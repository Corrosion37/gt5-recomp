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
cmake --build "$OUT/cmake" --target gt5 -j "$JOBS" -- -k 0 2>&1 | tee -a "$LOG"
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

SPU_TESTS="test_spu_direct test_spu_drain_launch test_spu_float_rz_mode test_spu_sdcrz test_spu_dispatch_miss
           test_spu_decrementer test_spu_machine_status test_spu_interpreter_handoff test_spu_interpreter_interrupt_branches
           test_spu_event_ack_sn test_spu_event_atomic test_spu_event_producers test_spu_irqwait_diag test_spu_raw_start
           test_spu_raw_runcntl_stop test_spu_workload_masked test_spu_dma_repeat test_spu_context_registries
           test_spurs_task_signal test_spurs_request test_spurs_first test_put_engine check_vm_pages"
BADT=""
# ---- 5. what only a Linux system can answer: the runtime's own tests of its Linux parts -------------------------------
T="$OUT/tests"; mkdir -p "$T"
BADU=""    # tests that failed: the others still run, the check ends with their names
bad() { echo "check_build: $*" >&2; BADU="$BADU [$*]"; }
unit() {   # unit <name> <flags and sources...>: built and run, two minutes at most
    local name="$1"; shift
    ( cd "$RC" && "$CC" -O2 -w -D_GNU_SOURCE "$@" -o "$T/$name" -lpthread -ldl -lm ) >> "$LOG" 2>&1 ||
        { grep -E "error|undefined|multiple definition" "$LOG" | tail -n 20; bad "test $name doesn't compile"; return 0; }
    timeout 120 "$T/$name" > "$T/$name.txt" 2>&1
    local rc=$?
    tail -n 2 "$T/$name.txt" | sed "s/^/  $name: /"
    [ $rc -eq 0 ] || { tail -n 30 "$T/$name.txt"; bad "test $name (exit $rc)"; }
    return 0
}
if [ -f "$RC/libs/video/tests/test_rsx_write_watch.c" ]; then
    unit win32_compat -std=gnu17 -I include -I runtime/platform runtime/platform/tests/test_win32_compat.c runtime/platform/win32_compat.c
    # The shim's locks with many threads in them, and what a hand-off costs: its own on Linux, then pthread's for comparison
    LK=(-std=gnu17 -I include -I runtime/platform runtime/platform/tests/test_locks.c runtime/platform/win32_compat.c)
    unit locks_pthread -DPS3_PTHREAD_LOCKS "${LK[@]}"; grep " each," "$T/locks_pthread.txt" | sed 's/^/  pthread: /'
    unit locks "${LK[@]}"; grep " each," "$T/locks.txt" | sed 's/^/  futex:   /'
    # The lock of the lines the game shares with its SPU jobs: a lock per group of lines
    unit lockline -std=gnu17 -I include -I runtime/spu -I runtime/platform -I runtime runtime/spu/tests/test_lockline.c runtime/spu/spu_coherency.c
    grep "a second" "$T/lockline.txt" | sed 's/^/  /'
    if timeout 180 "$T/lockline" broken > /dev/null 2>&1; then bad "test lockline: the broken run passed"; fi
    # A closed page of the guest's memory opens for whoever touches it, as often as a new thread's stack closes it again
    VF=(-std=c++20 -I include -I runtime/memory runtime/ppu/tests/test_vm_fault.cpp -lstdc++)
    unit vm_fault "${VF[@]}"; sed 's/^/  /' "$T/vm_fault.txt"
    if timeout 120 "$T/vm_fault" broken > "$T/vm_fault_old.txt" 2>&1; then cat "$T/vm_fault_old.txt"; bad "test vm_fault: the rule from before passed"; fi
    sed 's/^/  the rule from before: /' "$T/vm_fault_old.txt"
    # A crash, or a program that stands still: the file that says where, also while the locks of stderr and malloc are held
    LR=(-std=gnu17 -I include -I runtime/platform runtime/platform/tests/test_linux_report.c runtime/platform/linux_report.c
        runtime/platform/ps3_stdio.c runtime/platform/win32_compat.c)
    unit linux_report "${LR[@]}"; sed 's/^/  /' "$T/linux_report.txt"
    if timeout 200 "$T/linux_report" without > "$T/linux_report_old.txt" 2>&1; then bad "test linux_report: it passed without the report"; fi
    # The same with every thread made by the game's own pthread_create, which gives it its signal stack
    unit linux_report_own "${LR[@]}" "$GT5/linux/thread_stack.c" -Wl,--export-dynamic-symbol=pthread_create
    # Short slices for the threads others wait for (Linux 6.12 and later)
    unit slices -I include -I runtime/platform runtime/platform/tests/test_thread_slice.c runtime/platform/win32_compat.c
    grep -v "ok;" "$T/slices.txt" | sed 's/^/  /'
    unit write_watch -I libs/video libs/video/tests/test_rsx_write_watch.c
    printf '%s\n' '#define main ww_main' '#include "tests/test_rsx_write_watch.c"' '#undef main' \
        'int main(void) { char* a[] = { "t", "big", 0 }; return ww_main(2, a); }' > "$T/ww_big.c"
    unit write_watch_big -I libs/video "$T/ww_big.c"
    # one question about written pages for many kept draws and textures; "1" leaves reports out and must fail
    unit page_group -I libs/video libs/video/tests/test_page_group.c
    for b in 1 2; do if timeout 180 "$T/page_group" $b > /dev/null 2>&1; then bad "test page_group: the broken run $b passed"; fi; done
    unit vk_suballoc -I libs/video libs/video/tests/test_vk_suballoc.c
    unit vp_const_rows -I include -I libs/video libs/video/tests/test_vp_const_rows.c libs/video/rsx_vp_decompiler.c
    # A pixel program drawn again with other constants, read in one pass: the same answers as the six passes give
    unit fp_shape -I include -I libs/video libs/video/tests/test_fp_shape.c libs/video/rsx_fp_decompiler.c
    # a draw's vertices in the order they lie in memory (LD_VX_ORDER)
    unit vertex_order -std=gnu17 -msse4.1 -I include -I libs/video -ffunction-sections -fdata-sections -Wl,--gc-sections \
        libs/video/tests/test_vertex_order.c libs/video/rsx_vertex_compact.c libs/video/rsx_dispatch.c
    # The vertices of indexed draws on a thread of their own (RSX_VQ): the right ones, none read after the game wrote over
    # them. Told to write a label or its own data too early (1, 2) it must fail, or the test sees nothing.
    VQ=(-std=gnu17 -msse4.1 -I include -I libs/video -I runtime/platform -ffunction-sections -fdata-sections -Wl,--gc-sections
        libs/video/tests/test_vertex_queue.c libs/video/rsx_vertex_queue.c libs/video/rsx_vertex_compact.c libs/video/rsx_dispatch.c
        runtime/platform/win32_compat.c)
    unit vertex_queue "${VQ[@]}"
    for w in 1 2; do timeout 120 "$T/vertex_queue" 400000 $w > "$T/vq_wrong.txt" 2>&1 && bad "test vertex_queue: order $w broken and not seen"; done
    # The draw engine Linux uses: its own test, random draws with and without each saving among them
    DE=(-std=gnu17 -msse4.1 -I include -I libs/video -I runtime/platform -I runtime/settings -I runtime/menu
        libs/video/rsx_draw_engine.c libs/video/rsx_finetex.c libs/video/rsx_dispatch.c libs/video/rsx_vertex_compact.c libs/video/rsx_vertex_queue.c
        libs/video/rsx_texture_layout.c libs/video/rsx_standin.c libs/video/rsx_scene.c libs/video/rsx_mem.c
        libs/video/rsx_vp_decompiler.c libs/video/rsx_fp_decompiler.c libs/video/rsx_texpack.c libs/video/rsx_frame_rate.c
        libs/video/rsx_hlslc.c runtime/platform/win32_compat.c runtime/settings/gt5_settings.c libs/video/tests/engine_test_host.c)
    unit draw_engine "${DE[@]}" libs/video/tests/test_rsx_draw_engine.c
    unit standin_budget libs/video/tests/test_standin_budget.c
    # [materials] what a loaded model says of its pipelines, and that a damaged one is only left out
    unit materials -std=gnu17 -msse4.1 -I include -I libs/video -I runtime/platform libs/video/tests/test_materials.c runtime/platform/win32_compat.c
    # how much of the picture a draw covers, from its vertices: what is drawn first while its shader is being made
    unit draw_size -std=gnu17 -msse4.1 -I include -I libs/video -ffunction-sections -fdata-sections -Wl,--gc-sections \
        libs/video/tests/test_draw_size.c libs/video/rsx_dispatch.c -lm
    ( mkdir -p "$T/intro" && cd "$T/intro" && "$CC" -O2 -w -D_GNU_SOURCE -I "$RC/runtime/syscalls" "$RC/tests/test_intro_movie.c" -o t && ./t ) > "$T/intro.txt" 2>&1 ||
        { grep -v "  ok " "$T/intro.txt"; bad "test intro_movie"; }                    # when the opening movie plays
    unit menu_wait libs/video/tests/test_menu_wait.c      # a new car waited for in a menu, never in a race or replay
    unit full_size libs/video/tests/test_full_size.c -lm   # the picture at the window's own pixels: every window and margin comes out whole
    # [smoke] tyre smoke and dust at the picture's resolution: which passes, and what scale (rsx_smoke_scale.h)
    unit smoke_scale -I include -I libs/video libs/video/tests/test_smoke_scale.c
    # [mips] a DXT texture's smaller levels, checked and made again: against the plain versions, with SSE4.1 and without
    unit dxt_mips -std=gnu17 -msse4.1 -I include -I libs/video libs/video/tests/test_dxt_mips.c -lm
    unit dxt_mips_plain -std=gnu17 -I include -I libs/video libs/video/tests/test_dxt_mips.c -lm
    unit engine_mips $(printf '%s\n' "${DE[@]}" | grep -v '^libs/video/rsx_draw_engine.c$') libs/video/tests/test_engine_mips.c   # it takes the engine in
    # The same engine on a Vulkan driver, Mesa's software one if there is no other: random scenes, the targets' pixels
    # summed. The sums must not change with the record thread (VK_REC). With the packed vertices (LD_VX_PACK) the driver
    # turns bytes into floats itself, rounded either way in the last bit: a step of 255 here and there (px_diff.py). And
    # with Vulkan's validation layer there must be no complaint that isn't there without them.
    SP="$(find "$OUT/cmake" -name 'rsx_shader_spirv.cpp.o' | head -n 1)"
    if [ -n "$SP" ] && ls /usr/share/vulkan/icd.d/*.json > /dev/null 2>&1; then
        GL="$( { grep -oE '[^ =]*lib(glslang|SPIRV|SPVRemapper|HLSL|MachineIndependent|GenericCodeGen|OSDependent|OGLCompiler)[^ ]*[.](a|so)|-lSPIRV[^ ]*' \
              "$OUT/cmake/build.ninja"; ls /usr/lib/*/libSPIRV-Tools.a /usr/lib/*/libSPIRV-Tools-opt.a 2> /dev/null; } | sort -u | tr '\n' ' ')"
        # shellcheck disable=SC2086
        ( cd "$RC" && "$CC" -O2 -w -D_GNU_SOURCE -DPS3RECOMP_HAVE_SPIRV_TRANSLATION=1 -DPS3RECOMP_HAS_VULKAN=1 "${DE[@]}" \
              libs/video/rsx_vulkan_backend.c libs/video/tests/vk_test_host.c libs/video/tests/test_vk_engine_pixels.c "$SP" \
              -Wl,--start-group $GL -Wl,--end-group $(pkg-config --cflags --libs sdl2) -o "$T/vk_pixels" -lstdc++ -lpthread -ldl -lm \
        ) >> "$LOG" 2>&1 || { grep -E "error|undefined|multiple definition" "$LOG" | tail -n 20; bad "test vk_pixels doesn't compile (see $LOG)"; }
        px() {   # px <name> <VK_REC> <LD_VX_PACK> <seed> <frames> <draws> [more VAR=value ...]
            local f="$T/vkpx_$1.txt" r="$2" v="$3" a=("$4" "$5" "$6"); shift 6
            env PS3RECOMP_VK_GUEST_PROGRAMS=1 VK_DRAW_BATCH=1 PS3RECOMP_VK_ASYNC_SHADERS=0 PS3RECOMP_VK_NO_READBACK=1 \
                PX_DUMP="$f.px" VK_REC="$r" LD_VX_PACK="$v" "$@" timeout 300 "$T/vk_pixels" "${a[@]}" > "$f" 2> "$f.err" ||
                { tail -n 20 "$f" "$f.err"; bad "test vk_pixels: $f"; }
        }
        for s in 1 2; do
            px "$s-plain" 0 0 $s 30 120 RSX_VQ=0; px "$s-rec" 1 0 $s 30 120 RSX_VQ=0; px "$s-pack" 0 1 $s 30 120; px "$s-both" 1 1 $s 30 120
            px "$s-vq" 0 0 $s 30 120 RSX_VQ=1; px "$s-vqrec" 1 0 $s 30 120 RSX_VQ=1
            # what draws a part whose shader is still being made: the general shaders, here made to draw all they can
            px "$s-standin" 1 0 $s 30 120 VK_STANDIN_ALL=1
            grep -qE "stand-in: [1-9][0-9]* draws by [1-9]" "$T/vkpx_$s-standin.txt.err" || { grep stand-in "$T/vkpx_$s-standin.txt.err"; bad "test vk_pixels: the general shaders drew nothing"; }
            python3 "$RC/libs/video/tests/px_diff.py" "$T/vkpx_$s-plain.txt.px" "$T/vkpx_$s-standin.txt.px" > "$T/px_diff.txt" ||
                { cat "$T/px_diff.txt"; bad "test vk_pixels: other pixels with the general shaders (scene $s)"; }
            sed "s/px_diff:/  vk_pixels: general shaders, scene $s:/; s/; by target.*//" "$T/px_diff.txt"
            grep -o "stand-in: [0-9]* draws.*" "$T/vkpx_$s-standin.txt.err" | sed 's/^/  vk_pixels: /'
            grep -o "[[]card[]] a picture takes.*" "$T/vkpx_$s-rec.txt.err" | sed 's/^/  vk_pixels: /' || bad "test vk_pixels: no time from the card"
            cmp "$T/vkpx_$s-plain.txt" "$T/vkpx_$s-rec.txt" || bad "test vk_pixels: other pixels with the record thread (scene $s)"
            for k in vq vqrec; do
                cmp "$T/vkpx_$s-plain.txt" "$T/vkpx_$s-$k.txt" || bad "test vk_pixels: other pixels with the vertex thread (scene $s, $k)"
                grep -q "a thread of their own (RSX_VQ)" "$T/vkpx_$s-$k.txt.err" || bad "test vk_pixels: no vertex thread"
            done
            cmp "$T/vkpx_$s-pack.txt" "$T/vkpx_$s-both.txt" || bad "test vk_pixels: other pixels with the record thread, packed (scene $s)"
            python3 "$RC/libs/video/tests/px_diff.py" "$T/vkpx_$s-plain.txt.px" "$T/vkpx_$s-pack.txt.px" > "$T/px_diff.txt" ||
                { cat "$T/px_diff.txt"; bad "test vk_pixels: other pixels with packed vertices (scene $s)"; }
            sed "s/px_diff:/  vk_pixels: packed vertices, scene $s:/; s/; by target.*//" "$T/px_diff.txt"
            grep -q "record thread: on" "$T/vkpx_$s-both.txt.err" || bad "test vk_pixels: no record thread"
        done
        echo "  vk_pixels: $(grep -o 'using device.*' "$T/vkpx_1-both.txt.err" | head -n 1): the same pixels with the record thread and the vertex thread"
        # a depth buffer read, drawn over without a clear and read again: the second read shows the second depth
        env PS3RECOMP_VK_GUEST_PROGRAMS=1 VK_DRAW_BATCH=1 PS3RECOMP_VK_ASYNC_SHADERS=0 PS3RECOMP_VK_NO_READBACK=1 timeout 300 "$T/vk_pixels" 1 1 1 depth \
            > "$T/vkpx_depth.txt" 2> "$T/vkpx_depth.err" || { tail -n 14 "$T/vkpx_depth.txt" "$T/vkpx_depth.err"; bad "test vk_pixels: a read shows old depth"; }
        # the picture for the launcher: the 3D picture without what the game draws over it
        env PS3RECOMP_VK_GUEST_PROGRAMS=1 VK_DRAW_BATCH=1 PS3RECOMP_VK_ASYNC_SHADERS=0 PS3RECOMP_VK_NO_READBACK=1 timeout 300 "$T/vk_pixels" 1 1 1 cover \
            > "$T/vkpx_cover.txt" 2> "$T/vkpx_cover.err" || { tail -n 14 "$T/vkpx_cover.txt" "$T/vkpx_cover.err"; bad "test vk_pixels: the picture for the launcher"; }
        for k in plain both; do echo "  vk_pixels: $k: $(grep -o 'processor.*' "$T/vkpx_1-$k.txt.err")"; done
        # What the drawing thread waits for the card for: a picture the game copies out every frame stops nothing
        # shellcheck disable=SC2086
        ( cd "$RC" && "$CC" -O2 -w -D_GNU_SOURCE -DPS3RECOMP_HAVE_SPIRV_TRANSLATION=1 -DPS3RECOMP_HAS_VULKAN=1 "${DE[@]}" \
              libs/video/rsx_vulkan_backend.c libs/video/tests/vk_test_host.c libs/video/tests/test_vk_waits.c "$SP" \
              -Wl,--start-group $GL -Wl,--end-group $(pkg-config --cflags --libs sdl2) -o "$T/vk_waits" -lstdc++ -lpthread -ldl -lm \
        ) >> "$LOG" 2>&1 || { grep -E "error|undefined|multiple definition" "$LOG" | tail -n 20; bad "test vk_waits doesn't compile (see $LOG)"; }
        # (at the game's size and at twice it, where a picture is made small on the card before it goes out)
        for x in 1 2; do
            env PS3RECOMP_VK_GUEST_PROGRAMS=1 VK_DRAW_BATCH=1 PS3RECOMP_VK_ASYNC_SHADERS=0 VK_REC=0 LD_RES_SCALE=$x timeout 300 "$T/vk_waits" read \
                > "$T/vk_waits.txt" 2> "$T/vk_waits.err" || { cat "$T/vk_waits.txt"; tail -n 20 "$T/vk_waits.err"; bad "test vk_waits, size x$x"; }
            sed "s/^/  vk_waits x$x: /" "$T/vk_waits.txt"
        done
        # The in-game menu: opened by F1 and by Select + Start, a change written to settings.sh, the quit question
        IG="$GT5/third_party/imgui"
        if [ -f "$IG/backends/imgui_impl_vulkan.cpp" ]; then
            MD=(-O1 -w -D_GNU_SOURCE -DVK_NO_PROTOTYPES -DIMGUI_DISABLE_DEMO_WINDOWS -DIMGUI_DISABLE_DEBUG_TOOLS
                -DIMGUI_DISABLE_OBSOLETE_FUNCTIONS -I "$GT5/src/menu" -I "$GT5/src" -I "$GT5/linux" -I "$IG" -I "$IG/backends"
                -I runtime/settings -I runtime/platform -I include -I libs/codec -I libs/video)
            # shellcheck disable=SC2046
            ( cd "$RC" && "$CC" "${MD[@]}" -std=gnu17 -c "$GT5/src/menu/gt5_binds.c" -o "$T/mn_b.o" &&
              "$CC" "${MD[@]}" -std=gnu17 -c runtime/settings/gt5_settings.c -o "$T/mn_s.o" &&
              "$CC" "${MD[@]}" -std=gnu17 -c runtime/platform/win32_compat.c -o "$T/mn_w.o" &&
              "$CC" "${MD[@]}" -std=gnu17 -c libs/system/ps3_ask.c -o "$T/mn_a.o" &&
              "$CXX" "${MD[@]}" -std=c++20 $(pkg-config --cflags sdl2) "$GT5/linux/test_menu_sdl.cpp" \
                  "$GT5"/src/menu/{gt5_menu,gt5_menu_ui,gt5_menu_vk,gt5_menu_sdl,gt5_menu_rows,gt5_drift_ui,gt5_ghostrace_ui,gt5_party_ui,gt5_shot_file,gt5_cover,gt5_shot_vk,gt5_look,gt5_look_files,gt5_menustyle,gt5_look_vk}.cpp "$GT5/src/gt5_hud_layout.cpp" \
                  "$IG"/{imgui,imgui_draw,imgui_tables,imgui_widgets}.cpp "$IG/backends/imgui_impl_vulkan.cpp" \
                  "$T/mn_b.o" "$T/mn_s.o" "$T/mn_w.o" "$T/mn_a.o" $(pkg-config --libs sdl2) -o "$T/menu_sdl" -lpthread -ldl -lm \
            ) >> "$LOG" 2>&1 || { grep -E "error|undefined|multiple definition" "$LOG" | tail -n 20; bad "test menu_sdl doesn't compile (see $LOG)"; }
            ( cd "$T" && timeout 300 ./menu_sdl > menu_sdl.txt 2> menu_sdl.err ) || { cat "$T/menu_sdl.txt"; tail -n 20 "$T/menu_sdl.err"; bad "test menu_sdl"; }
            echo "  menu_sdl: $(grep -c PASS "$T/menu_sdl.txt") checks passed; $(grep -m 1 -o 'font: .*' "$T/menu_sdl.err")"
        fi
        # [smaa] LD_AA=smaa: the edges nearer to their lines, everything else and the HUD as it was, off again as before
        if [ -f "$GT5/third_party/smaa/AreaTex.h" ]; then
            # shellcheck disable=SC2046,SC2086
            ( cd "$RC" && "$CXX" -std=c++20 -O2 -w -c -I libs/video -I "$GT5/third_party/smaa" $(pkg-config --cflags sdl2) \
                  "$GT5/src/aa/gt5_smaa_vk.cpp" -o "$T/smaa_vk.o" &&
              "$CC" -O2 -w -D_GNU_SOURCE -DVK_TEST_SMAA=1 -DPS3RECOMP_HAVE_SPIRV_TRANSLATION=1 -DPS3RECOMP_HAS_VULKAN=1 "${DE[@]}" \
                  libs/video/rsx_vulkan_backend.c libs/video/tests/vk_test_host.c libs/video/tests/test_vk_smaa.c "$T/smaa_vk.o" "$SP" \
                  -Wl,--start-group $GL -Wl,--end-group $(pkg-config --cflags --libs sdl2) -o "$T/vk_smaa" -lstdc++ -lpthread -ldl -lm \
            ) >> "$LOG" 2>&1 || { grep -E "error|undefined|multiple definition" "$LOG" | tail -n 20; bad "test vk_smaa doesn't compile (see $LOG)"; }
            env PS3RECOMP_VK_GUEST_PROGRAMS=1 VK_DRAW_BATCH=1 PS3RECOMP_VK_ASYNC_SHADERS=0 timeout 300 "$T/vk_smaa" \
                > "$T/vk_smaa.txt" 2> "$T/vk_smaa.err" || { cat "$T/vk_smaa.txt"; tail -n 20 "$T/vk_smaa.err"; bad "test vk_smaa"; }
            grep -c PASS "$T/vk_smaa.txt" | sed 's/$/ checks passed/; s/^/  vk_smaa: /'
        fi
        # [smoke] the smoke's pass on the same driver: the size of its blocks before and after, and nothing else changed
        SE=(); for a in "${DE[@]}"; do [ "$a" = libs/video/rsx_draw_engine.c ] || SE+=("$a"); done    # the test includes it
        # shellcheck disable=SC2086
        ( cd "$RC" && "$CC" -O2 -w -D_GNU_SOURCE -DPS3RECOMP_HAVE_SPIRV_TRANSLATION=1 -DPS3RECOMP_HAS_VULKAN=1 "${SE[@]}" \
              libs/video/rsx_vulkan_backend.c libs/video/tests/vk_test_host.c libs/video/tests/test_vk_smoke_scale.c "$SP" \
              -Wl,--start-group $GL -Wl,--end-group $(pkg-config --cflags --libs sdl2) -o "$T/vk_smoke" -lstdc++ -lpthread -ldl -lm \
        ) >> "$LOG" 2>&1 || { grep -E "error|undefined|multiple definition" "$LOG" | tail -n 20; bad "test vk_smoke doesn't compile (see $LOG)"; }
        env VK_DRAW_BATCH=1 PS3RECOMP_VK_ASYNC_SHADERS=0 timeout 300 "$T/vk_smoke" 1 > "$T/vk_smoke.txt" 2> "$T/vk_smoke.err" ||
            { grep -v PASS "$T/vk_smoke.txt"; tail -n 20 "$T/vk_smoke.err"; bad "test vk_smoke"; }
        grep "blocks of" "$T/vk_smoke.txt" | sed 's/^.PASS./  vk_smoke:/'
        # [mirror] the 3D picture the other way round, the HUD as it is
        env VK_DRAW_BATCH=1 PS3RECOMP_VK_ASYNC_SHADERS=0 timeout 120 "$T/vk_smoke" mirror 1 > "$T/vk_mirror.txt" 2> "$T/vk_mirror.err" ||
            { grep -v PASS "$T/vk_mirror.txt"; tail -n 20 "$T/vk_mirror.err"; bad "test vk_mirror"; }
        tail -n 1 "$T/vk_mirror.txt" | sed 's/^/  vk_mirror: /'
        # [refl] the reflections in the cars' paint at 2x and 4x: sharper, every level's colours as before, and back again
        # shellcheck disable=SC2086
        ( cd "$RC" && "$CC" -O2 -w -D_GNU_SOURCE -DPS3RECOMP_HAVE_SPIRV_TRANSLATION=1 -DPS3RECOMP_HAS_VULKAN=1 "${SE[@]}" \
              libs/video/rsx_vulkan_backend.c libs/video/tests/vk_test_host.c libs/video/tests/test_vk_refl_cube.c "$SP" \
              -Wl,--start-group $GL -Wl,--end-group $(pkg-config --cflags --libs sdl2) -o "$T/vk_refl" -lstdc++ -lpthread -ldl -lm \
        ) >> "$LOG" 2>&1 || { grep -E "error|undefined|multiple definition" "$LOG" | tail -n 20; bad "test vk_refl doesn't compile (see $LOG)"; }
        mkdir -p "$T/refl"
        ( cd "$T/refl" && env VK_DRAW_BATCH=1 PS3RECOMP_VK_ASYNC_SHADERS=0 timeout 300 "$T/vk_refl" > "$T/vk_refl.txt" 2> "$T/vk_refl.err" ) ||
            { grep -v PASS "$T/vk_refl.txt"; tail -n 20 "$T/vk_refl.err"; bad "test vk_refl"; }
        echo "  vk_refl: $(grep -c PASS "$T/vk_refl.txt") checks"
        # [materials] a loaded model's pipelines are there before its parts are drawn; without them the same parts are drawn
        # shellcheck disable=SC2086
        ( cd "$RC" && "$CC" -O2 -w -D_GNU_SOURCE -DPS3RECOMP_HAVE_SPIRV_TRANSLATION=1 -DPS3RECOMP_HAS_VULKAN=1 "${SE[@]}" \
              libs/video/rsx_vulkan_backend.c libs/video/tests/vk_test_host.c libs/video/tests/test_vk_materials.c "$SP" \
              -Wl,--start-group $GL -Wl,--end-group $(pkg-config --cflags --libs sdl2) -o "$T/vk_mat" -lstdc++ -lpthread -ldl -lm \
        ) >> "$LOG" 2>&1 || { grep -E "error|undefined|multiple definition" "$LOG" | tail -n 20; bad "test vk_materials doesn't compile (see $LOG)"; }
        for m in 1 0; do
            rm -rf "$T/mat"; mkdir -p "$T/mat/cache"
            ( cd "$T/mat" && env VK_DRAW_BATCH=1 PS3RECOMP_SPIRV_CACHE="$T/mat/cache" timeout 300 "$T/vk_mat" $m > "$T/vk_mat.txt" 2> "$T/vk_mat.err" ) ||
                { cat "$T/vk_mat.txt"; tail -n 20 "$T/vk_mat.err"; bad "test vk_materials $m"; }
            echo "  vk_materials $m: $(grep -c PASS "$T/vk_mat.txt") checks"
        done
        if ls /usr/share/vulkan/explicit_layer.d/*validation*.json > /dev/null 2>&1; then
            VL=(VK_LOADER_DEBUG=layer VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT)
            px v-plain 0 0 3 8 80 VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation "${VL[@]}"
            px v-both  1 1 3 8 80 VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation "${VL[@]}"
            px v-vq    1 0 3 8 80 VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation "${VL[@]}" RSX_VQ=1
            px v-standin 1 1 3 8 80 VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation "${VL[@]}" VK_STANDIN_ALL=1
            grep -qi "insert.*layer.*khronos_validation" "$T/vkpx_v-both.txt.err" || bad "test vk_pixels: the validation layer did not load"
            for k in plain both vq standin; do
                cat "$T/vkpx_v-$k.txt" "$T/vkpx_v-$k.txt.err" | grep -oE '(VUID|UNASSIGNED|SYNC)-[A-Za-z0-9_-]+' | sort | uniq -c > "$T/vkpx_v-$k.ids"
                awk '{print $2}' "$T/vkpx_v-$k.ids" > "$T/vkpx_v-$k.names"
                echo "  vk_pixels: validation, $k: $(wc -l < "$T/vkpx_v-$k.names") kinds of complaint $(tr '\n' ';' < "$T/vkpx_v-$k.ids" | tr -s ' ')"
            done
            for k in both vq standin; do
                [ -z "$(comm -13 "$T/vkpx_v-plain.names" "$T/vkpx_v-$k.names")" ] ||
                    { grep -m 5 -A 4 "Validation" "$T/vkpx_v-$k.txt" "$T/vkpx_v-$k.txt.err" | cut -c1-600; bad "test vk_pixels: new validation complaints ($k)"; }
            done
        fi
    else
        echo "  vk_pixels: no Vulkan driver here, not run"
    fi
    # Command streams with copies between the draws: the 3D registers are what the 3D packets say, on both renderers
    unit gcm_packets -std=gnu17 -msse4.1 -I runtime/platform -I include -I libs/video -I runtime/settings -ffunction-sections -fdata-sections \
        -Wl,--gc-sections libs/video/tests/test_gcm_packets.c libs/video/rsx_dispatch.c runtime/platform/win32_compat.c
    # Picture copies that change size or layout: by rows they leave the same memory as pixel by pixel
    unit gcm_blit_rows -std=gnu17 -msse4.1 -I runtime/platform -I include -I libs/video -I runtime/settings -ffunction-sections -fdata-sections \
        -Wl,--gc-sections libs/video/tests/test_gcm_blit_rows.c libs/video/rsx_dispatch.c runtime/platform/win32_compat.c
    # [state] in the log: what changes from one draw to the next
    unit state_probe -std=gnu17 -I include -I libs/video libs/video/tests/test_state_probe.c
    # GT5/linux/huge_code.c: 160 MB of code moved onto 2 MB pages while the program runs
    unit huge_code "$GT5/linux/test_huge_code.c"
    # An event queue destroyed while threads wait on it: they are released (or the destroy is refused)
    unit event_queue_destroy -std=gnu17 -I . -I include -I runtime -I runtime/syscalls tests/sync_stress/test_event_queue_destroy.c \
        tests/sync_stress/test_shims.c runtime/syscalls/sys_event.c runtime/platform/win32_compat.c
    # When a finished frame is shown (used by the Direct3D 12 renderer, but the rules are plain C)
    unit present_pace -I libs/video libs/video/tests/test_present_pace.c
    # ... and whether the screen follows the pictures, told from the times they were shown at
    unit autorate -std=c++17 -O2 "$GT5/linux/test_autorate.cpp" -lstdc++ -lm
    # Resolution on Automatic: the lines for a card and a window
    unit auto_res -std=gnu17 -I runtime/settings -I libs/video libs/video/tests/test_auto_res.c
    # Packed files and textures, unpacked by the PC: streams made by hand, damaged ones, the game's two calls
    unit unpack -std=c++17 -O2 -I runtime/ppu -I include "$GT5/linux/test_unpack.cpp" -lstdc++
    # What is on Automatic, decided while a track loads: made-up computers, a laptop's battery, the next session
    "$CC" -O2 -w -I "$GT5/linux" -c "$GT5/linux/test_function_table.c" -o "$T/function_table.o" || fail "test_function_table.c doesn't compile"
    unit auto -std=c++17 -O2 -I libs/video -I runtime/ppu -I include "$GT5/linux/test_auto.cpp" "$GT5/src/gt5_find.cpp" -x none "$T/function_table.o" -lstdc++ -lm
    # Does the player drive: the menu's pause and the port's own displays in a race go by it
    unit driven -std=c++17 -O2 -I "$GT5/src" "$GT5/linux/test_driven.cpp" -lstdc++
    # Select and a button on a controller: what the port does, and what the game still gets
    unit shortcuts -std=c++17 -O2 -I "$GT5/src/menu" "$GT5/linux/test_shortcuts.cpp" -lstdc++
    unit career -std=c++17 -O2 -I "$GT5/src" "$GT5/linux/test_career.cpp" -lstdc++
    unit black_video -std=c++17 -O2 -I "$GT5/src" "$GT5/linux/test_black_video.cpp" -lstdc++
    # The camera's changes shown while the race is paused, with made-up cameras
    unit paused_view -std=c++17 -O2 -I "$GT5/src" "$GT5/linux/test_paused_view.cpp" -lstdc++ -lm
    # The layers of the sun's shadow map on a fixed grid, with made-up cameras
    unit shadowgrid -std=c++17 -O2 -I "$GT5/src" "$GT5/linux/test_shadowgrid.cpp" -lstdc++ -lm
    unit steadyview -std=c++17 -O2 -I "$GT5/src" "$GT5/linux/test_steadyview.cpp" -lstdc++ -lm
    unit stdmirrors -std=c++17 -O2 -I runtime/ppu -I include "$GT5/linux/test_stdmirrors.cpp" -lstdc++ -lm   # the door mirrors of standard cars with a borrowed cockpit
    # The menus out to the edges of a wide picture, with made-up pages
    unit menufill -std=c++20 -O2 -pthread -I runtime/ppu -I include -I "$GT5/src" "$GT5/linux/test_menufill.cpp" "$GT5/src/gt5_menufill.cpp" "$GT5/src/gt5_find.cpp" -lstdc++ -lm
    # A picture the game puts on the screen in several draws: which one is the last
    unit picture_steps -std=gnu17 -I include -I libs/video libs/video/tests/test_picture_steps.c libs/video/rsx_dispatch.c -lm
    # Steam Deck: the graphics clock while the game runs, against a stand-in for SteamOS' command
    bash "$GT5/linux/test_deck_gpu.sh" > "$T/deck_gpu.txt" 2>&1 || { cat "$T/deck_gpu.txt"; bad "test deck_gpu"; }
    tail -n 1 "$T/deck_gpu.txt" | sed 's/^/  deck_gpu: /'
    # setup.sh turning the Steam Deck settings on by itself, once
    bash "$GT5/linux/test_deck_setup.sh" "$GT5/../setup.sh" > "$T/deck_setup.txt" 2>&1 || { cat "$T/deck_setup.txt"; bad "test deck_setup"; }
    tail -n 1 "$T/deck_setup.txt" | sed 's/^/  deck_setup: /'
    # One game per install: play.sh and the game itself, with a stand-in for the game
    CC="$CC" bash "$GT5/linux/test_onegame.sh" > "$T/onegame.txt" 2>&1 || { cat "$T/onegame.txt"; bad "test onegame"; }
    tail -n 1 "$T/onegame.txt" | sed 's/^/  onegame: /'
    # The SPU jobs' branch counts: this clang reads the file and uses the counts, the build step gives them to the right job
    CC="$CC" bash "$GT5/linux/test_spu_prof.sh" > "$T/spu_prof.txt" 2>&1 || { cat "$T/spu_prof.txt"; bad "test spu_prof"; }
    tail -n 1 "$T/spu_prof.txt" | sed 's/^/  spu_prof: /'
    # The log's [threads] line: which kind of thread used how much of the processor
    unit threadstats -std=c++20 -I include "$GT5/linux/test_threadstats.cpp" "$GT5/src/gt5_threadstats.cpp" -lstdc++
    # The drawing thread's own core: which core, and the on/off comparison
    unit owncore -std=c++20 "$GT5/linux/test_owncore.cpp" "$GT5/src/gt5_owncore.cpp" "$GT5/src/gt5_squeeze.cpp" -lstdc++ -lm
    # The sound's job chain goes on as soon as the game asks for the next block
    JG=(); for f in spu_channels spu_drain spu_lockstep spu_coherency spu_workload spurs_policy spurs_job spu_tsp_weak spu_vm_pagemap \
                    spurs_policy_blob_weak spu_interp; do JG+=("runtime/spu/$f.c"); done
    unit jobguard -std=gnu17 -ffunction-sections -fdata-sections -Wl,--gc-sections -I include -I runtime/spu -I runtime/platform \
        -I runtime/settings tests/test_jobguard_wait.c "${JG[@]}" runtime/platform/win32_compat.c
    # A job fills the command line the drawing thread waits in: whoever sees the word sees the commands behind it
    unit put_order -I runtime/spu tests/test_put_order.c
    unit text_fmt -I libs/video libs/video/tests/test_text_fmt.c
    # Windows running the whole game on two processors: when that is so, and where the job threads go then
    unit squeeze -std=c++20 "$GT5/linux/test_squeeze.cpp" "$GT5/src/gt5_squeeze.cpp" -lstdc++ -lm
    # The log's [busy] lines: what a game thread at its limit was doing
    unit busy -std=c++20 -I include -I runtime/ppu -I runtime/syscalls -I runtime/spu "$GT5/linux/test_busy.cpp" "$GT5/src/gt5_busy.cpp" "$GT5/src/gt5_names.cpp" "$GT5/src/gt5_timeline.cpp" -lstdc++
    # The log's [tl] lines: a few frames step by step, with the marks the runtime sets around each SPU job
    TL=(-mavx2 -mfma -I include -I runtime/spu -I runtime/platform)
    ( cd "$RC" && "$CC" -O2 -w -D_GNU_SOURCE "${TL[@]}" -c runtime/spu/spu_drain.c -o "$T/tl_drain.o" ) >> "$LOG" 2>&1 ||
        bad "test timeline doesn't compile (see $LOG)"
    unit timeline -std=c++20 "${TL[@]}" "$GT5/linux/test_timeline.cpp" "$GT5/src/gt5_timeline.cpp" "$T/tl_drain.o" -lstdc++
    # The game's wait for its SPU job list: it ends when the SPUs are done, never early, and no wake is lost
    LW=(-msse4.1 -ffunction-sections -fdata-sections -I include -I runtime -I runtime/ppu -I runtime/spu -I runtime/syscalls
        -I runtime/settings -I runtime/memory -I runtime/platform)
    ( cd "$RC" && for f in runtime/spu/spu_coherency runtime/syscalls/sys_timer runtime/platform/win32_compat; do
          "$CC" -O2 -w -D_GNU_SOURCE -std=gnu17 "${LW[@]}" -c $f.c -o "$T/lw_$(basename $f).o" || exit 1; done ) >> "$LOG" 2>&1 ||
        { grep -E "error" "$LOG" | tail -n 20; bad "test listwait doesn't compile (see $LOG)"; }
    unit listwait -std=c++20 "${LW[@]}" -Wl,--gc-sections "$GT5/linux/test_listwait.cpp" "$GT5/src/gt5_listwait.cpp" \
        "$T/lw_spu_coherency.o" "$T/lw_sys_timer.o" "$T/lw_win32_compat.o" -lstdc++
    # The car program's wait for room in its output ring: there is room after it, and no wake is lost
    unit ringwait -std=c++20 "${LW[@]}" "$GT5/linux/test_ringwait.cpp" "$GT5/src/gt5_ringwait.cpp" "$T/lw_win32_compat.o" -lstdc++
    # The game's memcpy: the same bytes as a plain copy, reservations ended, reserved lines written whole
    unit guestcopy -std=c++20 "${LW[@]}" -Wl,--gc-sections "$GT5/linux/test_guestcopy.cpp" "$GT5/src/gt5_guestcopy.cpp" \
        "$T/lw_spu_coherency.o" "$T/lw_win32_compat.o" -lstdc++
    # settings.sh: read as the shell reads it, and a change made in the game touches that setting's line alone
    unit settings_sh -std=gnu17 -I runtime/settings runtime/settings/tests/test_settings_sh.c runtime/settings/gt5_settings.c
    # Lighter in the background: the window's focus as SDL notes it, and back at once
    # shellcheck disable=SC2046
    unit idlerate -std=c++20 -DGT5_FOCUS_SDL -I "$GT5/src" $(pkg-config --cflags sdl2) "$GT5/linux/test_idlerate.cpp" -lstdc++ -lpthread
    # Aspect ratio Auto: the shape of the screen SDL reports
    # shellcheck disable=SC2046
    unit display_aspect -std=gnu17 -I include $(pkg-config --cflags sdl2) libs/video/tests/test_display_aspect.c -lm
    # A steering wheel through /dev/input, with made-up wheels: axes, buttons, forces, the cable pulled
    unit wheel -std=gnu17 -DWHEEL_EVDEV=1 '-DWHEEL_EVDEV_KERNEL="tests/evdev_kernel.h"' -I include -I libs -I libs/input -I libs/hardware \
        -I runtime/settings -I runtime/platform libs/hardware/tests/test_wheel_evdev.c libs/hardware/dinput_evdev.c \
        libs/hardware/wheel_g27.c libs/input/input_layer.c runtime/settings/gt5_settings.c "$T/lw_win32_compat.o" -lm -lpthread
    # The same made-up wheel, and what looks after the game's steering force on Windows
    unit wheel_host -std=gnu17 -DWHEEL_GUARD_HOST=1 -DWHEEL_EVDEV=1 '-DWHEEL_EVDEV_KERNEL="tests/evdev_kernel.h"' -I include -I libs \
        -I libs/input -I libs/hardware -I runtime/settings -I runtime/platform libs/hardware/tests/test_wheel_evdev.c \
        libs/hardware/dinput_evdev.c libs/hardware/wheel_g27.c libs/input/input_layer.c runtime/settings/gt5_settings.c \
        "$T/lw_win32_compat.o" -lm -lpthread
    # The GT PSP garage transfer: the game's calls through the library to a made-up PSP and back, the cable pulled, no PSP at all
    unit psp -std=gnu17 -I include -I libs -I libs/hardware -I runtime/settings libs/hardware/tests/test_usbpspcm.c \
        libs/hardware/cellUsbPspcm.c libs/hardware/psp_link.c libs/hardware/psp_pretend.c libs/hardware/psp_usb_host.c -lpthread
    # A method of an object that is half destroyed: left out and noted, but no endless loop
    unit purecall -std=c++20 "${LW[@]}" "$GT5/linux/test_purecall.cpp" "$GT5/src/gt5_purecall.cpp" -lstdc++
    # A replay whose recording can't be read any further ends, with the state from before; in each of the five releases
    unit replayend -std=c++20 "${LW[@]}" -I "$GT5/src" "$GT5/linux/test_replayend.cpp" "$GT5/src/gt5_replayend.cpp" -lstdc++
    for r in 1 2 3 4; do timeout 180 "$T/replayend" $r > "$T/replayend_$r.txt" 2>&1 || { cat "$T/replayend_$r.txt"; bad "test replayend $r"; }; done
    # The black picture at a replay's change of camera: the numbers of a real replay
    unit cut_picture -I libs/video "$GT5/linux/test_cut_picture.c"
    # The card of an overtaken car (GT5_HUD_OVERTAKE): when a change of places counts
    unit moments -std=c++17 -I "$GT5/src" "$GT5/linux/test_moments.cpp" -lstdc++ -lm      # [highlights] a race's best moments, and cutting them out
    # [chat] the votes of a stream's chat; then all of it, from a server on this PC to the car (nothing goes out)
    unit chat -std=c++20 "$GT5/linux/test_chat.cpp" -lstdc++
    if have openssl; then
        ( cd "$RC" && "$CC" -O2 -w -D_GNU_SOURCE -std=c++20 -I include -I runtime/ppu "$GT5/linux/test_chat_link.cpp" -o "$T/chat_link" -lstdc++ -lpthread -ldl -lm ) >> "$LOG" 2>&1 ||
            bad "test chat_link doesn't compile (see $LOG)"
        timeout 200 python3 "$GT5/scripts/tests/test_chat_link.py" "$T/chat_link" > "$T/chat_link.txt" 2>&1 || { grep -v PASS "$T/chat_link.txt"; bad "test chat_link"; }
        tail -n 1 "$T/chat_link.txt" | sed 's/^/  chat_link: /'
    fi
    unit mirror_steer -DWHEEL -std=gnu17 -I include -I runtime/settings -I runtime/platform -I libs -I libs/input -I libs/hardware libs/input/tests/test_mirror_steer.c
    unit passcard -std=c++20 -I runtime/ppu -I "$GT5/src" "$GT5/linux/test_passcard.cpp" "$GT5/src/gt5_passcard.cpp" "$GT5/src/gt5_find.cpp" -lstdc++
    # The race engineer (GT5_ENGINEER): whole made-up races, every gap known, and its words in every language
    unit engineer -std=c++17 "$GT5/linux/test_engineer.cpp" -lstdc++ -lm
    # Stronger bumps (GT5_BUMPS): kerbs, hits and gear changes at every strength, a good road stays quiet
    unit bumps -std=c++17 "$GT5/linux/test_bumps.cpp" -lstdc++ -lm
    # Rain on any track (GT5_RAIN): the numbers GT5's own "it rains" writes, and which races are left alone
    unit rain -std=c++20 -I runtime/ppu "$GT5/linux/test_rain.cpp" "$GT5/src/gt5_rain.cpp" -lstdc++
    # Players' cards in LAN rooms (GT5_ROOM_CARD): packets whole and broken, the picture's way, a save made there, the game's questions
    unit room -std=c++20 -I runtime/ppu -I "$GT5/src" "$GT5/linux/test_room.cpp" "$GT5/src/gt5_room.cpp" -lstdc++ -lpthread
    # Opponents in split screen (GT5_SPLIT_BOTS): the change to the race's script, on a small script of its own
    unit splitbots -std=c++20 -I "$GT5/src" "$GT5/linux/test_splitbots.cpp" -lstdc++ -lm
    # The party games' rules (GT5_PARTY) on made-up drives; then a game between three copies of the port over real sockets
    unit party -std=c++20 -I runtime/ppu -I "$GT5/src" "$GT5/linux/test_party.cpp" -lstdc++ -lm
    unit party_room -std=c++20 -I runtime/ppu -I "$GT5/src" "$GT5/linux/test_party_room.cpp" "$GT5/src/gt5_room.cpp" "$GT5/src/gt5_party.cpp" -lstdc++ -lpthread -lm
    # The phone dashboard (GT5_DASHBOARD): a made-up race asked for as a phone does and as nobody should, on this machine's own address
    unit dashboard -std=c++20 -I "$GT5/src" "$GT5/linux/test_dashboard.cpp" -lstdc++ -lpthread
    # The lines of clean laps (GT5_LAP_LINES): a made-up track, laps, a race's end and ghosts, the files read back
    unit lapline -std=c++20 -I "$GT5/src" "$GT5/linux/test_lapline.cpp" -lstdc++ -lpthread
    # Shorter endurance races (GT5_ENDURANCE): made-up event files through the hook of the game's file loads, alone and with a mod on
    unit endurance -std=c++20 -I include -I runtime/ppu "$GT5/linux/test_endurance.cpp" "$GT5/src/gt5_endurance.cpp" \
        "$GT5/src/gt5_modevents.cpp" "$GT5/src/gt5_modfiles.cpp" -lstdc++
    timeout 180 "$T/endurance" mod > "$T/endurance_mod.txt" 2>&1 || { cat "$T/endurance_mod.txt"; bad "test endurance with a mod"; }
    # How many PSP cars Arcade Mode takes (GT5_PSP_CARS): made-up scripts read in every size, one number of them changed
    unit pspcars -std=c++20 -I runtime/ppu -I include "$GT5/linux/test_pspcars.cpp" -lstdc++
    # Race the ghosts (GT5_GHOST_RACE): laps cut out of made-up replays, the clock, the camera, the whole of it with lap files. And the
    # reader of the replays itself (test_replay_read EBOOT.elf checks it against the game's own)
    unit ghostrace -std=c++20 -ffp-contract=off -I "$GT5/src" "$GT5/linux/test_ghostrace.cpp" "$GT5/src/gt5_ghostrace.cpp" -lstdc++ -lpthread
    mkdir -p "$T/ghostrace_files"
    timeout 180 "$T/ghostrace" "$T/ghostrace_files" > "$T/ghostrace_all.txt" 2>&1 || { cat "$T/ghostrace_all.txt"; bad "test ghostrace with lap files"; }
    unit replay_read -std=c++20 -ffp-contract=off -I "$GT5/src" -I runtime/ppu -I include "$GT5/linux/test_replay_read.cpp" "$GT5/src/gt5_find.cpp" -lstdc++
    # A track loaded again waits until the one before has left the memory, and never writes its list where there is none
    unit courseroom -std=c++20 "${LW[@]}" "$GT5/linux/test_courseroom.cpp" "$GT5/src/gt5_courseroom.cpp" -lstdc++ -lpthread
    unit courselive -std=c++20 -I "$GT5/src" "${LW[@]}" "$GT5/linux/test_courselive.cpp" -lstdc++ -lm
    # The runtime side of the rewritten game code (scripts/ppu_opt.py): stores, reservations, calls through pointers.
    # It needs the loader but not the rest of the runtime, so names only the rest has stay open (never called).
    H="$(dirname "$(find "$OUT/cmake" -name ppu_recomp.h -path '*check_recomp*' | head -n 1)")"
    F=(-O2 -w -D_GNU_SOURCE -mavx2 -mfma -fno-strict-aliasing -I "$H" -I include -I runtime/ppu -I runtime/spu
       -I runtime/memory -I runtime/syscalls -I runtime/platform)
    # The game's file calls while a file is open or missing: deleted, renamed, one line in the log for many tries
    mkdir -p "$T/fs_held_files"
    ( cd "$RC" && "$CXX" -std=c++20 "${F[@]}" -I libs -I runtime runtime/ppu/tests/test_fs_held.cpp -o "$T/fs_held" -lpthread ) >> "$LOG" 2>&1 ||
        bad "test fs_held doesn't compile (see $LOG)"
    timeout 180 "$T/fs_held" "$T/fs_held_files" > "$T/fs_held.txt" 2>&1 || { cat "$T/fs_held.txt"; bad "test fs_held"; }
    tail -n 1 "$T/fs_held.txt" | sed 's/^/  fs_held: /'
    # A save takes the old one's place in one piece: the program ends at every point of it, the save is whole each time
    mkdir -p "$T/savedata_swap_files"
    ( cd "$RC" && "$CC" -std=gnu17 "${F[@]}" -I runtime/settings libs/system/tests/test_savedata_swap.c -o "$T/savedata_swap" -lpthread -lm ) >> "$LOG" 2>&1 ||
        bad "test savedata_swap doesn't compile (see $LOG)"
    timeout 180 "$T/savedata_swap" "$T/savedata_swap_files" > "$T/savedata_swap.txt" 2>&1 || { grep -E "FAIL|WRONG" "$T/savedata_swap.txt"; bad "test savedata_swap"; }
    tail -n 1 "$T/savedata_swap.txt" | sed 's/^/  savedata_swap: /'
    # The earned trophies' file: swapped whole, cut short it still counts, and it is never written over unread
    mkdir -p "$T/trophy_files"
    ( cd "$RC" && "$CC" -std=gnu17 "${F[@]}" -I libs -I runtime/settings libs/network/tests/test_trophy_file.c runtime/platform/win32_compat.c -o "$T/trophy_file" -lpthread -lm ) >> "$LOG" 2>&1 ||
        bad "test trophy_file doesn't compile (see $LOG)"
    timeout 180 "$T/trophy_file" "$T/trophy_files" > "$T/trophy_file.txt" 2>&1 || { grep FAIL "$T/trophy_file.txt"; bad "test trophy_file"; }
    tail -n 1 "$T/trophy_file.txt" | sed 's/^/  trophy_file: /'
    ( cd "$RC" && "$CXX" -std=c++20 "${F[@]}" -c runtime/ppu/tests/test_ppu_fast.cpp -o "$T/pf_t.o" &&
      "$CXX" -std=c++20 "${F[@]}" -c runtime/ppu/ppu_loader.cpp -o "$T/pf_l.o" &&
      "$CC" "${F[@]}" -c runtime/spu/spu_coherency.c -o "$T/pf_c.o" ) >> "$LOG" 2>&1 ||
        bad "test ppu_fast doesn't compile (see $LOG)"
    # The rest of the runtime that these two files name is never called here: 64 zero bytes stand in for each name the
    # linker misses (it names some, then more; --unresolved-symbols=ignore-all makes a program that doesn't start).
    : > "$T/pf_s.s"; ok=0
    for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
        if "$CXX" "$T/pf_t.o" "$T/pf_l.o" "$T/pf_c.o" "$T/pf_s.s" -Wl,--no-demangle -o "$T/ppu_fast" -lpthread -ldl -lm \
            > "$T/pf_link.txt" 2>&1; then ok=1; break; fi
        grep -oE "undefined (reference to|symbol:) [\`']?[A-Za-z_][A-Za-z0-9_]*" "$T/pf_link.txt" | sed -E "s/.*[ \`']//" |
            sort -u > "$T/pf_names.txt"
        [ -s "$T/pf_names.txt" ] || break
        sed 's/.*/.data\n.balign 16\n.globl &\n&: .zero 64/' "$T/pf_names.txt" >> "$T/pf_s.s"
    done
    [ $ok = 1 ] || { tail -n 20 "$T/pf_link.txt"; bad "test ppu_fast doesn't link"; }
    timeout 240 "$T/ppu_fast" > "$T/ppu_fast.txt" 2>&1
    rc=$?
    tail -n 2 "$T/ppu_fast.txt" | sed 's/^/  ppu_fast: /'
    [ $rc -eq 0 ] || { tail -n 30 "$T/ppu_fast.txt"; bad "test ppu_fast (exit $rc)"; }
fi
if [ -f "$RC/runtime/spu/tests/test_spu_flush.c" ]; then
    # SPU float results, for the three kinds of processor the SPU code is built for
    S=(-Wno-everything -ffp-contract=off -DSPU_X86_RZ_ALWAYS=1 runtime/spu/tests/test_spu_flush.c)
    unit spu_flush_avx2 -mavx2 -mfma "${S[@]}"
    unit spu_flush_avx -mavx "${S[@]}"
    unit spu_flush_sse42 -msse4.2 "${S[@]}"
    # How converted SPU code calls, jumps, takes interrupts and stops: the runtime's own tests (tools/test_*.py).
    # They list the files they link; what later parts of those files ask for (job capture, A/B switch, clock) is off
    # here: weak stand-ins, linked in by a compiler of their own.
    printf '%s\n' '#define W __attribute__((weak))' 'W int g_spu_jcap_on = 0;' \
        'W int ps3_ab_on(const char* w) { (void)w; return -1; }' 'W void spu_static_note_unknown(void) {}' \
        'W unsigned long long ps3_qpc_us(void) { return 0; }' \
        '#include <sched.h>' 'W void ps3_host_nap_or_yield(void) { sched_yield(); }' \
        'W int ps3_host_sleep_on(void* ev, unsigned us) { (void)ev; (void)us; sched_yield(); return 0; }' > "$T/extras.c"
    for n in init active in_op dispatch run_begin run_end drain_leave reached restart op_wrch op_rdch op_rchcnt op_post \
             xfer_pre xfer_post atomic_pre atomic_post op_irq; do
        echo "W int spu_jcap_$n(void) { return 0; }" >> "$T/extras.c"
    done
    "$CC" -O1 -w -c "$T/extras.c" -o "$T/extras.o" || fail "the stand-ins don't compile"
    printf '%s\n' '#!/bin/sh' 'for a in "$@"; do [ "$a" = -c ] && exec "'"$CC"'" "$@"; done' \
        'exec "'"$CC"'" "$@" "'"$T/extras.o"'"' > "$T/cc.sh"; chmod +x "$T/cc.sh"
    for t in $SPU_TESTS; do
        f="tools/$t.py"; [ -f "$RC/$f" ] || f="tests/$t.py"      # a new one goes into tests/: tools/ is part of the lift stamp
        ( cd "$RC" && CC="$T/cc.sh" timeout 300 python3 "$f" ) > "$T/$t.txt" 2>&1
        rc=$?
        tail -n 1 "$T/$t.txt" | cut -c1-150 | sed "s/^/  $t: /"
        grep " busy threads, " "$T/$t.txt" | sed "s/^/    /"
        [ $rc -eq 0 ] || { tail -n 30 "$T/$t.txt"; BADT="$BADT $t"; }
    done
    [ -z "$BADT" ] || fail "runtime test(s) failed:$BADT"
fi
[ -z "$BADU" ] || fail "test(s) failed:$BADU"
echo "check_build: OK (GT5's hand-written code and the runtime compile, link and pass their tests on Linux)"
