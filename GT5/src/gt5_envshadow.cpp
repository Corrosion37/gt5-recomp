// The sun shadow map and the cars' reflection cube drawn less often, for slow processors (research:
// wip_v0102\detail\race\NOTES_mirror_env_shadow.md). Written from the game's code alone: never seen working in
// a race when it was released (v0.1.187).
//
// Two scene passes besides the main view, Europe 1.00 addresses in the comments (tools/mir_static_check.py and
// tools/mir_thunk_check.py find the same shapes in all five executables; their outputs are the .txt files next
// to them).
//
// [shadow] PDIScene::PassShadow slot 2 (render, 0x009391E4, descriptor 0x0182E608 = vtable 0x017E4460's only
//   reference; no direct callers) builds the sun shadow map. It returns at once when the context has no scene
//   (0x00450260 -> ctx impl +8). It reads the cascade count the environment push left in the context
//   (0x00322E60 -> ctx impl +0x28, at 0x0093930C): 0 -> the single-map path, >= 1 -> the split path 0x009395A0
//   (0x00965094 per cascade). It ends with PassShadowBase slot 2 (0x00938BEC, called at 0x00939AC4), which reads
//   the count again (0x00938D6C) and, for split shadows, loops over the cascades (0x00938E30-0x00938F4C) with one
//   virtual call per cascade (0x00938E94, through +0x34 of the object at r28) between glMatrixMode /
//   glLoadMatrixf calls (0x00CE0924 with 0x1701 / 0x1700). That the virtual call is the caster draw is INFERRED
//   from its place. Scene slot 0 (0x00918BF8) calls its passes' slot 2 through their vtables (8 such calls), so
//   the descriptor trick reaches the pass.
//   PS3_SHADOW_RATE=N: the pass runs at most 60/N times a second (each PassShadow object on its own clock). Between
//   runs the shadow map keeps its last picture.
//   [steady] v0.1.215: in v0.1.187-214 the sun shadows flickered at any rate but 1 (JohnnyGusta, 9 Dec, Europe 2.11).
//   The receivers find the shadow map through one sampler of the game's render state (Europe 1.00: state
//   0x01939F30, word +0xB10, setter 0x00959EBC; Europe 2.11: 0x0182FFB0, +0xB10, 0x008D6644). PassShadowBase sets it
//   to the game's "no shadow map" texture at its start (getter 0x00CC853C / 0x00B906D0) and to the map's texture at
//   its end (0x0093914C / 0x008B9518). A frame without the pass calls the game's setter with the texture the last
//   run left there. v0.1.216, how it gets lost [V for the code]: the other callers of the setter save the word, set
//   0 and put the saved value back afterwards (2.11: 0x008B5CD8 / 0x008B5CDC / 0x008B5DEC; 0x008BA954 / 0x008BA9A8
//   / 0x008BAD24; the car's mirror 0x002C6070 / 0x002C6268, 0x002C63C4 / 0x002C67AC; 1.00 the same at 0x00935238,
//   0x0093A194, 0x00304C84, 0x00305060). One that encloses the passes brings the value from before the pass back
//   after it, so the next frame starts without the map. The setter's stw is the only store to +0xB10, and the render
//   state is cleared only once, at start-up (2.11 0x008D4330 -> 0x008D4190). Seen [V, 1.00, Arcade colour choice,
//   PS3_SHADOW_RATE=4, GT5_ENVSHADOW_PROBE=1]: on 44 of 44 frames a second without the pass the sampler held 0
//   there. So the put-back is needed, but it was not enough: [ctx] below. Found by shape in all five executables
//   (perf214\tools\find_shadowtex.py); without it PS3_SHADOW_RATE is ignored.
//   [ctx] v0.1.216: the render context (the pass's r4; its first word points at its data, "impl") is reset at the
//   start of every view (2.11 0x00429590 -> 0x008A3E3C, every frame): impl+0x18 (the shadow object) = 0, +0x28 (the
//   cascade count) = 0, +0x60 (the cascade last loaded) = -1, the split distances and fade values to defaults. Only
//   PassShadow puts its values back: impl+0x18 = this + 0x20 at its very end (2.11 0x008B9FE0 -> 0x008A3BD8; 1.00
//   0x00939AD0 -> 0x0091B6F4), +0x48/+0x4C, +0x20, +0x24 (2.11 0x008B9A18 / 24 / 30), and the splits +0x30.. clamped
//   to the shadow distance, with the count lowered to match (0x008B9A9C -> 0x008A338C). The receivers load their
//   cascade's matrix per object through the context (2.11 0x008A3920 / 0x008A3A4C / 0x008A3D50, called from the
//   track 0x003E0880 and the cars 0x002C38D0 / 0x002C4CD0: nothing when +0x28 <= 1 or +0x18 is 0), so on a frame
//   without the pass every object drew with whichever cascade matrix was loaded last [V for the code; I that this is
//   the flicker seen]. Now each real run notes which context words in +0x18..+0x4F it changed, and a frame without
//   the pass writes those back (+0x60 is left at -1, so the first object loads its matrix again). The shadow object
//   is part of the pass object, so its pointer stays good while the pass lives; it is checked to lie in it.
//   What stays between runs, and is in the nature of drawing the map less often: the map and its cascades are
//   fitted to the camera of the last run, so while the camera moves fast the shadows nearest to it (the first
//   cascade is short, more so with PS3_SHADOW_DIST) can be cut off or slide until the next run. If the game's
//   shadow matrices map from eye space and not world space (not found out), all shadows would also slide with the
//   camera between runs.
//   [off] PS3_SHADOW_CASCADES=0 (v0.1.215): sun shadows off. The pass is left out on every frame and the sampler gets
//   the game's "no shadow map" texture: what the game's own PassShadow does when its shadow object is disabled (1.00
//   0x00939528: lbz +0x1D4; 0x00959F38 = the getter, then the setter; then its end) [V]. Before, a 0 there only
//   chose the game's single-map path (gt5_carlod.cpp), which draws the casters as often as 1 layer does.
//   GT5_SHADOW_SKIP=1 (test only, an environment variable, never a setting or a menu row): the pass never runs and
//   nothing is put back, to see on a picture what the receivers then show.
//
// [cascades] NOT in this file. The three blocks the environment push hands to 0x004C1C60 (+0x15F8 / +0x163C /
//   +0x1680 of the course parameter set) are shadowMap / shadowMapOnBoard / shadowMapInterior; their +0x20 is
//   splitCount (detail/env/NOTES.md section 1; gt5_carlod.cpp kShadowRel). gt5_carlod.cpp already wraps that push
//   (the GlobalEnvironment thunk 0x01818158 AND the primary slot 9 / 10 descriptor) and caps splitCount with
//   PS3_SHADOW_CASCADES=1..8. A 0 there selects the game's own single-map path (one caster draw instead of one
//   per cascade), and 0x004C1C60 then switches the game's state 0xA68 off (meaning not known; with the
//   single-map path most likely the cascade selection: INFERRED). Since v0.1.215 a 0 also means [off] above.
//
// [env] PDIScene::DynamicEnvMapRender slot 0 (0x00934D50) renders the cars' environment cube: the per-view
//   render 0x004AB1A8 builds the object on its stack (ctor 0x00934CD8: pass type 1, id 0) and calls slot 0
//   DIRECTLY (0x004AB71C, through stub 0x00D47260; a plain bl on 2.1x); its descriptor 0x0182E590 is referenced
//   by the vtable only. The descriptor trick cannot reach a direct call, and no data switch was found that skips
//   it safely (its target word comes from RV+8, a scene object other calls use: 0x0019EABC writes through it). So
//   PS3_ENVMAP_RATE uses a build-time wrap of the lifted function itself (src/native/ppu_natives.txt,
//   wrap:env_render -> gt5_pre_env_render at the end of this file): the releases with a pinned line there
//   (Europe 1.00 and 2.11). Left out, the cube keeps the faces of its last run (INFERRED).
//   The env pass's level of detail is already a setting: carlod's PS3_WORLD_DETAIL scales lodEnv too.
//
// [far] PS3_SHADOW_FAR_RATE=N (2..4; 1 = off, the default), overhaul job `shadow` (wip_v0102\overhaul\shadow\DESIGN.md
//   section 2): the layer around the camera is drawn every run, each farther layer on every Nth run only (the layers
//   take turns). PassShadowBase slot 2 draws the layers count-1 down to 0 into bands of one depth map; per layer it
//   first calls the shadow object's viewport getter (obj r3, layer r4, &x r5, &y r6, &w r7, &h r8; 1.00 0x00966534,
//   2.11 0x008E1A7C: one caller in every release, tools\getter.py), then sets that layer's viewport, clears its band
//   when this+0x18 is set (glClear(DEPTH) per layer, after the viewport: 1.00 0x00938EA8, 2.11 0x008B92D4), loads its
//   projection (data + 0x10 + k*0x100), light view (+0x90) and receiver matrix (+0x50), and walks the caster list
//   (head this+4; 2.11 0x008A29B8). The renderer clears only the scissored band (rsx_live_draw.c [shadow]
//   LD_CLEAR_RECT, Vulkan eng_clear_rect), so a band neither cleared nor drawn keeps its last picture. A layer whose
//   turn it is not: its 0x100-byte block gets back the values its band was drawn with (the receivers then load the
//   matching matrices for the whole frame), its clear is off (this+0x18 = 0) and its caster list is empty (this+4 = 0)
//   for that layer only; both are put back at the next layer, and after the pass. The getter is a direct call, so
//   src/native/ppu_natives.txt wraps it at build time (wrap:shadow_layer, pinned by the game's code on all five
//   releases); without that line in the build the setting is ignored. Never seen in a race when written.
// [track] The scenery's shadows on the track (JohnnyGusta, 18 Dec 2026: with PS3_SHADOW_RATE or PS3_SHADOW_FAR_RATE above
//   1 the track flickered between two kinds of shadows). Why [V for the code, all five executables; Europe 2.11
//   addresses]: the scene's pass list (Scene::render 0x008A1B78 walks it: entries at scene + 0x18, 0x14 bytes each =
//   {pass, its count, category, type, 2 flags}, count at scene + 0x298) holds TWO shadow passes for the ONE depth map:
//   PassShadow (category 0x80) clears the map and draws the casters of level 0 (this + 0x1C), then the track is drawn
//   (category 8), then PassShadowLV (category 0x100; this + 0x18 = 0: no clear, + 0x1C = 1) adds the casters of level 1,
//   then the cars are drawn (category 0x10). The level is a filter on each model's shapes (0x008CC6D8, 0x008C949C). So the
//   game's track gets level 0 only: the scenery that is level 1 (trees, fences: INFERRED from his pictures) shadows the
//   cars, not the road, whose own shadows are baked in. On a frame with PassShadow left out the track met the map of
//   the last frame's END, with both levels in it. The far layers [far] keeps have both in them too.
//   Now, where the pass is left out at times (either rate above 1, automatic detail's too), PassShadowLV's entry stands
//   right behind PassShadow's in the list (the scene's own loop then draws it there, with its category, type and target),
//   and it is left out together with PassShadow (and draws nothing into a layer [far] keeps): the track meets level 0 + 1
//   on every frame. The map after both passes is the same as before, so nothing changes for the cars; one draw less for
//   the scenery on the frames left out, none more. The game's own look on the frames left out would need a second map
//   with level 0 only.
//   PS3_TRACK_SHADOWS=1 (0 = the game's order; not set: 1 with Ultra shadows, else 0): the same order at any rate, as a look of its own. The entry
//   goes back to its place when nothing asks for it any more. The list is filled when the scene is built, and only its
//   own loops read it. The entry and its index are the loop's r31 and r30 in all five executables; anything that does
//   not fit leaves the list alone (one log line). Test: wip_v0102\shad1219\test. Never seen in a race when written.
// [layers] GT5_SHADOW_PROBE=1: once a second during runs with layers, per layer the time from its getter call to the
//   next one (its clear, matrices and casters), the cars' shadow calls in it and their time (gt5_carlod.cpp), and the
//   rest of the pass (its fits before the loop, its end after it): the scenery's share = layer time - cars' time.
// [grid] PS3_SHADOW_STEADY (on; 0 = the game's fit): the layers of the shadow map stay on a grid fixed to the world instead of turning
//   and moving with the camera, so that the edges of standing shadows no longer crawl. gt5_shadowgrid.h has the why, the price and the
//   arithmetic. The game fits all layers in one call (obj r3; 1.00 0x009669F8, Asia 2.01 0x00ADCCA0, 2.11 0x008E540C, 2.17 0x008E7550)
//   and right behind it works out the sizes and places between them from the receivers' matrices (1.00 0x00966580, 2.11 0x008E1AF8), so
//   the layers are changed at the end of that call (ppu_natives.txt hook:shadow_fit). A layer's block: +0x10 the casters' projection, +0x50
//   the receivers' matrix, +0x90 the light's view, +0xEC / +0xF0 its texels. The camera's view is the matrix stack's stored copy ([space] G +
//   0xC00). Whether the matrices start from the world or from the camera isn't known for 2.xx: the header finds out while the camera turns.
//   Only with High and Ultra shadows. Price: a layer's square is larger than the game's rectangle, so more casters lie in it.
//   Tests: PS3_AB_PERIOD=<s> PS3_AB_WHAT=farrate alternates the far rate (the setting, or 2) and every layer each run
//   inside one race ("[ab] on|off" lines).
//
// Settings: PS3_SHADOW_RATE (1..8), PS3_ENVMAP_RATE (1..8, where the wrap line applies): at most 60/N runs a second;
// PS3_SHADOW_CASCADES=0: sun shadows off; PS3_TRACK_SHADOWS=1: [track]. They are read again when they change (the
// settings' callbacks, and the shadow wrapper looks at the settings' change counter once a frame: the runtime keeps only
// so many callbacks).
// GT5_ENVSHADOW_PROBE=1: a line a second with the pass counts, the context's cascade count and its pass type; with
// PS3_SHADOW_RATE above 1 also what a frame without the pass found and put back ([ctx], [steady]).

#include <atomic>
#include <chrono>
#include <math.h>
#include <mutex>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gt5_shadowgrid.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" PPU_THREAD_LOCAL ppu_context* g_active_ctx;
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" size_t gt5_setting_str(const char* key, char* out, size_t n);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" int rsx_auto_shadows(void);              // libs/video/rsx_frame_rate.h: 0 Standard, 1 High, 2 Ultra
extern "C" unsigned rsx_auto_quality_serial(void);
extern "C" volatile unsigned g_gt5_settings_gen;   // counts every change of a setting (one load to test)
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
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" int ps3_ab_on(const char* what);   // PS3_AB_PERIOD / PS3_AB_WHAT (sys_ppu_thread.c): -1 = not listed
extern "C" uint32_t cellGcm_flip_present_count(void);   // cellGcmSys.c: frames put on the display (any renderer)
extern "C" unsigned gt5_highfps_serial(void);           // gt5_highfps.cpp: this picture's number above 60 a second, else 0

namespace {

const uint32_t kImageLo = 0x00010000;
const uint32_t kImageHi = 0x02000000;

uint32_t rd32(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
void wr32(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
void wr64(uint32_t ea, uint64_t v) { wr32(ea, (uint32_t)(v >> 32)); wr32(ea + 4, (uint32_t)v); }
uint8_t rd8(uint32_t ea) { return vm_base[ea]; }
void wr8(uint32_t ea, uint8_t v) { vm_base[ea] = v; }
int32_t s16(uint32_t w) { return (int16_t)(w & 0xFFFF); }
bool in_image(uint32_t ea) { return ea >= kImageLo && ea < kImageHi && !(ea & 3); }
bool data_ptr(uint32_t ea) { return ea >= kImageLo && ea < 0x40000000u && !(ea & 3); }
// A guest object pointer worth reading through: the game's heap is at 0x60000000.. in this port (runtime vm.h), so
// data_ptr's bound would turn the render context away (it did in v0.1.215's probe line); as gt5_carlod.cpp.
bool heap_ptr(uint32_t ea) { return ea >= 0x00010000u && ea < 0xF0000000u && !(ea & 3); }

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

// As gt5_carlod.cpp's find_vtables.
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

uint32_t branch_target(uint32_t ea, uint32_t w)
{
    int32_t off = (int32_t)(w & 0x03FFFFFCu);
    if (off & 0x02000000) off -= 0x04000000;
    return ea + off;
}

// The target of "bl" at ea (0 if not one), through a TOC-switching stub.
uint32_t call_target(uint32_t ea)
{
    const uint32_t w = rd32(ea);
    if ((w & 0xFC000003u) != 0x48000001u) return 0;
    uint32_t t = branch_target(ea, w);
    if (in_image(t) && rd32(t) == 0xF8410028u && (rd32(t + 4) >> 16) == 0x3C42u &&
        (rd32(t + 12) & 0xFC000003u) == 0x48000000u)
        t = branch_target(t + 12, rd32(t + 12));
    return t;
}

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t f = 0; f < function_table_count; f++)
        if (function_table[f].addr == code) return function_table[f].func;
    return nullptr;
}

void drain(ppu_context* ctx)
{
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

double now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// At most 60/rate runs a second (0.8 of the interval, so a 30 fps game at rate 2 still runs every 2nd frame).
bool due(double* last, int rate)
{
    if (rate <= 1) return true;
    const double t = now_s();
    if (t - *last >= 0.8 * rate / 60.0) { *last = t; return true; }
    return false;
}

// ---- found at load ---------------------------------------------------------------------------------------------
uint32_t s_shadow_opd;                 // PassShadow slot 2 descriptor, 0 = not found
uint32_t s_shadow_code;
void (*s_shadow_fn)(ppu_context*);
uint32_t s_env_code;                   // DynamicEnvMapRender slot 0 (0x00934D50), 0 = not found
bool s_env_pinned;                     // src/native/ppu_natives.txt has a wrap line for this executable's function
// [steady] / [off]
uint32_t s_tex_set;                    // the game's setter of the shadow-map sampler (0x00959EBC), 0 = not found
void (*s_tex_set_fn)(ppu_context*);
uint32_t s_tex_toc;                    // PassShadowBase's TOC (the setter is a plain bl from there)
uint32_t s_tex_state;                  // the render state it is called on (0x01939F30)
uint32_t s_tex_slot;                   // the sampler's word in it (+0xB10)
uint32_t s_tex_none;                   // the game's "no shadow map" texture (what 0x00CC853C returns), 0 = not known
// [track] PassShadowLV has PassShadowBase's own slot 2, through one descriptor that no direct call uses (PassShadow calls
// the base's code itself), so wrapping it reaches PassShadowLV only.
uint32_t s_lv_vt;                      // what a PassShadowLV object's first word holds, 0 = not found
uint32_t s_lv_opd;                     // that descriptor
void (*s_lv_fn)(ppu_context*);

// ---- settings and state ----------------------------------------------------------------------------------------
volatile int s_shadow_rate = 1, s_env_rate = 1;
std::atomic<int> s_gov_rate{1};        // [gov] automatic detail's least redraw interval (gt5_governor.cpp), 1 = none
volatile bool s_shadow_off;            // [off] PS3_SHADOW_CASCADES=0 and the setter is found
bool s_skip_test;                      // GT5_SHADOW_SKIP=1
bool s_shadow_wrapped;
bool s_probe;
volatile bool s_track;                 // [track] PS3_TRACK_SHADOWS=1 and the scenery's pass is found
volatile bool s_gov_set;               // [track][gov] automatic detail or lighter heavy tracks is set
double s_env_last;
long s_n_shadow_run, s_n_shadow_skip, s_n_env_run, s_n_env_skip, s_n_shadow_kept, s_n_shadow_off;
unsigned s_gen_seen;                   // g_gt5_settings_gen when the settings were last read

// [ctx] The context words a run may leave changed: impl+0x18 (the shadow object) to +0x4F (fade values). Not +0x60
// (the cascade whose matrix is loaded): the view's reset leaves -1 there, so the first object loads its own.
const uint32_t kCtxLo = 0x18, kCtxHi = 0x50;
const int kCtxWords = (int)((kCtxHi - kCtxLo) / 4);
const uint32_t kCtxShadowObj = 0x18;   // the shadow object: this + 0x20 on 1.00 and 2.11 (checked: inside the pass)
long s_n_ctx_put, s_n_ctx_was0, s_n_tex_differs;   // [probe] frames without the pass: context put back / its shadow
                                                   // object was 0 / the sampler held another texture than kept
bool s_ctx_bad_said;

// [space] GT5_ENVSHADOW_PROBE=1 only: does the sun's light view follow the camera? About once a second at a run
// (20 lines a session): the shadow object's cascade-0 light view (data + 0x90; data = *(object + D), D from the
// game's getter "slwi r4,r4,8; lwz r0,D(r3); addi r4,r4,0x90; add r4,r4,r0; clrldi r3,r4,32; blr": 0 on 2.11,
// 0x7F5C on 1.00) and the camera's (the matrix stack's MODELVIEW top G+0x11C8 and stored view G+0xC00; G from the
// MatrixMode called after "li r3,0x1701" in PassShadowBase). Rows that turn when the camera turns: the light view
// maps from the camera's space (the shadows would slide with the camera between redraws); rows that stay put while
// the camera turns: from the world's.
uint32_t s_obj_data_off = ~0u;         // D, ~0u = not found
uint32_t s_gl;                         // G (0x01938E00 on 2.11, 0x01A39500 on 1.00), 0 = not found

// [steady] Each PassShadow object (r3) on its own clock, with the texture its last run left in the sampler and the
// context words it changed ([ctx]).
struct ShadowRun {
    uint32_t pass;
    uint32_t tex;
    bool have_tex;
    bool have_ctx;
    uint32_t ctx_mask;              // bit k: word kCtxLo + 4k was changed by the last run
    uint32_t ctx_val[kCtxWords];    // its value after that run
    double last, seen;
};
const int kRuns = 8;
ShadowRun s_runs[kRuns];
int s_n_runs;

ShadowRun* run_of(uint32_t pass, double t)
{
    ShadowRun* r = nullptr;
    for (int i = 0; i < s_n_runs && !r; i++)
        if (s_runs[i].pass == pass) r = &s_runs[i];
    if (r && t - r->seen > 0.5) {   // not seen for half a second (another race, perhaps): runs at once, nothing kept
        r->have_tex = false;
        r->have_ctx = false;
        r->last = 0.0;
    }
    if (!r) {
        if (s_n_runs < kRuns) {
            r = &s_runs[s_n_runs++];
        } else {                     // the one seen longest ago gives up its place
            r = &s_runs[0];
            for (int i = 1; i < kRuns; i++)
                if (s_runs[i].seen < r->seen) r = &s_runs[i];
        }
        *r = ShadowRun{};
        r->pass = pass;
    }
    r->seen = t;
    return r;
}

// [ctx] The context's data (its first word), 0 when it does not look like one.
uint32_t ctx_impl(const ppu_context* ctx)
{
    const uint32_t c = (uint32_t)ctx->gpr[4];
    const uint32_t impl = heap_ptr(c) ? rd32(c) : 0;
    return heap_ptr(impl) ? impl : 0;
}

void ctx_read(uint32_t impl, uint32_t* out)
{
    for (int k = 0; k < kCtxWords; k++) out[k] = rd32(impl + kCtxLo + 4u * (uint32_t)k);
}

// After a real run: the words it changed and their values. The shadow object must lie in the pass object (it is
// this + 0x20 in the releases looked at); otherwise nothing is kept and the frames without the pass are as before.
void ctx_note(ShadowRun* r, uint32_t impl, const uint32_t* before)
{
    uint32_t after[kCtxWords];
    ctx_read(impl, after);
    uint32_t mask = 0;
    for (int k = 0; k < kCtxWords; k++)
        if (after[k] != before[k]) mask |= 1u << k;
    const uint32_t obj = after[(kCtxShadowObj - kCtxLo) / 4];
    if (obj && (obj < r->pass || obj >= r->pass + 0x1000)) {
        if (!s_ctx_bad_said) {
            s_ctx_bad_said = true;
            fprintf(stderr, "[envshadow] the render context's shadow object 0x%08X is not part of the pass 0x%08X: the"
                            " context is not put back between redraws\n", obj, r->pass);
        }
        r->have_ctx = false;
        return;
    }
    memcpy(r->ctx_val, after, sizeof after);
    r->ctx_mask = mask;
    r->have_ctx = true;
}

// A frame without the pass: the context as the last run left it (the words it changed).
void ctx_put_back(const ShadowRun* r, uint32_t impl)
{
    if (!rd32(impl + kCtxShadowObj)) s_n_ctx_was0++;
    for (int k = 0; k < kCtxWords; k++)
        if (r->ctx_mask & (1u << k)) wr32(impl + kCtxLo + 4u * (uint32_t)k, r->ctx_val[k]);
    s_n_ctx_put++;
}

// The game's setter of the shadow-map sampler, called from here on the render thread (a copy of the caller's
// registers with a frame of its own below the caller's, as gt5_modfiles.cpp's call()).
void set_shadow_tex(const ppu_context* from, uint32_t tex)
{
    ppu_context c = *from;
    c.gpr[1] = (from->gpr[1] - 0x400) & ~0xFull;
    wr64((uint32_t)c.gpr[1], from->gpr[1]);   // the back chain
    c.gpr[2] = s_tex_toc;
    c.gpr[3] = s_tex_state;
    c.gpr[4] = tex;
    c.lr = 0;
    c.cia = s_tex_set;
    ppu_context* saved = g_active_ctx;
    g_active_ctx = &c;
    s_tex_set_fn(&c);
    drain(&c);
    g_active_ctx = saved;
}

void envshadow_refresh();

float rdf(uint32_t ea)
{
    const uint32_t w = rd32(ea);
    float f;
    memcpy(&f, &w, 4);
    return f;
}

// [space] Words 0-11 of a matrix (the rotation part in either order, and one of its translations).
void fmt12(char* out, size_t n, uint32_t ea)
{
    if (!heap_ptr(ea)) {
        snprintf(out, n, "-");
        return;
    }
    snprintf(out, n, "%.3f %.3f %.3f %.3f / %.3f %.3f %.3f %.3f / %.3f %.3f %.3f %.3f", rdf(ea), rdf(ea + 4),
             rdf(ea + 8), rdf(ea + 12), rdf(ea + 16), rdf(ea + 20), rdf(ea + 24), rdf(ea + 28), rdf(ea + 32),
             rdf(ea + 36), rdf(ea + 40), rdf(ea + 44));
}

void probe_space_line(uint32_t impl)
{
    static int n;
    static double s_next;
    // Only with cascades (a race; the menus' scenes have none and their shadow object's matrices are not set, as
    // seen on 1.00's car screen), every 3 seconds: 30 lines = 90 s of a race.
    if (n >= 30 || s_obj_data_off == ~0u || !impl || (int)rd32(impl + 0x28) <= 1) return;
    const double t = now_s();
    if (t < s_next) return;
    const uint32_t obj = rd32(impl + kCtxShadowObj);
    const uint32_t data = heap_ptr(obj) ? rd32(obj + s_obj_data_off) : 0;
    if (!heap_ptr(data)) return;
    s_next = t + 3.0;
    n++;
    char lv[200], mv[200], vw[200];
    fmt12(lv, sizeof lv, data + 0x90);
    fmt12(mv, sizeof mv, s_gl ? rd32(s_gl + 0x11C8) : 0);
    fmt12(vw, sizeof vw, s_gl ? s_gl + 0xC00 : 0);
    fprintf(stderr, "[envshadow-probe] space %d: light view %s | camera modelview %s | camera view %s | context +0x74"
                    " %.3f %.3f %.3f\n", n, lv, mv, vw, rdf(impl + 0x74), rdf(impl + 0x78), rdf(impl + 0x7C));
}

// ---- [track]: the scenery's shadow pass in the scene's pass list --------------------------------------------------
const uint32_t kListAt = 0x18, kEntrySize = 0x14, kListCount = 0x298;   // in the scene's data
const uint32_t kListMax = 32;          // (0x298 - 0x18) / 0x14
struct Moved {                         // a scene whose list was changed: where the pass was
    uint32_t scene, count, at, from;
};
Moved s_moved[kRuns];
int s_n_moved;                         // how many places were ever used; the oldest is used again
uint32_t s_gov_scene;                  // [gov] the scene automatic detail has held the shadows down in: keeps the order
                                       // until the next one, so the track's look does not come and go with its steps
struct LvNext {                        // what PassShadow's call says about the PassShadowLV call right behind it
    uint32_t pass;                     // its object, 0 = nothing to say
    bool skip;                         // leave it out
    unsigned kept;                     // bit k: draw nothing into layer k ([far] kept it, with both levels in it)
};
LvNext s_lv_next;
uint32_t s_lv_run;                     // the PassShadowLV call in progress, when it has kept layers
unsigned s_lv_kept;
bool s_lv_held;                        // its caster list is empty for the layer being drawn
uint32_t s_lv_list;
long s_n_lv_skip;

// The scene whose loop is calling PassShadow::render(pass), 0 when it does not look like it. i = PassShadow's index, n =
// the number of passes.
uint32_t scene_of(const ppu_context* ctx, uint32_t pass, uint32_t* i, uint32_t* n)
{
    const uint32_t entry = (uint32_t)ctx->gpr[31], k = (uint32_t)ctx->gpr[30];
    if (k >= kListMax || !heap_ptr(entry) || rd32(entry) != pass) return 0;
    const uint32_t scene = entry - kListAt - k * kEntrySize;
    if (!heap_ptr(scene)) return 0;
    const uint32_t count = rd32(scene + kListCount);
    if (count > kListMax || k >= count) return 0;
    *i = k;
    *n = count;
    return scene;
}

void list_move(uint32_t scene, uint32_t from, uint32_t to)
{
    unsigned char* const a = vm_base + scene + kListAt;
    unsigned char e[kEntrySize];
    memcpy(e, a + from * kEntrySize, kEntrySize);
    if (from > to) memmove(a + (to + 1) * kEntrySize, a + to * kEntrySize, (from - to) * kEntrySize);
    else memmove(a + from * kEntrySize, a + (from + 1) * kEntrySize, (to - from) * kEntrySize);
    memcpy(a + to * kEntrySize, e, kEntrySize);
}

// On the render thread, while the scene's loop stands at PassShadow (index i): it reads the entries behind i afresh for
// each pass. early: PassShadowLV right behind PassShadow; else back where the game has it. Returns PassShadowLV's object
// when its call comes next, else 0.
uint32_t track_order(const ppu_context* ctx, bool early, bool gov)
{
    static int lines;
    uint32_t i = 0, n = 0, lv = 0, obj = 0;
    const uint32_t scene = scene_of(ctx, (uint32_t)ctx->gpr[3], &i, &n);
    for (uint32_t k = i + 1; scene && k < n && !lv; k++) {
        const uint32_t p = rd32(scene + kListAt + k * kEntrySize);
        if (heap_ptr(p) && rd32(p) == s_lv_vt) { lv = k; obj = p; }
    }
    if (gov) s_gov_scene = scene;
    else if (!s_gov_set) s_gov_scene = 0;
    if (scene && scene == s_gov_scene) early = true;
    if (!lv) {
        static bool said;
        if (early && !said) {
            said = true;
            fprintf(stderr, "[envshadow] track shadows: the scenery's shadow pass isn't in the scene's list as expected"
                            " (scene 0x%08X, %u passes): left as it is (PS3_TRACK_SHADOWS ignored)\n", scene, n);
        }
        return 0;
    }
    Moved* m = nullptr;
    for (Moved& x : s_moved)
        if (x.scene == scene) m = &x;
    if (early && lv != i + 1) {
        if (!m) m = &s_moved[s_n_moved++ % kRuns];
        *m = Moved{scene, n, i + 1, lv};
        list_move(scene, lv, i + 1);
        if (lines < 20) {
            lines++;
            fprintf(stderr, "[envshadow] track shadows: the scenery's shadow pass comes before the track now (scene 0x%08X,"
                            " place %u -> %u of %u): the track shows the scenery's shadows on every frame (%s)\n", scene,
                    lv, i + 1, n, s_track ? "as chosen, or with Ultra shadows" : "the shadow map is not redrawn every frame");
        }
    } else if (!early && lv == i + 1 && m && m->count == n && m->at == lv && m->from < n) {
        list_move(scene, lv, m->from);
        if (lines < 20) {
            lines++;
            fprintf(stderr, "[envshadow] track shadows: as in the game again (scene 0x%08X, place %u -> %u)\n", scene, lv,
                    m->from);
        }
        *m = Moved{};
        return 0;
    }
    return early ? obj : 0;
}

void lv_release()
{
    if (s_lv_held && rd32(s_lv_run + 4) == 0) wr32(s_lv_run + 4, s_lv_list);
    s_lv_held = false;
}

// PassShadowLV's layer k starts (PassShadowBase's loop is the same code for both passes).
void lv_layer_begin(int k)
{
    lv_release();
    if (k < 0 || k >= 32 || !(s_lv_kept & (1u << k))) return;
    s_lv_list = rd32(s_lv_run + 4);
    wr32(s_lv_run + 4, 0);
    s_lv_held = true;
}

// PassShadowLV::render(this r3, context r4) = PassShadowBase slot 2 through its descriptor.
void lv_render(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    const LvNext next = s_lv_next;
    s_lv_next = LvNext{};
    if (self && self == next.pass) {
        if (next.skip) { s_n_lv_skip++; return; }   // the map still holds its casters from the last run
        if (next.kept) {
            s_lv_run = self;
            s_lv_kept = next.kept;
        }
    }
    s_lv_fn(ctx);
    drain(ctx);
    if (s_lv_run) {
        lv_release();
        s_lv_run = 0;
        s_lv_kept = 0;
    }
}

// The two shadow passes' descriptors pointed at shadow_render and lv_render (one aligned word each). Once repointed they
// stay: with nothing to do the wrappers only call the game's passes.
void wrap_passes()
{
    if (s_shadow_wrapped) return;
    if (s_lv_opd) wr32(s_lv_opd, s_lv_opd);
    wr32(s_shadow_opd, s_shadow_opd);
    s_shadow_wrapped = true;
}

void probe_line(ppu_context* ctx)
{
    static double s_next;
    const double t = now_s();
    if (t < s_next) return;
    s_next = t + 1.0;
    // The context (r4): *(ctx) + 0x28 = the cascade count (0x00322E60). (+0x74 is not a pass type: on 2.11 it is
    // the light direction the shadow update is handed, 0x008A31BC; printed by the [space] lines.)
    const uint32_t c = (uint32_t)ctx->gpr[4];
    const uint32_t impl = heap_ptr(c) ? rd32(c) : 0;
    fprintf(stderr, "[envshadow-probe] shadow passes run %ld, left out %ld (map put back %ld), off %ld | env cubes run"
                    " %ld, left out %ld | context cascades %d | between redraws: context put back %ld"
                    " (its shadow object was 0 in %ld), sampler held another texture %ld | pass objects %d | scenery's"
                    " pass left out %ld\n",
            s_n_shadow_run, s_n_shadow_skip, s_n_shadow_kept, s_n_shadow_off, s_n_env_run, s_n_env_skip,
            heap_ptr(impl) ? (int)rd32(impl + 0x28) : -1, s_n_ctx_put, s_n_ctx_was0, s_n_tex_differs, s_n_runs,
            s_n_lv_skip);
    s_n_lv_skip = 0;
    s_n_shadow_run = s_n_shadow_skip = s_n_env_run = s_n_env_skip = s_n_shadow_kept = s_n_shadow_off = 0;
    s_n_ctx_put = s_n_ctx_was0 = s_n_tex_differs = 0;
}

// [probe] The first runs and frames without the pass in detail (at most 12 lines of each kind in a session).
void probe_run_line(const ShadowRun* r, uint32_t impl, const uint32_t* before)
{
    static int n;
    if (n >= 12) return;
    n++;
    fprintf(stderr, "[envshadow-probe] run: pass 0x%08X context 0x%08X: shadow object 0x%08X -> 0x%08X, cascades %d ->"
                    " %d, words changed 0x%08X (+0x18 = bit 0), sampler now 0x%08X\n", r->pass, impl, before[0],
            rd32(impl + kCtxShadowObj), (int)before[(0x28 - kCtxLo) / 4], (int)rd32(impl + 0x28),
            r->have_ctx ? r->ctx_mask : 0xFFFFFFFFu, rd32(s_tex_state + s_tex_slot));
}

void probe_skip_line(const ShadowRun* r, uint32_t impl, uint32_t obj_before, int cascades_before, uint32_t tex_before)
{
    static int n;
    if (n >= 12) return;
    n++;
    fprintf(stderr, "[envshadow-probe] left out: pass 0x%08X context 0x%08X: shadow object was 0x%08X (now 0x%08X),"
                    " cascades %d (now %d); sampler was 0x%08X, kept 0x%08X\n", r->pass, impl, obj_before,
            impl ? rd32(impl + kCtxShadowObj) : 0, cascades_before, impl ? (int)rd32(impl + 0x28) : -1, tex_before,
            r->tex);
}

// ---- [grid] -----------------------------------------------------------------------------------------------------
unsigned s_fit_addr;                   // the fit's hook is in this build, 0 = not
int s_fit_how;
volatile bool s_steady;                // PS3_SHADOW_STEADY, and everything it needs is known here

// ---- [far] / [layers]: one run's layers -------------------------------------------------------------------------
// Found at load: the layer loop's viewport getter in PassShadowBase slot 2, and whether src/native/ppu_natives.txt's
// wrap:shadow_layer is built in at that address (then gt5_pre_shadow_layer runs at the start of each layer).
uint32_t s_layer_getter;               // 0 = not found
uint32_t s_layer_data_off = ~0u;       // its displacement D: data = *(obj + D) (0x7F5C on 1.00, 0 from 2.0 on)
bool s_layer_hook;                     // the wrap is in this build, at that getter
volatile int s_far_rate = 1;           // PS3_SHADOW_FAR_RATE (1 = off)
std::atomic<int> s_gov_far{1};         // [gov] automatic detail's far-layer rate, 1 = none
bool s_layer_probe;                    // GT5_SHADOW_PROBE=1
bool s_far_ab;                         // PS3_AB_WHAT lists "farrate": its "on" half far rate (2 if unset), "off" 1
const uint32_t kBlock = 0x100;         // one layer's block in the shadow object's data
const int kLayers = 8;
// The run in progress (the render thread only).
uint32_t s_run_this, s_run_impl;       // PassShadow's this (= PassShadowBase's this), its context data; 0 = no run
int s_run_far = 1;                     // this run's far-layer rate
unsigned s_run_n;                      // runs with layers so far (whose turn it is)
uint32_t s_run_flip, s_multi_until;    // [far] two runs in one displayed frame (several views): no layer is left out
unsigned s_run_serial;                 // [highfps] the picture of the last run (above 60 the display is a picture or two behind)
int s_run_layer = -1;                  // the layer being drawn (-1 = before the loop, or after it)
bool s_held;                           // a left-out layer's clear flag and caster list are changed
uint8_t s_held_clear;
uint32_t s_held_list;
struct Kept {                          // [far] what a layer's band was last drawn with
    uint32_t pass, data;
    int count;
    unsigned run;
    bool have;
    uint8_t block[kBlock];
};
Kept s_kept[kLayers];
long s_n_layer_drawn, s_n_layer_kept;
unsigned s_run_kept;                   // [track] bit k: this run kept layer k
// [layers] probe sums over a second.
uint64_t s_lp_t0;                      // the current layer's start (ns), 0 = none
uint64_t s_lp_run_t0;
uint64_t s_lp_layer_ns[kLayers], s_lp_car_ns[kLayers], s_lp_run_ns;
unsigned s_lp_car_n[kLayers], s_lp_kept[kLayers], s_lp_runs;
int s_lp_count;
double s_lp_last;

uint64_t now_ns()
{
    using namespace std::chrono;
    return (uint64_t)duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count();
}

// [far] The left-out layer's clear flag and caster list back (only where they still hold what was written).
void layer_release()
{
    if (!s_held) return;
    s_held = false;
    if (!s_run_this) return;
    if (rd8(s_run_this + 0x18) == 0) wr8(s_run_this + 0x18, s_held_clear);
    if (rd32(s_run_this + 4) == 0) wr32(s_run_this + 4, s_held_list);
}

// [layers] The current layer's time into its sums.
void layer_close(uint64_t t)
{
    if (s_lp_t0 && s_run_layer >= 0 && s_run_layer < kLayers) s_lp_layer_ns[s_run_layer] += t - s_lp_t0;
    s_lp_t0 = 0;
}

void layer_probe_line()
{
    static int lines;
    const double t = now_s();
    if (s_lp_last == 0.0) { s_lp_last = t; return; }
    if (t - s_lp_last < 1.0) return;
    const double span = t - s_lp_last;
    s_lp_last = t;
    char buf[640];
    buf[0] = 0;
    size_t n = 0;
    uint64_t in_layers = 0;
    const int cnt = s_lp_count > kLayers ? kLayers : s_lp_count;
    for (int k = cnt - 1; k >= 0 && n + 96 < sizeof buf; k--) {
        in_layers += s_lp_layer_ns[k];
        if (s_lp_runs)
            n += (size_t)snprintf(buf + n, sizeof buf - n, " | layer %d: %.2f ms, cars %.1f calls %.2f ms, kept %u", k,
                                  s_lp_layer_ns[k] / 1e6 / s_lp_runs, (double)s_lp_car_n[k] / s_lp_runs,
                                  s_lp_car_ns[k] / 1e6 / s_lp_runs, s_lp_kept[k]);
    }
    if (s_lp_runs && in_layers && lines < 120) {   // only seconds with layers drawn (a race), 120 lines a session
        lines++;
        fprintf(stderr, "[shadow-probe] %.1f runs a second, %.2f ms a run (fits, setup and end %.2f ms)%s | far rate %d,"
                        " clear flag %u, caster list 0x%08X | ab shadowrough %d farrate %d\n", s_lp_runs / span,
                s_lp_run_ns / 1e6 / s_lp_runs, (s_lp_run_ns > in_layers ? s_lp_run_ns - in_layers : 0) / 1e6 / s_lp_runs,
                buf, s_run_far, s_run_this ? (unsigned)rd8(s_run_this + 0x18) : 0u, s_run_this ? rd32(s_run_this + 4) : 0u,
                ps3_ab_on("shadowrough"), ps3_ab_on("farrate"));
    }
    memset(s_lp_layer_ns, 0, sizeof s_lp_layer_ns);
    memset(s_lp_car_ns, 0, sizeof s_lp_car_ns);
    memset(s_lp_car_n, 0, sizeof s_lp_car_n);
    memset(s_lp_kept, 0, sizeof s_lp_kept);
    s_lp_run_ns = 0;
    s_lp_runs = 0;
}

// A layer starts: the getter (obj, k) is about to run. Everything the layer reads after it is decided here.
void layer_begin(uint32_t obj, int k)
{
    const uint64_t t = s_layer_probe ? now_ns() : 0;
    if (s_layer_probe) layer_close(t);
    layer_release();
    s_run_layer = k;
    if (s_layer_probe) s_lp_t0 = t;
    if (k < 0 || k >= kLayers || s_layer_data_off == ~0u || !heap_ptr(obj)) return;
    const int count = s_run_impl ? (int)rd32(s_run_impl + 0x28) : 0;
    if (s_layer_probe && count > s_lp_count && count <= kLayers) s_lp_count = count;
    if (count < 2 || k >= count) return;
    const uint32_t data = rd32(obj + s_layer_data_off);
    if (!heap_ptr(data) || !heap_ptr(data + (uint32_t)k * kBlock + kBlock)) return;
    const uint32_t blk = data + (uint32_t)k * kBlock;
    Kept& kp = s_kept[k];
    const int far_n = s_run_far;
    // Left out: a far layer whose turn it is not, with a band drawn for this pass and this shadow object no more
    // than far-1 runs ago, and only one run a displayed frame (several views would share the bands).
    const bool turn = far_n <= 1 || k == 0 || ((s_run_n + (unsigned)k) % (unsigned)far_n) == 0;
    const bool one_view = (int32_t)(s_run_flip - s_multi_until) >= 0;
    // The band must be where it was (its viewport +0xE8..+0xF3: the same count of layers, the same map).
    const bool same_band = kp.have && kp.count == count && memcmp(kp.block + 0xE8, vm_base + blk + 0xE8, 12) == 0;
    if (!turn && one_view && same_band && kp.pass == s_run_this && kp.data == data && s_run_n - kp.run < (unsigned)far_n) {
        memcpy(vm_base + blk, kp.block, kBlock);          // the matrices the band was drawn with, for the whole frame
        s_held_clear = rd8(s_run_this + 0x18);
        s_held_list = rd32(s_run_this + 4);
        wr8(s_run_this + 0x18, 0);                        // its band is not cleared ...
        wr32(s_run_this + 4, 0);                          // ... and no caster is drawn into it
        s_held = true;
        s_run_kept |= 1u << k;
        s_n_layer_kept++;
        if (s_layer_probe) s_lp_kept[k]++;
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[envshadow] far shadow layers: layer %d of %d kept from run %u (pass 0x%08X, shadow data"
                            " 0x%08X; clear flag was %u, caster list 0x%08X)\n", k, count, kp.run, s_run_this, data,
                    (unsigned)s_held_clear, s_held_list);
        }
        return;
    }
    memcpy(kp.block, vm_base + blk, kBlock);              // drawn now: what its band is drawn with
    kp.pass = s_run_this;
    kp.data = data;
    kp.count = count;
    kp.run = s_run_n;
    kp.have = true;
    s_n_layer_drawn++;
}

// Around a real run of the pass.
void layers_run_start(ppu_context* ctx)
{
    int far_n = s_far_rate;
    const int gfar = s_gov_far.load(std::memory_order_relaxed);
    if (gfar > far_n) far_n = gfar;
    if (s_far_ab) {                    // tests: both halves inside one race
        const int ab = ps3_ab_on("farrate");
        far_n = ab > 0 ? (far_n > 1 ? far_n : 2) : (ab == 0 ? 1 : far_n);
    }
    if (!s_layer_hook) far_n = 1;
    const uint32_t flip = cellGcm_flip_present_count();
    const unsigned serial = gt5_highfps_serial();
    const bool same_picture = serial || s_run_serial ? serial == s_run_serial : flip == s_run_flip;
    s_run_serial = serial;
    if (s_run_n && same_picture) {   // a second run in the same displayed frame
        if ((int32_t)(s_run_flip - s_multi_until) >= 0 && far_n > 1) {
            static bool said;
            if (!said) {
                said = true;
                fprintf(stderr, "[envshadow] far shadow layers: two shadow runs in one frame (a second view): every"
                                " layer drawn while that lasts\n");
            }
        }
        s_multi_until = flip + 120;
    }
    s_run_flip = flip;
    s_run_far = far_n;
    s_run_this = (uint32_t)ctx->gpr[3];
    s_run_impl = ctx_impl(ctx);
    s_run_layer = -1;
    s_run_kept = 0;
    s_held = false;
    s_run_n++;
    if (s_layer_probe) s_lp_run_t0 = now_ns();
}

void layers_run_end()
{
    if (s_layer_probe) {
        const uint64_t t = now_ns();
        layer_close(t);
        if (s_lp_run_t0) { s_lp_run_ns += t - s_lp_run_t0; s_lp_runs++; }
        s_lp_run_t0 = 0;
    }
    layer_release();
    if (s_layer_probe) layer_probe_line();   // before s_run_this goes: the line shows the pass's own flag and list
    s_run_this = 0;
    s_run_impl = 0;
    s_run_layer = -1;
}

// PassShadow::render(this r3, context r4). Left out: return (it returns nothing; its own early return when the
// context has no scene, 0x0093925C -> 0x00939AD8, does the same), after the sampler is set as the pass would.
void shadow_render(ppu_context* ctx)
{
    const unsigned gen = g_gt5_settings_gen + rsx_auto_quality_serial();
    if (gen != s_gen_seen) {          // a setting changed (its callback may not have reached this file), or what goes by the PC
        s_gen_seen = gen;
        envshadow_refresh();
    }
    if (s_probe) probe_line(ctx);
    s_lv_next = LvNext{};
    if (s_skip_test) { s_n_shadow_skip++; return; }
    if (s_shadow_off) {               // [off] as the game's own PassShadow with its shadow object disabled
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[envshadow] sun shadows off: the shadow pass is left out and the game's \"no shadow map\""
                            " texture 0x%08X is set (PS3_SHADOW_CASCADES=0)\n", s_tex_none);
        }
        s_n_shadow_off++;
        set_shadow_tex(ctx, s_tex_none);
        return;
    }
    int rate = s_shadow_rate;         // the menu can change it on another thread
    const int grate = s_gov_rate.load(std::memory_order_relaxed);   // [gov] the longer interval of the two
    if (grate > rate) rate = grate;
    uint32_t lv = 0;                  // [track] PassShadowLV's object, when its call comes right after this one
    if (s_lv_fn) {
        const bool gov = grate > 1 || (s_layer_hook && s_gov_far.load(std::memory_order_relaxed) > 1);
        lv = track_order(ctx, s_track || rate > 1 || s_far_rate > 1 || (s_far_ab && s_layer_hook) || gov, gov);
    }
    const double t = rate > 1 ? now_s() : 0.0;
    ShadowRun* r = rate > 1 ? run_of((uint32_t)ctx->gpr[3], t) : nullptr;
    const uint32_t impl = r ? ctx_impl(ctx) : 0;  // [ctx] read before the call: r4 does not survive it
    if (r && t - r->last < 0.8 * rate / 60.0) {   // [steady] left out: the last run's map stays bound
        s_n_shadow_skip++;
        const uint32_t obj_before = impl ? rd32(impl + kCtxShadowObj) : 0;
        const int casc_before = impl ? (int)rd32(impl + 0x28) : -1;
        const uint32_t tex_before = rd32(s_tex_state + s_tex_slot);
        if (r->have_ctx && impl) {                // [ctx] before the sampler, as the pass's own order
            // Said once, at the 30th such frame after runs that left a shadow object there (past a race's first runs,
            // not the menus' scenes, whose shadow object is off): what the context held before the put-back says
            // whether the view's reset took the pass's values away (0 = it did; then bit 0 of the words is set).
            static int n_said;
            if (r->ctx_val[(kCtxShadowObj - kCtxLo) / 4] && n_said < 30 && ++n_said == 30)
                fprintf(stderr, "[envshadow] sun shadows between redraws: the render context gets the last run's shadow"
                                " values back each frame (words 0x%08X; shadow object 0x%08X, found 0x%08X there,"
                                " cascades %d); the shadow map 0x%08X, found 0x%08X\n", r->ctx_mask,
                        r->ctx_val[(kCtxShadowObj - kCtxLo) / 4], obj_before, casc_before, r->tex, tex_before);
            ctx_put_back(r, impl);
        }
        if (r->have_tex) {
            if (tex_before != r->tex) s_n_tex_differs++;
            s_n_shadow_kept++;
            set_shadow_tex(ctx, r->tex);
        }
        if (s_probe) probe_skip_line(r, impl, obj_before, casc_before, tex_before);
        if (lv) s_lv_next = LvNext{lv, true, 0};  // [track] the map has its casters too
        return;
    }
    if (r) r->last = t;
    s_n_shadow_run++;
    uint32_t before[kCtxWords];
    if (impl) ctx_read(impl, before);
    layers_run_start(ctx);            // [far] [layers] (reads r3 / r4: before the call)
    s_shadow_fn(ctx);
    drain(ctx);
    layers_run_end();
    if (lv && s_run_kept) s_lv_next = LvNext{lv, false, s_run_kept};   // [track][far]
    if (r) {
        r->tex = rd32(s_tex_state + s_tex_slot);   // what the pass's end (or its own early return) left there
        r->have_tex = true;
        if (impl) {
            ctx_note(r, impl, before);
            if (s_probe) {
                probe_run_line(r, impl, before);
                probe_space_line(impl);
            }
        } else {
            r->have_ctx = false;
        }
    }
}

// ---- finding ---------------------------------------------------------------------------------------------------

// [steady] In PassShadowBase slot 2 (code, its TOC): a call of the sampler's setter T (one of T's first 4 words is
// stw r4,D(r3), D 0x800..0xFFF) after an mr r3,rX, rX the render state (lwz rX,d(r2), or addi rX,rY,lo after a
// lis rY,hi); within 8 words before it, a call of the getter of the "no shadow map" texture (lwz r3,d(r2); blr or
// lis r3,hi; addi r3,r3,lo; blr). At least 2 calls of T in the function (its start and its end).
bool find_shadow_tex(uint32_t code, uint32_t toc)
{
    uint32_t end = code + 0x800;
    for (uint32_t ea = code + 0x100; ea < code + 0x800; ea += 4)
        if (rd32(ea) == 0x4E800020u) { end = ea; break; }   // blr
    uint32_t t_fn = 0, slot = 0, state = 0, none = 0;
    for (uint32_t ea = code + 16; ea < end && !t_fn; ea += 4) {
        const uint32_t t = call_target(ea);
        if (!t || !in_image(t)) continue;
        uint32_t d = 0;
        for (uint32_t k = 0; k < 4 && !d; k++) {
            const uint32_t w = rd32(t + 4 * k);
            if ((w >> 16) == 0x9083u && (w & 0xFFFF) >= 0x800 && (w & 0xFFFF) < 0x1000) d = w & 0xFFFF;
        }
        if (!d) continue;
        uint32_t rx = 32, mr_at = 0;
        for (uint32_t k = 1; k <= 3 && rx == 32; k++) {
            const uint32_t w = rd32(ea - 4 * k);                     // mr r3,rX
            if ((w & 0xFC0007FFu) == 0x7C000378u && ((w >> 21) & 31) == ((w >> 11) & 31) && ((w >> 16) & 31) == 3) {
                rx = (w >> 21) & 31;
                mr_at = ea - 4 * k;
            }
        }
        if (rx == 32) continue;
        uint32_t ss = 0;
        const uint32_t lo = ea - 0x100 > code ? ea - 0x100 : code;
        for (uint32_t a = mr_at - 4; a > lo && !ss; a -= 4) {
            const uint32_t w = rd32(a);
            if (((w >> 21) & 31) != rx) continue;
            if ((w >> 26) == 32 && ((w >> 16) & 31) == 2) {            // lwz rX,d(r2)
                ss = rd32(toc + s16(w));
                break;
            }
            if ((w >> 26) == 14 && ((w >> 16) & 31)) {                  // addi rX,rY,lo
                const uint32_t ry = (w >> 16) & 31;
                for (uint32_t b = a - 4; b > a - 0x40 && b > code; b -= 4) {
                    const uint32_t v = rd32(b);
                    if ((v >> 26) == 15 && ((v >> 21) & 31) == ry && ((v >> 16) & 31) == 0) {   // lis rY,hi
                        ss = ((v & 0xFFFF) << 16) + (uint32_t)s16(w);
                        break;
                    }
                }
                break;
            }
        }
        if (!ss || !data_ptr(ss)) continue;
        for (uint32_t k = 1; k <= 8; k++) {
            const uint32_t g = call_target(ea - 4 * k);
            if (!g) continue;
            if (in_image(g)) {
                const uint32_t w0 = rd32(g), w1 = rd32(g + 4), w2 = rd32(g + 8);
                if ((w0 >> 16) == 0x8062u && w1 == 0x4E800020u)                                   // lwz r3,d(r2); blr
                    none = rd32(toc + s16(w0));
                else if ((w0 >> 16) == 0x3C60u && (w1 >> 16) == 0x3863u && w2 == 0x4E800020u)    // lis; addi; blr
                    none = ((w0 & 0xFFFF) << 16) + (uint32_t)s16(w1);
            }
            break;
        }
        t_fn = t;
        slot = d;
        state = ss;
    }
    if (!t_fn) return false;
    int calls = 0;
    for (uint32_t ea = code; ea < end; ea += 4)
        if (call_target(ea) == t_fn) calls++;
    void (*fn)(ppu_context*) = lifted(t_fn);
    if (calls < 2 || !fn) return false;
    s_tex_set = t_fn;
    s_tex_set_fn = fn;
    s_tex_toc = toc;
    s_tex_state = state;
    s_tex_slot = slot;
    s_tex_none = none && data_ptr(none) ? none : 0;
    return true;
}

// [space] D and G (see s_obj_data_off). Probe only: a scan of the image for the getter.
void find_space_bits(uint32_t bcode, uint32_t btoc)
{
    for (uint32_t ea = find_word(0x38840090u, kImageLo); ea; ea = find_word(0x38840090u, ea + 4)) {
        const uint32_t w1 = rd32(ea - 4);
        // ... and the receivers' getter (+0x50, 0x008E1AC8 on 2.11) right after it, with the same D.
        if (rd32(ea - 8) == 0x5484402Eu && (w1 >> 16) == 0x8003u && rd32(ea + 4) == 0x7C840214u &&
            rd32(ea + 8) == 0x78830020u && rd32(ea + 12) == 0x4E800020u && rd32(ea + 16) == 0x5484402Eu &&
            rd32(ea + 20) == w1 && rd32(ea + 24) == 0x38840050u) {
            s_obj_data_off = w1 & 0xFFFFu;
            break;
        }
    }
    for (uint32_t i = 0; i < 0x200 && !s_gl; i++) {
        if (rd32(bcode + 4 * i) != 0x38601701u) continue;
        for (uint32_t k = 1; k <= 3 && !s_gl; k++) {
            const uint32_t x = call_target(bcode + 4 * (i + k));
            if (!in_image(x) || rd32(x) != 0x7C641B78u) continue;   // mr r4,r3
            const uint32_t a = rd32(x + 4), b = rd32(x + 8);
            if ((a >> 16) == 0x3C60u && (b >> 16) == 0x3863u) s_gl = (a << 16) + (uint32_t)s16(b);   // lis; addi
            else if ((a >> 16) == 0x8062u) s_gl = rd32(btoc + (uint32_t)s16(a));                      // lwz r3,d(r2)
        }
    }
    if (s_gl && !data_ptr(s_gl)) s_gl = 0;
    if (s_probe)
        fprintf(stderr, "[envshadow-probe] light view space: shadow object data at +0x%X, matrix stack 0x%08X\n",
                s_obj_data_off, s_gl);
}

// [far] [layers] The layer loop's viewport getter: a call in PassShadowBase slot 2 (bcode) to
//   lwz r9,D(r3); slwi r4,r4,8; li r0,0; add r4,r4,r9; stw r0,0(r5); clrldi r4,r4,32; lwz r0,0xE8(r4); stw r0,0(r6);
//   lwz r9,0xEC(r4); stw r9,0(r7); lwz r0,0xF0(r4); stw r0,0(r8); blr
// (1.00 0x00966534 D 0x7F5C, Asia 2.01 0x00AD8DC8, 2.11 0x008E1A7C, 2.17 0x008E3BC0, D 0; tools\getter.py). And
// whether ppu_natives.txt's wrap:shadow_layer is built in at it.
void find_layer_getter(uint32_t bcode)
{
    static const uint32_t kShape[13] = {0x81230000u, 0x5484402Eu, 0x38000000u, 0x7C844A14u, 0x90050000u, 0x78840020u,
                                        0x800400E8u, 0x90060000u, 0x812400ECu, 0x91270000u, 0x800400F0u, 0x90080000u,
                                        0x4E800020u};
    uint32_t end = bcode + 0x800;
    for (uint32_t ea = bcode + 0x100; ea < bcode + 0x800; ea += 4)
        if (rd32(ea) == 0x4E800020u) { end = ea; break; }   // blr
    for (uint32_t ea = bcode; ea < end && !s_layer_getter; ea += 4) {
        const uint32_t t = call_target(ea);
        if (!t || !in_image(t)) continue;
        bool ok = (rd32(t) & 0xFFFF0000u) == kShape[0];
        for (int i = 1; i < 13 && ok; i++) ok = rd32(t + 4 * i) == kShape[i];
        if (!ok) continue;
        s_layer_getter = t;
        s_layer_data_off = rd32(t) & 0xFFFFu;
    }
    unsigned addr = 0;
    int how = 0;
    s_layer_hook = s_layer_getter && gt5_ppu_hook_in_build("shadow_layer", &addr, &how) && addr == s_layer_getter;
    const char* p = getenv("GT5_SHADOW_PROBE");
    s_layer_probe = p && p[0] == '1';
    s_far_ab = ps3_ab_on("farrate") >= 0;
    if (s_layer_probe || s_probe)
        fprintf(stderr, "[shadow-probe] layer loop: viewport getter 0x%08X (shadow data at +0x%X), build-time wrap %s%s\n",
                s_layer_getter, s_layer_data_off, s_layer_hook ? "in this build" : "NOT in this build",
                s_layer_hook ? (how ? " (pinned by the game's code)" : " (pinned by the lifted text)") : "");
}

// [track] PassShadowLV: the vtable whose slot 2 is PassShadowBase's (bopd -> bcode).
void find_lv_pass(uint32_t bopd, uint32_t bcode)
{
    uint32_t vts[4];
    const int n = find_vtables("N8PDIScene12PassShadowLVE", vts, 4);
    void (*fn)(ppu_context*) = lifted(bcode);
    for (int k = 0; k < n && fn && !s_lv_fn; k++) {
        if (rd32(vts[k] + 8 + 4 * 2) != bopd) continue;
        s_lv_vt = vts[k] + 8;
        s_lv_opd = bopd;
        s_lv_fn = fn;
        ppu_register_function(bopd, lv_render);   // as below: nothing calls it until wrap_passes
    }
    if (s_probe)
        fprintf(stderr, "[envshadow-probe] scenery's shadow pass: vtable 0x%08X, descriptor 0x%08X (code 0x%08X)\n", s_lv_vt,
                s_lv_opd, bcode);
}

bool find_shadow_pass()
{
    uint32_t vts[4], vb[4];
    if (find_vtables("N8PDIScene10PassShadowE", vts, 4) != 1) return false;
    const uint32_t opd = rd32(vts[0] + 8 + 4 * 2);
    if (!in_image(opd) || !in_image(rd32(opd)) || count_words(opd) != 1) return false;
    const uint32_t code = rd32(opd);
    // It must end in PassShadowBase's slot 2 (0x00939AC4 -> 0x00938BEC). Two vtables carry the name on 1.00; one
    // of them holds junk: both are tried.
    const int nb = find_vtables("N8PDIScene14PassShadowBaseE", vb, 4);
    bool base_call = false;
    uint32_t bopd_found = 0, bcode = 0, btoc = 0;
    for (int k = 0; k < nb && !base_call; k++) {
        const uint32_t bopd = rd32(vb[k] + 8 + 4 * 2);
        if (!in_image(bopd) || !in_image(rd32(bopd))) continue;
        for (uint32_t i = 0; i < 0x400 && !base_call; i++) base_call = call_target(code + 4 * i) == rd32(bopd);
        if (base_call) {
            bopd_found = bopd;
            bcode = rd32(bopd);
            btoc = rd32(bopd + 4);
        }
    }
    void (*fn)(ppu_context*) = lifted(code);
    if (!base_call || !fn) return false;
    find_shadow_tex(bcode, btoc);   // [steady] [off]
    find_layer_getter(bcode);       // [far] [layers]
    find_lv_pass(bopd_found, bcode);   // [track]
    if (s_probe || gt5_ppu_hook_in_build("shadow_fit", &s_fit_addr, &s_fit_how)) find_space_bits(bcode, btoc);   // [grid]
    s_shadow_opd = opd;
    s_shadow_code = code;
    s_shadow_fn = fn;
    ppu_register_function(opd, shadow_render);   // nothing calls it until envshadow_refresh repoints the descriptor
    return true;
}

// [track] Not chosen: with Ultra shadows, the player's or the ones this PC has by itself (gt5_auto.cpp; nothing before its first word).
bool track_wanted()
{
    char v[24] = "";
    gt5_setting_str("PS3_TRACK_SHADOWS", v, sizeof v);
    if (v[0] && strcmp(v, "auto")) return gt5_setting_float("PS3_TRACK_SHADOWS", 0.0) > 0.5;
    gt5_setting_str("LD_SHADOWS", v, sizeof v);
    if (!v[0] || !strcmp(v, "auto")) return rsx_auto_quality_serial() && rsx_auto_shadows() == 2;
    return !strcmp(v, "ultra") || !strcmp(v, "4");
}

void envshadow_refresh()
{
    s_gen_seen = g_gt5_settings_gen + rsx_auto_quality_serial();
    double r = gt5_setting_float("PS3_SHADOW_RATE", 1.0);
    if (!(r == r) || r < 1.0) r = 1.0;
    if (r > 8.0) r = 8.0;
    double e = gt5_setting_float("PS3_ENVMAP_RATE", 1.0);
    if (!(e == e) || e < 1.0) e = 1.0;
    if (e > 8.0) e = 8.0;
    int rate = (int)lround(r);
    const int erate = (int)lround(e);
    const double c = gt5_setting_float("PS3_SHADOW_CASCADES", -1.0);   // [off] 0 = sun shadows off (unset: -1)
    bool off = c == c && c > -0.5 && c < 0.5;
    const bool tex_ok = s_shadow_opd && s_tex_set_fn;
    if (rate != 1 && !tex_ok) {        // [steady] without the setter the shadows would flicker between redraws
        static bool said;
        if (!said && s_shadow_opd) {
            said = true;
            fprintf(stderr, "[envshadow] the shadow map's sampler isn't found here: PS3_SHADOW_RATE ignored\n");
        }
        rate = 1;
    }
    if (off && (!tex_ok || !s_tex_none)) {
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[envshadow] the game's \"no shadow map\" switch isn't found here: PS3_SHADOW_CASCADES=0 only"
                            " picks the game's single-map path\n");
        }
        off = false;
    }
    // [far] PS3_SHADOW_FAR_RATE: 1 (off) .. 4.
    double fr = gt5_setting_float("PS3_SHADOW_FAR_RATE", 1.0);
    if (!(fr == fr) || fr < 1.0) fr = 1.0;
    if (fr > 4.0) fr = 4.0;
    int far_n = (int)lround(fr);
    if (far_n > 1 && !s_layer_hook) {
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[envshadow] far shadow layers: the layer loop isn't hooked in this build (viewport getter"
                            " 0x%08X): PS3_SHADOW_FAR_RATE ignored\n", s_layer_getter);
        }
        far_n = 1;
    }
    if (far_n != s_far_rate)
        fprintf(stderr, "[envshadow] far shadow layers: %s\n", far_n == 1 ? "drawn every run" : "the nearest layer every run,"
                " each farther one every few runs (kept between)");
    s_far_rate = far_n;
    // [track]
    const bool track_set = track_wanted();
    const bool track = track_set && s_shadow_opd && s_lv_fn;
    if (track_set && !track) {
        static bool said;
        if (!said) {
            said = true;
            fprintf(stderr, "[envshadow] track shadows: the scenery's shadow pass isn't found here: PS3_TRACK_SHADOWS"
                            " ignored\n");
        }
    }
    s_track = track;
    // [grid]
    const bool steady = gt5_setting_float("PS3_SHADOW_STEADY", 1.0) > 0.5 && s_fit_addr && s_obj_data_off != ~0u && s_gl && s_shadow_opd;
    s_steady = steady;
    s_gov_set = gt5_setting_float("GT5_AUTO_DETAIL", 0.0) > 0.5 || gt5_setting_float("GT5_HEAVY_TRACKS", 0.0) >= 0.5;
    const bool want = rate != 1 || off || s_skip_test || s_probe || far_n != 1 || s_layer_probe ||
                      (s_far_ab && s_layer_hook) || track || steady;
    if (want && !s_shadow_opd) {
        static bool said;
        if (!said) { said = true; fprintf(stderr, "[envshadow] the shadow pass isn't found here: PS3_SHADOW_RATE ignored\n"); }
    } else if (want || s_shadow_wrapped) {
        if (rate != s_shadow_rate || off != s_shadow_off || !s_shadow_wrapped)
            fprintf(stderr, "[envshadow] sun shadow map: %s (pass 0x%08X, descriptor 0x%08X; sampler setter 0x%08X on"
                            " 0x%08X +0x%X)\n",
                    s_skip_test ? "NOT DRAWN (GT5_SHADOW_SKIP test)"
                                : off ? "off" : rate == 1 ? "every frame" : "updated less often, kept between redraws",
                    s_shadow_code, s_shadow_opd, s_tex_set, s_tex_state, s_tex_slot);
        s_shadow_rate = rate;
        s_shadow_off = off;
        wrap_passes();
    }
    if (erate != 1 && !s_env_pinned) {
        static bool said;
        if (!said) { said = true; fprintf(stderr, "[envshadow] the reflection pass isn't hooked for this release of the game: PS3_ENVMAP_RATE ignored\n"); }
    } else if (erate != s_env_rate) {
        fprintf(stderr, "[envshadow] cars' reflections: %s (pass 0x%08X)\n", erate == 1 ? "every frame" : "updated less often", s_env_code);
    }
    s_env_rate = erate;
}

void envshadow_setting_changed(const char*, const char*, const char*, void*) { envshadow_refresh(); }

void race_envshadow_loaded()
{
    const char* probe = getenv("GT5_ENVSHADOW_PROBE");
    s_probe = probe && probe[0] == '1';
    const char* skip = getenv("GT5_SHADOW_SKIP");
    s_skip_test = skip && skip[0] == '1';
    find_shadow_pass();
    uint32_t vts[4];
    if (find_vtables("N8PDIScene19DynamicEnvMapRenderE", vts, 4) == 1 && in_image(rd32(vts[0] + 8))) {
        s_env_code = rd32(rd32(vts[0] + 8));
        // [releases] Wrapped at build time (src/native/ppu_natives.txt, wrap:env_render) on this very function. Until
        // the overhaul: the two addresses its lines were made for (Europe 1.00 0x00934D50, 2.11 0x008B585C), the same
        // answer there; a line added for another release now counts without a change here.
        unsigned wrapped_at = 0;
        s_env_pinned = gt5_ppu_hook_in_build("env_render", &wrapped_at, nullptr) && wrapped_at == s_env_code;
    }
    if (s_probe)
        fprintf(stderr, "[envshadow-probe] shadow pass 0x%08X (descriptor 0x%08X), sampler setter 0x%08X on 0x%08X +0x%X,"
                        " no-map texture 0x%08X, reflection pass 0x%08X%s\n", s_shadow_code, s_shadow_opd, s_tex_set,
                s_tex_state, s_tex_slot, s_tex_none, s_env_code, s_env_pinned ? " (wrapped at build time)" : "");
    envshadow_refresh();
    gt5_settings_on_change("PS3_SHADOW_RATE", envshadow_setting_changed, nullptr);
    gt5_settings_on_change("PS3_ENVMAP_RATE", envshadow_setting_changed, nullptr);
    gt5_settings_on_change("PS3_SHADOW_FAR_RATE", envshadow_setting_changed, nullptr);   // [far]
    gt5_settings_on_change("PS3_SHADOW_STEADY", envshadow_setting_changed, nullptr);     // [grid]
    gt5_settings_on_change("PS3_TRACK_SHADOWS", envshadow_setting_changed, nullptr);   // [track]
}

const int s_registered = (ps3_on_loaded(race_envshadow_loaded), 0);

}  // namespace

// For the in-game menu: bit 0 the shadow rate can be set here, bit 1 sun shadows can be switched off
// (PS3_SHADOW_CASCADES=0), bit 2 the reflection rate, bit 3 the far layers' rate ([far]), bit 4 the scenery's shadows on
// the track ([track]).
extern "C" int gt5_envshadow_found(void)
{
    const bool tex = s_shadow_opd && s_tex_set_fn;
    return (tex ? 1 : 0) | (tex && s_tex_none ? 2 : 0) | (s_env_pinned ? 4 : 0) |
           (s_shadow_opd && s_layer_hook ? 8 : 0) | (s_shadow_opd && s_lv_fn ? 16 : 0);
}

// For gt5_carlod.cpp's PS3_SHADOW_CASCADES callback: read the settings again ([off]; that key has no callback here).
extern "C" void gt5_envshadow_refresh(void) { envshadow_refresh(); }

// [gov] gt5_governor.cpp (automatic detail), on the race thread: the shadow pass pointed at shadow_render, as
// PS3_SHADOW_RATE would (one aligned word; it stays, and at rate 1 only calls the game's pass). 0 = the rate can't act
// here (the same test as gt5_envshadow_found's bit 0: without the sampler setter the shadows would flicker).
extern "C" int gt5_envshadow_gov_attach(void)
{
    if (!s_shadow_opd || !s_tex_set_fn) return 0;
    if (!s_shadow_wrapped) {
        wrap_passes();
        fprintf(stderr, "[envshadow] automatic detail: the sun shadow pass is wrapped (pass 0x%08X, descriptor 0x%08X)\n",
                s_shadow_code, s_shadow_opd);
    }
    return 1;
}

// [gov] The sun shadows redrawn at most every rate/60 s while the governor holds them down (1 = the player's own).
extern "C" void gt5_envshadow_gov_rate(int rate)
{
    s_gov_rate.store(rate < 1 ? 1 : (rate > 8 ? 8 : rate), std::memory_order_relaxed);
}

// [far][gov] The far layers drawn on every nth run only while the governor holds them down (1 = the player's own). The
// pass is pointed at shadow_render here if nothing else did yet (one aligned word; it stays). 0 = can't act here.
extern "C" int gt5_envshadow_gov_far(int n)
{
    if (!s_shadow_opd || !s_layer_hook) return 0;
    n = n < 1 ? 1 : (n > 4 ? 4 : n);
    if (n > 1 && !s_shadow_wrapped) {
        wrap_passes();
        fprintf(stderr, "[envshadow] automatic detail: the sun shadow pass is wrapped (pass 0x%08X, descriptor 0x%08X)\n",
                s_shadow_code, s_shadow_opd);
    }
    s_gov_far.store(n, std::memory_order_relaxed);
    return 1;
}

// [layers] gt5_carlod.cpp around each car's shadow call (outermost): the time it took, in the layer being drawn.
extern "C" uint64_t gt5_envshadow_car_begin(void) { return s_layer_probe && s_run_this ? now_ns() : 0; }
extern "C" void gt5_envshadow_car_end(uint64_t t0)
{
    if (!t0 || !s_run_this || s_run_layer < 0 || s_run_layer >= kLayers) return;
    s_lp_car_ns[s_run_layer] += now_ns() - t0;
    s_lp_car_n[s_run_layer]++;
}

// [far] [layers] src/native/ppu_natives.txt (wrap:shadow_layer) puts these around the lifted viewport getter of the
// shadow object's layers (one caller: PassShadowBase's layer loop). Always 0: the getter runs as it is.
extern "C" int gt5_pre_shadow_layer(ppu_context* ctx)
{
    if (s_lv_run) lv_layer_begin((int)(int32_t)(uint32_t)ctx->gpr[4]);   // [track] PassShadowLV's run of the loop
    if (!s_run_this) return 0;       // not inside a wrapped run of the pass
    layer_begin((uint32_t)ctx->gpr[3], (int)(int32_t)(uint32_t)ctx->gpr[4]);
    return 0;
}
extern "C" void gt5_hook_shadow_layer(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// [grid] The shadows are finer than the PS3's: a wider square around a layer costs nothing one can see.
static bool grid_fine()
{
    static unsigned seen;
    static bool fine;
    const unsigned now = g_gt5_settings_gen + rsx_auto_quality_serial() + 1u;
    if (seen != now) {
        seen = now;
        char v[24] = "";
        gt5_setting_str("LD_SHADOWS", v, sizeof v);
        for (char* c = v; *c; c++) *c |= 32;
        fine = !strcmp(v, "standard") || !strcmp(v, "ps3") || !strcmp(v, "off") || !strcmp(v, "0") || !strcmp(v, "1") ? false
             : !v[0] || !strcmp(v, "auto") ? rsx_auto_shadows() > 0 : true;
    }
    return fine;
}
static void grid_read(uint32_t ea, double* m) { for (int i = 0; i < 16; i++) { const uint32_t w = rd32(ea + 4 * i); float f; memcpy(&f, &w, 4); m[i] = f; } }
static void grid_write(uint32_t ea, const double* m) { for (int i = 0; i < 16; i++) { const float f = (float)m[i]; uint32_t w; memcpy(&w, &f, 4); wr32(ea + 4 * i, w); } }
// src/native/ppu_natives.txt (hook:shadow_fit): the game has fitted the layers of the shadow object r3.
extern "C" void gt5_hook_shadow_fit(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    if (!s_steady || !s_run_this || !grid_fine()) return;        // s_run_this: inside a run of the sun's pass
    const uint32_t obj = (uint32_t)r3;
    const int count = s_run_impl ? (int)rd32(s_run_impl + 0x28) : 0;
    const uint32_t data = heap_ptr(obj) ? rd32(obj + s_obj_data_off) : 0;
    if (count < 2 || count > kLayers || !heap_ptr(data) || !heap_ptr(data + (uint32_t)count * kBlock)) return;
    static struct { uint32_t obj; gt5_shadow_grid g; } of[4];    // one for each shadow object: a second view has its own
    int at = 0;
    while (at < 4 && of[at].obj && of[at].obj != obj) at++;
    if (at == 4) { at = 0; of[0].g = gt5_shadow_grid(); }
    of[at].obj = obj;
    gt5_shadow_grid& g = of[at].g;
    double view[16], p[kLayers][16], r[kLayers][16], light[16];
    grid_read(s_gl + 0xC00, view);
    int done = 0;
    for (; done < count; done++) {                               // all of them or none: the game reckons between them
        const uint32_t blk = data + (uint32_t)done * kBlock;
        grid_read(blk + 0x10, p[done]);
        grid_read(blk + 0x50, r[done]);
        grid_read(blk + 0x90, light);
        if (!done) g.look(p[0], light, view);
        if (!g.put(done, p[done], light, r[done], view, (int)rd32(blk + 0xEC), (int)rd32(blk + 0xF0))) break;
    }
    static int said;
    if (done == count) {
        for (int k = 0; k < count; k++) {
            grid_write(data + (uint32_t)k * kBlock + 0x10, p[k]);
            grid_write(data + (uint32_t)k * kBlock + 0x50, r[k]);
        }
        if (!(said & 1)) {
            said |= 1;
            fprintf(stderr, "[envshadow] steady shadows: %d layers on a grid of their own, matrices from %s, half a side %.1f %.1f %.1f m\n", count,
                    g.space ? "the camera" : "the world", g.l[0].size, g.l[1].size, count > 2 ? g.l[2].size : 0.0);
        }
    } else if (g.space >= 0 && !(said & 2)) {
        said |= 2;
        fprintf(stderr, "[envshadow] steady shadows: layer %d of %d left as the game fits it: %s\n", done, count, g.why);
    }
}

extern "C" int gt5_auto_scenery(void);                 // gt5_auto.cpp: Automatic wants the whole track in the reflections

// [env] src/native/ppu_natives.txt (wrap:env_render) puts these around the lifted DynamicEnvMapRender slot 0, so the
// per-view render's direct call comes here first. Non-zero = left out: the function returns nothing, and its own
// early return (no scene) leaves everything as it was too.
extern "C" int gt5_pre_env_render(ppu_context*)
{
    static bool said;                // proof in a player's log that the build-time wrap is in their build
    if (!said && s_env_rate > 1) {
        said = true;
        fprintf(stderr, "[envshadow] the reflection pass is wrapped in this build\n");
    }
    // [highfps] Above 60 pictures a second the cube needs no more redraws than a game at 60 gives it: six views of the
    // track less in the pictures between. Decided once a picture (split screen has the pass twice in one), and never two
    // redraws under 10.5 ms apart: every 2nd picture at 100 to 190 a second, every 3rd at 240. GT5_HIGH_REFLECT=1: all.
    if (const unsigned pic = s_env_rate <= 1 ? gt5_highfps_serial() : 0) {
        static const char* const every = getenv("GT5_HIGH_REFLECT");
        static unsigned last_pic;
        static bool run = true;
        if (pic != last_pic) {
            last_pic = pic;
            const double t = now_s();
            run = (every && *every == '1') || t - s_env_last >= 0.0105 || t < s_env_last;
            if (run) s_env_last = t;
            static bool told;
            if (!run && !told) {
                told = true;
                fprintf(stderr, "[envshadow] above 60 pictures a second: the cars' reflections are redrawn at 50 to 95 of them\n");
            }
        }
        if (!run) { s_n_env_skip++; return 1; }
        s_n_env_run++;
        return 0;
    }
    if (!due(&s_env_last, s_env_rate)) { s_n_env_skip++; return 1; }
    s_n_env_run++;
    return 0;
}
extern "C" void gt5_hook_env_render(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// [scenery] LD_REFLECTIONS=8 (Ultra; on Automatic gt5_auto.h says when): the whole track in the cars' reflections (JohnnyGusta, 30 Dec 2026: on GT5's own tracks
// buildings jump into the bonnet and far scenery is missing there; on tracks brought over from GT4 all of it is there).
// Why [V for the code, all five executables]: a track holds a list of what is seen from each stretch of its road for each
// view, and the one for the reflections is the short one. When a track's renderer is set up (1.00 0x00469688) each view's
// scene is given its lists; a track whose GTCourse::EnvironmentParameter.envAsWorld says so has the world's own in the
// reflections too. The game does the set-up again for every picture of a race, emptying the scenes first, so the same is done
// here right after it and nothing has to be undone. A scene has passes ({pass, .., category}, 0x14 bytes each from +0x18, their
// number at +0x298), a pass a chain at +4 of {next, list}; the entry changes its list and nothing else has to know. The detail
// in the reflections stays that of the reflections (lodEnv). Tests: PS3_AB_WHAT=reflectscenery, GT5_REFLECT_DUMP=1.
namespace {
// fn(category, node, list) for every entry of a scene until it says false
template <class F> void scene_entries(uint32_t scene, F fn)
{
    if (!scene) return;
    const uint32_t count = rd32(scene + 0x298);
    for (uint32_t i = 0; i < count && i < 32; i++) {
        const uint32_t at = scene + 0x18 + i * 0x14, pass = rd32(at), cat = rd32(at + 8);
        if (!pass) continue;
        uint32_t node = rd32(pass + 4);
        for (int k = 0; node && k < 64; k++, node = rd32(node))
            if (!fn(cat, node, rd32(node + 4))) return;
    }
}

bool scenery_wanted()
{
    static unsigned gen = ~0u;
    static int chosen;                      // -1: Automatic
    if (gen != g_gt5_settings_gen) {
        gen = g_gt5_settings_gen;
        char v[16] = "";
        gt5_setting_str("LD_REFLECTIONS", v, sizeof v);
        chosen = !v[0] || !strcmp(v, "auto") ? -1 : atoi(v) >= 8;
    }
    const int ab = ps3_ab_on("reflectscenery");
    return ab >= 0 ? ab != 0 : chosen >= 0 ? chosen != 0 : gt5_auto_scenery() != 0;
}

}  // namespace

extern "C" int gt5_pre_course_setup(ppu_context*) { return 0; }
extern "C" void gt5_hook_course_setup(ppu_context*, uint64_t r3, uint64_t r4, uint64_t, uint64_t)
{
    const uint32_t holder = (uint32_t)r3, scenes = (uint32_t)r4;
    const uint32_t impl = holder ? rd32(holder) : 0;
    if (!impl || !scenes) return;
    const auto scene = [&](uint32_t at) { const uint32_t h = rd32(scenes + at); return h ? rd32(h + 4) : 0u; };
    const uint32_t world = scene(0xC), env = scene(0x10);
    if (!env) return;
    const auto ours = [&](uint32_t list) { return list - impl < 0x600u; };
    // A track from the course maker has the things beside its road in a list of their own (1.00 +0x260 to 0x2EF, 2.01 and later
    // +0x2C0 to 0x34F), in the same category and before the track's: the reflections have theirs already.
    const auto beside = [&](uint32_t list) { return list - impl >= 0x260u && list - impl < 0x350u; };
    static const bool dump = getenv("GT5_REFLECT_DUMP") != nullptr;
    static int dumped;
    if (dump && dumped < 3 && ++dumped)
        for (int k = 0; k < 2; k++)
            scene_entries(k ? env : world, [&](uint32_t cat, uint32_t, uint32_t list) {
                fprintf(stderr, "[envshadow] %s: category %05X list %s%X\n", k ? "reflections" : "world", cat, ours(list) ? "+" : "", ours(list) ? list - impl : list);
                return true;
            });
    const bool on = scenery_wanted();
    int of = 0, done = 0;
    scene_entries(env, [&](uint32_t cat, uint32_t node, uint32_t own) {
        if (!ours(own) || beside(own)) return true;
        uint32_t whole = 0;                 // what the world has in the same category: its first list there
        scene_entries(world, [&](uint32_t c, uint32_t, uint32_t list) {
            if (!(c & cat) || !ours(list) || beside(list)) return true;
            whole = list;
            return false;
        });
        of++;
        if (on && whole && whole != own) { wr32(node + 4, whole); done++; }
        return true;
    });
    static int said = -1;
    static int times;
    if (said != (int)on && times < 8) {
        said = on;
        times++;
        fprintf(stderr, "[envshadow] the cars' reflections show %s: %d of %d lists\n", on ? "the whole track" : "the track's short list", on ? done : of, of);
    }
}
