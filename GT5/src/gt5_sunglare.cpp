// gt5_sunglare.cpp - [glare] PS3_SUN_GLARE: the game's sun glare (its bloom and lens flare) at a chosen strength, for
// tracks where the sun washes the picture out (KDBNR78, Discord 1-2 Dec 2026: "the sun shines so hard"). Job wlook,
// item 50 of the 17 Dec list. Research and tools: wip_v0102\wants1217\wlook (tools\glare_check.py).
//
// What the glare is (Europe 1.00 addresses; tools\glare_check.py finds the same shapes in all five executables):
// - GTCourse::EnvironmentParameter holds a GTRender::GlareSetting at +0x1768 (its reflected members: enable +0,
//   threshold +4, sigma +8, sigmaStep +0xC, weightMaster +0x10, weight[4] +0x14, feedback +0x24, linear +0x25,
//   nLensFlare +0x28, lensFlareIntensity +0x2C, scotopicCoef +0x30, scotopicSaturation +0x40, level +0x44); for a
//   track whose light changes with the time of day it is blended each frame between two sets
//   (EnvironmentParameterInterface slot 12, 0x00485744, when enableGlare is set).
// - The picture's glare is drawn by PDIScene::GlareEffectRenderer, slot 0 of its vtable (1.00 0x009229F4, descriptor
//   0x0182E480; Asia 2.01 0x00A92B44; Europe 2.11 0x008A9740; 2.17 0x008AB884). Its descriptor is referenced by that
//   vtable only, so repointing it reaches every call. The call reads the renderer's own copy of the setting: four
//   glare weights at +0x18..+0x24 (a loop multiplies each by the scene's factor into the list the glare work gets,
//   1.00 0x00922AD4: lfs f0,0x18(r9); fmuls f0,f31,f0), the lens flare count at +0x3C and its intensity at +0x40
//   (lwz r4,0x3C(r31); ...; lfs f1,0x40(r31); bl 0x00929278). Found here by those code shapes, not by address.
// - PS3_SUN_GLARE=<percent> (0..99; unset or 100: nothing here is put in): for the call, the four weights and the
//   lens flare intensity are multiplied by percent / 100 and put back after it (only where the call left them as
//   written). 0 = no glare and no lens flare. The threshold, the blur and the exposure are the game's.
//   INFERRED, not seen in a game: that the weights are what the glare adds to the picture (their place in the
//   call, the names of the setting's members). Never seen in a race when written.
// - Every renderer (DirectX 12, Vulkan, frame generation): the game draws less glare; nothing in the renderer changes.
// Settings: PS3_SUN_GLARE (followed at once: its callback and the settings' change counter, read at each call).
// GT5_SUNGLARE_PROBE=1 (test only): once a second, the calls and the game's numbers before the scaling.
#include <chrono>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);
struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

const uint32_t kImageLo = 0x00010000;
const uint32_t kImageHi = 0x02000000;

uint32_t rd32(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
void wr32(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
int32_t s16(uint32_t w) { return (int16_t)(w & 0xFFFF); }
bool in_image(uint32_t ea) { return ea >= kImageLo && ea < kImageHi && !(ea & 3); }
bool heap_ptr(uint32_t ea) { return ea >= 0x00010000u && ea < 0xF0000000u && !(ea & 3); }
float u2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
uint32_t f2u(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

uint32_t find_word(uint32_t value, uint32_t from)
{
    const uint32_t be = __builtin_bswap32(value);
    for (uint32_t ea = (from + 3) & ~3u; ea < kImageHi; ea += 4) {
        uint32_t w;
        memcpy(&w, vm_base + ea, 4);
        if (w == be) return ea;
    }
    return 0;
}

// As gt5_envshadow.cpp's (and gt5_carlod.cpp's) find_vtables: the vtables of the class with this type name.
int find_vtables(const char* name, uint32_t* out, int max)
{
    const size_t len = strlen(name) + 1;
    const unsigned char* lo = vm_base + kImageLo;
    const unsigned char* hi = vm_base + kImageHi;
    int n = 0;
    for (const unsigned char* p = lo; p + len <= hi; p++) {
        p = (const unsigned char*)memchr(p, name[0], (size_t)(hi - p));
        if (!p || p + len > hi) break;
        if (memcmp(p, name, len) != 0) continue;
        const uint32_t name_ea = (uint32_t)(p - vm_base);
        for (uint32_t h = find_word(name_ea, kImageLo); h; h = find_word(name_ea, h + 4)) {
            const uint32_t ti = h - 4;
            if (!rd32(ti)) continue;
            for (uint32_t v = find_word(ti, kImageLo); v; v = find_word(ti, v + 4))
                if (rd32(v - 4) == 0 && n < max) out[n++] = v - 4;
        }
    }
    return n;
}

int count_words(uint32_t value)
{
    int n = 0;
    for (uint32_t ea = find_word(value, kImageLo); ea; ea = find_word(value, ea + 4)) n++;
    return n;
}

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t f = 0; f < function_table_count; f++)
        if (function_table[f].addr == code) return function_table[f].func;
    return nullptr;
}

// ---- found at load ----
uint32_t s_opd, s_code;              // GlareEffectRenderer slot 0: its descriptor and code
void (*s_fn)(ppu_context*);
uint32_t s_w_off, s_n_off, s_l_off;  // the four weights, the lens flare count and intensity in the renderer
bool s_wrapped;
bool s_probe;
// ---- the setting ----
volatile float s_k = 1.0f;           // PS3_SUN_GLARE / 100; 1 = the game's
unsigned s_gen_seen = ~0u;
unsigned s_calls, s_scaled, s_kept_game;
double s_probe_t;

// In slot 0's first 0x100 instructions (see the head of the file): the weights loop and the lens flare call.
bool find_fields(uint32_t code)
{
    uint32_t w = 0, n = 0, l = 0;
    for (uint32_t i = 0; i < 0x100; i++) {
        const uint32_t a = code + 4 * i, x = rd32(a);
        // lfs f0,W(r9) ; fmuls f0,f31,f0 ; stfs f0,0(r11)
        if (!w && (x >> 26) == 48 && ((x >> 21) & 31) == 0 && ((x >> 16) & 31) == 9 && rd32(a + 4) == 0xEC1F0032u &&
            (rd32(a + 8) >> 16) == 0xD00Bu)
            w = (uint32_t)s16(x);
        // lwz r4,N(r31) ; lwz r3,4(r31) ; extsw r4,r4 ; lfs f1,L(r31)
        if (!n && (x >> 16) == 0x809Fu && rd32(a + 4) == 0x807F0004u && rd32(a + 8) == 0x7C8407B4u &&
            (rd32(a + 12) >> 16) == 0xC03Fu) {
            n = (uint32_t)s16(x);
            l = (uint32_t)s16(rd32(a + 12));
        }
    }
    if (!w || !n || !l || w > 0x200 || l > 0x200) return false;
    s_w_off = w;
    s_n_off = n;
    s_l_off = l;
    return true;
}

bool plausible(float v) { return v == v && v >= 0.0f && v < 1.0e6f; }

void refresh();

void probe_line(uint32_t self)
{
    using namespace std::chrono;
    const double t = duration<double>(steady_clock::now().time_since_epoch()).count();
    if (t - s_probe_t < 1.0) return;
    s_probe_t = t;
    fprintf(stderr, "[sunglare-probe] calls %u, scaled %u, left as the game had them %u | this 0x%08X: weights %.4g %.4g"
                    " %.4g %.4g, lens flares %d at %.4g | strength %.0f %%\n", s_calls, s_scaled, s_kept_game, self,
            u2f(rd32(self + s_w_off)), u2f(rd32(self + s_w_off + 4)), u2f(rd32(self + s_w_off + 8)),
            u2f(rd32(self + s_w_off + 12)), (int)rd32(self + s_n_off), u2f(rd32(self + s_l_off)), s_k * 100.0f);
}

void glare_render(ppu_context* ctx)
{
    const unsigned gen = g_gt5_settings_gen;
    if (gen != s_gen_seen) refresh();     // a change whose callback did not reach this file
    const uint32_t self = (uint32_t)ctx->gpr[3];
    const float k = s_k;
    s_calls++;
    uint32_t game[5] = {}, mine[5] = {};
    bool scaled = false;
    if (k != 1.0f && heap_ptr(self)) {
        for (int i = 0; i < 4; i++) game[i] = rd32(self + s_w_off + 4u * (uint32_t)i);
        game[4] = rd32(self + s_l_off);
        bool ok = true;
        for (int i = 0; i < 5; i++) ok = ok && plausible(u2f(game[i]));
        if (ok) {
            for (int i = 0; i < 5; i++) mine[i] = f2u(u2f(game[i]) * k);
            for (int i = 0; i < 4; i++) wr32(self + s_w_off + 4u * (uint32_t)i, mine[i]);
            wr32(self + s_l_off, mine[4]);
            scaled = true;
            s_scaled++;
        } else {
            s_kept_game++;
        }
    }
    if (s_probe) probe_line(self);
    s_fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
    if (scaled) {   // the game's numbers back, where the call left what was written
        for (int i = 0; i < 4; i++) {
            const uint32_t ea = self + s_w_off + 4u * (uint32_t)i;
            if (rd32(ea) == mine[i]) wr32(ea, game[i]);
        }
        if (rd32(self + s_l_off) == mine[4]) wr32(self + s_l_off, game[4]);
    }
}

void refresh()
{
    s_gen_seen = g_gt5_settings_gen;
    double p = gt5_setting_float("PS3_SUN_GLARE", 100.0);
    if (!(p == p) || p >= 100.0 || p < 0.0) p = 100.0;    // unset, 100, nonsense: the game's
    const float k = (float)(p / 100.0);
    if (k == s_k && (k == 1.0f || s_wrapped)) return;
    if (k != 1.0f && !s_opd) {
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[sunglare] the game's glare isn't found in this executable: PS3_SUN_GLARE ignored\n");
        }
        return;
    }
    s_k = k;
    if (k != 1.0f && !s_wrapped) {        // once repointed it stays: at 100 % the wrapper only calls the game's
        wr32(s_opd, s_opd);
        s_wrapped = true;
    }
    if (s_opd)
        fprintf(stderr, "[sunglare] sun glare and lens flare: %s (glare 0x%08X, weights at +0x%X, lens flare at +0x%X)\n",
                k == 1.0f ? "as in the game" : k == 0.0f ? "off" : "weaker", s_code, s_w_off, s_l_off);
    if (k != 1.0f && k != 0.0f) fprintf(stderr, "[sunglare] strength %.0f %% of the game's\n", k * 100.0f);
}

void changed(const char*, const char*, const char*, void*) { refresh(); }

void sunglare_loaded()
{
    const char* pr = getenv("GT5_SUNGLARE_PROBE");
    s_probe = pr && pr[0] == '1';
    uint32_t vts[4];
    const int nv = find_vtables("N8PDIScene19GlareEffectRendererE", vts, 4);
    if (nv == 1) {
        const uint32_t opd = rd32(vts[0] + 8);             // slot 0
        const uint32_t code = in_image(opd) ? rd32(opd) : 0;
        void (*fn)(ppu_context*) = in_image(code) ? lifted(code) : nullptr;
        if (fn && count_words(opd) == 1 && find_fields(code)) {
            s_opd = opd;
            s_code = code;
            s_fn = fn;
            ppu_register_function(opd, glare_render);   // nothing calls it until refresh repoints the descriptor
        }
    }
    if (s_probe || !s_opd)
        fprintf(stderr, "[sunglare%s] glare renderer: %d vtable(s), slot 0 0x%08X (descriptor 0x%08X), weights +0x%X, lens"
                        " flare count +0x%X and intensity +0x%X%s\n", s_probe ? "-probe" : "", nv, s_code, s_opd, s_w_off,
                s_n_off, s_l_off, s_opd ? "" : ": not found, PS3_SUN_GLARE has no effect here");
    refresh();
    gt5_settings_on_change("PS3_SUN_GLARE", changed, nullptr);
}

const int s_registered = (ps3_on_loaded(sunglare_loaded), 0);

}  // namespace

// For the menus: 1 when the game's glare was found (the row is shown).
extern "C" int gt5_sunglare_found(void) { return s_opd ? 1 : 0; }
