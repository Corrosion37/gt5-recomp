// gt5_carshadow.cpp - car shadows only for the nearest cars (design: wip_v0102/lowend60/designs/carshadow/DESIGN.md;
// the in-view rule: wip_v0102/overhaul/fb). Called from gt5_carlod.cpp's car_render.
//
// [near] Car shadows only for the car nearest the camera (yours, in the driving views) and the next nearest:
//   PS3_CAR_SHADOW_NEAR=<n>   your car and the n nearest others cast shadows; unset or negative = every car
//                             (the game as it is, the default); 0 = only your car.
//   PS3_CAR_SHADOW_DIST=<m>   no shadow from cars further than m metres from the camera (your car always keeps
//                             its own); unset or 0 = any distance.
// [view] Which n (10 Dec 2026, a player's report: cars in front lost or got their shadow whenever a car came up from
// behind): the cars the camera sees come first, nearest first; a car behind the camera gets a shadow only when
// places are left over (it can still show in a mirror, small). Seen = in front of the camera by the camera's own
// direction, so looking back, a replay's TV camera and any other view rank the cars that view shows. [sticky] A car
// keeps its shadow until a car taking its place is clearly nearer (15 %) or in view while it isn't, and each change
// waits 0.3 s, as before. [cut] When the camera jumps (looking back, a replay's next camera, a new view) the new
// answers apply at once: the picture changes completely then, so nothing is seen to pop.
// Both are read at once (in-game menu, settings callbacks in gt5_carlod.cpp). PS3_CAR_NO_SHADOW=1 still wins:
// gt5_carlod.cpp leaves every car out before it asks here.
// [fade] (overhaul job `shadowfade`, 11 Dec 2026: a player found a shadow coming or going in one frame jarring) A car's
// shadow is not one thing that could be dimmed: it is the car itself drawn into the sun's shadow map, once per shadow
// layer, by the one call carlod wraps (body, four wheels and the driver as depth; no blob, no quad, and no strength
// anywhere: the receivers only compare depths, the shadow's darkness is the scene's). So the nearest thing to a fade:
// for kFade seconds after a car's answer changes, its call runs with the car shrunk about its own centre on the game's
// matrix stack (the camera's matrix times a scale about the car's position, written into the current modelview for
// the call and put back after it): its shadow shrinks into the car and is gone, or grows out from under it. The
// call's per-view wheel set-up stores the wheels' modelviews in the car (from the shrunk camera); they are written
// again as the game's own call would have left them (camera x wheel world matrix). The fade is decided at the
// ranking, so every layer of a frame draws the same size. At once, as before: your car, a car just come, a camera
// jump, PS3_CAR_SHADOW_FADE unset or 0 (the default since job wlook, 17 Dec: opt-in until seen in a race), or an
// executable where the wheel set-up isn't found. Cost: a car is drawn for kFade
// longer when it loses its shadow and from the moment it gets one; nothing else.
// [dither] PS3_CAR_SHADOW_FADE=2 (job shadowfade, second way; 1 = the shrink above; neither is on unless chosen): the shadow keeps its size and gets lighter instead. The renderer keeps only a share of the car's
// shadow-map pixels, in a 4x4 ordered dither, and the game's soft shadow filter averages them into a lighter shadow
// (ps3recomp libs\video\rsx_shadow_dither.h). The share reaches the renderer inside the car's own matrices: for the
// call, fade_begin writes the camera unchanged but for its last element (1.0f) = 1.0f + (16 + level) ulp, level =
// 16ths of the shadow drawn (1..15); every matrix the call and its SPU jobs make from it carries that element bit for
// bit, the walker takes it from the transform constants, puts 1.0f back and dithers the shadow-map draws whose vertex
// program reads a marked constant, whoever wrote them into the command stream and whenever. After the call the camera
// is put back as with the shrink, and the wheels' stored modelviews get 1.0f back in their last element.
// It needs the DirectX 12 renderer: on Vulkan, and if the renderer has tagged no draw after kDitherProof marked calls
// (the mark lost on the way), shadows shrink instead, with one line in the log.
// [gov] GT5_AUTO_DETAIL (gt5_governor.cpp) can lower the count for a while (gt5_carshadow_gov_near: the fewer of the
// two counts); its "no car shadows" wins the same way PS3_CAR_NO_SHADOW does.
// Tests: PS3_AB_PERIOD=<s> PS3_AB_WHAT=carshadow alternates "every car" and the settings (or "your car and the 3
// nearest" when neither is set) inside one run, with an "[ab] on|off: ..." line per segment.
// GT5_CARSHADOW_PROBE=1: the offsets found at load, then a line a second (calls, left out, distances) and, with the
// fade, a "[carshadow-probe] fade:" line a second (cars fading, calls drawn shrunk or marked, what was put back, and
// with 2 what the renderer did with the marks).
//
// How it is hooked: gt5_carlod.cpp already owns the descriptor of GTRender::CarGraphics::Impl::CallShadowRender's
// render (vtable slot 0, render(this r3, render context r4)): Europe 1.00 0x002FA944, Asia 1.00 0x002FA948,
// Asia 2.01 0x00375DBC, Europe 2.11 (and US 2.11, the same code) 0x002BE5B8, Europe 2.17 0x002BECC4. Only one file
// may register a descriptor, so this file has no hook of its own: carlod's car_render asks gt5_carshadow_skip()
// for its shadow call (i == 2) and returns at once on 1, exactly as PS3_CAR_NO_SHADOW does for every car. [fade] On
// 0 it then calls gt5_carshadow_fade_begin() (1: shrunk for this call, gt5_carshadow_fade_end() after it; -1: left
// out of this layer; 0: drawn as it is) around the game's render.
//
// The shadow pass walks its whole caster list once per shadow layer (2.11: PassShadowBase 0x008B9070 calls the walk
// 0x008A2B50 at 0x008B9338 for each cascade; 1.00: 0x0091A4F0 at 0x00938F2C), so each car's call comes once per
// layer, before the game's own visibility test inside it. A decision must therefore be the same for every layer of
// one frame (else a car's shadow would be cut where two layers meet): cars are ranked again only when the camera
// changed or 0.1 s passed, and the pass never changes the camera between its layers (it loads only the projection:
// MatrixMode 0x1701 + load, then MatrixMode 0x1700 with no load; the light view goes to a shader slot, 0x008D8BF4).
//
// What is read (all found at load by the code's shape, no fixed address; check_finders.py runs the same searches
// over the five ELFs, results in DESIGN.md):
//   this+4                   the car's CarGraphics::Impl (every CallXRender object is a member of its Impl:
//                            constructor 0x00E25FF8 on 1.00 stores the Impl at +4)
//   Impl+M .. +M+0x3F        the car's world matrix, multiplied onto the matrix stack inside the call
//                            (lwz r3,4(r29); addi r3,r3,M; clrldi; bl multiply). M = 0x500 on 1.00, 0x530 on 2.xx.
//   Impl+M+0x30 .. +0x3B     its position (column-major, translation in elements 12..14; the game's own
//                            visibility box is centred there: addi r9,r9,M+0x30 next to lfs f1 = 20.0)
//   G                        the GL-like matrix-stack object, from the multiply's first words (lis/addi on 2.11
//                            and 2.17; lwz from the TOC through the call's TOC stub on 1.00 and 2.01): 0x01A39500
//                            on 1.00, 0x01938E00 on 2.11 and 2.17, 0x01BE1680 on Asia 2.01
//   *(G+0x11C8)              the current matrix (MODELVIEW in the shadow pass) = the camera's view when the car's
//                            call starts; G+0xC00 the stored view (probe only). Offsets from the one function that
//                            copies the one to the other (0x00CE0A58 on 1.00, 0x00BA787C on 2.11).
//   G+0x11C4                 [fade] the active matrix mode's descriptor (MatrixMode, 1.00 0x00CE08CC, stores
//                            G+0x11C8+16*(mode-0x1700) there): G+0x11C8 = the modelview's, whose first word is the
//                            current matrix above. The shrink is written only while it points there.
//   Impl+W+i*S, Impl+V+i*S   [fade] wheel i's world matrix and the modelview the call's wheel set-up stores from it
//                            (1.00 0x002F6B74: push, multiply W, store V, pop; read back by the wheel draws, 1.00
//                            0x002F78A4 here and 0x002F7BBC / 0x002F5534 in the main pass): W 0x1D0 V 0x190 on 1.00,
//                            0x1F8 / 0x1B8 on Asia 2.01, 0x1FC / 0x1BC on 2.11 and 2.17, S 0xCC (find_wheels;
//                            wip_v0102\overhaul\shadowfade\tools\check_fade_finders.py runs it on the five ELFs)
// The player's own car is not known at this call (nothing found that tells it): the nearest car to the camera
// stands in for it. In the chase, bumper, bonnet and cockpit views that is the player's car; in replays and TV
// cameras it is whichever car is nearest, which is the one whose shadow shows most.
//
// Safe ways out: anything not found or not plausible (a car's matrix whose last element isn't 1, a camera matrix
// that isn't one) means "drawn", i.e. the game's picture.

#include <atomic>
#include <chrono>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" int ps3_ab_on(const char* what);   // PS3_AB_PERIOD / PS3_AB_WHAT (sys_ppu_thread.c): -1 = not listed
// [dither] ps3recomp libs\video\rsx_shadow_dither.h (in rsx_dispatch.c): the walker's marks on / off, whether this
// renderer draws them, its counters (marks seen, shadow-map draws tagged, dither pipelines made, marked draws that went
// into no shadow map)
extern "C" void rsx_sd_enable(int on);
extern "C" int rsx_sd_backend(void);
extern "C" void rsx_sd_stats(unsigned long long out[4]);

namespace {

const uint32_t kImageLo = 0x00010000;
const uint32_t kImageHi = 0x02000000;

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

float rdf(uint32_t ea)
{
    const uint32_t u = rd32(ea);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

void wrf(uint32_t ea, float f)   // [fade]
{
    uint32_t u;
    memcpy(&u, &f, 4);
    u = __builtin_bswap32(u);
    memcpy(vm_base + ea, &u, 4);
}

// [fade] out = a x b, 4x4 column-major as the game's matrix stack multiplies (the current matrix times the argument:
// out[4j + r] = sum_k a[4k + r] b[4j + k]).
void mat_mul(const float* a, const float* b, float* out)
{
    for (int j = 0; j < 4; j++)
        for (int r = 0; r < 4; r++)
            out[4 * j + r] = a[r] * b[4 * j] + a[4 + r] * b[4 * j + 1] + a[8 + r] * b[4 * j + 2] + a[12 + r] * b[4 * j + 3];
}

int32_t s16(uint32_t w) { return (int16_t)(w & 0xFFFF); }
bool in_image(uint32_t ea) { return ea >= kImageLo && ea < kImageHi && !(ea & 3); }
bool data_ptr(uint32_t ea) { return ea >= kImageLo && ea < 0x40000000u && !(ea & 3); }
// A guest object pointer worth reading through (the game's heap is at 0x60000000.. in this port).
bool heap_ptr(uint32_t ea) { return ea >= 0x00010000u && ea < 0xF0000000u && !(ea & 3); }

uint32_t branch_target(uint32_t ea, uint32_t w)
{
    int32_t off = (int32_t)(w & 0x03FFFFFCu);
    if (off & 0x02000000) off -= 0x04000000;
    return ea + off;
}

double now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// ---- Found once, at load (gt5_carshadow_init) ---------------------------------------------------------------------

bool s_found;
uint32_t s_code;        // CallShadowRender's render (for the log)
uint32_t s_mat_off;     // M: the car's world matrix in its Impl
uint32_t s_gl;          // G: the matrix-stack object
uint32_t s_top_off;     // G + this: pointer to the current matrix (0x11C8)
uint32_t s_view_off;    // G + this: the stored view (0xC00), probe only
const char* s_via = "";
uint32_t s_mul_raw;     // [fade] the car-matrix multiply's bl target as written (a TOC stub on 1.00 / 2.01)
uint32_t s_whl_code;    // [fade] the wheel set-up (log); 0 = not found: no fade
uint32_t s_whl_world;   // [fade] Impl + this + i * stride: wheel i's world matrix
uint32_t s_whl_stored;  // [fade] Impl + this + i * stride: the modelview the wheel set-up stores from it
uint32_t s_whl_stride;

// In the shadow call's first 0x100 instructions: lwz r3,4(rX); addi r3,r3,M; clrldi r3,r3,32; bl multiply, the
// multiply being  lis r9,HI; mr r4,r3; addi r9,r9,LO; addi r3,r9,O  (2.11 0x00BA72E0, 2.17 0x00BA9420)  or
// lwz r9,D(r2); mr r4,r3; addi r3,r9,O  (1.00 0x00CE04DC, Asia 2.01 0x00DD4EA0), reached on 1.00 / 2.01 through a
// TOC stub (std r2,0x28(r1); addis r2,r2,hi; addi r2,r2,lo; b) whose TOC is the one the lwz uses. Exactly one such
// call, and the visibility box centre addi r9,r9,M+0x30 in the same function, or nothing is used.
bool find_car_matrix(uint32_t code, uint32_t toc)
{
    int hits = 0;
    uint32_t m = 0, gl = 0, raw = 0;
    const char* via = "";
    for (uint32_t i = 0; i < 0x100; i++) {
        const uint32_t a = code + 4 * i;
        const uint32_t w0 = rd32(a), w1 = rd32(a + 4), w2 = rd32(a + 8), w3 = rd32(a + 12);
        if ((w0 & 0xFFE0FFFFu) != 0x80600004u || (w1 & 0xFFFF0000u) != 0x38630000u || w2 != 0x78630020u) continue;
        if ((w3 & 0xFC000003u) != 0x48000001u) continue;
        uint32_t t = branch_target(a + 12, w3), ttoc = toc;
        const uint32_t t_raw = t;
        const char* v = "direct";
        if (in_image(t) && rd32(t) == 0xF8410028u && (rd32(t + 4) >> 16) == 0x3C42u && (rd32(t + 8) >> 16) == 0x3842u &&
            (rd32(t + 12) & 0xFC000003u) == 0x48000000u) {
            ttoc = toc + ((uint32_t)s16(rd32(t + 4)) << 16) + (uint32_t)s16(rd32(t + 8));
            t = branch_target(t + 12, rd32(t + 12));
            v = "through a TOC stub";
        }
        if (!in_image(t)) continue;
        const uint32_t x0 = rd32(t), x1 = rd32(t + 4), x2 = rd32(t + 8), x3 = rd32(t + 12);
        uint32_t g = 0;
        if ((x0 >> 16) == 0x3D20u && x1 == 0x7C641B78u && (x2 >> 16) == 0x3929u && (x3 >> 16) == 0x3869u)
            g = ((uint32_t)s16(x0) << 16) + (uint32_t)s16(x2) + (uint32_t)s16(x3);
        else if ((x0 >> 16) == 0x8122u && x1 == 0x7C641B78u && (x2 >> 16) == 0x3869u && in_image(ttoc + (uint32_t)s16(x0)))
            g = rd32(ttoc + (uint32_t)s16(x0)) + (uint32_t)s16(x2);
        if (!g) continue;
        hits++;
        m = w1 & 0xFFFFu;
        gl = g;
        via = v;
        raw = t_raw;
    }
    if (hits != 1 || m < 0x100 || m > 0x4000 || !data_ptr(gl)) return false;
    bool centre = false;
    for (uint32_t i = 0; i < 0x100 && !centre; i++) centre = rd32(code + 4 * i) == (0x39290000u | (m + 0x30));
    if (!centre) return false;
    s_mat_off = m;
    s_gl = gl;
    s_via = via;
    s_mul_raw = raw;
    return true;
}

// [fade] The per-view wheel set-up the shadow call runs after its box test (1.00 0x002F6B74, Asia 2.01 0x00370618,
// 2.11 0x002B8D04, 2.17 0x002B9410), called as  lwz r3,4(rX); lwz r4,D(r3); bl WS  (exactly one in the call's first
// 0x100 instructions). In WS's first 0x20 instructions:  addi r31,r3,A,  then the loop  addi r3,r31,B; clrldi r3,r3,32;
// bl MUL (the same bl target as the car matrix's multiply)  ...  addi r3,r31,C; clrldi r3,r3,32; addi r31,r31,S;
// bl GET  ...  cmpwi r30,3. Four wheels: world matrix Impl+A+B+i*S, the modelview stored from it Impl+A+C+i*S.
bool find_wheels(uint32_t code)
{
    int hits = 0;
    uint32_t ws = 0;
    for (uint32_t i = 0; i < 0x100; i++) {
        const uint32_t a = code + 4 * i;
        const uint32_t w0 = rd32(a), w1 = rd32(a + 4), w2 = rd32(a + 8);
        if ((w0 & 0xFFE0FFFFu) != 0x80600004u || (w1 & 0xFFFF0000u) != 0x80830000u || (w2 & 0xFC000003u) != 0x48000001u)
            continue;
        hits++;
        ws = branch_target(a + 8, w2);
    }
    if (hits != 1 || !in_image(ws) || !s_mul_raw) return false;
    if (rd32(ws) == 0xF8410028u && (rd32(ws + 4) >> 16) == 0x3C42u && (rd32(ws + 8) >> 16) == 0x3842u &&
        (rd32(ws + 12) & 0xFC000003u) == 0x48000000u)   // a TOC stub (none in the five releases)
        ws = branch_target(ws + 12, rd32(ws + 12));
    if (!in_image(ws)) return false;
    uint32_t A = 0, B = 0, C = 0, S = 0;
    int step = 0;   // 0: looking for A, 1: B, 2: C, 3: the loop's end
    for (uint32_t i = 0; i < 0x20 && step < 4; i++) {
        const uint32_t a = ws + 4 * i, w = rd32(a);
        if (step == 0) {
            if ((w & 0xFFFF0000u) == 0x3BE30000u) { A = w & 0xFFFFu; step = 1; }                 // addi r31,r3,A
        } else if (step == 1) {
            if ((w & 0xFFFF0000u) == 0x387F0000u && rd32(a + 4) == 0x78630020u &&               // addi r3,r31,B
                (rd32(a + 8) & 0xFC000003u) == 0x48000001u && branch_target(a + 8, rd32(a + 8)) == s_mul_raw) {
                B = w & 0xFFFFu;
                step = 2;
            }
        } else if (step == 2) {
            if ((w & 0xFFFF0000u) == 0x387F0000u && rd32(a + 4) == 0x78630020u &&               // addi r3,r31,C
                (rd32(a + 8) & 0xFFFF0000u) == 0x3BFF0000u && (rd32(a + 12) & 0xFC000003u) == 0x48000001u) {
                C = w & 0xFFFFu;
                S = rd32(a + 8) & 0xFFFFu;                                                      // addi r31,r31,S
                step = 3;
            }
        } else if (w == 0x2F9E0003u) {                                                          // cmpwi cr7,r30,3
            step = 4;
        }
    }
    if (step != 4 || B == C || B >= 0x100 || C >= 0x100 || S < 0x40 || S > 0x200 || A < 0x100 || A > 0x800) return false;
    s_whl_code = ws;
    s_whl_world = A + B;
    s_whl_stored = A + C;
    s_whl_stride = S;
    return true;
}

// The one function that copies the current matrix into the stored view: lwz r11,D1(r3) ... addi r8,r3,D2 within 5
// words, 4 lvx + 4 stvx (1.00 0x00CE0A58, Asia 2.01 0x00DD541C, 2.11 0x00BA787C, 2.17 0x00BA99BC; D1 0x11C8, D2
// 0xC00 in all five). Not exactly one: nothing is used.
bool find_view_copy()
{
    int hits = 0;
    uint32_t d1 = 0, d2 = 0;
    for (uint32_t ea = kImageLo; ea + 4 * 24 <= kImageHi; ea += 4) {
        const uint32_t w = rd32(ea);
        if ((w & 0xFFFF0000u) != 0x81630000u) continue;
        const uint32_t a = w & 0xFFFFu;
        if (a < 0x800 || a > 0x2000) continue;
        for (int k = 1; k <= 5; k++) {
            const uint32_t y = rd32(ea + 4 * k);
            if ((y & 0xFFFF0000u) != 0x39030000u || (y & 0xFFFFu) < 0x400 || (y & 0xFFFFu) >= 0x2000) continue;
            int lv = 0, st = 0;
            for (int j = 0; j < 24; j++) {
                const uint32_t z = rd32(ea + 4 * j) & 0xFC0007FEu;
                if (j < 20 && z == 0x7C0000CEu) lv++;
                if (z == 0x7C0001CEu) st++;
            }
            if (lv >= 4 && st >= 4) {
                hits++;
                d1 = a;
                d2 = y & 0xFFFFu;
            }
            break;
        }
    }
    if (hits != 1) return false;
    s_top_off = d1;
    s_view_off = d2;
    return true;
}

// ---- Settings -------------------------------------------------------------------------------------------------------

std::atomic<int> s_near{-1};       // -1: no count limit
std::atomic<float> s_dist{0.0f};   // 0: no distance limit
std::atomic<int> s_gov_near{-1};   // [gov] automatic detail's count (gt5_governor.cpp via gt5_carlod.cpp), -1: none
std::atomic<bool> s_fade{false};   // [fade] PS3_CAR_SHADOW_FADE 1 or 2 and the wheel set-up found
std::atomic<bool> s_dither{false}; // [dither] ... and it is 2: lighter instead of smaller
std::atomic<unsigned> s_dither_gen{0};   // [dither] each change of s_dither: the calls' thread starts over
bool s_ab;                         // PS3_AB_WHAT lists "carshadow"
bool s_probe;

// ---- The ranking, per view (the render context in r4: the sun's shadow pass has its own) -------------------------

const int kMaxCars = 64;
const int kViews = 4;
const double kHold = 0.3;          // a car's shadow goes on or off only after the new answer held this long
const double kForget = 2.0;        // a car not seen for this long is dropped (race over, car gone)
// [view] In view = in front of the camera. The game's eye space looks down -z as GL's does: the probe's nearest
// car in the car-select view sits at eye z -11 straight ahead (x 0), and the free camera reads the game's view rows
// as right / up / back (gt5_freecam.cpp). A car counts as in view while its centre is less than kSeenIn metres
// behind the camera's plane (in front, or beside the camera: a car drawing level is ranked as in view just before it
// shows, so its shadow is already there when it comes into the picture), and stops counting kSeenOut behind it.
const float kSeenIn = 3.0f;
const float kSeenOut = 5.0f;
const float kClearly = 0.85f;      // [sticky] a newcomer takes a shadow only when 15 % nearer (or in view, the other not)
// [cut] A camera jump since the view's last ranking: turned more than about 45 degrees (back axes' dot product under
// kCutTurn), moved more than kCutMove metres, or no ranking for kCutGap seconds (a view's first ranking too). More
// than kCutMax jumps in a second in one view means two cameras take turns in it (a mirror's pass on the same
// context, say): for kUnsteady seconds that view is then ranked by distance alone, with the hold, as before [view].
const float kCutTurn = 0.7f;
const float kCutMove = 25.0f;
const double kCutGap = 0.5;
const int kCutMax = 6;
const double kUnsteady = 2.0;
// [fade] A shadow shrinks away or grows back over kFade seconds once its answer has changed (after the kHold above);
// a car shrunk below kMinScale is left out (nothing of its shadow is seen then, and it costs nothing).
const double kFade = 0.5;
const float kMinScale = 0.05f;
// [dither] The mark (rsx_shadow_dither.h RSX_SD_MARK): the camera's last element, 1.0f, becomes kMarkBase + level,
// level 1..15 = 16ths of the shadow drawn (the dither has 17 steps: 0 is left out, 16 drawn as it is). After
// kDitherProof marked calls the renderer must have tagged a draw, else the shrink.
const uint32_t kOne = 0x3F800000u;
const uint32_t kMarkBase = kOne + 16u;
const int kDitherLevels = 16;
const int kDitherProof = 600;

struct Car {
    uint32_t impl;
    uint8_t keep;                  // 1: its shadow is drawn (or growing back) - the answer
    uint8_t ahead;                 // [view] in view (in front of the camera, or beside it) at the last ranking
    uint8_t fresh;                 // new to the table: its first ranking applies at once
    float d;                       // distance to the camera at the last ranking, metres; -1 = not readable
    float fade;                    // [fade] how much of its shadow is drawn: 1 whole, 0 none, between: shrunk
    double seen, pending;          // last call; since when the ranking disagrees with keep (0 = it agrees)
};
struct View {
    uint32_t key;                  // the render context word (r4)
    double used, rank_t;
    float cam[16];
    double cut_t0, unsteady_until; // [cut] this second's jumps since cut_t0; ranked by distance alone until then
    int cut_n;
    int n;
    Car car[kMaxCars];
};
View s_view[kViews];
int s_nview;
bool s_shared;                     // the context word changes all the time: one table for every call
double s_churn_t0;
int s_churn_n;

thread_local char t_tag;           // its address tells the threads apart
std::atomic<const void*> s_owner{nullptr};

// Probe counters (the owning thread only).
int s_n_calls, s_n_out, s_n_other, s_n_ranks, s_n_flips, s_n_badcam, s_n_cuts;
float s_p_near = -1, s_p_lastkept = -1, s_p_firstout = -1, s_p_scale = 0, s_p_eye[3];
int s_p_cars, s_p_kept, s_p_ahead, s_p_behind;
bool s_p_unsteady;
double s_p_t;
// [fade] probe counters: fades started (in, out), calls drawn shrunk, left out as too small, the camera put back /
// found changed (not put back) / the current matrix moved meanwhile, wheel modelviews written again, the modelview
// not the active matrix mode (left out), cars mid-fade at the last ranking.
int s_n_fade_in, s_n_fade_out, s_n_shrunk, s_n_tiny, s_n_back, s_n_notback, s_n_moved, s_n_wheels, s_n_notmv;
int s_n_lost;   // [fade] a shrink whose end never came (the call left another way)
int s_p_fading;
// [fade] calls put back whose wheel modelviews the call didn't write: the game's own test inside the call found the
// car outside that shadow layer, so nothing of it was drawn there (the wheel set-up comes after that test)
int s_n_undrawn;
// [dither] calls marked; calls shrunk instead because the camera's last row wasn't exactly 0 0 0 1
int s_n_marked, s_n_inexact;
// [dither] the state on the calls' thread: 0 not looked at yet, 1 marking (not proven), 2 marking (the renderer has
// tagged draws), -1 this renderer can't (the shrink), -2 nothing tagged after kDitherProof calls (the shrink)
int s_sd_state;
unsigned s_sd_gen_seen;
int s_sd_marked_total;
unsigned long long s_sd_base[4], s_sd_last[4];

// [fade] The shrink decided by gt5_carshadow_skip for the call it was asked about (this thread), taken by
// gt5_carshadow_fade_begin right after it; what fade_begin wrote, for fade_end (the owning thread only).
thread_local uint32_t t_pend_impl;
thread_local float t_pend_scale;
thread_local int t_pend_level;     // [dither] > 0: mark the call at this level instead of shrinking it
uint32_t s_f_p;                    // the current matrix written (0: nothing to put back)
uint32_t s_f_impl;
uint32_t s_f_mark;                 // [dither] the mark written (0: a shrink)
unsigned char s_f_orig[64], s_f_written[64];   // its bytes before and as written (guest order)
float s_f_cam[16];                 // the camera, as read
unsigned char s_f_wheel[4][64];    // the wheels' stored modelviews before the call

// [fade] A shrink still open when the next call comes (the game left that call another way, so carlod never called
// gt5_carshadow_fade_end): its camera put back if the matrix still holds what was written; that car's wheels are
// left alone (later calls may have stored new ones). The owning thread only.
void fade_lost()
{
    if (!s_f_p) return;
    if (memcmp(vm_base + s_f_p, s_f_written, 64) == 0) memcpy(vm_base + s_f_p, s_f_orig, 64);
    s_f_p = 0;
    s_n_lost++;
}

// [dither] Whether this call's fade may be the lighter one (PS3_CAR_SHADOW_FADE=2), on the calls' thread: the renderer
// must draw it (the DirectX 12 one; Vulkan doesn't), and once kDitherProof calls were marked it must have tagged a
// draw. Else the shrink, said once in the log.
bool dither_ready()
{
    const unsigned gen = s_dither_gen.load(std::memory_order_acquire);
    if (gen != s_sd_gen_seen) {
        s_sd_gen_seen = gen;
        if (s_sd_state > 0) rsx_sd_enable(0);
        s_sd_state = 0;
        s_sd_marked_total = 0;
    }
    if (!s_dither.load(std::memory_order_relaxed)) return false;
    if (s_sd_state == 0) {
        if (rsx_sd_backend()) {
            rsx_sd_stats(s_sd_base);
            memcpy(s_sd_last, s_sd_base, sizeof s_sd_last);
            rsx_sd_enable(1);
            s_sd_state = 1;
        } else {
            s_sd_state = -1;
            fprintf(stderr, "[carshadow] PS3_CAR_SHADOW_FADE=2 draws a fading shadow lighter only with the DirectX 12"
                            " renderer: here a shadow shrinks away or grows back instead (as with 1)\n");
        }
    }
    if (s_sd_state == 1 && s_sd_marked_total >= kDitherProof) {
        unsigned long long st[4];
        rsx_sd_stats(st);
        if (st[1] != s_sd_base[1]) {
            s_sd_state = 2;
        } else {
            s_sd_state = -2;
            rsx_sd_enable(0);
            fprintf(stderr, "[carshadow] PS3_CAR_SHADOW_FADE=2: the renderer found the mark on none of %d fading shadow"
                            " calls (marks seen %llu, marked draws into no shadow map %llu): a shadow shrinks away or grows"
                            " back instead (as with 1)\n", s_sd_marked_total, st[0] - s_sd_base[0], st[3] - s_sd_base[3]);
        }
    }
    return s_sd_state > 0;
}

// The current matrix of the stack: the camera's view while the shadow pass runs (column-major, translation in
// elements 12..14; the probe of 1 Dec showed words 3, 7 and 11 zero and the stored view equal to it).
bool read_camera(float* m)
{
    const uint32_t p = rd32(s_gl + s_top_off);
    if (p < kImageLo || p >= 0xF0000000u || (p & 15)) return false;   // lvx reads it: 16-byte aligned
    for (int i = 0; i < 16; i++) m[i] = rdf(p + 4 * i);
    if (!(fabsf(m[3]) < 1e-3f && fabsf(m[7]) < 1e-3f && fabsf(m[11]) < 1e-3f && fabsf(m[15] - 1.0f) < 1e-3f)) return false;
    for (int i = 12; i < 15; i++)
        if (!(fabsf(m[i]) < 1e7f)) return false;   // NaN too
    return true;
}

bool car_pos(uint32_t impl, float* p)
{
    const uint32_t a = impl + s_mat_off + 0x30;
    p[0] = rdf(a);
    p[1] = rdf(a + 4);
    p[2] = rdf(a + 8);
    if (!(fabsf(rdf(a + 12) - 1.0f) < 1e-3f)) return false;
    for (int i = 0; i < 3; i++)
        if (!(fabsf(p[i]) < 1e6f)) return false;
    return true;
}

// The car's position in the camera's space (metres, divided by the camera matrix's scale).
void eye_pos(const float* m, const float* p, float scale, float* v)
{
    for (int i = 0; i < 3; i++) v[i] = (m[i] * p[0] + m[4 + i] * p[1] + m[8 + i] * p[2] + m[12 + i]) / scale;
}

float col_len(const float* m, int c) { return sqrtf(m[4 * c] * m[4 * c] + m[4 * c + 1] * m[4 * c + 1] + m[4 * c + 2] * m[4 * c + 2]); }
float cam_scale(const float* m) { return (col_len(m, 0) + col_len(m, 1) + col_len(m, 2)) / 3.0f; }

// [cut] The camera's place in the world, metres: the view is R p + t with R = s Q (Q a rotation), so the eye is at
// -Q^T t / s = -R^T t / s^2 (column-major: R[i][c] = m[4c + i]).
void cam_eye(const float* m, float s, float* p)
{
    for (int c = 0; c < 3; c++) p[c] = -(m[4 * c] * m[12] + m[4 * c + 1] * m[13] + m[4 * c + 2] * m[14]) / (s * s);
}

// [cut] Whether the camera jumped since the view's last ranking (kCutTurn, kCutMove, kCutGap).
bool camera_cut(const View* v, const float* cam, float scale, double t)
{
    if (t - v->rank_t >= kCutGap) return true;
    const float* p = v->cam;
    const float ps = cam_scale(p);
    if (!(ps > 0.01f && ps < 100.0f)) return true;
    // the two cameras' back axes in the world: each matrix's third row
    const float dot = (p[2] * cam[2] + p[6] * cam[6] + p[10] * cam[10]) / (ps * scale);
    if (!(dot > kCutTurn)) return true;
    float a[3], b[3];
    cam_eye(p, ps, a);
    cam_eye(cam, scale, b);
    const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return !(dx * dx + dy * dy + dz * dz < kCutMove * kCutMove);
}

View* view_of(uint32_t key, double t)
{
    if (s_shared) key = 0;
    View* lru = nullptr;
    for (int i = 0; i < s_nview; i++) {
        if (s_view[i].key == key) {
            s_view[i].used = t;
            return &s_view[i];
        }
        if (!lru || s_view[i].used < lru->used) lru = &s_view[i];
    }
    if (!s_shared) {
        if (t - s_churn_t0 > 1.0) {
            s_churn_t0 = t;
            s_churn_n = 0;
        }
        if (++s_churn_n > 8) {   // a new context word every frame: the words say nothing, one table for all
            s_shared = true;
            s_nview = 0;
            lru = nullptr;
            key = 0;
            if (s_probe) fprintf(stderr, "[carshadow-probe] the render context changes every frame: one ranking for all calls\n");
        }
    }
    View* v = s_nview < kViews ? &s_view[s_nview++] : lru;
    memset(v, 0, sizeof *v);
    v->key = key;
    v->used = t;
    v->rank_t = -1e9;
    return v;
}

Car* car_of(View* v, uint32_t impl, double t)
{
    for (int i = 0; i < v->n; i++)
        if (v->car[i].impl == impl) {
            v->car[i].seen = t;
            return &v->car[i];
        }
    if (v->n >= kMaxCars) return nullptr;   // full: this car is drawn
    Car* c = &v->car[v->n++];
    c->impl = impl;
    c->keep = 1;                            // a car seen for the first time is drawn until the next ranking,
    c->fresh = 1;                           // which then decides it at once (no hold: it has only just come)
    c->ahead = 0;
    c->d = -1.0f;
    c->fade = 1.0f;
    c->seen = t;
    c->pending = 0.0;
    return c;
}

// [fade] The scale a car's shadow call is drawn at for a fade value f: eased at both ends (smoothstep).
float fade_scale(float f) { return f * f * (3.0f - 2.0f * f); }

void rank(View* v, const float* cam, double t, int near_n, float dist, bool fade_on)
{
    // [fade] the time since this view's last ranking (0 at its first): how far each fade moves now
    const double since = v->rank_t > -1e8 && t > v->rank_t ? t - v->rank_t : 0.0;
    const float step = (float)(since / kFade);
    const float scale = cam_scale(cam);
    const bool scale_ok = scale > 0.01f && scale < 100.0f;
    // [cut] Against the view's last camera, before it is replaced. A view's first ranking is a cut too (its rank_t
    // starts far back) but not counted as a jump.
    bool cut = scale_ok && camera_cut(v, cam, scale, t);
    if (cut && v->rank_t > -1e8) {
        s_n_cuts++;
        if (t - v->cut_t0 > 1.0) {
            v->cut_t0 = t;
            v->cut_n = 0;
        }
        if (++v->cut_n > kCutMax) {
            if (t >= v->unsteady_until && s_probe)
                fprintf(stderr, "[carshadow-probe] more than %d camera jumps a second in one view: two cameras take turns"
                                " there, ranked by distance alone for a while\n", kCutMax);
            v->unsteady_until = t + kUnsteady;
        }
    }
    const bool steady = t >= v->unsteady_until;   // [cut] one camera: the in-view rule and cuts apply
    if (!steady) cut = cut && t - v->rank_t >= kCutGap;
    memcpy(v->cam, cam, sizeof v->cam);
    v->rank_t = t;
    s_n_ranks++;
    int w = 0;
    for (int i = 0; i < v->n; i++)
        if (t - v->car[i].seen < kForget) v->car[w++] = v->car[i];
    v->n = w;
    if (!scale_ok) {
        for (int i = 0; i < v->n; i++)
            v->car[i].keep = 1, v->car[i].fade = 1.0f, v->car[i].pending = 0.0, v->car[i].fresh = 0;
        return;
    }
    // Where each car is. "Yours" = the nearest car, in or out of view (in the cockpit and bumper views the camera
    // sits in or ahead of your car's middle).
    int nearest = -1;
    for (int i = 0; i < v->n; i++) {
        Car& c = v->car[i];
        float p[3], e[3];
        if (!car_pos(c.impl, p)) {          // not readable: drawn
            c.d = -1.0f;
            c.keep = 1;
            c.fade = 1.0f;
            c.pending = 0.0;
            c.fresh = 0;
            continue;
        }
        eye_pos(cam, p, scale, e);
        c.d = sqrtf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]);
        // [view] -z is ahead; a car in view stays so until kSeenOut behind the camera's plane (not across a cut)
        const bool was = c.ahead && !cut && !c.fresh;
        c.ahead = e[2] < (was ? kSeenOut : kSeenIn) ? 1 : 0;
        if (nearest < 0 || c.d < v->car[nearest].d) {
            nearest = i;
            memcpy(s_p_eye, e, sizeof e);
        }
    }
    // The others in order: [view] in view first (by distance alone while two cameras take turns), nearest first.
    int order[kMaxCars];
    float key[kMaxCars];
    int n = 0, n_ahead = 0, n_behind = 0;
    for (int i = 0; i < v->n; i++) {
        const Car& c = v->car[i];
        if (c.d < 0.0f || i == nearest) continue;
        if (c.ahead) n_ahead++;
        else n_behind++;
        const float k = steady && !c.ahead ? c.d + 1e6f : c.d;
        int j = n++;
        while (j > 0 && key[j - 1] > k) {
            order[j] = order[j - 1];
            key[j] = key[j - 1];
            j--;
        }
        order[j] = i;
        key[j] = k;
    }
    // The ones that would get the places with nothing kept from before: the first near_n within the distance
    // (10 % past it for a car that has its shadow, so a car on the line doesn't blink).
    const int places = near_n < 0 ? kMaxCars : near_n;
    int pick[kMaxCars], rest[kMaxCars];
    int np = 0, nr = 0;
    for (int r = 0; r < n; r++) {
        const Car& c = v->car[order[r]];
        const float lim = dist > 0.0f ? (c.keep && !c.fresh ? dist * 1.1f : dist) : 1e30f;
        if (!(c.d <= lim)) continue;
        if (np < places) pick[np++] = order[r];
        else rest[nr++] = order[r];
    }
    // [sticky] A car that has its shadow but is no longer among them (best first) takes back the place of the weakest
    // car that would newly get one, unless that car is clearly better: in view while it isn't, or 15 % nearer.
    // Not at a cut: then the new answers stand.
    if (!cut) {
        int k = np - 1;
        for (int r = 0; r < nr; r++) {
            const Car& h = v->car[rest[r]];
            if (!h.keep || h.fresh) continue;
            while (k >= 0 && v->car[pick[k]].keep && !v->car[pick[k]].fresh) k--;   // skip the ones keeping theirs
            if (k < 0) break;
            const Car& c = v->car[pick[k]];
            const bool better = steady && c.ahead != h.ahead ? c.ahead != 0 : c.d < h.d * kClearly;
            if (better) break;               // and every newcomer before it is better still
            pick[k--] = rest[r];
        }
    }
    bool on[kMaxCars] = {};
    if (nearest >= 0) on[nearest] = true;    // yours: never left out
    for (int k = 0; k < np; k++) on[pick[k]] = true;
    int kept = 0, fading = 0;
    float lastkept = -1.0f, firstout = -1.0f;
    for (int i = 0; i < v->n; i++) {
        Car& c = v->car[i];
        if (c.d < 0.0f) continue;            // not readable: drawn (above)
        // [fade] at once, not faded: your car's own shadow, a camera jump, a car just come
        const bool at_once = (i == nearest && on[i]) || cut || c.fresh;
        if (on[i] == (c.keep != 0)) {
            c.pending = 0.0;
        } else if (at_once) {
            c.keep = on[i] ? 1 : 0;          // at once: your car's own shadow, a camera jump, a car just come
            c.pending = 0.0;
            s_n_flips++;
        } else {
            if (c.pending == 0.0) c.pending = t;
            if (t - c.pending >= kHold) {
                c.keep = on[i] ? 1 : 0;
                c.pending = 0.0;
                s_n_flips++;
            }
        }
        // [fade] The shadow follows the answer: at once (as before) without the fade or where the answer came at
        // once; else it shrinks or grows by the time since the last ranking, kFade for the whole way.
        const float target = c.keep ? 1.0f : 0.0f;
        if (!fade_on || at_once) {
            c.fade = target;
        } else if (c.fade != target) {
            if (c.fade == 1.0f) s_n_fade_out++;
            else if (c.fade == 0.0f) s_n_fade_in++;
            c.fade = c.fade < target ? (c.fade + step < target ? c.fade + step : target)
                                     : (c.fade - step > target ? c.fade - step : target);
        }
        if (c.fade > 0.0f && c.fade < 1.0f) fading++;
        c.fresh = 0;
        if (c.keep) {
            kept++;
            if (c.d > lastkept) lastkept = c.d;
        } else if (firstout < 0.0f || c.d < firstout) {
            firstout = c.d;
        }
    }
    s_p_cars = v->n;
    s_p_kept = kept;
    s_p_fading = fading;
    s_p_ahead = n_ahead;
    s_p_behind = n_behind;
    s_p_unsteady = !steady;
    s_p_near = nearest >= 0 ? v->car[nearest].d : -1.0f;
    s_p_lastkept = lastkept;
    s_p_firstout = firstout;
    s_p_scale = scale;
}

void probe_tick(double t)
{
    if (s_p_t == 0.0) s_p_t = t;
    if (t - s_p_t < 1.0) return;
    fprintf(stderr, "[carshadow-probe] %.1f s: shadow calls %d, left out %d (%.0f %%), from another thread %d, camera not"
                    " readable %d; rankings %d, shadows switched %d; views %d%s; cars %d, kept %d; nearest %.1f m (eye"
                    " %.1f %.1f %.1f), furthest kept %.1f m, nearest left out %.1f m; camera scale %.3f; others in view"
                    " %d, behind %d; camera jumps %d%s\n",
            t - s_p_t, s_n_calls, s_n_out, s_n_calls ? 100.0 * s_n_out / s_n_calls : 0.0, s_n_other, s_n_badcam, s_n_ranks,
            s_n_flips, s_nview, s_shared ? " (shared)" : "", s_p_cars, s_p_kept, s_p_near, s_p_eye[0], s_p_eye[1],
            s_p_eye[2], s_p_lastkept, s_p_firstout, s_p_scale, s_p_ahead, s_p_behind, s_n_cuts,
            s_p_unsteady ? " (two cameras: by distance alone)" : "");
    // [fade] a second line, while the fade is on; [dither] with 2, what the renderer did with the marks this second
    // (tagged: shadow-map draws dithered; pipelines: dither pipelines made; no shadow map: marked draws elsewhere)
    if (s_fade.load(std::memory_order_relaxed)) {
        char dith[288];
        dith[0] = '\0';
        if (s_dither.load(std::memory_order_relaxed)) {
            unsigned long long st[4] = {0, 0, 0, 0};
            if (s_sd_state > 0) rsx_sd_stats(st);
            else memcpy(st, s_sd_last, sizeof st);
            const char* state = s_sd_state == 2 ? "on" : s_sd_state == 1 ? "on, not yet proven" : s_sd_state == 0 ? "not started"
                              : s_sd_state == -1 ? "off: not this renderer" : "off: nothing tagged";
            snprintf(dith, sizeof dith, "; lighter (%s): calls marked %d, shrunk instead (camera not exact) %d; renderer:"
                                        " marks seen %llu, draws tagged %llu, dither pipelines made %llu, marked draws into"
                                        " no shadow map %llu", state, s_n_marked, s_n_inexact, st[0] - s_sd_last[0],
                     st[1] - s_sd_last[1], st[2] - s_sd_last[2], st[3] - s_sd_last[3]);
            memcpy(s_sd_last, st, sizeof st);
        }
        fprintf(stderr, "[carshadow-probe] fade: cars fading now %d; fades started: in %d, out %d; calls drawn shrunk %d, left"
                        " out as too small %d; put back: camera %d, camera changed meanwhile %d, current matrix moved %d,"
                        " wheel modelviews written again %d, not drawn by the game (outside the layer) %d; modelview not the"
                        " active mode %d; end missed %d%s\n",
                s_p_fading, s_n_fade_in, s_n_fade_out, s_n_shrunk, s_n_tiny, s_n_back, s_n_notback, s_n_moved, s_n_wheels,
                s_n_undrawn, s_n_notmv, s_n_lost, dith);
    }
    s_n_calls = s_n_out = s_n_other = s_n_ranks = s_n_flips = s_n_badcam = s_n_cuts = 0;
    s_n_fade_in = s_n_fade_out = s_n_shrunk = s_n_tiny = s_n_back = s_n_notback = s_n_moved = s_n_wheels = s_n_notmv = 0;
    s_n_lost = s_n_undrawn = s_n_marked = s_n_inexact = 0;
    s_p_t = t;
}

void note_bad_camera()
{
    static int run;
    static bool said;
    s_n_badcam++;
    if (++run < 600 || said) return;
    said = true;
    fprintf(stderr, "[carshadow] the camera can't be read here (matrix stack 0x%08X +0x%X): every car keeps its shadow\n",
            s_gl, s_top_off);
}

}  // namespace

// For gt5_carlod.cpp, once at load, with CallShadowRender's render code and TOC (the descriptor's two words, read
// before carlod points the descriptor at its wrapper).
extern "C" void gt5_carshadow_refresh(void);
extern "C" void gt5_carshadow_init(uint32_t code, uint32_t toc)
{
    const char* p = getenv("GT5_CARSHADOW_PROBE");
    s_probe = p && p[0] == '1';
    s_ab = ps3_ab_on("carshadow") >= 0;
    s_code = code;
    const bool mat = in_image(code) && find_car_matrix(code, toc);
    const bool cam = mat && find_view_copy();
    s_found = mat && cam;
    // [fade] the wheel set-up; the modelview's descriptor sits just after the active-mode word (G + s_top_off - 4)
    if (!(s_found && s_top_off >= 4 && find_wheels(code))) s_whl_code = 0;
    if (s_probe) {
        fprintf(stderr, "[carshadow-probe] shadow call 0x%08X (toc 0x%08X): car matrix %s+0x%X, matrix stack 0x%08X (%s),"
                        " current matrix +0x%X, stored view +0x%X%s\n", code, toc, mat ? "" : "NOT FOUND ", s_mat_off,
                s_gl, s_via, s_top_off, s_view_off, cam ? "" : " (copy NOT FOUND)");
        if (s_whl_code)
            fprintf(stderr, "[carshadow-probe] fade: wheel set-up 0x%08X, wheel world matrices +0x%X, their stored modelviews"
                            " +0x%X, 4 wheels 0x%X apart; active matrix mode at stack +0x%X\n", s_whl_code, s_whl_world,
                    s_whl_stored, s_whl_stride, s_top_off - 4);
        else
            fprintf(stderr, "[carshadow-probe] fade: the wheel set-up isn't found here: car shadows switch at once\n");
    }
    gt5_carshadow_refresh();
}

// Reads the settings (gt5_carlod.cpp's callbacks call it).
extern "C" void gt5_carshadow_refresh(void)
{
    const double n = gt5_setting_float("PS3_CAR_SHADOW_NEAR", -1.0);
    const double d = gt5_setting_float("PS3_CAR_SHADOW_DIST", 0.0);
    // [fade] 0 (unset) = at once, as before; 1 (or anything else) = the shrink; [dither] 2 = lighter
    const double fd = gt5_setting_float("PS3_CAR_SHADOW_FADE", 0.0);
    int near_n = (n == n && n > -0.5) ? (int)lround(n) : -1;
    if (near_n > kMaxCars - 2) near_n = -1;
    const float dist = (d == d && d > 0.0) ? (float)(d < 5.0 ? 5.0 : (d > 5000.0 ? 5000.0 : d)) : 0.0f;
    const bool want = near_n >= 0 || dist > 0.0f;
    const bool fade = s_found && s_whl_code && !(fd == fd && fabs(fd) < 0.5);
    const bool dither = fade && fd == fd && fd >= 1.5 && fd < 2.5;
    static int said_near = -1;
    static float said_dist = 0.0f;
    static bool said_missing, said_fade, said_dither;
    if (want && !s_found) {
        if (!said_missing) {
            said_missing = true;
            fprintf(stderr, "[carshadow] car shadows by distance can't be used with this executable (the shadow call's"
                            " car matrix or the camera isn't found): PS3_CAR_SHADOW_NEAR and PS3_CAR_SHADOW_DIST ignored\n");
        }
    } else if (near_n != said_near || dist != said_dist || (want && (fade != said_fade || dither != said_dither))) {
        char who[96];
        if (near_n < 0 && dist <= 0.0f) snprintf(who, sizeof who, "every car");
        else if (near_n < 0) snprintf(who, sizeof who, "every car within %.0f m, and yours", dist);
        else if (near_n == 0) snprintf(who, sizeof who, "only yours");
        else if (dist <= 0.0f) snprintf(who, sizeof who, "yours and the %d nearest", near_n);
        else snprintf(who, sizeof who, "yours and the %d nearest within %.0f m", near_n, dist);
        // [view] the rule, in a few words, when a count picks the cars
        const char* rule = near_n > 0 ? "; cars in view first, behind the camera only with places left; a car keeps"
                                        " its shadow until another is clearly nearer" : "";
        // [fade] how a shadow comes and goes
        const char* how = !want ? "" : dither ? "; a shadow fades out or in over half a second, drawn lighter"
                                                " (PS3_CAR_SHADOW_FADE=2)"
                                   : fade ? "; a shadow shrinks away or grows back over half a second"
                                   : s_whl_code ? "; a shadow comes and goes at once (PS3_CAR_SHADOW_FADE=1 shrinks it, 2 fades it lighter)"
                                                : "; a shadow comes and goes at once (no fade with this executable)";
        fprintf(stderr, "[carshadow] car shadows: %s (\"yours\" = the car nearest the camera%s%s; shadow call 0x%08X, car"
                        " matrix +0x%X, matrix stack 0x%08X +0x%X)\n", who, rule, how, s_code, s_mat_off, s_gl, s_top_off);
        said_near = near_n;
        said_dist = dist;
        said_fade = fade;
        said_dither = dither;
    }
    s_near.store(near_n, std::memory_order_relaxed);
    s_dist.store(dist, std::memory_order_relaxed);
    s_fade.store(fade, std::memory_order_relaxed);
    // [dither] the calls' thread starts over at its next call (dither_ready); the walker's marks off at once when not 2
    if (s_dither.exchange(dither, std::memory_order_relaxed) != dither) {
        if (!dither) rsx_sd_enable(0);
        s_dither_gen.fetch_add(1, std::memory_order_release);
    }
}

// Whether gt5_carlod.cpp should ask (and so wrap its shadow call even with PS3_CAR_DETAIL at 100).
extern "C" int gt5_carshadow_active(void)
{
    return s_found && (s_near.load(std::memory_order_relaxed) >= 0 || s_dist.load(std::memory_order_relaxed) > 0.0f || s_ab);
}

// For the in-game menu: whether the two rows can act here.
extern "C" int gt5_carshadow_found(void) { return s_found ? 1 : 0; }

// [gov] gt5_governor.cpp's cap, through gt5_carlod_gov_caps (which also makes car_render ask here while it is set):
// your car and at most n nearest cast shadows, -1 = no cap. The player's PS3_CAR_SHADOW_NEAR, when lower, still
// counts; PS3_CAR_SHADOW_DIST still applies. Read at the next ranking (0.1 s), then each car's 0.3 s hold.
extern "C" void gt5_carshadow_gov_near(int n)
{
    s_gov_near.store(n < 0 ? -1 : (n > kMaxCars - 2 ? kMaxCars - 2 : n), std::memory_order_relaxed);
}

// From gt5_carlod.cpp's car_render, for CallShadowRender (r3 = the call object, r4 = the render context), before
// the game's render. 1 = leave this car out of this shadow layer. [fade] On 0 for a car whose shadow is fading, the
// shrink is noted for gt5_carshadow_fade_begin, which carlod calls next.
extern "C" int gt5_carshadow_skip(ppu_context* ctx)
{
    t_pend_impl = 0;   // [fade] nothing noted for this call yet
    t_pend_level = 0;
    if (!s_found) return 0;
    int near_n = s_near.load(std::memory_order_relaxed);
    const int gov_n = s_gov_near.load(std::memory_order_relaxed);   // [gov] automatic detail: the fewer cars of the two
    if (gov_n >= 0 && (near_n < 0 || gov_n < near_n)) near_n = gov_n;
    float dist = s_dist.load(std::memory_order_relaxed);
    if (s_ab) {
        const int ab = ps3_ab_on("carshadow");
        if (ab == 0) return 0;                                       // the A/B's "off" half: the game's picture
        if (ab > 0 && near_n < 0 && !(dist > 0.0f)) near_n = 3;
    }
    if (near_n < 0 && !(dist > 0.0f)) return 0;
    const void* me = &t_tag;
    const void* owner = s_owner.load(std::memory_order_relaxed);
    if (owner != me) {
        const void* expect = nullptr;
        if (owner != nullptr || !s_owner.compare_exchange_strong(expect, me)) {
            s_n_other++;                                             // (racy count, probe only)
            return 0;                                                // another thread: drawn
        }
    }
    fade_lost();   // [fade] the camera as the game has it, before it is read
    const uint32_t self = (uint32_t)ctx->gpr[3];
    if (!heap_ptr(self)) return 0;
    const uint32_t impl = rd32(self + 4);
    if (!heap_ptr(impl)) return 0;
    float cam[16];
    if (!read_camera(cam)) {
        note_bad_camera();
        return 0;
    }
    const double t = now_s();
    const bool fade_on = s_fade.load(std::memory_order_relaxed);
    View* v = view_of((uint32_t)ctx->gpr[4], t);
    // Ranked first: rank() drops old cars and moves the table's entries. A car new to the table is drawn until the
    // next ranking (the next frame), so all layers of this frame agree about it too.
    if (memcmp(cam, v->cam, sizeof cam) != 0 || t - v->rank_t >= 0.1) rank(v, cam, t, near_n, dist, fade_on);
    Car* c = car_of(v, impl, t);
    s_n_calls++;
    bool out = c && !c->keep;
    // [fade] With the fade the value from the ranking decides (so every layer of a frame draws the same size): whole,
    // shrunk (between the two ends: fade_begin), or left out (0, or shrunk to almost nothing).
    if (c && fade_on) {
        if (c->fade >= 1.0f) {
            out = false;
        } else {
            const float sc = fade_scale(c->fade > 0.0f ? c->fade : 0.0f);
            // [dither] lighter: 16ths of the shadow, the same eased value; 0 is left out, 16 drawn as it is
            const int level = dither_ready() ? (int)lroundf(sc * kDitherLevels) : -1;
            out = level < 0 ? sc < kMinScale : level == 0;
            if (out) {
                if (c->fade > 0.0f) s_n_tiny++;
            } else if (level < kDitherLevels) {
                t_pend_impl = impl;
                t_pend_scale = sc;
                t_pend_level = level > 0 ? level : 0;
            }
        }
    }
    if (out) s_n_out++;
    if (s_probe) probe_tick(t);
    return out ? 1 : 0;
}

// [fade] From gt5_carlod.cpp's car_render right after gt5_carshadow_skip gave 0, outermost call only, before the
// game's render: for a car whose shadow is fading, the current modelview (the camera here) becomes camera x scale
// about the car's position, so the call draws the car (body, wheels, driver: all under it) shrunk into the shadow map.
// 1 = shrunk: gt5_carshadow_fade_end must follow the render. 0 = draw as it is. -1 = leave it out of this layer
// (a fading car whose shrink can't be written: a missing small shadow for one layer is less seen than a whole one).
extern "C" int gt5_carshadow_fade_begin(ppu_context* ctx)
{
    const uint32_t impl = t_pend_impl;
    const float sc = t_pend_scale;
    const int level = t_pend_level;
    t_pend_impl = 0;
    t_pend_level = 0;
    if (!impl) return 0;
    if (rd32((uint32_t)ctx->gpr[3] + 4) != impl) return 0;   // not the call skip() noted (can't happen)
    fade_lost();   // (skip() has done it already; for safety)
    // The modelview must be the active matrix mode (MatrixMode keeps its descriptor's address at the word before it).
    if (rd32(s_gl + s_top_off - 4) != s_gl + s_top_off) {
        s_n_notmv++;
        return -1;
    }
    float cam[16], pos[3];
    if (!read_camera(cam) || !car_pos(impl, pos)) return -1;
    const uint32_t p = rd32(s_gl + s_top_off);
    // [dither] The mark: the camera as it is but for its last element. Only on a last row of exactly 0 0 0 1 (zeros of
    // either sign), so every product's last row is exactly 0 0 0 mark; else this call shrinks.
    if (level > 0) {
        if ((rd32(p + 12) & 0x7FFFFFFFu) == 0 && (rd32(p + 28) & 0x7FFFFFFFu) == 0 && (rd32(p + 44) & 0x7FFFFFFFu) == 0 &&
            rd32(p + 60) == kOne) {
            memcpy(s_f_orig, vm_base + p, 64);
            for (int w = 0; w < 4; w++) memcpy(s_f_wheel[w], vm_base + impl + s_whl_stored + w * s_whl_stride, 64);
            const uint32_t mark = __builtin_bswap32(kMarkBase + (uint32_t)level);
            memcpy(vm_base + p + 60, &mark, 4);
            memcpy(s_f_written, vm_base + p, 64);
            memcpy(s_f_cam, cam, sizeof cam);
            s_f_p = p;
            s_f_impl = impl;
            s_f_mark = kMarkBase + (uint32_t)level;
            s_n_marked++;
            s_sd_marked_total++;
            return 1;
        }
        s_n_inexact++;
    }
    // camera x S, S = translate(pos) x scale(sc) x translate(-pos): the car shrinks about its own position, which
    // stays where it is (so the game's box test inside the call sees the same centre)
    float s[16] = {sc, 0, 0, 0, 0, sc, 0, 0, 0, 0, sc, 0, (1.0f - sc) * pos[0], (1.0f - sc) * pos[1], (1.0f - sc) * pos[2], 1};
    float shrunk[16];
    mat_mul(cam, s, shrunk);
    memcpy(s_f_orig, vm_base + p, 64);
    for (int w = 0; w < 4; w++) memcpy(s_f_wheel[w], vm_base + impl + s_whl_stored + w * s_whl_stride, 64);
    for (int i = 0; i < 16; i++) wrf(p + 4 * i, shrunk[i]);
    memcpy(s_f_written, vm_base + p, 64);
    memcpy(s_f_cam, cam, sizeof cam);
    s_f_p = p;
    s_f_impl = impl;
    s_f_mark = 0;
    s_n_shrunk++;
    return 1;
}

// [fade] After the game's render of a call fade_begin shrank (or [dither] marked): the camera put back (if the matrix
// still holds what was written), and the wheels' stored modelviews the call wrote from the changed camera written
// again as the game's own call leaves them (the main pass's wheel draws read them back): camera x the wheel's world
// matrix after a shrink; after a mark only the last element differs (the camera's rows 0-2 are the game's, and the
// product's last row is 0 0 0 mark), so 1.0f goes back there and the rest stays the game's own bits.
// The wheel set-up runs after the game's own test inside the call (1.00: 0x002FAA2C bl 0x002F925C, a 20 m sphere at
// the car against this layer's view, then 0x002FAA44 bl 0x002F6B74): for a car outside the layer the call draws
// nothing and stores nothing, so nothing is written again (counted as "not drawn by the game").
extern "C" void gt5_carshadow_fade_end(ppu_context* ctx)
{
    (void)ctx;
    const uint32_t p = s_f_p, impl = s_f_impl, mark = s_f_mark;
    if (!p) return;
    s_f_p = 0;
    if (rd32(s_gl + s_top_off) != p) s_n_moved++;
    if (memcmp(vm_base + p, s_f_written, 64) == 0) {
        memcpy(vm_base + p, s_f_orig, 64);
        s_n_back++;
    } else {
        s_n_notback++;
    }
    int stored = 0;
    for (int w = 0; w < 4; w++) {
        const uint32_t st = impl + s_whl_stored + w * s_whl_stride, wm = impl + s_whl_world + w * s_whl_stride;
        if (memcmp(vm_base + st, s_f_wheel[w], 64) == 0) continue;   // not written by this call (its test said no)
        stored++;
        if (mark) {
            if (rd32(st + 60) == mark) {
                const uint32_t one = __builtin_bswap32(kOne);
                memcpy(vm_base + st + 60, &one, 4);
                s_n_wheels++;
            }
            continue;
        }
        float world[16], mv[16];
        for (int i = 0; i < 16; i++) world[i] = rdf(wm + 4 * i);
        mat_mul(s_f_cam, world, mv);
        for (int i = 0; i < 16; i++) wrf(st + 4 * i, mv[i]);
        s_n_wheels++;
    }
    if (!stored) s_n_undrawn++;
}
