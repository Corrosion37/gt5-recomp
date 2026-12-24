// Car detail: how far away GT5 switches the cars to their simpler models (research: wip_v0102\carlod\NOTES.md).
//
// PS3_CAR_DETAIL      percent of the game's switching distance for the cars' level of detail: 100 = the game,
//                     50 = every car switches to its simpler models at half the distance (less work for the
//                     processor), 200 = at twice the distance (more detail). Accepted 10..400. Unset (or 100):
//                     nothing here touches the game, no hook is put in. Follows the settings registry, so the
//                     in-game menu (Performance page, menu\gt5_menu_ui.cpp) can change it during a race.
// PS3_CAR_NO_SHADOW=1   the cars are not drawn into the shadow pass: they cast no shadow (the track's own
//                     objects still do). The game's CallShadowRender is simply not run.
// PS3_CAR_NO_REFLECT=1  the cars are not drawn into the reflection pass: other cars don't show in a car's
//                     paint and glass (the track still does). The game's CallReflectRender is not run.
//                     Both are for slow processors: every car left out of a pass is draw set-up and cull jobs
//                     that aren't done. Unset: untouched. Both follow the menu too.
// PS3_WORLD_DETAIL    the same percentage for everything else a race track draws through the level picker (the
//                     track's own objects and, through lodEnv, the environment-map pass): 50 = simpler models at
//                     half the distance. 10..400, unset or 100 = the game.
// PS3_DETAIL_DIST     [dist] (overhaul job `picture`) percent of the game's switching distance for cars and track
//                     alike, on top of the two above, for strong PCs: 150 / 200 / 300 = detailed models out to that
//                     much further. Accepted 100..400; car and track percentages are multiplied by it and the result
//                     kept to 10..400 (the range the two have always had). 100: the two as they are. Unset: the same.
//                     "auto": gt5_autoquality.cpp chooses the distance while a track loads ([extra] below).
// PS3_WORLD_ROUGHEST=1  every model at its roughest level (the track's own forceRoughestLOD switch). The flag is
//                     one for the whole picture, so the cars are roughest too. For the weakest machines.
// PS3_SHADOW_DIST     percent of the sun shadow's far distance (shadowMap / OnBoard / Interior .far), 10..100.
// PS3_SHADOW_CASCADES at most this many layers (cascades) for the sun shadow (.splitCount), 0..8; 0 = the game's
//                     single-map path here, and sun shadows off in gt5_envshadow.cpp (v0.1.215: the single-map path
//                     alone drew the casters as often as 1 layer); unset = the game.
// PS3_LIGHT_SHADOWS   at most this many of the extra lights cast a shadow (light.addLight.enableShadowCount);
//                     0 = none; unset = the game.
// PS3_DRAW_DIST=N     N percent (10..100) of the track's own far distances, on tracks that set them: the push takes
//                     near and far for the view (and for the reflection pass) from the parameter object's first
//                     block only when its useNearFar byte is set (Europe 1.00 0x004C2550 lbz r0,0x10(r29); far +0,
//                     envFar +0xC; 2.01: byte +0x24, extra far +8, envFar +0x10; 2.1x: byte +0x2C). Those floats are
//                     scaled around the call like the others. What lies beyond is cut off. The 2.xx far pass
//                     (farPass*) and the mirror and reflect distances are left alone. Experimental.
// PS3_WORLD_STAGES=1  test only: all of the above for the menu and photo stages too (GTStage's interface).
// GT5_WORLD_PROBE=1   test only: wraps from the start, logs what was found and, every 600 wrapped calls, the
//                     game's numbers.
//                     How these work (wip_v0102\detail\env\NOTES.md): once per view the scene's environment list
//                     calls slot [2] of every PDIScene::GlobalEnvironment on it. The track's
//                     GTCourse::EnvironmentParameterInterface has that base at +4, so the call comes through its
//                     secondary vtable: a thunk (addi r3,r3,-4; b body), then the push, which reads the track's
//                     parameter object live on every call: lod / lodEnv (K = h / discreteBase,
//                     T = base * discreteBase / h, the roughest flag), the sun shadow (near, far, splitCount into
//                     the view), the extra lights. The wrapper changes those fields, runs the game's call and puts
//                     each field back if it still holds what was written. discreteBase / m gives exactly K * m and
//                     T / m. The thunk's descriptor is wrapped and, to be safe, the primary vtable's entry for the
//                     same body (slot 9 / 10; v0.1.183 wrapped only that one, which the per-view call never goes
//                     through). The cars keep their own percentage: their wrapper takes the track's factor out.
// PS3_NO_CROWD=1      the spectators are not drawn: GTCourse::CrowdRenderObject's render (vtable slot 0) is not
//                     run. Both crowd passes (the view and the mirrored one) go through it. Their animation
//                     elsewhere keeps running. The wrapper also says once, in the log, whether it is called at all
//                     in this build (7 Dec 2026: a player on 2.11 saw the crowd and the roadside NPCs either way
//                     with the switch on, so the next report's log shows whether the wrapped render is reached).
// PS3_NO_WINDOW_FX=1  the car windows' particle effect (rain drops and dirt on the glass, seen from the cockpit) is
//                     not run: GTRender::CarGraphics::Impl::WindowTextureRender (vtable slot 0) is run with the
//                     effect's gate byte cleared, so the "window" jobs the cockpit view adds are not kicked but the
//                     call still binds the window textures to the glass. On a rain track that binding is what fills
//                     the glass: leaving the whole call out (v0.1.186-201) left every window solid white there (a
//                     player's picture, 7 Dec 2026). The gate, read from the call's own code: the outer byte the
//                     call tests first (Impl + 0x1150 on 2.01, +0x1170 on 2.1x); Europe / Asia 1.00 have no outer
//                     byte and the gate is the window manager's byte +8, which the kick reads. Not found: the
//                     switch is ignored and said so. Research: wip_v0102\detail\race\NOTES_cockpit_fx.md.
//                     Both follow the menu.
// PS3_CAR_SHADOW_ROUGH=1  [rough] (overhaul job `shadow`, wip_v0102\overhaul\shadow\DESIGN.md section 1): the cars'
//                     shadow call (CallShadowRender) runs with the game's own "roughest level" bit of the render state
//                     set, so every car is drawn into the sun shadow map from the last (simplest) level of its models;
//                     the main view, mirrors and reflections keep their levels. The bit, from the model interpreters'
//                     code (both copies must agree): state+0x32 mask 0x80 on 1.00, mask 0x20 from 2.0 on. Automatic
//                     detail can set it too (gt5_carlod_gov_rough). Tests: PS3_AB_PERIOD=<s> PS3_AB_WHAT=shadowrough
//                     alternates it inside one race ("[ab] on|off" lines). Never seen in a race when written.
// GT5_CARLOD_PROBE=1  test only: wraps from the start and logs, every 600 car draws, the game's two level-of-detail
//                     numbers and the small-car factor as the game set them, the draws of each kind and the thread
//                     that drew them.
//
// How GT5 picks a car's detail (Europe 1.00 addresses; wip_v0102\carlod\NOTES.md has the evidence):
// - A model (PDIGraphics::ModelSet) is a small program. Its level-of-detail command holds a bounding sphere and,
//   usually, a list of thresholds. The interpreter (0x010315B4, run on the PPU while the car is drawn) measures
//   how big the sphere looks on screen: centre and centre + 1 m (up, in view space) through the projection
//   matrix (0x00CC70F8), times the radius, times 1000. So the size follows the distance and the field of view.
// - With thresholds, 0x00953108 picks the level from K * 0.2 * size; without, 0x0095319C compares the size
//   with T, T/2, T/4. K and T are two words of PDIGraphics' render state (state+0x14, state+0x10; 0x0193BF90 on
//   Europe 1.00). The game sets them for every view from the track's environment setting ("lod": discreteBase,
//   base) and the view's height on screen: K = 100 h / discreteBase, T = base * discreteBase / (100 h).
// - Each car also asks "am I small on screen?" (0x002F6278): the same size measure, times a factor of 25 (a
//   CarGraphics global, +4; 0x018F01F4 on Europe 1.00) and 100 h, under 1.0 = small: then its extra parts are not
//   drawn.
// Here the cars' render calls are wrapped (GTRender::CarGraphics::Impl::CallNormalRender, ...WithWheels,
// CallShadowRender, CallReflectRender: vtable slot 0, the render). Around each call K is multiplied and T and
// the small-car factor are divided / multiplied so that every car looks PS3_CAR_DETAIL percent as big to the
// level picker, then the game's values are put back. Only the cars change: the track's own models and the view
// are untouched. Every address is found by code pattern (two code shapes: the 1.00 / Asia 2.01 builds read the
// words through the TOC, the 2.1x updates through absolute addresses); checked on Europe 1.00, Asia 1.00 and
// 2.01, Europe 2.11 and 2.17 by tools\static_check.py. What isn't found is logged and left alone.
//
// [gov] GT5_AUTO_DETAIL (gt5_governor.cpp) holds car detail, the cars' detail in the shadow pass, the nearest-cars rule,
// the cars in the shadow pass, the sun shadow distance and layers down through caps set here (gt5_carlod_gov_caps):
// each render call draws the lower detail of the player's setting and the cap. Until it has been on, the render calls
// pay one load for it (s_gov_on).
//
// [extra] Detail distance on Automatic: one factor for a whole race (gt5_autoquality.cpp, through gt5_extradetail.cpp and
// gt5_carlod_extra), on top of the game's own numbers and only where nothing holds them down: the cars' calls of the
// view and the mirror and the track's `lod` block. The reflection pass (`lodEnv`, 128 pixels a side) and the shadow pass
// keep the game's detail. Which of the two blocks a call of the push used: K * T is the block's `base`, and lodEnv's is
// written a 1024th larger around the call, which changes nothing anyone could see.
#include <atomic>
#include <mutex>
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
extern "C" void gt5_envshadow_refresh(void);   // gt5_envshadow.cpp [off]
extern "C" int ps3_ab_on(const char* what);   // PS3_AB_PERIOD / PS3_AB_WHAT (sys_ppu_thread.c): -1 = not listed
extern "C" uint64_t gt5_envshadow_car_begin(void);   // gt5_envshadow.cpp [layers]: 0 = not measuring
extern "C" void gt5_envshadow_car_end(uint64_t t0);
// gt5_carshadow.cpp [near]: car shadows only for the nearest cars (PS3_CAR_SHADOW_NEAR / PS3_CAR_SHADOW_DIST).
extern "C" void gt5_carshadow_init(uint32_t code, uint32_t toc);
extern "C" void gt5_carshadow_refresh(void);
extern "C" int gt5_carshadow_active(void);
extern "C" int gt5_carshadow_skip(ppu_context* ctx);
extern "C" void gt5_carshadow_gov_near(int n);   // [gov] automatic detail's count of nearest cars (-1 = none)
// gt5_carshadow.cpp [fade]: a shadow that comes or goes is drawn shrunk for half a second (PS3_CAR_SHADOW_FADE)
extern "C" int gt5_carshadow_fade_begin(ppu_context* ctx);
extern "C" void gt5_carshadow_fade_end(ppu_context* ctx);
// gt5_shadowreach.cpp [reach]: PS3_SHADOW_REACH, the sun shadows' far distance and layer ends (env_push writes them)
extern "C" int gt5_shadowreach_refresh(void);
extern "C" unsigned gt5_shadowreach_block(float far_in, const float split_in[3], int n, int shorter, float* far_out,
                                          float split_out[3]);
// The settings registry (ps3recomp runtime/settings/gt5_settings.h).
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);

// The lifted function table (generated/ppu_recomp_table.cpp): guest address -> lifted function.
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

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

void wr32(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}

float rdf(uint32_t ea)
{
    const uint32_t u = rd32(ea);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

void wrf(uint32_t ea, float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    wr32(ea, u);
}

int32_t s16(uint32_t w) { return (int16_t)(w & 0xFFFF); }
uint8_t rd8(uint32_t ea) { return vm_base[ea]; }
void wr8(uint32_t ea, uint8_t v) { vm_base[ea] = v; }
uint32_t fbits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
bool plausible(float f) { return f > 0.0f && f < 1e7f; }

bool in_image(uint32_t ea) { return ea >= kImageLo && ea < kImageHi && !(ea & 3); }

// A guest object pointer worth reading through (the game's heap is at 0x60000000.. in this port).
bool heap_ptr(uint32_t ea) { return ea >= 0x00010000u && ea < 0xF0000000u && !(ea & 3); }

// The first aligned word at or after `from` holding `value`, or 0.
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

// The vtables ({0, type information, slots...}) of the class with this C++ type name. The byte before the name
// is not checked: GT5 packs some names right after other data (GTCourse's EnvironmentParameterInterface is one).
int find_vtables(const char* name, uint32_t* out, int max)
{
    const size_t len = strlen(name) + 1;   // with its terminating zero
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

struct Pat {
    uint32_t value, mask;
};
const uint32_t F = 0xFFFFFFFFu, H = 0xFFFF0000u;

// Where `pat` occurs in the image: the number of places, the first in *at.
int find_code(const Pat* pat, int n, uint32_t* at)
{
    int hits = 0;
    for (uint32_t ea = kImageLo; ea + 4 * n <= kImageHi; ea += 4) {
        if ((rd32(ea) & pat[0].mask) != pat[0].value) continue;
        int k = 1;
        while (k < n && (rd32(ea + 4 * k) & pat[k].mask) == pat[k].value) k++;
        if (k < n) continue;
        if (!hits) *at = ea;
        hits++;
    }
    return hits;
}

// The target of "bl" at ea, or 0.
uint32_t bl_target(uint32_t ea)
{
    const uint32_t w = rd32(ea);
    if ((w & 0xFC000003u) != 0x48000001u) return 0;
    int32_t off = (int32_t)(w & 0x03FFFFFCu);
    if (off & 0x02000000) off -= 0x04000000;
    return ea + off;
}

// Does the code at `code` call (bl) into the function that holds `inside` within its first n instructions? A call
// counts when no blr sits between its target and `inside`.
bool calls_into(uint32_t code, int n, uint32_t inside)
{
    for (int i = 0; i < n; i++) {
        const uint32_t t = bl_target(code + 4 * i);
        if (!t || t > inside || inside - t >= 0x200) continue;
        bool blr = false;
        for (uint32_t ea = t; ea < inside && !blr; ea += 4) blr = rd32(ea) == 0x4E800020u;
        if (!blr) return true;
    }
    return false;
}

// ---- The code shapes (Europe 1.00 addresses in the comments) ---------------------------------------------------

// The default level picker (0x0095319C): lwz r9,D(r2) | lis r9,HI; li r3,0; lfs f13,0x10(r9) | LO(r9); fcmpu cr7,f13,f1
const Pat kTPickToc[] = {{0x81220000u, H}, {0x38600000u, F}, {0xC1A90010u, F}, {0xFF8D0800u, F}};
const Pat kTPickAbs[] = {{0x3D200000u, H}, {0x38600000u, F}, {0xC1A90000u, H}, {0xFF8D0800u, F}};
// The threshold-list picker (0x00953108): ...; slwi r5,r5,2; (lfs); mr r4,r3; srawi r5,r5,2; lfs f0|f13,0x14(r9)|LO(r9)
const Pat kKPickToc[] = {{0x81220000u, H}, {0x54A5103Au, F}, {0xC1A20000u, H}, {0x7C641B78u, F}, {0x7CA51670u, F},
                         {0xC0090014u, F}};
const Pat kKPickAbs[] = {{0x3D200000u, H}, {0x54A5103Au, F}, {0x7C641B78u, F}, {0x7CA51670u, F}, {0xC1A90000u, H}};
// The small-car test (0x002F636C): the factor is lfs f13,4(r9) after lwz r9,G(r2) | lfs f0,LO(r9) after lis r9,HI
const Pat kSmallToc[] = {{0x81220000u, H}, {0xC1820000u, H}, {0x38000001u, F}, {0xC00B0000u, F}, {0xEC210032u, F},
                         {0xC1A90004u, F}, {0xEC210372u, F}, {0xEC2107F2u, F}, {0xFF816000u, F}};
const Pat kSmallAbs[] = {{0x3D200000u, H}, {0x38000001u, F}, {0xC1AB0000u, F}, {0xEC210372u, F}, {0xC0090000u, H},
                         {0x3D200000u, H}, {0xEC210032u, F}, {0xC0090000u, H}, {0xEC2107F2u, F}, {0xFF810000u, F}};
#define N_OF(a) ((int)(sizeof(a) / sizeof((a)[0])))

// The car render calls wrapped: their vtable slot 0 is render(view).
const int kCalls = 4;
const char* const kCallName[kCalls] = {
    "N8GTRender11CarGraphics4Impl16CallNormalRenderE",
    "N8GTRender11CarGraphics4Impl26CallNormalRenderWithWheelsE",
    "N8GTRender11CarGraphics4Impl16CallShadowRenderE",
    "N8GTRender11CarGraphics4Impl17CallReflectRenderE",
};
const char* const kCallShort[kCalls] = {"normal", "wheels", "shadow", "reflect"};

uint32_t s_opd[kCalls];                    // the render's function descriptor, 0 = not wrapped
uint32_t s_code[kCalls];
void (*s_render[kCalls])(ppu_context*);
int s_calls_found;
uint32_t s_k, s_t;                         // the two level-of-detail words (state+0x14, state+0x10), 0 = not found
uint32_t s_small;                          // the small-car factor (CarGraphics globals +4), 0 = not found
const char* s_how = "";                    // "toc" / "absolute"
float s_mult = 1.0f;                       // PS3_CAR_DETAIL / 100
bool s_skip[4];                            // per render call: left out (PS3_CAR_NO_SHADOW, PS3_CAR_NO_REFLECT)
bool s_near_on;                            // [near] the shadow call asks gt5_carshadow.cpp, car by car
// [rough] The game's own "roughest level" bit in the render-state block (state = the K word - 0x14, the 64-bit word at
// +0x30): every level-of-detail command of the model interpreter reads it live and then takes the last (roughest)
// level of its list instead of measuring the model's size. Bit 16 on 1.00, bit 18 from 2.0 on (big-endian bit numbers).
uint32_t s_rough_ea;                       // the byte that holds it (state + 0x30..0x33), 0 = not found
uint8_t s_rough_mask;
int s_rough_bit = -1, s_rough_sites;       // the bit, and how many copies of the interpreter read it
volatile bool s_shadow_rough;              // PS3_CAR_SHADOW_ROUGH: the cars' roughest models in the shadow pass
bool s_rough_ab;                           // PS3_AB_WHAT lists "shadowrough": its "on" half has them, "off" not
// [world] The track's parameters, changed around the per-view call.
uint32_t s_push_tail;                      // the end of the push (its code signature), 0 = not found
uint32_t s_lod;                            // offset of "lod" in the parameter object (0x16C4 / 0x16D0 / 0x16D8)
uint32_t s_light_sc;                       // offset of light.addLight.enableShadowCount, 0 = not found
// Relative to lod, the same in every release: shadowMap = lod - 0xCC, shadowMapOnBoard = lod - 0x88,
// shadowMapInterior = lod - 0x44 (far +0x14, splitCount +0x20); lodEnv = lod + 0x1C; discreteBase +0,
// forceRoughestLOD +0x18.
const uint32_t kShadowRel[3] = {0xCC, 0x88, 0x44};
enum { kCourse = 0, kStage = 1, kIfaces = 2, kSlots = 4 };
const char* const kIfaceName[kIfaces] = {"N8GTCourse29EnvironmentParameterInterfaceE",
                                          "N7GTStage18EnvironmentSetting18ParameterInterfaceE"};
struct Slot {
    uint32_t opd;                          // the wrapped descriptor
    int iface;
    uint32_t this_adj;                     // the whole object = r3 - this_adj (4 at the thunk, 0 at the primary slot)
    bool thunk_here;                       // the thunk has no translated function: its one instruction is done here
    void (*fn)(ppu_context*);
};
Slot s_slot[kSlots];
int s_slots;
bool s_world_wrapped;
bool s_world_probe;
// Read once per call (the menu can change them on another thread).
volatile float s_world_mult = 1.0f;        // PS3_WORLD_DETAIL / 100
volatile float s_shadow_mult = 1.0f;       // PS3_SHADOW_DIST / 100
volatile bool s_reach = false;             // [reach] PS3_SHADOW_REACH set (gt5_shadowreach.cpp has the numbers)
volatile float s_far_mult = 1.0f;          // PS3_DRAW_DIST / 100
uint32_t s_use_off, s_envfar_off, s_xfar_off;   // useNearFar byte, envFar, extra far (0 = none) in the parameter object
volatile int s_roughest, s_cascades = -1, s_light_shadows = -1, s_stages;
volatile float s_world_k;                  // what the last wrapped push left in the K word (0 = the game's own)
volatile float s_world_used = 1.0f;        // and the factor it used
bool s_wrapped;
bool s_probe;
// [skip] Whole render calls that can be left out (slot 0 of the class, returning nothing).
enum { kSkips = 2 };
struct SkipCall {
    const char* type;
    const char* key;
    const char* what;
    uint32_t opd;
    void (*fn)(ppu_context*);
    volatile bool skip;
    bool wrapped;
    unsigned runs, skips;
    // The windows' entry: the call is run with the effect's gate byte cleared instead of being left out, so the
    // glass keeps its picture (a rain track's glass is filled by this call) while the effect's jobs are not kicked.
    bool gate_call;
    uint32_t gate_off;      // the outer gate byte from the Impl (0x1150 / 0x1170), UINT32_MAX = not found
    uint32_t mgr_off;       // the window manager's offset from the Impl; the gate is then the manager's byte +8
    bool said_call, said_gate;
};
SkipCall s_sk[kSkips] = {
    {"N8GTCourse17CrowdRenderObjectE", "PS3_NO_CROWD", "the spectators", 0, nullptr, false, false, 0, 0,
     false, UINT32_MAX, 0, false, false},
    {"N8GTRender11CarGraphics4Impl19WindowTextureRenderE", "PS3_NO_WINDOW_FX", "the car windows' effect", 0, nullptr, false,
     false, 0, 0, true, UINT32_MAX, 0, false, false},
};
thread_local int t_depth;                  // render calls inside render calls are left to the outer one
// [gov] Automatic detail's caps (gt5_governor.cpp sets them on the race thread; the render calls read them). Each one
// "not held down" at 0 / -1 / false. s_gov_on is false until GT5_AUTO_DETAIL has been on: one load per call till then.
std::atomic<bool> s_gov_on{false};
std::atomic<float> s_gov_car{0.0f};          // car detail factor, every pass
std::atomic<float> s_gov_shadow_car{0.0f};   // car detail factor in the shadow pass
std::atomic<float> s_gov_shadow_dist{0.0f};  // sun shadow distance factor
std::atomic<int> s_gov_layers{-1};           // at most this many sun shadow layers
std::atomic<bool> s_gov_no_car_shadow{false};   // the cars left out of the shadow pass (wins over the nearest-cars rule)
std::atomic<bool> s_gov_near{false};         // the shadow call asks gt5_carshadow.cpp (its count: gt5_carshadow_gov_near)
std::atomic<bool> s_gov_rough{false};        // [rough] the cars' roughest models in the shadow pass
std::atomic<float> s_gov_world{0.0f};        // [heavy] the track's own detail factor (as PS3_WORLD_DETAIL / 100)
std::atomic<float> s_extra{1.0f};             // [extra] 1 = the game's distance, up to 2
std::atomic<unsigned> s_gov_draws{0};        // car render calls, normal and with wheels, outermost: the governor's load
// [bspec-light] "Watching B-Spec"'s caps (gt5_bspeclight.cpp, GT5_BSPEC_LIGHT: while a race nobody drives is on the
// screen), apart from automatic detail's so neither one undoes the other: the lowest of the player's, the governor's
// and these is drawn. 0 = not held down; s_lt_on false until it first turns on.
std::atomic<bool> s_lt_on{false};
std::atomic<float> s_lt_car{0.0f};           // car detail factor, every pass
std::atomic<float> s_lt_world{0.0f};         // track detail factor
std::atomic<float> s_lt_shadow_dist{0.0f};   // sun shadow distance factor
std::atomic<int> s_lt_layers{-1};            // at most this many sun shadow layers

// The two LOD words, by the pickers' code. False when they aren't found exactly once.
bool find_lod_words()
{
    uint32_t ta = 0, tb = 0, ka = 0, kb = 0;
    const int nta = find_code(kTPickToc, N_OF(kTPickToc), &ta), ntb = find_code(kTPickAbs, N_OF(kTPickAbs), &tb);
    const int nka = find_code(kKPickToc, N_OF(kKPickToc), &ka), nkb = find_code(kKPickAbs, N_OF(kKPickAbs), &kb);
    if (nta == 1 && nka == 1 && !ntb && !nkb) {
        // Through the engine's TOC: the descriptor of the ModelSet::Callback slot that calls the default picker.
        uint32_t vts[4];
        const int nvt = find_vtables("N11PDIGraphics8ModelSet8CallbackE", vts, 4);
        uint32_t toc = 0;
        for (int v = 0; v < nvt && !toc; v++)
            for (int i = 0; i < 48 && !toc; i++) {
                const uint32_t opd = rd32(vts[v] + 8 + 4 * i);
                if (!in_image(opd) || !in_image(rd32(opd))) break;
                for (int k = 0; k < 8 && !toc; k++)
                    if (bl_target(rd32(opd) + 4 * k) == ta) toc = rd32(opd + 4);
            }
        if (!toc) return false;
        const uint32_t st_t = rd32(toc + s16(rd32(ta))), st_k = rd32(toc + s16(rd32(ka)));
        if (st_t != st_k || !in_image(st_t)) return false;
        s_t = st_t + 0x10;
        s_k = st_t + 0x14;
        s_how = "toc";
        return true;
    }
    if (ntb == 1 && nkb == 1 && !nta && !nka) {
        const uint32_t t = ((rd32(tb) & 0xFFFF) << 16) + s16(rd32(tb + 8));
        const uint32_t k = ((rd32(kb) & 0xFFFF) << 16) + s16(rd32(kb + 16));
        if (k != t + 4 || !in_image(t)) return false;
        s_t = t;
        s_k = k;
        s_how = "absolute";
        return true;
    }
    return false;
}

// The small-car factor; `normal_opd` = CallNormalRender's descriptor (its code calls the test directly, and its
// TOC is the game's).
bool find_small_factor(uint32_t normal_opd)
{
    uint32_t a = 0, b = 0;
    const int na = find_code(kSmallToc, N_OF(kSmallToc), &a), nb = find_code(kSmallAbs, N_OF(kSmallAbs), &b);
    if (na + nb != 1 || !normal_opd) return false;
    const uint32_t sig = na ? a : b;
    if (!calls_into(rd32(normal_opd), 0x400, sig)) return false;
    uint32_t f;
    if (na) {
        const uint32_t g = rd32(rd32(normal_opd + 4) + s16(rd32(sig)));
        f = g + 4;
    } else {
        f = ((rd32(sig) & 0xFFFF) << 16) + s16(rd32(sig + 16));
    }
    if (!in_image(f)) return false;
    s_small = f;
    return true;
}

// [rough] The interpreters' level-of-detail command (1.00 0x01031BB0 / 0x010337A4, 2.11 0x00ECEC7C / 0x00ED057C):
//   ld r0,0x30(rA); rldicl r9,r0,2,63 (the LOD-on bit); rldicl r0,r0,SH,63 (the roughest bit, = bit SH-1)
// rA is the render-state block whose +0x10 / +0x14 are the T and K words found above (the game's own setter of the bit,
// 1.00 0x0094EEDC / 2.11 0x008CC8C4, writes that block). Every copy must name the same bit; the byte is then
// state + 0x30 + bit / 8. Needs the K word (the block's address).
bool find_rough_bit()
{
    if (!s_k) return false;
    int sh = -1, n = 0;
    for (uint32_t ea = kImageLo; ea + 12 <= kImageHi; ea += 4) {
        if ((rd32(ea) & 0xFFE0FFFFu) != 0xE8000030u) continue;          // ld r0,0x30(rA)
        if (rd32(ea + 4) != 0x780917E0u) continue;                        // rldicl r9,r0,2,63
        const uint32_t w = rd32(ea + 8);
        if ((w & 0xFFFF07FFu) != 0x780007E0u) continue;                   // rldicl r0,r0,SH,63 (SH < 32)
        const int s = (int)((w >> 11) & 31);
        if (sh >= 0 && s != sh) return false;                             // two copies disagree: not what it seems
        sh = s;
        n++;
    }
    if (!n || sh < 1) return false;
    const int bit = sh - 1;
    const uint32_t ea = s_k - 0x14 + 0x30 + (uint32_t)(bit / 8);
    if (!in_image(ea & ~3u)) return false;
    s_rough_bit = bit;
    s_rough_sites = n;
    s_rough_ea = ea;
    s_rough_mask = (uint8_t)(0x80u >> (bit % 8));
    return true;
}

// GT5_CARLOD_PROBE: a line every 600 car draws (at most 100 lines).
void probe_note(int i, float k, float t, float small)
{
    static int s_n[kCalls], s_total, s_lines;
    s_n[i]++;
    if (++s_total < 600 || s_lines >= 100) return;
    s_lines++;
    fprintf(stderr, "[carlod-probe] game K %.5g T %.5g small-car factor %.4g | x%.2f | draws: normal %d, wheels %d,"
                    " shadow %d, reflect %d | thread %p\n", k, t, small, s_mult, s_n[0], s_n[1], s_n[2], s_n[3],
            (void*)&t_depth);
    memset(s_n, 0, sizeof s_n);
    s_total = 0;
}

void car_render(int i, ppu_context* ctx)
{
    // Left out of this pass: the render call returns nothing (its last instructions restore registers and
    // return), so not running it is all there is to do.
    if (s_skip[i]) return;
    float m = s_mult;                          // the menu can change it on another thread
    const float own = m;
    bool gov_near = false;
    if (s_gov_on.load(std::memory_order_relaxed)) {   // [gov] automatic detail's caps: the lower detail of the two
        if (i == 2) {
            if (s_gov_no_car_shadow.load(std::memory_order_relaxed)) return;   // wins over the nearest-cars rule
            gov_near = s_gov_near.load(std::memory_order_relaxed);
        }
        float g = s_gov_car.load(std::memory_order_relaxed);
        const float gs = i == 2 ? s_gov_shadow_car.load(std::memory_order_relaxed) : 0.0f;
        if (gs > 0.0f && (g <= 0.0f || gs < g)) g = gs;
        if (g > 0.0f && g < m) m = g;
        if (i <= 1 && t_depth == 0) s_gov_draws.fetch_add(1, std::memory_order_relaxed);
    }
    if (s_lt_on.load(std::memory_order_relaxed)) {   // [bspec-light] the lower detail again
        const float l = s_lt_car.load(std::memory_order_relaxed);
        if (l > 0.0f && l < m) m = l;
    }
    if (i <= 1 && m == own) m *= s_extra.load(std::memory_order_relaxed);   // [extra] not in shadows and reflections
    // [near] This car left out of this shadow layer: gt5_carshadow.cpp ranks the cars by their distance to the
    // camera once a frame, so every layer of a frame gets the same answer. Same early return as PS3_CAR_NO_SHADOW.
    const bool near_ask = i == 2 && (s_near_on || gov_near);
    if (near_ask && gt5_carshadow_skip(ctx)) return;
    const bool outer = t_depth == 0;
    // [fade] A car whose shadow is coming or going: this call runs with the car shrunk on the matrix stack (1, put
    // back after the render), or the car is left out of this layer (-1). 0: as it is.
    const int shrink = near_ask && outer ? gt5_carshadow_fade_begin(ctx) : 0;
    if (shrink < 0) return;
    // [rough] The car's roughest model in this shadow layer (PS3_CAR_SHADOW_ROUGH, or automatic detail's cap): the
    // game's own bit, set for this one call unless the game has it set already, and cleared after it. Only this call
    // sees it (the same thread draws nothing else in between); the main view, mirrors and reflections keep their levels.
    bool rough_set = false;
    bool want_rough = s_shadow_rough || (s_gov_on.load(std::memory_order_relaxed) && s_gov_rough.load(std::memory_order_relaxed));
    if (s_rough_ab && i == 2) want_rough = ps3_ab_on("shadowrough") > 0;   // tests: both halves inside one race
    if (i == 2 && outer && s_rough_ea && want_rough) {
        const uint8_t b = rd8(s_rough_ea);
        if (!(b & s_rough_mask)) {
            wr8(s_rough_ea, (uint8_t)(b | s_rough_mask));
            rough_set = true;
        }
    }
    // [layers] GT5_SHADOW_PROBE (gt5_envshadow.cpp): the cars' calls and time in each shadow layer. 0 = not measuring.
    const uint64_t layer_t0 = i == 2 && outer ? gt5_envshadow_car_begin() : 0;
    float k = 0.0f, t = 0.0f, small = 0.0f, k_w = 0.0f, t_w = 0.0f, small_w = 0.0f;
    const float wk = s_world_k;
    if (outer && (m != 1.0f || s_probe || wk != 0.0f)) {
        if (s_k) { k = rdf(s_k); t = rdf(s_t); }
        if (s_small) small = rdf(s_small);
        if (s_probe) probe_note(i, k, t, small);
        // [world] The track's factor is in the two words already (the push's wrapper wrote them): the cars
        // keep their own percentage, so it comes out again for this call.
        float mk = m;
        if (wk != 0.0f && k == wk && s_world_used > 0.0f) mk = m / s_world_used;
        if (mk != 1.0f) {
            // Every car looks m times as big to the level picker: K * m, T / m, the small-car factor * m.
            if (k > 0.0f && k < 1e30f) { k_w = k * mk; wrf(s_k, k_w); }
            if (t > 0.0f && t < 1e30f) { t_w = t / mk; wrf(s_t, t_w); }
        }
        if (m != 1.0f && small > 0.0f && small < 1e30f) { small_w = small * m; wrf(s_small, small_w); }
    }
    t_depth++;
    s_render[i](ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
    t_depth--;
    if (shrink > 0) gt5_carshadow_fade_end(ctx);   // [fade] the camera and the wheels' stored modelviews put back
    if (rough_set) {   // [rough] only the bit written here; whatever else the call left in the word stays
        const uint8_t b = rd8(s_rough_ea);
        if (b & s_rough_mask) wr8(s_rough_ea, (uint8_t)(b & ~s_rough_mask));
    }
    if (layer_t0) gt5_envshadow_car_end(layer_t0);
    // The game's values back, unless the game wrote new ones meanwhile.
    if (k_w != 0.0f && rdf(s_k) == k_w) wrf(s_k, k);
    if (t_w != 0.0f && rdf(s_t) == t_w) wrf(s_t, t);
    if (small_w != 0.0f && rdf(s_small) == small_w) wrf(s_small, small);
}

template <int I>
void car_render_n(ppu_context* ctx) { car_render(I, ctx); }

// [world] One field changed around the call: put back only if it still holds what was written.
struct Saved {   // [reach] 32 places: shadow reach adds up to 4 a shadow block to the 14 the other settings can use
    uint32_t ea[32];
    uint32_t old[32], now[32];
    uint8_t size[32];
    int n;
};
void set32(Saved& sv, uint32_t ea, uint32_t v)
{
    if (sv.n >= 32) return;
    sv.ea[sv.n] = ea; sv.old[sv.n] = rd32(ea); sv.now[sv.n] = v; sv.size[sv.n] = 4; sv.n++;
    wr32(ea, v);
}
void set8(Saved& sv, uint32_t ea, uint8_t v)
{
    if (sv.n >= 32) return;
    sv.ea[sv.n] = ea; sv.old[sv.n] = rd8(ea); sv.now[sv.n] = v; sv.size[sv.n] = 1; sv.n++;
    wr8(ea, v);
}
void restore(const Saved& sv)
{
    for (int i = sv.n - 1; i >= 0; i--) {
        if (sv.size[i] == 4 && rd32(sv.ea[i]) == sv.now[i]) wr32(sv.ea[i], sv.old[i]);
        if (sv.size[i] == 1 && rd8(sv.ea[i]) == sv.now[i]) wr8(sv.ea[i], (uint8_t)sv.old[i]);
    }
}

// The parameter object the push will read: the track's is inside the interface (+0x10), the stage's is a
// pointer (*(interface + 0x14)).
uint32_t param_of(const Slot& s, uint32_t r3)
{
    const uint32_t whole = r3 - s.this_adj;
    if (s.iface == kCourse) return whole + 0x10;
    const uint32_t p = rd32(whole + 0x14);
    return p && !(p & 3) && p < 0xF0000000u ? p : 0;
}

// GT5_WORLD_PROBE: a line every 600 wrapped calls of a kind (at most 100 lines).
void world_probe_note(const Slot& s, uint32_t param, float k_after)
{
    static int s_n[kSlots], s_lines;
    const int i = (int)(&s - s_slot);
    if (++s_n[i] < 600 || s_lines >= 100) return;
    s_n[i] = 0;
    s_lines++;
    if (!param) {
        fprintf(stderr, "[world-probe] %s %s: 600 calls, parameters not touched\n", s.iface ? "stage" : "track",
                s.this_adj ? "thunk" : "primary slot");
        return;
    }
    if (s_use_off)
        fprintf(stderr, "[world-probe] %s: far %.5g envFar %.5g extra far %.5g, the track sets near and far: %d\n",
                s.iface ? "stage" : "track", rdf(param), rdf(param + s_envfar_off), s_xfar_off ? rdf(param + s_xfar_off) : 0.0f,
                (int)rd8(param + s_use_off));
    fprintf(stderr, "[world-probe] %s %s: 600 calls | param 0x%08X discreteBase %.4g lodEnv %.4g roughest %d | sun shadow"
                    " far %.4g layers %d (on board %.4g/%d, interior %.4g/%d) | light shadows %d | K after %.5g\n",
            s.iface ? "stage" : "track", s.this_adj ? "thunk" : "primary slot", param, rdf(param + s_lod),
            rdf(param + s_lod + 0x1C), (int)rd8(param + s_lod + 0x18), rdf(param + s_lod - 0xCC + 0x14),
            (int)rd32(param + s_lod - 0xCC + 0x20), rdf(param + s_lod - 0x88 + 0x14), (int)rd32(param + s_lod - 0x88 + 0x20),
            rdf(param + s_lod - 0x44 + 0x14), (int)rd32(param + s_lod - 0x44 + 0x20),
            s_light_sc ? (int)rd32(param + s_light_sc) : -1, k_after);
}

// [extra] Whether the push that left these two words took the view's block (`lod`), whose base is given.
bool extra_took_view(float k, float t, float base_view)
{
    return base_view > 0.0f && fabsf(k * t / base_view - 1.0f) < 1.0f / 4096.0f;
}

void env_push(int i, ppu_context* ctx)
{
    const Slot& s = s_slot[i];
    float m = s_world_mult;
    const float fm = s_far_mult;
    float sm = s_shadow_mult;
    const int rough = s_roughest, lsh = s_light_shadows;
    int casc = s_cascades;
    if (s_gov_on.load(std::memory_order_relaxed)) {   // [gov] automatic detail's caps: the lower detail of the two
        const float gsm = s_gov_shadow_dist.load(std::memory_order_relaxed);
        if (gsm > 0.0f && gsm < sm) sm = gsm;
        const int gl = s_gov_layers.load(std::memory_order_relaxed);
        if (gl >= 1 && (casc < 0 || gl < casc)) casc = gl;   // 0 (the player's single map) stays
        const float gw = s_gov_world.load(std::memory_order_relaxed);   // [heavy] the cars take it out again below
        if (gw > 0.0f && gw < m) m = gw;
    }
    if (s_lt_on.load(std::memory_order_relaxed)) {   // [bspec-light] the same rule for its caps
        const float lw = s_lt_world.load(std::memory_order_relaxed);
        if (lw > 0.0f && lw < m) m = lw;
        const float lsm = s_lt_shadow_dist.load(std::memory_order_relaxed);
        if (lsm > 0.0f && lsm < sm) sm = lsm;
        const int ll = s_lt_layers.load(std::memory_order_relaxed);
        if (ll >= 1 && (casc < 0 || ll < casc)) casc = ll;
    }
    float extra = m == s_world_mult && s_k && s_t ? s_extra.load(std::memory_order_relaxed) : 1.0f;   // [extra]
    float base_view = 0.0f, base_env = 0.0f;
    Saved sv;
    sv.n = 0;
    uint32_t param = 0;
    if (s.iface == kCourse || s_stages) param = param_of(s, (uint32_t)ctx->gpr[3]);
    // Only an object that looks like one is touched: both level-of-detail blocks hold sensible numbers.
    if (param && !(param + s_lod + 0x40 < 0xF0000000u && plausible(rdf(param + s_lod)) && plausible(rdf(param + s_lod + 0x1C))))
        param = 0;
    if (s_world_probe) world_probe_note(s, param, s_k ? rdf(s_k) : 0.0f);
    if (param && extra != 1.0f) {
        base_view = rdf(param + s_lod + 4);
        base_env = rdf(param + s_lod + 0x1C + 4);
        if (!plausible(base_view) || !plausible(base_env)) extra = 1.0f;
    }
    if (param) {
        if (m * extra != 1.0f) set32(sv, param + s_lod, fbits(rdf(param + s_lod) / (m * extra)));
        if (m != 1.0f) set32(sv, param + s_lod + 0x1C, fbits(rdf(param + s_lod + 0x1C) / m));
        if (extra != 1.0f)     // [extra] so that K * T says which block the call took
            set32(sv, param + s_lod + 0x1C + 4, fbits(base_env * (1.0f + 1.0f / 1024.0f)));
        if (rough) {
            set8(sv, param + s_lod + 0x18, 1);
            set8(sv, param + s_lod + 0x1C + 0x18, 1);
        }
        for (int j = 0; j < 3; j++) {
            const uint32_t sh = param + s_lod - kShadowRel[j];
            if (casc >= 0) {
                const int32_t n = (int32_t)rd32(sh + 0x20);
                if (n > casc && n <= 8) set32(sv, sh + 0x20, (uint32_t)casc);
            }
            // [reach] PS3_SHADOW_REACH (gt5_shadowreach.cpp): the far distance and the layer ends, from the game's
            // numbers (the count as just written); before the distance setting, which wins over Longer.
            if (s_reach) {
                const float sp_in[3] = {rdf(sh + 0x24), rdf(sh + 0x28), rdf(sh + 0x2C)};
                float far_out = 0.0f, sp_out[3] = {0.0f, 0.0f, 0.0f};
                const unsigned rm = gt5_shadowreach_block(rdf(sh + 0x14), sp_in, (int)(int32_t)rd32(sh + 0x20), sm < 1.0f,
                                                          &far_out, sp_out);
                if (rm & 1u) set32(sv, sh + 0x14, fbits(far_out));
                for (int k = 0; k < 3; k++)
                    if (rm & (2u << k)) set32(sv, sh + 0x24 + 4u * (uint32_t)k, fbits(sp_out[k]));
            }
            if (sm != 1.0f && plausible(rdf(sh + 0x14))) set32(sv, sh + 0x14, fbits(rdf(sh + 0x14) * sm));
        }
        if (lsh >= 0 && s_light_sc) {
            const int32_t n = (int32_t)rd32(param + s_light_sc);
            if (n > lsh && n <= 64) set32(sv, param + s_light_sc, (uint32_t)lsh);
        }
        // [draw] Only where the track sets its own near and far (the push reads them only then).
        if (fm != 1.0f && s_use_off && s.iface == kCourse && rd8(param + s_use_off) != 1) {
            static bool said_none;
            if (!said_none) {
                said_none = true;
                fprintf(stderr, "[carlod] draw distance: this track sets no far distance of its own (far %.5g unused): nothing"
                                " to shorten here\n", rdf(param));
            }
        }
        if (fm != 1.0f && s_use_off && rd8(param + s_use_off) == 1) {
            static bool said_far;
            if (!said_far && plausible(rdf(param))) {
                said_far = true;
                fprintf(stderr, "[carlod] draw distance: the track's far distance %.5g is drawn as %.5g\n", rdf(param),
                        rdf(param) * fm);
            }
            if (plausible(rdf(param))) set32(sv, param, fbits(rdf(param) * fm));
            if (plausible(rdf(param + s_envfar_off))) set32(sv, param + s_envfar_off, fbits(rdf(param + s_envfar_off) * fm));
            if (s_xfar_off && plausible(rdf(param + s_xfar_off))) set32(sv, param + s_xfar_off, fbits(rdf(param + s_xfar_off) * fm));
        }
    }
    if (s.thunk_here) ctx->gpr[3] = (uint32_t)((uint32_t)ctx->gpr[3] - s.this_adj);   // addi r3,r3,-adj; b body
    s.fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
    if (sv.n) restore(sv);
    // For the cars: what the K word holds now, and the track's factor that is in it.
    if (s_k) {
        if (extra != 1.0f && param) {
            const float used = extra_took_view(rdf(s_k), rdf(s_t), base_view) ? m * extra : m;
            s_world_used = used;
            s_world_k = used != 1.0f ? rdf(s_k) : 0.0f;
        } else if (param && m != 1.0f) { s_world_used = m; s_world_k = rdf(s_k); }
        else s_world_k = 0.0f;
    }
}
template <int I>
void env_push_n(ppu_context* ctx) { env_push(I, ctx); }
void (*const kEnvWrap[kSlots])(ppu_context*) = {env_push_n<0>, env_push_n<1>, env_push_n<2>, env_push_n<3>};

// The type information object of the class with this C++ type name (exactly one), or 0.
uint32_t find_typeinfo(const char* name)
{
    const size_t len = strlen(name) + 1;
    const unsigned char* lo = vm_base + kImageLo;
    const unsigned char* hi = vm_base + kImageHi;
    uint32_t found = 0;
    int n = 0;
    for (const unsigned char* p = lo; p + len <= hi; p++) {
        p = (const unsigned char*)memchr(p, name[0], (size_t)(hi - p));
        if (!p || p + len > hi) break;
        if (memcmp(p, name, len) != 0) continue;
        const uint32_t name_ea = (uint32_t)(p - vm_base);
        for (uint32_t h = find_word(name_ea, kImageLo); h; h = find_word(name_ea, h + 4))
            if (rd32(h - 4)) { found = h - 4; n++; }
    }
    return n == 1 ? found : 0;
}

// The address point of the vtable group of `ti` whose offset-to-top is -off (a secondary vtable), or 0.
uint32_t find_group(uint32_t ti, uint32_t off)
{
    uint32_t found = 0;
    int n = 0;
    for (uint32_t v = find_word(ti, kImageLo); v; v = find_word(ti, v + 4))
        if (rd32(v - 4) == (uint32_t)(0u - off) && in_image(rd32(v + 4))) { found = v + 4; n++; }
    return n == 1 ? found : 0;
}

// The offset of base class `base_ti` in a __vmi_class_type_info {vptr, name, flags, count, {base, off<<8|fl}...};
// -1 when it isn't a direct base.
int vmi_base_offset(uint32_t ti, uint32_t base_ti)
{
    const uint32_t n = rd32(ti + 0xC);
    if (n == 0 || n > 16) return -1;
    for (uint32_t i = 0; i < n; i++)
        if (rd32(ti + 0x10 + 8 * i) == base_ti) return (int)(rd32(ti + 0x14 + 8 * i) >> 8);
    return -1;
}

uint32_t branch_target(uint32_t ea)      // b / bl (not absolute)
{
    const uint32_t w = rd32(ea);
    if ((w >> 26) != 18 || (w & 2)) return 0;
    int32_t off = (int32_t)(w & 0x03FFFFFCu);
    if (off & 0x02000000) off -= 0x04000000;
    return ea + off;
}
// Through a TOC-switching stub (std r2,40(r1); addis r2,r2,X; addi r2,r2,Y; b target) if there is one.
uint32_t through_stub(uint32_t t)
{
    if (in_image(t) && rd32(t) == 0xF8410028u && (rd32(t + 4) >> 16) == 0x3C42u && (rd32(t + 8) >> 16) == 0x3842u)
        return branch_target(t + 12);
    return t;
}

// Does code at `code` reach the function holding `inside` (bl, tail b, stubs; `depth` levels; a target holds
// `inside` when it starts at most 0x200 bytes before it with no blr between)? A body ends after 512 instructions,
// at a blr followed by a prologue, or at a branch out of it; "b" inside it is a jump.
bool reaches(uint32_t code, int depth, uint32_t inside)
{
    for (int i = 0; i < 512; i++) {
        const uint32_t ea = code + 4 * i;
        if (!in_image(ea)) break;
        const uint32_t w = rd32(ea);
        if (w == 0x4E800020u) {
            const uint32_t nx = rd32(ea + 4);
            if ((nx >> 16) == 0xF821u || nx == 0x7C0802A6u) break;
            continue;
        }
        if ((w >> 26) != 18) continue;
        const bool link = (w & 1) != 0;
        const uint32_t raw = branch_target(ea);
        if (!link && raw > code && raw < code + 4 * 512) continue;   // a jump inside this body
        const uint32_t t = through_stub(raw);
        if (!t || !in_image(t)) continue;
        if (t <= inside && inside - t < 0x200) {
            bool blr = false;
            for (uint32_t a = t; a < inside && !blr; a += 4) blr = rd32(a) == 0x4E800020u;
            if (!blr) return true;
        }
        if (depth > 1 && reaches(t, depth - 1, inside)) return true;
        if (!link) break;                       // a tail branch ends this body
    }
    return false;
}

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t f = 0; f < function_table_count; f++)
        if (function_table[f].addr == code) return function_table[f].func;
    return nullptr;
}

// The end of the push (Europe 1.00 0x004C24F4): lfs f3,0x10(r31); lfs f4,0x14(r31); bl mesh; [ld r2,0x28(r1)];
// lbz r3,0x18(r31); bl forceRoughest, with, up to 0x80 bytes before it, "addi r31,rX,lodEnv" and
// "addi r31,rX,lod" (lodEnv = lod + 0x1C). Gives the lod offset and, from the call of the extra lights' push
// after it, the light offset.
bool find_push()
{
    int n = 0;
    uint32_t hit = 0;
    for (uint32_t ea = kImageLo; ea + 24 <= kImageHi; ea += 4) {
        if (rd32(ea) != 0xC07F0010u || rd32(ea + 4) != 0xC09F0014u || (rd32(ea + 8) & 0xFC000003u) != 0x48000001u)
            continue;
        uint32_t b = ea + 12;
        if (rd32(b) == 0xE8410028u) b += 4;
        if (rd32(b) != 0x887F0018u || (rd32(b + 4) & 0xFC000003u) != 0x48000001u) continue;
        hit = ea;
        n++;
    }
    if (n != 1) return false;
    int32_t imm[2];
    int k = 0;
    for (uint32_t ea = hit - 4; ea > hit - 0x80 && k < 2; ea -= 4) {
        const uint32_t w = rd32(ea);
        if ((w & 0xFFE00000u) == 0x3BE00000u && ((w >> 16) & 31) > 2) imm[k++] = s16(w);   // addi r31,rX,imm
    }
    if (k != 2) return false;
    const int32_t lo = imm[0] < imm[1] ? imm[0] : imm[1], hi = imm[0] < imm[1] ? imm[1] : imm[0];
    if (hi - lo != 0x1C || lo < 0x1000 || lo > 0x2000) return false;
    s_push_tail = hit;
    s_lod = (uint32_t)lo;
    // [draw] The near/far block by release (the parameter object's first block grew in 2.xx); used only when the
    // push really reads that byte after its tail: lbz r0,use(rX).
    {
        uint32_t use = 0, env = 0, xf = 0;
        if (lo == 0x16C4) { use = 0x10; env = 0x0C; }
        else if (lo == 0x16D0) { use = 0x24; env = 0x10; xf = 8; }
        else if (lo == 0x16D8) { use = 0x2C; env = 0x10; xf = 8; }
        bool read = false;
        for (uint32_t ea = hit; use && ea < hit + 0x200 && !read; ea += 4) {
            const uint32_t w = rd32(ea);
            read = (w >> 26) == 34 && ((w >> 21) & 31) == 0 && (uint32_t)s16(w) == use;
        }
        if (read) { s_use_off = use; s_envfar_off = env; s_xfar_off = xf; }
    }
    // The extra lights: after the tail, "addi r3,rX,light" (0x90 / 0x9C / 0xA4) and within 4 instructions a bl
    // to their push, which holds "lwz r4,0x1B0(r31)" (addLight.enableShadowCount).
    for (uint32_t ea = hit; ea < hit + 0x400 && !s_light_sc; ea += 4) {
        const uint32_t w = rd32(ea);
        if ((w >> 26) != 14 || ((w >> 21) & 31) != 3 || s16(w) < 0x80 || s16(w) >= 0x100) continue;
        for (int q = 1; q <= 4; q++) {
            const uint32_t b = ea + 4 * q;
            if ((rd32(b) & 0xFC000003u) != 0x48000001u) continue;
            const uint32_t t = through_stub(branch_target(b));
            for (int j = 0; j < 32 && in_image(t); j++)
                if (rd32(t + 4 * j) == 0x809F01B0u) { s_light_sc = (uint32_t)s16(w) + 0x1B0; break; }
            break;
        }
    }
    return true;
}

// Each interface: the GlobalEnvironment group's slot [2] (the thunk) and the primary vtable's entry for the
// same body. A call passes through exactly one of the two.
void find_slots()
{
    const uint32_t ge = find_typeinfo("N8PDIScene17GlobalEnvironmentE");
    if (!ge) return;
    for (int f = 0; f < kIfaces; f++) {
        const uint32_t ti = find_typeinfo(kIfaceName[f]);
        if (!ti) continue;
        const int off = vmi_base_offset(ti, ge);
        if (off <= 0 || off > 0x100) continue;
        const uint32_t ap = find_group(ti, (uint32_t)off);
        if (!ap) continue;
        const uint32_t opd = rd32(ap + 8);                  // slot [2]
        if (!in_image(opd) || !in_image(rd32(opd)) || count_words(opd) != 1) continue;
        const uint32_t code = rd32(opd);
        // addi r3,r3,-off; b body
        if (rd32(code) != (0x38630000u | ((uint32_t)(-off) & 0xFFFF)) || (rd32(code + 4) & 0xFC000003u) != 0x48000000u)
            continue;
        const uint32_t body = branch_target(code + 4);
        if (!body || !in_image(body) || !reaches(body, 4, s_push_tail)) continue;
        void (*const body_fn)(ppu_context*) = lifted(body);
        void (*fn)(ppu_context*) = lifted(code);
        const bool here = !fn;
        if (here) fn = body_fn;
        if (!fn || s_slots >= kSlots) continue;
        s_slot[s_slots] = Slot{opd, f, (uint32_t)off, here, fn};
        ppu_register_function(opd, kEnvWrap[s_slots]);     // nothing calls it until the descriptor points here
        s_slots++;
        for (uint32_t v = find_word(ti, kImageLo); v; v = find_word(ti, v + 4)) {
            if (rd32(v - 4) != 0) continue;
            for (int i = 0; i < 32; i++) {
                const uint32_t q = rd32(v + 4 + 4 * i);
                if (!in_image(q) || !in_image(rd32(q))) break;
                if (rd32(q) == body && count_words(q) == 1 && s_slots < kSlots && body_fn) {
                    s_slot[s_slots] = Slot{q, f, 0, false, body_fn};
                    ppu_register_function(q, kEnvWrap[s_slots]);
                    s_slots++;
                }
            }
        }
    }
}

bool world_has_track()
{
    for (int i = 0; i < s_slots; i++)
        if (s_slot[i].iface == kCourse && s_slot[i].this_adj) return true;
    return false;
}

// [dist] PS3_DETAIL_DIST as a factor: 1.0 (unset, 100 or not a number) .. 4.0.
double detail_dist()
{
    double d = gt5_setting_float("PS3_DETAIL_DIST", 100.0);
    if (!(d == d) || d <= 100.0) return 1.0;
    return (d > 400.0 ? 400.0 : d) / 100.0;
}

// Reads the track's settings and, the first time one of them is set, points the descriptors at the wrapper.
void world_refresh()
{
    double wp = gt5_setting_float("PS3_WORLD_DETAIL", 100.0);
    if (!(wp == wp) || wp == 0.0) wp = 100.0;
    wp = wp < 10.0 ? 10.0 : (wp > 400.0 ? 400.0 : wp);
    if (detail_dist() != 1.0) {   // [dist]
        wp *= detail_dist();
        wp = wp > 400.0 ? 400.0 : wp;
    }
    double sp = gt5_setting_float("PS3_SHADOW_DIST", 100.0);
    if (!(sp == sp) || sp == 0.0) sp = 100.0;
    sp = sp < 10.0 ? 10.0 : (sp > 100.0 ? 100.0 : sp);
    const int rough = gt5_setting_float("PS3_WORLD_ROUGHEST", 0.0) > 0.5;
    const double c = gt5_setting_float("PS3_SHADOW_CASCADES", -1.0);
    const int casc = c >= 0.0 && c <= 8.0 ? (int)c : -1;      // 0 = the game's single-map path
    const double l = gt5_setting_float("PS3_LIGHT_SHADOWS", -1.0);
    const int lsh = l >= 0.0 && l <= 64.0 ? (int)l : -1;
    const int stages = gt5_setting_float("PS3_WORLD_STAGES", 0.0) > 0.5;
    double dp = gt5_setting_float("PS3_DRAW_DIST", 100.0);
    if (!(dp == dp) || dp == 0.0 || !s_use_off) dp = 100.0;
    dp = dp < 10.0 ? 10.0 : (dp > 100.0 ? 100.0 : dp);
    const bool reach = gt5_shadowreach_refresh() != 0;   // [reach] its own log line
    const bool any = wp != 100.0 || sp != 100.0 || rough || casc >= 0 || lsh >= 0 || dp != 100.0 || reach;
    static bool said_none;
    if (!world_has_track() || !s_lod) {
        if (any && !said_none) {
            said_none = true;
            fprintf(stderr, "[carlod] the track's detail settings aren't found in this executable: PS3_WORLD_DETAIL,"
                            " PS3_WORLD_ROUGHEST, PS3_SHADOW_DIST, PS3_SHADOW_CASCADES, PS3_LIGHT_SHADOWS and PS3_SHADOW_REACH ignored\n");
        }
        return;
    }
    // The cars take the track's factor out again, which needs their render calls and the K word.
    if (wp != 100.0 && !(s_k && s_calls_found == kCalls)) {
        static bool said_cars;
        if (!said_cars) {
            said_cars = true;
            fprintf(stderr, "[carlod] the cars' render calls aren't all found here: PS3_WORLD_DETAIL ignored\n");
        }
        wp = 100.0;
    }
    const float wm = (float)(wp / 100.0), smu = (float)(sp / 100.0), fmu = (float)(dp / 100.0);
    const bool changed = wm != s_world_mult || smu != s_shadow_mult || rough != s_roughest || casc != s_cascades ||
                         lsh != s_light_shadows || stages != s_stages || fmu != s_far_mult;
    s_far_mult = fmu;
    s_world_mult = wm;
    s_shadow_mult = smu;
    s_roughest = rough;
    s_cascades = casc;
    s_light_shadows = lsh;
    s_stages = stages;
    s_reach = reach;
    if ((any || s_world_probe) && !s_world_wrapped) {
        for (int i = 0; i < s_slots; i++) wr32(s_slot[i].opd, s_slot[i].opd);   // the descriptor's own address stands in
        s_world_wrapped = true;
    }
    if (changed && s_world_wrapped) {
        char cs[24] = "the game's", ls[24] = "the game's";
        if (casc >= 0) snprintf(cs, sizeof cs, "at most %d", casc);
        if (lsh >= 0) snprintf(ls, sizeof ls, "at most %d", lsh);
        fprintf(stderr, "[carlod] track detail %.0f %%%s; sun shadow: %.0f %% of the distance, layers %s; shadows from extra"
                        " lights: %s; draw distance %.0f %%%s (%d calls wrapped, the track's by its per-view call 0x%08X, lod at"
                        " +0x%X)\n",
                wp, rough ? ", every model at its roughest" : "", sp, cs, ls, dp, stages ? "; menu stages too" : "", s_slots,
                s_slot[0].opd, s_lod);
    }
}

// [skip]
void skip_call(int i, ppu_context* ctx)
{
    SkipCall& s = s_sk[i];
    if (s_probe && (s.runs + s.skips) % 600 == 599)
        fprintf(stderr, "[carlod-probe] %s: %u run, %u left out\n", s.what, s.runs + (s.skip ? 0 : 1), s.skips + (s.skip ? 1 : 0));
    if (s.gate_call) {
        // The windows' effect: the call is run with the effect's gate byte cleared, so the window textures are
        // still bound to the glass while the effect's jobs are not kicked.
        if (s.skip && !s.said_call) {
            s.said_call = true;
            fprintf(stderr, "[carlod] %s: the call is reached; its effect gate is cleared from now on while the switch is on\n",
                    s.what);
        }
        if (s.skip) {
            uint32_t ea = 0;
            const uint32_t self = (uint32_t)ctx->gpr[3];
            if (heap_ptr(self)) {
                const uint32_t impl = rd32(self + 4);
                if (heap_ptr(impl)) {
                    if (s.gate_off != UINT32_MAX) ea = impl + s.gate_off;
                    else if (s.mgr_off) {
                        const uint32_t mgr = rd32(impl + s.mgr_off);
                        if (heap_ptr(mgr)) ea = mgr + 8;
                    }
                }
            }
            if (ea) {
                const uint8_t save = rd8(ea);
                if (save) {
                    wr8(ea, 0);
                    s.skips++;
                    s.fn(ctx);
                    while (g_trampoline_fn) {
                        void (*tf)(void*) = g_trampoline_fn;
                        g_trampoline_fn = nullptr;
                        tf(ctx);
                    }
                    if (rd8(ea) == 0) wr8(ea, save);   // the game wrote it meanwhile: leave its word
                    if (!s.said_gate) {
                        s.said_gate = true;
                        fprintf(stderr, "[carlod] %s: the first call left its effect out and kept the glass (gate byte 0x%08X cleared)\n",
                                s.what, ea);
                    }
                    return;
                }
            }
        }
        s.runs++;
        s.fn(ctx);
        while (g_trampoline_fn) {
            void (*tf)(void*) = g_trampoline_fn;
            g_trampoline_fn = nullptr;
            tf(ctx);
        }
        return;
    }
    if (!s.said_call) {
        s.said_call = true;
        fprintf(stderr, "[carlod] %s: the render is called in this build (left out: %s)\n", s.what,
                s.skip ? "yes" : "no");
    }
    if (s.skip) {
        s.skips++;
        if (!s.said_gate) {
            s.said_gate = true;
            fprintf(stderr, "[carlod] %s: the first render call is left out\n", s.what);
        }
        return;                                // the call returns nothing: not running it is all there is to do
    }
    s.runs++;
    s.fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}
template <int I>
void skip_call_n(ppu_context* ctx) { skip_call(I, ctx); }
void (*const kSkipWrap[kSkips])(ppu_context*) = {skip_call_n<0>, skip_call_n<1>};

// The windows' effect gate, from the call's own code: the Impl (lwz rX,4(r3)), then - near it - the window manager
// (lwz rY,D(Impl), D = 0x40..0x200; Europe 1.00 0x74, 2.1x 0x88), then - near it - the outer gate byte (lbz rZ,
// Dg(Impl), Dg = 0x1000..0x1400; 2.01 0x1150, 2.1x 0x1170). Europe / Asia 1.00 have no outer byte: the gate is
// then the manager's byte +8, which the kick reads (gate_off stays UINT32_MAX).
void find_window_gate(uint32_t code)
{
    int impl_k = -1;
    for (int k = 0; k < 24 && impl_k < 0; k++) {
        const uint32_t w = rd32(code + 4 * k);
        if ((w >> 26) == 32 && ((w >> 16) & 31) == 3 && (w & 0xFFFF) == 4) impl_k = k;   // lwz rX,4(r3)
    }
    if (impl_k < 0) return;
    const uint32_t impl = (rd32(code + 4 * impl_k) >> 21) & 31;
    for (int k = impl_k + 1; k <= impl_k + 4; k++) {
        const uint32_t w = rd32(code + 4 * k);
        if ((w >> 26) == 32 && ((w >> 16) & 31) == impl) {
            const uint32_t d = w & 0xFFFF;
            if (d >= 0x40 && d <= 0x200) { s_sk[1].mgr_off = d; break; }
        }
    }
    for (int k = impl_k + 1; k <= impl_k + 10; k++) {
        const uint32_t w = rd32(code + 4 * k);
        if ((w >> 26) == 34 && ((w >> 16) & 31) == impl) {   // lbz rZ,D(Impl)
            const uint32_t d = w & 0xFFFF;
            if (d >= 0x1000 && d <= 0x1400) { s_sk[1].gate_off = d; break; }
        }
    }
}

void find_skip_calls()
{
    for (int i = 0; i < kSkips; i++) {
        uint32_t vts[4];
        if (find_vtables(s_sk[i].type, vts, 4) != 1) continue;
        const uint32_t opd = rd32(vts[0] + 8);
        if (!in_image(opd) || !in_image(rd32(opd)) || count_words(opd) != 1) continue;   // only this vtable uses it
        const uint32_t code = rd32(opd);
        bool ok = false;
        if (i == 0) {
            // The crowd's render tests its pass flags first: li r0,0x89; and r0,r3,r0 in its first 40 instructions.
            bool li = false, an = false;
            for (int k = 0; k < 40; k++) {
                const uint32_t w = rd32(code + 4 * k);
                li |= w == 0x38000089u;
                an |= w == 0x7C600038u;
            }
            ok = li && an;
        } else {
            for (int k = 0; k < 4; k++)
                if ((rd32(code + 4 * k) & 0xFFFF0000u) == 0xF8210000u) ok = true;   // stdu r1,-N(r1)
            if (ok) find_window_gate(code);
        }
        void (*fn)(ppu_context*) = ok ? lifted(code) : nullptr;
        if (!fn) continue;
        s_sk[i].opd = opd;
        s_sk[i].fn = fn;
        ppu_register_function(opd, kSkipWrap[i]);   // nothing calls it until skip_refresh points the descriptor here
    }
}

void skip_refresh()
{
    for (int i = 0; i < kSkips; i++) {
        SkipCall& s = s_sk[i];
        const bool want = gt5_setting_float(s.key, 0.0) > 0.5;
        if (!s.opd) {
            if (want && !s.wrapped) {
                s.wrapped = true;              // said once
                fprintf(stderr, "[carlod] %s: the call isn't found in this executable: %s ignored\n", s.what, s.key);
            }
            continue;
        }
        if (s.gate_call && s.gate_off == UINT32_MAX && !s.mgr_off) {
            if (want && !s.wrapped) {
                s.wrapped = true;              // said once
                fprintf(stderr, "[carlod] %s: the effect's gate isn't found in this executable: %s ignored\n", s.what, s.key);
            }
            continue;
        }
        if ((want || s_probe) && !s.wrapped) {
            wr32(s.opd, s.opd);                // the descriptor's own address stands in for the function
            s.wrapped = true;
        }
        if (want != s.skip)
            fprintf(stderr, "[carlod] %s: %s\n", s.what,
                    !want ? "drawn" : (s.gate_call ? "left out (the effect only: the glass keeps its picture)" : "left out"));
        s.skip = want;
    }
}

void (*const kWrap[kCalls])(ppu_context*) = {car_render_n<0>, car_render_n<1>, car_render_n<2>, car_render_n<3>};

// Reads PS3_CAR_DETAIL and, the first time it isn't 100, points the descriptors at the wrappers (one aligned word
// each: a render call on another thread sees the old or the new one). The wrappers stay once they are in; at 100
// they only run the game's render.
void carlod_refresh()
{
    double pc = gt5_setting_float("PS3_CAR_DETAIL", 100.0);
    if (!(pc == pc) || pc == 0.0) pc = 100.0;   // unset, empty or not a number: the game
    pc = pc < 10.0 ? 10.0 : (pc > 400.0 ? 400.0 : pc);
    if (detail_dist() != 1.0) {   // [dist] PS3_DETAIL_DIST on top
        pc *= detail_dist();
        pc = pc > 400.0 ? 400.0 : pc;
    }
    float m = (float)(pc / 100.0);
    const bool no_shadow = gt5_setting_float("PS3_CAR_NO_SHADOW", 0.0) > 0.5 && s_opd[2];
    const bool no_reflect = gt5_setting_float("PS3_CAR_NO_REFLECT", 0.0) > 0.5 && s_opd[3];
    gt5_carshadow_refresh();                                      // [near] PS3_CAR_SHADOW_NEAR / _DIST
    const bool near_on = !no_shadow && s_opd[2] && gt5_carshadow_active();
    // [rough] PS3_CAR_SHADOW_ROUGH: the cars' roughest models in the shadow pass only.
    const bool rough_want = gt5_setting_float("PS3_CAR_SHADOW_ROUGH", 0.0) > 0.5;
    const bool rough = rough_want && !no_shadow && s_opd[2] && s_rough_ea;
    if (rough_want && !(s_opd[2] && s_rough_ea)) {
        static bool said_rough_none;
        if (!said_rough_none) {
            said_rough_none = true;
            fprintf(stderr, "[carlod] simplest cars in shadows: not found in this executable (shadow call %s, the game's"
                            " roughest-level bit %s): PS3_CAR_SHADOW_ROUGH ignored\n", s_opd[2] ? "found" : "not found",
                    s_rough_ea ? "found" : "not found");
        }
    }
    if (rough != s_shadow_rough)
        fprintf(stderr, "[carlod] cars in the shadow pass: %s (the game's roughest-level bit, byte 0x%08X mask 0x%02X)\n",
                rough ? "their simplest models" : "their usual models", s_rough_ea, s_rough_mask);
    s_shadow_rough = rough;
    world_refresh();   // [world]
    skip_refresh();    // [skip]
    static bool said_none;
    if (m == 1.0f && !no_shadow && !near_on && !no_reflect && !rough && !s_rough_ab && !s_wrapped && !s_probe && !s_world_wrapped) return;   // the game as it is
    if (!s_calls_found || (!s_k && !no_shadow && !near_on && !no_reflect)) {
        if (!said_none) {
            said_none = true;
            fprintf(stderr, "[carlod] the cars' level of detail isn't found in this executable (render calls %d of %d,"
                            " level words %s): PS3_CAR_DETAIL ignored\n", s_calls_found, kCalls, s_k ? "found" : "not found");
        }
        return;
    }
    if (!s_k) m = 1.0f;                         // only the passes can be switched here
    if (no_shadow != s_skip[2] || no_reflect != s_skip[3])
        fprintf(stderr, "[carlod] cars in the shadow pass: %s; in the reflection pass: %s\n", no_shadow ? "left out" : "drawn",
                no_reflect ? "left out" : "drawn");
    s_skip[2] = no_shadow;
    s_skip[3] = no_reflect;
    s_near_on = near_on;
    const bool changed = m != s_mult;
    s_mult = m;
    if (!s_wrapped) {
        for (int i = 0; i < kCalls; i++)
            if (s_opd[i]) wr32(s_opd[i], s_opd[i]);   // the descriptor's own address stands in for the function
        s_wrapped = true;
    }
    if (changed || s_probe)
        fprintf(stderr, "[carlod] car detail %.0f %%: cars switch to simpler models at %.2fx the game's distance"
                        " (render calls wrapped %d of %d; level words 0x%08X/0x%08X by %s; small-car factor %s0x%08X)\n",
                pc, m, s_calls_found, kCalls, s_k, s_t, s_how, s_small ? "" : "not found ", s_small);
}

void carlod_setting_changed(const char*, const char*, const char*, void*)
{
    carlod_refresh();
    gt5_envshadow_refresh();   // [off] PS3_SHADOW_CASCADES=0 is read there too, and has no callback of its own there
}

void gt5_carlod_loaded()
{
    // Found once, when the game is loaded (code and the TOC are in the image already; the small-car factor's
    // value is only set by the game's start-up code, so it is read at each call, never here).
    const char* probe = getenv("GT5_CARLOD_PROBE");
    s_probe = probe && probe[0] == '1';
    uint32_t normal_opd = 0;
    for (int i = 0; i < kCalls; i++) {
        uint32_t vts[4];
        if (find_vtables(kCallName[i], vts, 4) != 1) continue;
        const uint32_t opd = rd32(vts[0] + 8);
        if (!in_image(opd) || !in_image(rd32(opd))) continue;
        const uint32_t code = rd32(opd);
        bool frame = false;
        for (int k = 0; k < 4; k++)
            if ((rd32(code + 4 * k) & 0xFFFF0000u) == 0xF8210000u) frame = true;   // stdu r1,-N(r1)
        if (!frame || count_words(opd) != 1) continue;                            // only this vtable uses it
        void (*fn)(ppu_context*) = nullptr;
        for (uint64_t f = 0; f < function_table_count; f++)
            if (function_table[f].addr == code) fn = function_table[f].func;
        if (!fn) continue;
        s_opd[i] = opd;
        s_code[i] = code;
        s_render[i] = fn;
        ppu_register_function(opd, kWrap[i]);   // nothing calls it until carlod_refresh points the descriptor here
        s_calls_found++;
        if (i == 0) normal_opd = opd;
    }
    // [near] The shadow call's code and TOC: the descriptor's two words, read here before carlod_refresh points the
    // descriptor at the wrapper (that rewrites only the code word; the TOC word stays).
    if (s_opd[2]) gt5_carshadow_init(s_code[2], rd32(s_opd[2] + 4));
    if (!find_lod_words()) s_k = s_t = 0;
    find_small_factor(normal_opd);
    s_rough_ab = ps3_ab_on("shadowrough") >= 0;
    if (find_rough_bit())   // [rough]
        fprintf(stderr, "[carlod] the game's roughest-level bit: byte 0x%08X mask 0x%02X (bit %d of the word at state+0x30,"
                        " read by %d interpreter copies)\n", s_rough_ea, s_rough_mask, s_rough_bit, s_rough_sites);
    else
        fprintf(stderr, "[carlod] the game's roughest-level bit isn't found here (level words %s)\n", s_k ? "found" : "not found");
    find_skip_calls();   // [skip]
    {   // [world]
        const char* wprobe = getenv("GT5_WORLD_PROBE");
        s_world_probe = wprobe && wprobe[0] == '1';
        if (find_push()) find_slots();
        if (s_world_probe) {
            fprintf(stderr, "[world-probe] push tail 0x%08X, lod +0x%X, light shadow count +0x%X, %d calls:", s_push_tail,
                    s_lod, s_light_sc, s_slots);
            for (int i = 0; i < s_slots; i++)
                fprintf(stderr, " %s 0x%08X (%s%s)", s_slot[i].iface ? "stage" : "track", s_slot[i].opd,
                        s_slot[i].this_adj ? "thunk" : "primary slot", s_slot[i].thunk_here ? ", done here" : "");
            fprintf(stderr, "\n");
        }
    }
    if (s_probe)
        fprintf(stderr, "[carlod-probe] render calls %s 0x%08X, %s 0x%08X, %s 0x%08X, %s 0x%08X; level words 0x%08X/0x%08X"
                        " (%s); small-car factor 0x%08X\n", kCallShort[0], s_code[0], kCallShort[1], s_code[1],
                kCallShort[2], s_code[2], kCallShort[3], s_code[3], s_k, s_t, s_how, s_small);
    carlod_refresh();
    gt5_settings_on_change("PS3_CAR_DETAIL", carlod_setting_changed, nullptr);
    gt5_settings_on_change("PS3_CAR_NO_SHADOW", carlod_setting_changed, nullptr);
    gt5_settings_on_change("PS3_CAR_SHADOW_NEAR", carlod_setting_changed, nullptr);   // [near]
    gt5_settings_on_change("PS3_CAR_SHADOW_DIST", carlod_setting_changed, nullptr);
    gt5_settings_on_change("PS3_CAR_SHADOW_FADE", carlod_setting_changed, nullptr);   // [fade]
    gt5_settings_on_change("PS3_CAR_NO_REFLECT", carlod_setting_changed, nullptr);
    gt5_settings_on_change("PS3_CAR_SHADOW_ROUGH", carlod_setting_changed, nullptr);   // [rough]
    for (const SkipCall& sc : s_sk) gt5_settings_on_change(sc.key, carlod_setting_changed, nullptr);   // [skip]
    const char* const world_keys[] = {"PS3_WORLD_DETAIL", "PS3_WORLD_ROUGHEST", "PS3_SHADOW_DIST", "PS3_SHADOW_CASCADES",
                                      "PS3_LIGHT_SHADOWS", "PS3_WORLD_STAGES", "PS3_DRAW_DIST",
                                      "PS3_DETAIL_DIST",    // [dist] cars and track: carlod_setting_changed does both
                                      "PS3_SHADOW_REACH"};  // [reach]
    for (const char* key : world_keys) gt5_settings_on_change(key, carlod_setting_changed, nullptr);
}

const int s_registered = (ps3_on_loaded(gt5_carlod_loaded), 0);

}  // namespace

// For the in-game menu: whether the car detail can be changed in this executable.
extern "C" int gt5_car_detail_found(void) { return s_calls_found && s_k ? 1 : 0; }
// Bit 0: the cars can be left out of the shadow pass here; bit 1: out of the reflection pass.
extern "C" int gt5_car_passes_found(void) { return (s_opd[2] ? 1 : 0) | (s_opd[3] ? 2 : 0); }
// [rough] Whether the cars can be drawn at their roughest level in the shadow pass here (PS3_CAR_SHADOW_ROUGH).
extern "C" int gt5_car_shadow_rough_found(void) { return s_opd[2] && s_rough_ea ? 1 : 0; }
// [rough][gov] gt5_governor.cpp's cap: the cars' roughest models in the shadow pass (read while the caps are read).
extern "C" void gt5_carlod_gov_rough(int on) { s_gov_rough.store(on != 0 && s_opd[2] && s_rough_ea, std::memory_order_relaxed); }
// Whether the track's level of detail can be changed here (the cars' render calls are needed with it: they
// take the track's factor out again).
extern "C" int gt5_world_detail_found(void) { return world_has_track() && s_lod && s_k && s_calls_found == kCalls ? 1 : 0; }
// Bit 0: the track's shadow distance / layers and the roughest-models switch can be changed here; bit 1: the
// extra lights' shadow count too.
extern "C" int gt5_world_shadow_found(void)
{
    return world_has_track() && s_lod ? (s_light_sc ? 3 : 1) | (s_use_off ? 4 : 0) : 0;   // bit 2: the draw distance
}
// Bit 0: the spectators can be left out here; bit 1: the car windows' effect (with its gate found, so the switch
// can act here at all).
extern "C" int gt5_skip_found(void) { return (s_sk[0].opd ? 1 : 0) | (s_sk[1].opd && (s_sk[1].gate_off != UINT32_MAX || s_sk[1].mgr_off) ? 2 : 0); }

namespace {
// [gov][bspec-light] The cars' render calls and the track's per-view calls pointed at the wrappers here, as a setting of
// the player's would (one aligned word each; they stay), so caps set from now on are read. Automatic detail calls it on
// the race thread, watching B-Spec on its own: one at a time.
void wrap_for_caps(const char* who)
{
    static std::mutex mx;
    std::lock_guard<std::mutex> lk(mx);
    {
        if (s_calls_found && !s_wrapped) {
            for (int i = 0; i < kCalls; i++)
                if (s_opd[i]) wr32(s_opd[i], s_opd[i]);   // the descriptor's own address stands in for the function
            s_wrapped = true;
        }
        if (world_has_track() && s_lod && !s_world_wrapped) {
            for (int i = 0; i < s_slots; i++) wr32(s_slot[i].opd, s_slot[i].opd);
            s_world_wrapped = true;
        }
        static bool said[2];
        bool& sd = said[who[0] == 'a' ? 0 : 1];
        if (!sd) {
            sd = true;
            fprintf(stderr, "[carlod] %s reads its caps here: the cars' render calls %s (%d of %d), the track's"
                            " per-view calls %s (%d)\n", who, s_wrapped ? "wrapped" : "NOT wrapped", s_calls_found, kCalls,
                    s_world_wrapped ? "wrapped" : "NOT wrapped", s_slots);
        }
    }
}
}  // namespace

// [gov] gt5_governor.cpp (automatic detail), on the race thread. on = 1: the cars' render calls and the track's per-view
// calls are pointed at the wrappers here, as a setting of the player's would (one aligned word each; they stay), and the
// caps are read from now on; on = 0: they are not read any more (the switch went off).
extern "C" void gt5_carlod_gov_attach(int on)
{
    if (on) wrap_for_caps("automatic detail");
    s_gov_on.store(on != 0, std::memory_order_relaxed);
}

// [bspec-light] gt5_bspeclight.cpp: on = 1 with its caps (as PS3_CAR_DETAIL / PS3_WORLD_DETAIL / PS3_SHADOW_DIST / 100,
// 0 = none; layers as PS3_SHADOW_CASCADES 1..8, -1 = none), on = 0: none of them read any more. Any thread.
extern "C" void gt5_carlod_light(int on, float car, float world, float shadow_dist, int layers)
{
    if (on) {
        wrap_for_caps("watching B-Spec");
        s_lt_car.store(car > 0.0f ? (car < 0.1f ? 0.1f : car) : 0.0f, std::memory_order_relaxed);
        s_lt_world.store(world > 0.0f ? (world < 0.1f ? 0.1f : world) : 0.0f, std::memory_order_relaxed);
        s_lt_shadow_dist.store(shadow_dist > 0.0f ? (shadow_dist < 0.1f ? 0.1f : shadow_dist) : 0.0f, std::memory_order_relaxed);
        s_lt_layers.store(layers >= 1 && layers <= 8 ? layers : -1, std::memory_order_relaxed);
    }
    s_lt_on.store(on != 0, std::memory_order_relaxed);
}

// [gov] The caps, as the lower detail the governor wants (only where it is lower than the player's own): car and
// shadow_car factors as PS3_CAR_DETAIL / 100 (0 = none), shadow_dist as PS3_SHADOW_DIST / 100 (0 = none), layers as
// PS3_SHADOW_CASCADES 1..8 (-1 = none), no_car_shadow as PS3_CAR_NO_SHADOW, shadow_near as PS3_CAR_SHADOW_NEAR (-1 =
// none; ignored while no_car_shadow is on).
extern "C" void gt5_carlod_gov_caps(float car, float shadow_car, float shadow_dist, int layers, int no_car_shadow,
                                    int shadow_near)
{
    gt5_carshadow_gov_near(shadow_near);   // first: the flag below makes the shadow call ask with this count
    s_gov_car.store(car > 0.0f ? (car < 0.1f ? 0.1f : car) : 0.0f, std::memory_order_relaxed);
    s_gov_shadow_car.store(shadow_car > 0.0f ? (shadow_car < 0.1f ? 0.1f : shadow_car) : 0.0f, std::memory_order_relaxed);
    s_gov_shadow_dist.store(shadow_dist > 0.0f ? (shadow_dist < 0.1f ? 0.1f : shadow_dist) : 0.0f, std::memory_order_relaxed);
    s_gov_layers.store(layers >= 1 && layers <= 8 ? layers : -1, std::memory_order_relaxed);
    s_gov_no_car_shadow.store(no_car_shadow != 0 && s_opd[2] != 0, std::memory_order_relaxed);
    s_gov_near.store(shadow_near >= 0 && s_opd[2] != 0, std::memory_order_relaxed);
}

// [heavy] gt5_governor.cpp (lighter detail on heavy tracks): a cap on the track's own detail, as PS3_WORLD_DETAIL / 100
// (0 = none). Read where the player's own is, per call, the lower of the two; the cars keep their own percentage as with
// PS3_WORLD_DETAIL (s_world_used). The governor sends it only where gt5_world_detail_found() says the cars' calls and the
// K word are found.
extern "C" void gt5_carlod_gov_world(float f)
{
    s_gov_world.store(f > 0.0f && f < 1.0f ? (f < 0.1f ? 0.1f : f) : 0.0f, std::memory_order_relaxed);
}

// [extra] gt5_extradetail.cpp, at the refresh: how much farther out than the player's setting the detailed models go
// (1..2). 0: the cars' or the track's level words aren't found here, nothing can be raised.
extern "C" int gt5_carlod_extra(float factor)
{
    if (!gt5_world_detail_found()) return 0;
    if (!(factor > 1.0f)) factor = 1.0f;
    else wrap_for_caps("extra detail");
    s_extra.store(factor > 2.0f ? 2.0f : factor, std::memory_order_relaxed);
    return 1;
}

// [gov] The cars' render calls so far (normal and with wheels, outermost; counted only while the caps are read).
extern "C" unsigned gt5_carlod_gov_draws(void) { return s_gov_draws.load(std::memory_order_relaxed); }
