// gt5_smoke.cpp - more tyre smoke and dust straight into the picture while this PC has time to spare.
//
// GT5 draws smoke and dust straight into the picture only while there is little of it. The smokeRender job adds up how
// much of the screen all puffs cover, in screens of 1280x1080, and picks where they are drawn:
//     up to 0.8 screens    the picture itself
//     up to 2.4 / 3.75 / 6.7 / more    a picture of 640x360 / 512x288 / 384x216 / 256x144, stretched over the screen
// The last ones are where a big cloud turned into coarse blocks with a rim around the cars in front of it. A PS3's card
// had no time for more. The first number is a constant plus smokeSubBufferThreshold, a number of the track's in the
// smoke's own object, and the others are worked out from the two:  (first * 1280*1080 - 552960) / (width * height).
//
// What removes the blocks is the renderers' part (the runtime's libs/video/rsx_smoke_scale.h, #199): they draw the small
// pictures larger, 640x360 at the height the 3D picture has and the others at the same scale, at every amount of smoke.
//
// Here the track's number is raised around the one call that draws the particles and put back after it, so the game's
// own first way of drawing is taken for longer; nothing new is drawn. How far is gt5_extradetail.cpp's to say: 1.2, 1.6
// and 2 screens at its three steps, the game's 0.8 at none (a PC that is busy, lost frames, no race). It was 2.4, 4 and
// 8 while the small pictures were small. But the other limits follow the first, six screens for each one of its own: at 8
// the 640x360 picture was taken for up to 45.6 screens of puffs, 19 times what the game allows itself, and now each of its
// texels costs more. At 2 it is 9.6, 15 and 26.7: four times, so a cloud still keeps the larger pictures for longer.
// Smoke straight into the picture is no sharper than in a 640x360 one drawn at the picture's height.
//
// GT5_SMOKE_FULL=0: as the game does it, here and in the renderers. =1: the last step and the renderers' whole scale at
// all times. Not set: as above.
//
// Found by structure in every release (linux/test_smoke.cpp): GTStage::ParticleControlStab's getter of the smoke object
// (slot 12, its eight instructions compared), the draw call through the forwarding function of its second vtable, and
// the place of the track's number from the code that adds the constant, which the function that sets the number must
// have too. Anything not as expected: nothing is changed.
#include <atomic>
#include <initializer_list>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gt5_find.h"
#include "gt5_smoke.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" volatile unsigned g_gt5_settings_gen;
struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };   // generated/ppu_recomp_table.cpp
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

gt5_smoke_places s_at;
void (*s_draw)(ppu_context*);                // the lifted draw call, and the forwarding function if it is lifted
void (*s_forward)(ppu_context*);
std::atomic<int> s_step{0};

void wr32(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}
uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}
bool heap(uint32_t ea) { return ea >= 0x10000 && ea < 0xF0000000u && !(ea & 3); }

float extra()
{
    static std::atomic<unsigned> gen{~0u};
    static std::atomic<int> how{0};          // 0: by the step, -1 never, 1 always
    const unsigned g = g_gt5_settings_gen;
    if (gen.load(std::memory_order_relaxed) != g) {
        how.store(gt5_setting_is("GT5_SMOKE_FULL", "0") ? -1 : gt5_setting_is("GT5_SMOKE_FULL", "1") ? 1 : 0,
                  std::memory_order_relaxed);
        gen.store(g, std::memory_order_relaxed);
    }
    const int h = how.load(std::memory_order_relaxed);
    return h < 0 ? 0.0f : gt5_smoke_extra(h ? gt5_smoke_steps : s_step.load(std::memory_order_relaxed));
}

void draw(ppu_context* ctx, uint32_t self, void (*fn)(ppu_context*))
{
    uint32_t ea = 0, old = 0, now = 0;
    const float more = extra();
    if (more > 0.0f && heap(self)) {
        // The getter's way: the controller's own part, the particle manager, the smoke's handle in it, the smoke.
        const uint32_t part = rd32(self + 8), mgr = heap(part) ? rd32(part + 0x10) : 0;
        const uint32_t smoke = heap(mgr) ? rd32(mgr + 0xC) : 0;
        if (heap(smoke)) {
            float f;
            old = rd32(smoke + s_at.number);
            memcpy(&f, &old, 4);
            if (f >= 0.0f && f < 100.0f) {   // a track's own number; false for anything that isn't one
                f += more;
                memcpy(&now, &f, 4);
                ea = smoke + s_at.number;
                wr32(ea, now);
            }
        }
    }
    fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
    if (ea && rd32(ea) == now) wr32(ea, old);
}

void wrap_draw(ppu_context* ctx) { draw(ctx, (uint32_t)ctx->gpr[3], s_draw); }
void wrap_forward(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3] - 4;
    if (s_forward) return draw(ctx, self, s_forward);
    ctx->gpr[3] -= 4;                        // the forwarding function's one instruction
    draw(ctx, self, s_draw);
}

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

void loaded()
{
    s_at = gt5_smoke_find();
    if (s_at.draw_opd && s_at.forward_opd && s_at.number) {
        s_draw = lifted(gt5_find_rd32(s_at.draw_opd));
        s_forward = lifted(gt5_find_rd32(s_at.forward_opd));
    }
    if (!s_draw) {
        fprintf(stderr, "[smoke] the smoke's draw call isn't as known in this executable: drawn as the game does it\n");
        return;
    }
    // Each descriptor's own address stands in for its function from here on.
    ppu_register_function(s_at.draw_opd, wrap_draw);
    ppu_register_function(s_at.forward_opd, wrap_forward);
    wr32(s_at.draw_opd, s_at.draw_opd);
    wr32(s_at.forward_opd, s_at.forward_opd);
}

const int s_loaded = (ps3_on_loaded(loaded), 0);

}  // namespace

// gt5_extradetail.cpp: the step it is at. Returns 0 when this executable's smoke isn't as known.
extern "C" int gt5_smoke_step(int step)
{
    s_step.store(step, std::memory_order_relaxed);
    return s_draw != nullptr;
}

gt5_smoke_places gt5_smoke_find(void)
{
    gt5_smoke_places p = {};
    const uint32_t vt = gt5_find_vtable("N7GTStage19ParticleControlStabE");
    if (!vt) return p;
    static const uint32_t getter[8] = {0x81230008, 0x38600000, 0x81290010, 0x2F890000,
                                       0x419E0008, 0x3869000C, 0x78630020, 0x4E800020};
    const uint32_t get = gt5_find_opd_code(gt5_find_slot_opd(vt, 12));
    for (int i = 0; i < 8; i++)
        if (!get || gt5_find_rd32(get + 4 * i) != getter[i]) return p;
    // The second vtable: {-4, the same type}, then a function that takes 4 off `this` and goes on to the draw call.
    const uint32_t type = gt5_find_rd32(vt + 4);
    uint32_t second = vt + 8;
    while (second < vt + 0x100 && !(gt5_find_rd32(second) == 0xFFFFFFFCu && gt5_find_rd32(second + 4) == type)) second += 4;
    if (second >= vt + 0x100) return p;
    const uint32_t forward = gt5_find_rd32(second + 8), fcode = gt5_find_opd_code(forward);
    const uint32_t jump = fcode ? gt5_find_rd32(fcode + 4) : 0;
    if (!fcode || gt5_find_rd32(fcode) != 0x3863FFFCu || (jump & 0xFC000003u) != 0x48000000u) return p;
    const uint32_t code = fcode + 4 + (uint32_t)((int32_t)(jump << 6) >> 6 & ~3);
    // The draw call's own descriptor is the last function of the first vtable.
    const uint32_t draw = gt5_find_rd32(second - 4);
    if (gt5_find_opd_code(draw) != code) return p;
    for (const uint32_t opd : {draw, forward}) {   // only this class uses them
        const uint32_t at = gt5_find_word(opd, 0x10000, 0x02000000);
        if (!at || gt5_find_word(opd, at + 4, 0x02000000)) return p;
    }
    // fadds f31,f30,f31 followed by stfs f31,0x90(r1): the constant plus the track's number, which was loaded before by
    // lfs f30,N(r9), r9 = the smoke object. The function that takes the track's number has the same place:
    // lwz r9,0(r3); stfs f1,N(r9); blr. One place in the code is all of that.
    static const uint32_t sum[1] = {0xEFFEF82Au}, all[3] = {~0u, ~0u, ~0u};
    uint32_t hit[32], add = 0, number = 0;
    const int n = gt5_find_pattern_all(sum, all, 1, hit, 32);
    for (int i = 0; i < n && i < 32; i++) {
        bool kept = false;
        for (int k = 1; k < 24; k++) kept |= gt5_find_rd32(hit[i] + 4 * k) == 0xD3E10090u;
        if (!kept) continue;
        uint32_t ea = hit[i] - 4;
        while (ea > hit[i] - 0x400 && (gt5_find_rd32(ea) & 0xFFFF0000u) != 0xC3C90000u) ea -= 4;
        if (ea <= hit[i] - 0x400) continue;
        const uint32_t at = gt5_find_rd32(ea) & 0xFFFFu;
        const uint32_t set[3] = {0x81230000, 0xD0290000u | at, 0x4E800020};
        if (at < 0x800 || at > 0x2000 || (at & 3) || !gt5_find_pattern(set, all, 3, 0)) continue;
        if (add) return p;
        add = hit[i];
        number = at;
    }
    if (!add) return p;
    p.draw_opd = draw;
    p.forward_opd = forward;
    p.number = number;
    p.sum = add;
    return p;
}
