#!/usr/bin/env bash
# Profile-guided build of the Linux game (clang), optional: compile once with counters, play, compile again using
# the counts, so hot code is laid out together and branches go the way they usually go. Covers the lifted PPU and
# SPU code and the runtime alike. From AlexWooz's PR #44 (Steam Deck, US 2.17, race paused on the starting grid:
# 107.4 ms a frame with the normal build, 92.5 ms with this one), with zarif98's llvm-profdata-N lookup (#44).
#
#   bash GT5/scripts/pgo_linux.sh gen     # build-pgo-gen/gt5, with counters (an hour or more on a Steam Deck)
#   bash GT5/scripts/pgo_linux.sh record  # puts it in build-linux/gt5 and LLVM_PROFILE_FILE in settings.sh: play
#                                         # menus and a race as usual, quit with Esc (Game Mode: quit from the
#                                         # game, not from Steam), then:
#   bash GT5/scripts/pgo_linux.sh use     # merges the counts, puts the normal build back, builds build-pgo-use/gt5
#   bash GT5/scripts/pgo_linux.sh install # build-linux/gt5 = the profile-guided build (normal one: gt5.release)
#   bash GT5/scripts/pgo_linux.sh normal  # the normal build back in build-linux/gt5
#
# Same processor level and options as setup.sh's build (read from build-linux/CMakeCache.txt). The counts are made
# by playing, so they stay on this PC (GT5/analysis/pgo, never committed). After an update that re-lifts, record
# again (old counts are only partly used); setup.sh's next rebuild of build-linux/gt5 is the normal build again.
set -euo pipefail
GT5="$(cd "$(dirname "$0")/.." && pwd)"
PROF="$GT5/analysis/pgo"
CACHE="$GT5/build-linux/CMakeCache.txt"
have() { command -v "$1" > /dev/null 2>&1; }
stop() { echo "pgo_linux.sh: $*" >&2; exit 1; }
NINJA=ninja; have ninja || NINJA=ninja-build
mem_gb=$(( $(awk '/MemAvailable/ {print $2}' /proc/meminfo) / 1048576 ))
JOBS="${JOBS:-$(nproc)}"; [ $((mem_gb / 2)) -lt "$JOBS" ] && JOBS=$((mem_gb / 2)); [ "$JOBS" -lt 1 ] && JOBS=1
# llvm-profdata of clang's own version first (Ubuntu installs only llvm-profdata-18 and the like), else the plain name.
PROFDATA=""
for p in "llvm-profdata-$(clang -dumpversion 2> /dev/null | cut -d. -f1)" llvm-profdata; do
    have "$p" && { PROFDATA="$p"; break; }
done
need_profdata() {
    [ -n "$PROFDATA" ] || stop "llvm-profdata is missing. It comes with LLVM's tools, the same version as clang" \
        "(Ubuntu/Debian: sudo apt install llvm; Fedora: sudo dnf install llvm; Arch: sudo pacman -S llvm)."
}
opt() { sed -n "s/^$1:[A-Z]*=//p" "$CACHE" 2> /dev/null; }
cfg() {   # cfg <dir> <flags> [more cmake args]
    [ -f "$CACHE" ] || stop "build the game with setup.sh first (no $CACHE yet)."
    cmake -S "$GT5/linux" -B "$GT5/$1" -G Ninja -DCMAKE_MAKE_PROGRAM="$(command -v $NINJA)" \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
        -DGT5_CPU="$(opt GT5_CPU)" -DGT5_LINUX_DETAIL="$(opt GT5_LINUX_DETAIL)" -DGT5_PPU_NATIVE="$(opt GT5_PPU_NATIVE)" \
        "-DCMAKE_C_FLAGS=$2" "-DCMAKE_CXX_FLAGS=$2" "${@:3}"
}
put() {   # put <binary>: becomes build-linux/gt5, also while the game runs (a copy over a running program fails
          # with "Text file busy"; a rename does not)
    cp -p "$1" "$GT5/build-linux/gt5.new" && mv -f "$GT5/build-linux/gt5.new" "$GT5/build-linux/gt5"
}
drop_record_lines() {
    [ -f "$GT5/settings.sh" ] && sed -i "/pgo_linux.sh record/d; /LLVM_PROFILE_FILE/d" "$GT5/settings.sh"
    return 0
}
case "${1:-}" in
gen)
    need_profdata
    cfg build-pgo-gen "-fprofile-generate" -DCMAKE_EXE_LINKER_FLAGS=-fprofile-generate
    "$NINJA" -C "$GT5/build-pgo-gen" -j "$JOBS" gt5
    echo "Next: bash GT5/scripts/pgo_linux.sh record" ;;
record)
    [ -x "$GT5/build-pgo-gen/gt5" ] || stop "run gen first."
    mkdir -p "$PROF"; rm -f "$PROF"/*.profraw
    [ -f "$GT5/build-linux/gt5.release" ] || cp -p "$GT5/build-linux/gt5" "$GT5/build-linux/gt5.release"
    put "$GT5/build-pgo-gen/gt5"
    drop_record_lines
    printf '# pgo_linux.sh record (for a while)\nexport LLVM_PROFILE_FILE=%s/gt5-%%p.profraw\n' "$PROF" >> "$GT5/settings.sh"
    echo "Play menus and a race, quit the game itself (Esc), then: bash GT5/scripts/pgo_linux.sh use" ;;
use)
    need_profdata
    ls "$PROF"/gt5-*.profraw > /dev/null 2>&1 || stop "no counts in $PROF yet: record, play, quit with Esc."
    "$PROFDATA" merge -o "$PROF/gt5.profdata" "$PROF"/gt5-*.profraw
    drop_record_lines
    if [ -f "$GT5/build-linux/gt5.release" ]; then put "$GT5/build-linux/gt5.release"; fi
    cfg build-pgo-use "-fprofile-use=$PROF/gt5.profdata -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date"
    # ninja doesn't track the profile: with the same flags and sources a new profile would be ignored ("no work to
    # do"), so every object is built again.
    "$NINJA" -C "$GT5/build-pgo-use" -t clean > /dev/null
    "$NINJA" -C "$GT5/build-pgo-use" -j "$JOBS" gt5
    echo "Next: bash GT5/scripts/pgo_linux.sh install" ;;
install)
    [ -x "$GT5/build-pgo-use/gt5" ] || stop "run use first."
    [ -f "$GT5/build-linux/gt5.release" ] || cp -p "$GT5/build-linux/gt5" "$GT5/build-linux/gt5.release"
    put "$GT5/build-pgo-use/gt5"
    echo "build-linux/gt5 is now the profile-guided build (the normal one: build-linux/gt5.release;" \
         "bash GT5/scripts/pgo_linux.sh normal puts it back)." ;;
normal)
    [ -f "$GT5/build-linux/gt5.release" ] || stop "no build-linux/gt5.release: build-linux/gt5 is already the normal build."
    drop_record_lines
    put "$GT5/build-linux/gt5.release"
    echo "build-linux/gt5 is the normal build again." ;;
*) sed -n '2,17p' "$0"; exit 1 ;;
esac
