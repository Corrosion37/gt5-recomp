// gt5_shaderahead.cpp - the shader programs of a file the game has just loaded, told to the renderer at once.
//
// Every car, wheel, track and sky brings its programs in a container ("SHDS", libs/video/rsx_shds.h). A new program was
// compiled when something was first drawn with it: a car appeared piece by piece, or the picture stood still. The renderer
// can make a shader from the program alone (libs/video/rsx_general_d3d12.inc), so it only has to hear of it in time: a
// car's file is in memory a good while before the car is drawn.
//
// The game's function that takes a loaded container into use walks its two tables and calls one function for each vertex
// program (entries of 40 bytes) and one for each fragment program (32 bytes), through their descriptors, and then writes
// "sHDS" over the container's mark. That mark is written in one place of each release; the descriptors are the two that
// are made right before the two loops. They point here instead.
//   an entry: vertex   +0 blob: +0 instructions (halfword), +4 the attributes it reads, +0x12 where its code starts in the blob
//             fragment +0 meta: +8 the SHADER_CONTROL word; +4 code, +8 bytes
//
// GT5_SHADER_AHEAD=0: off (the renderer's own switch is LD_GENERAL). Direct3D 12 only so far.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gt5_find.h"
#include "ppu_context.h"

extern "C" {
extern unsigned char* vm_base;
void ps3_on_loaded(void (*fn)(void));
void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern const uint64_t function_table_count;
struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };
extern const gt5_func_entry function_table[];
void rsx_shader_ahead(uint32_t stage, const uint8_t* code, uint32_t size, uint32_t about);   // libs/video/rsx_general_d3d12.inc
}

namespace {

uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
uint32_t rd16(uint32_t a) { return (uint32_t)vm_base[a] << 8 | vm_base[a + 1]; }
void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + a, &v, 4); }
bool good(uint32_t a) { return a >= 0x10000 && a < 0xE0000000u && !(a & 3); }

uint32_t s_opd[2];                       // [0] a vertex program's, [1] a fragment program's
void (*s_fn[2])(ppu_context*);

void run(int k, ppu_context* ctx)
{
    s_fn[k](ctx);
    while (g_trampoline_fn) {            // a tail call the function left
        void (*const next)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        next(ctx);
    }
}
void vertex_program(ppu_context* ctx)
{
    const uint32_t e = (uint32_t)ctx->gpr[3], blob = good(e) ? rd32(e) : 0;
    if (good(blob)) {
        const uint32_t n = rd16(blob), at = rd16(blob + 0x12), bytes = rd32(e + 4);
        if (n && n <= 544 && at >= 0x14 && at + n * 16 <= bytes) rsx_shader_ahead('V', vm_base + blob + at, n * 16, rd32(blob + 4));
    }
    run(0, ctx);
}
void fragment_program(ppu_context* ctx)
{
    const uint32_t e = (uint32_t)ctx->gpr[3], meta = good(e) ? rd32(e) : 0, code = meta ? rd32(e + 4) : 0;
    if (good(meta) && good(code)) {
        const uint32_t n = rd32(e + 8);
        if (n >= 16 && n <= 65536) rsx_shader_ahead('P', vm_base + code, n, rd32(meta + 8));
    }
    run(1, ctx);
}

void (*host_function(uint32_t code))(ppu_context*)
{
    for (uint64_t i = 0; i < function_table_count; i++) if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

// The two descriptors: 0 = not found.
bool find(uint32_t opd[2])
{
    const gt5_find_segs* const s = gt5_find_segments();
    opd[0] = opd[1] = 0;
    // lis rX, 'sH'; ... ori rX, rX, 'DS'
    uint32_t mark = 0;
    for (uint32_t a = s->code_lo; a + 48 < s->code_hi; a += 4) {
        const uint32_t w = rd32(a);
        if ((w & 0xFC1FFFFFu) != 0x3C007348u) continue;
        const uint32_t r = w >> 21 & 31;
        for (int k = 1; k < 12; k++)
            if ((rd32(a + 4 * k) & 0xFFE0FFFFu) == (0x60004453u | r << 21)) { if (mark) return false; mark = a; break; }
    }
    if (!mark) return false;
    // before it: the register a loop calls through, and the loop's step
    struct { uint32_t reg, hi, lo; bool toc; } made[2] = {}, last = {};
    uint32_t lis[32] = {}, lis_at[32] = {};
    for (uint32_t a = mark - 4 * 130; a < mark; a += 4) {
        const uint32_t w = rd32(a), op = w >> 26, rt = w >> 21 & 31, ra = w >> 16 & 31, im = w & 0xFFFF;
        if (w == 0x4E800020u) { last = {}; made[0] = made[1] = {}; }                          // blr: another function
        if (op == 15 && !ra) { lis[rt] = im; lis_at[rt] = a; }
        if (op == 14 && ra && ra != rt && lis_at[ra] && a - lis_at[ra] <= 8) last = {rt, lis[ra], im, false};
        if (op == 32 && ra == 2) last = {rt, 0, im, true};
        if (op == 14 && ra == rt && (im == 40 || im == 32) && last.reg) made[im == 32] = last;
    }
    if (!made[0].reg || !made[1].reg || made[0].toc != made[1].toc) return false;
    auto fits = [&](uint32_t x) { return gt5_find_in_image(x) && gt5_find_in_code(rd32(x)) && mark - rd32(x) < 0x4000; };
    if (!made[0].toc) {
        for (int k = 0; k < 2; k++) opd[k] = (made[k].hi << 16) + (uint32_t)(int32_t)(int16_t)made[k].lo;
    } else {
        uint32_t toc[64];
        const int n = gt5_find_tocs(toc, 64);
        for (int i = 0; i < n && i < 64; i++) {
            uint32_t x[2];
            for (int k = 0; k < 2; k++) {
                const uint32_t slot = toc[i] + (uint32_t)(int32_t)(int16_t)made[k].lo;
                x[k] = gt5_find_in_image(slot) ? rd32(slot) : 0;
            }
            if (!fits(x[0]) || !fits(x[1])) continue;
            if (opd[0] && (opd[0] != x[0] || opd[1] != x[1])) return false;
            opd[0] = x[0]; opd[1] = x[1];
        }
    }
    return opd[0] && opd[1] && opd[0] != opd[1] && fits(opd[0]) && fits(opd[1]);
}

void loaded(void)
{
    const char* const e = getenv("GT5_SHADER_AHEAD");
    if (e && *e && atoi(e) == 0) return;
    const char* why = nullptr;
    if (!find(s_opd)) why = "the place where the game takes a file's programs isn't where it should be";
    else for (int k = 0; k < 2 && !why; k++) if (!(s_fn[k] = host_function(rd32(s_opd[k])))) why = "a function isn't in the translated game";
    if (why) { fprintf(stderr, "[ahead] off: %s; new shaders are made when something is drawn with them\n", why); return; }
    ppu_register_function(s_opd[0], vertex_program);
    ppu_register_function(s_opd[1], fragment_program);
    for (int k = 0; k < 2; k++) wr32(s_opd[k], s_opd[k]);
    fprintf(stderr, "[ahead] a file's shader programs are made as it is loaded (GT5_SHADER_AHEAD=0 off)\n");
}

struct Start { Start() {
#ifdef _WIN32
    ps3_on_loaded(loaded);
#endif
} } s_start;

}   // namespace

extern "C" int gt5_shaderahead_test_find(uint32_t opd[2]) { return find(opd); }
extern "C" void gt5_shaderahead_test_loaded(void) { loaded(); }
