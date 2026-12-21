#!/usr/bin/env bash
# The Linux build checked without the game: GT5's hand-written sources (GT5/src, the boot scaffold) and the ps3recomp
# runtime compiled by the Linux compiler and linked, with the runtime's smoke title standing in for the lifted game
# code (GT5_CHECK_ONLY in GT5/linux/CMakeLists.txt). No game files are needed and nothing comes out to play. The share
# repository runs this on every push (.github/workflows/linux-build.yml), so a break like GitHub #97 (a source only
# the Windows list had) or #112 (a function only the Windows build defines) shows there, not at a player's setup.
#
#   bash GT5/linux/check_build.sh [build folder]          (default GT5/build-check; safe to run again)
#
# ps3recomp: $PS3RECOMP_DIR if set (a checkout with GT5/patches/ps3recomp.patch applied), else the one setup.sh made
# beside GT5 (../ps3recomp), else a clone of upstream at GT5/patches/ps3recomp-base.txt with the patch applied, in
# the build folder. Compiler: $CC / $CXX (default clang / clang++, as setup.sh). Jobs: $GT5_CHECK_JOBS (default: cores).
# Needs what setup.sh installs: git, python3, clang, cmake, ninja, SDL2, Vulkan headers, glslang, FFmpeg headers.
#
# Passes with "check_build: OK" and exit 0. Fails with "check_build: FAILED: <why>" and exit 1.
set -uo pipefail

GT5="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${1:-$GT5/build-check}"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
LOG="$OUT/check_build.log"
fail() { echo "check_build: FAILED: $*" >&2; exit 1; }
have() { command -v "$1" > /dev/null 2>&1; }

for t in git python3 cmake; do have "$t" || fail "$t is not installed"; done
NINJA=ninja; have ninja || NINJA=ninja-build; have "$NINJA" || fail "ninja is not installed"
CC="${CC:-clang}"; CXX="${CXX:-clang++}"
have "$CC" && have "$CXX" || fail "$CC / $CXX not found (the game code needs Clang)"
JOBS="${GT5_CHECK_JOBS:-$(nproc 2> /dev/null || echo 2)}"

# ---- 1. ps3recomp with this version's patch ------------------------------------------------------------------------
RC="${PS3RECOMP_DIR:-}"
if [ -z "$RC" ] && [ -f "$GT5/../ps3recomp/CMakeLists.txt" ]; then
    RC="$(cd "$GT5/../ps3recomp" && pwd)"
    echo "check_build: ps3recomp beside GT5 ($RC), as it is"
elif [ -z "$RC" ]; then
    RC="$OUT/ps3recomp"
    PATCH="$GT5/patches/ps3recomp.patch"
    [ -f "$PATCH" ] || fail "no $PATCH"
    [ -f "$GT5/patches/ps3recomp-base.txt" ] || fail "no GT5/patches/ps3recomp-base.txt (the ps3recomp commit the patch is for)"
    BASEC="$(tr -d '\r\n ' < "$GT5/patches/ps3recomp-base.txt")"
    want="$BASEC $(sha1sum "$PATCH" | cut -d' ' -f1)"
    if [ "$(cat "$OUT/ps3recomp.applied" 2> /dev/null)" != "$want" ]; then
        if [ ! -d "$RC/.git" ]; then
            git clone --quiet --config core.autocrlf=false https://github.com/sp00nznet/ps3recomp.git "$RC" ||
                fail "couldn't clone ps3recomp"
        fi
        git -C "$RC" cat-file -e "$BASEC^{commit}" 2> /dev/null || git -C "$RC" fetch --quiet origin "$BASEC" ||
            fail "couldn't fetch ps3recomp $BASEC"
        git -C "$RC" checkout --quiet --force "$BASEC" && git -C "$RC" clean -fdq || fail "couldn't check out ps3recomp $BASEC"
        git -C "$RC" apply --whitespace=nowarn "$PATCH" || fail "GT5/patches/ps3recomp.patch doesn't apply to ps3recomp $BASEC"
        echo "$want" > "$OUT/ps3recomp.applied"
    fi
    echo "check_build: ps3recomp $BASEC with this version's patch"
fi
[ -f "$RC/tools/make_smoke_elf.py" ] || fail "$RC has no tools/make_smoke_elf.py (the smoke title the check links against)"

# ---- 2. configure: check-only, with the two off-unless-asked parts too (their sources are hand-written as well) -----
cmake -S "$GT5/linux" -B "$OUT/cmake" -G Ninja -DCMAKE_MAKE_PROGRAM="$(command -v $NINJA)" \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER="$CC" -DCMAKE_CXX_COMPILER="$CXX" -DPS3RECOMP_DIR="$RC" \
      -DGT5_CHECK_ONLY=ON -DGT5_LINUX_DETAIL=ON -DGT5_PPU_NATIVE=ON 2>&1 | tee "$LOG"
[ "${PIPESTATUS[0]}" -eq 0 ] || fail "configuring failed (see above)"

# ---- 3. compile and link ---------------------------------------------------------------------------------------------
cmake --build "$OUT/cmake" --target gt5 -j "$JOBS" 2>&1 | tee -a "$LOG"
[ "${PIPESTATUS[0]}" -eq 0 ] || fail "the build failed (see the first error above)"
[ -x "$OUT/cmake/gt5" ] || fail "no program came out of the link"

# ---- 4. the names the link could not find: the lifted code's pass, any other fails ---------------------------------
python3 - "$LOG" "$GT5/linux/check_lifted_symbols.txt" << 'PYEOF'
import re, sys
log = open(sys.argv[1], encoding="utf-8", errors="replace").read()
names, pats = set(), []
for line in open(sys.argv[2], encoding="utf-8"):
    line = line.strip()
    if not line or line.startswith("#"):
        continue
    if line.startswith("re:"):
        pats.append(re.compile(line[3:]))
    else:
        names.add(line)
seen = set()
# GNU ld: "undefined reference to `name'"; lld: "undefined symbol: name"
for m in re.finditer(r"undefined reference to [`']([^'\n]+)'|undefined symbol: ([^\n]+)", log):
    seen.add((m.group(1) or m.group(2)).strip())
bad = sorted(n for n in seen if n not in names and not any(p.search(n) for p in pats))
ok = len(seen) - len(bad)
if ok:
    print("check_build: %d name(s) only the lifted game code supplies (check_lifted_symbols.txt)" % ok)
if bad:
    print("check_build: the link found no definition of:")
    for n in bad:
        print("  " + n)
    print("A function the Linux build lacks (only defined for Windows?), or a source missing from GT5/linux/CMakeLists.txt.")
    sys.exit(1)
PYEOF
[ $? -eq 0 ] || fail "undefined names in the link (listed above)"

# ---- 5. what only a Linux system can answer: the runtime's own tests of its Linux parts -------------------------------
T="$OUT/tests"; mkdir -p "$T"
unit() {   # unit <name> <flags and sources...>: built and run, two minutes at most
    local name="$1"; shift
    ( cd "$RC" && "$CC" -O2 -w -D_GNU_SOURCE "$@" -o "$T/$name" -lpthread -ldl -lm ) >> "$LOG" 2>&1 ||
        fail "test $name doesn't compile (see $LOG)"
    timeout 120 "$T/$name" > "$T/$name.txt" 2>&1
    local rc=$?
    tail -n 2 "$T/$name.txt" | sed "s/^/  $name: /"
    [ $rc -eq 0 ] || { tail -n 30 "$T/$name.txt"; fail "test $name (exit $rc)"; }
}
if [ -f "$RC/libs/video/tests/test_rsx_write_watch.c" ]; then
    unit win32_compat -std=gnu17 -I runtime/platform runtime/platform/tests/test_win32_compat.c runtime/platform/win32_compat.c
    unit write_watch -I libs/video libs/video/tests/test_rsx_write_watch.c
    unit vk_suballoc -I libs/video libs/video/tests/test_vk_suballoc.c
    unit vp_const_rows -I include -I libs/video libs/video/tests/test_vp_const_rows.c libs/video/rsx_vp_decompiler.c
fi
echo "check_build: OK (GT5's hand-written code and the runtime compile, link and pass their tests on Linux)"
