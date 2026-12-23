#!/usr/bin/env bash
# test_spu_prof.sh -- the branch counts of the SPU jobs (src/native/spu_prof.py, cmake/spu_prof.cmake) with this system's
# clang, CMake and Python (check_build.sh runs it; no game files needed): does clang take the file spu_prof.py writes,
# does it use the counts, and does the build step give them to the right source?
G="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && { pwd -W 2> /dev/null || pwd; })"   # (Git Bash: C:/..., for CMake)
CC="${CC:-clang}"
PY=python3; command -v python3 > /dev/null 2>&1 || PY=python
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
bad=0
ok() { echo "  ok: $1"; }
wrong() { echo "  WRONG: $1"; bad=1; }

# 1. a function with a branch, its hash as this clang works it out, and made-up counts for it
cat > "$T/f.c" <<'C'
extern int a(void), b(void);
int gt5_wtest_f(int x) { if (x > 3) return a(); return b(); }
C
"$CC" -O0 -fprofile-instr-generate -emit-llvm -S "$T/f.c" -o "$T/f.ll" || { echo "test_spu_prof: this clang makes no counts"; exit 1; }
h="$(sed -n 's/^@__profd_gt5_wtest_f = .*{ i64 [-0-9]*, i64 \([-0-9]*\),.*/\1/p' "$T/f.ll")"
[ -n "$h" ] && ok "hash $h" || wrong "no hash in $(grep profd "$T/f.ll")"
"$PY" - "$h" "$T/t.txt" <<'P'
import sys
open(sys.argv[2], "w").write("image wtest\n@f %x 1000 10\n@other 1234 5 0*3 7\n%%s 99 1\n" % (int(sys.argv[1] or 0) & (1 << 64) - 1))
P
f="$("$PY" "$G/src/native/spu_prof.py" "$T/t.txt" "$T/out" wother wtest)"
case "$f" in wtest.*.profdata) ok "written: $f";; *) wrong "spu_prof.py printed '$f'";; esac
"$CC" -O1 "-fprofile-instr-use=$T/out/$f" -emit-llvm -S "$T/f.c" -o "$T/g.ll" 2> "$T/err"
if [ $? = 0 ] && [ ! -s "$T/err" ]; then ok "clang reads it"; else wrong "clang: $(cat "$T/err")"; fi
if grep -q 'function_entry_count.*i64 1000' "$T/g.ll" && grep -qE '"branch_weights".*(i32 11, i32 991|i32 991, i32 11)' "$T/g.ll"; then ok "the counts are the ones written"
else wrong "counts: $(grep -E 'entry_count|branch_weights' "$T/g.ll")"; fi

# 2. the build step: two made-up jobs, one of them named like a job the table has counts for
mkdir -p "$T/p/w018CAD00" "$T/p/wnone"
echo 'int x(void) { return 1; }' > "$T/p/w018CAD00/spu_recomp.c"
echo 'int y(void) { return 2; }' > "$T/p/wnone/spu_recomp.c"
cat > "$T/p/CMakeLists.txt" <<C
cmake_minimum_required(VERSION 3.20)
project(t C)
set(S \${CMAKE_CURRENT_SOURCE_DIR}/w018CAD00/spu_recomp.c \${CMAKE_CURRENT_SOURCE_DIR}/wnone/spu_recomp.c)
set_source_files_properties(\${S} PROPERTIES COMPILE_OPTIONS "-O2;-w")
include("$G/cmake/spu_prof.cmake")
gt5_spu_profile("$G" \${S})
add_library(t OBJECT \${S})
foreach(s \${S})
    get_source_file_property(o \${s} COMPILE_OPTIONS)
    message(STATUS "options: \${o}")
endforeach()
C
N=ninja; command -v ninja > /dev/null 2>&1 || N=ninja-build
if cmake -S "$T/p" -B "$T/b" -G Ninja -DCMAKE_MAKE_PROGRAM="$(command -v $N)" -DCMAKE_C_COMPILER="$CC" > "$T/log" 2>&1 && cmake --build "$T/b" >> "$T/log" 2>&1
then ok "it builds"; else wrong "the build step: $(tail -n 20 "$T/log")"; fi
grep -q 'SPU profile:     w018CAD00$' "$T/log" && ok "one job has counts" || wrong "$(grep 'SPU profile' "$T/log")"
grep -q -- '-- options: -O2;-w;-fprofile-instr-use=.*/spu_prof/w018CAD00\.[0-9a-f]*\.profdata$' "$T/log" && grep -q -- '-- options: -O2;-w$' "$T/log" &&
    ok "and only that one's compile line names them" || wrong "$(grep -- '-- options' "$T/log")"
[ $bad = 0 ] && echo "test_spu_prof: ok"
exit $bad
