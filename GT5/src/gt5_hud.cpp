// The game's own race display: which speedometer it shows, its pieces out at the edges of a wide picture, and ([hudlay])
// each piece moved, sized, faded or hidden as the player placed it.
//
// GT5_HUD_METER   dials   = the two round dials (speed, revs), also in the views where the game has its digital row
//                 digital = the digital row (speed, gear, bar rev counter), also where the game has the dials
//                 unset   = the game's choice: the dials in the bumper view, the row in the others
// GT5_HUD_WIDE    1       = with a picture wider than 16:9 the display's left pieces move out to the left edge and
//                           its right pieces to the right edge, with the margin they have at 16:9
//                 half    = half of the way (for a very wide screen)
//                 unset   = the game's own places, in a 16:9 block in the middle
// GT5_HUD_THEME, GT5_HUD_LAYOUT ([hudlay], gt5_hud_layout.cpp): where each piece goes, how big, how strong, or none.
// GT5_HUD_NAMES   cars    = the running order names the cars, not their drivers (gt5_passcard.cpp; here: 1.00's rows)
// All follow the settings registry, so the in-game menu changes them while a race runs. Unset, nothing here touches
// the game.
//
// The speedometer. The race display's state, filled in each tick (Europe 1.00 0x001864AC, Europe and US 2.11
// 0x0018BD10), says which view it is for: the dials are shown for the bumper view, the row for any other. The answer
// comes from the camera's status object (GTCamera::DirectRaceCameraStatus, vtable slot 26; Europe 1.00 0x00511668, 2.11
// 0x0046FB08). Here that function's descriptor is pointed at a host function that runs the game's and, for the race
// display only, answers another view. The game then lays its display out as it does in that view: nothing is drawn here.
//
// The edges. The display is a tree of widgets on a 1920 x 1080 canvas, placed by the game's race script
// (OnboardMeterRoot: sLayoutHD, and sLayoutSD for a 4:3 TV, which is the same with the left pieces 240 further right
// and the right ones 240 further left). A native class, GTMENU::mRaceDisplayFace, fills them in each frame. Wider than
// 16:9 the canvas goes on to both sides (gt5_widescreen.cpp), and the pieces stay where they are. Here the class's
// update is wrapped: after it, the pieces of the left group (lap and position, course map, tyres, fuel, pedals, speed)
// get -d and those of the right group (times, the list of drivers, gear, rev counter, boost) +d on their own x, with
// d = how far the canvas goes on beyond 16:9. Their text, pictures and clip windows are placed from that x and move
// with it. (Not translate_x, the script's attribute for moving a widget: text that is drawn from a stored picture,
// like the drivers' names, doesn't follow it.) The page they are on cuts what it holds to 1920 x 1080, so it is drawn
// without that cut while they are moved. The x the game itself put there is kept and added to, and comes back when the
// setting is taken away. Only the ordinary display of one player's race is moved: split screen and the other displays
// the class serves (the start screen's lap header, the online spectator's) are left alone. The dials, the G bar, the
// mirror, the messages and the adjusting sliders are in the middle and stay there.
//
// [hudlay] The pieces one by one. The display's widgets are the ones its fill-in code asks the game's search for by
// name (Europe 1.00 0x000484E8): InfoLeft (position, lap), InfoRight (times; the list of drivers is its RacerPane),
// Info (the lap time in the middle), MapClip (the course map), Panel (the round dials), Parette (the digital row: Tire,
// Gas, Input, speed, gear / Indicator, Tacho, Boost, Gmonitor) and WongWay (the wrong-way sign). After the update:
//   - across and down are added to the widget's own x and y, as the edges' move above (the two add up);
//   - size is the widget's scale (the script's scale_x / scale_y), around a point of its box (the script's
//     center_x / center_y: the corner the piece sits in for the groups that cover the whole canvas);
//   - opacity is the widget's opacity times the player's percent;
//   - hidden clears the widget's visible flag (the script's visible).
// Each value the game itself put there is kept and changed from, and comes back when the player's goes. Where a widget
// keeps them: read in the five executables' widget code (the attribute setters; Europe 1.00 and Asia 1.00 the same,
// Europe and US 2.11 and Europe 2.17 the same, Asia 2.01 its own), and checked at start by finding those setters' code;
// a release whose code doesn't match moves its pieces but doesn't size, fade or hide them (one log line).
// The rear-view mirror is part of the 3D picture, not of this display: it isn't one of the pieces.
//
// Found, not fixed: the classes by their type names, the slots of the update and of a page's drawing by their code, the
// widgets' places in the object and the function that finds a widget by name from the code that fills them in, and
// where a widget keeps its x and its parent from the widgets themselves, the first time they are moved. Checked on the
// five executables at hand (Europe 1.00, Asia 1.00, Asia 2.01, Europe and US 2.11, Europe 2.17). One that has none of
// it is logged and left alone.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <initializer_list>
#include <iterator>

#include "gt5_find.h"
#include "gt5_hud_layout.h"
#include "gt5_menufill.h"
#include "gt5_showcar.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" float ps3_display_aspect(void);
extern "C" int ps3_display_wide(void);
// The settings registry (ps3recomp runtime/settings/gt5_settings.h).
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);
extern "C" void gt5_stepblend_hud(uint32_t state);     // gt5_stepblend.cpp: the needles between two steps, above 60
extern "C" int gt5_passcard_rows(void);                // gt5_passcard.cpp: the running order names the cars, and a row's name
extern "C" int gt5_passcard_row(uint32_t slot, char out[32]);
extern "C" void gt5_hudlay_listen(void (*fn)(void));   // gt5_hud_layout.cpp: called after what is in force changed

// The lifted function table (generated/ppu_recomp_table.cpp): guest address -> lifted function.
struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

typedef void (*Lifted)(ppu_context*);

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

// A flag word the game changes with lwarx / stwcx.: set or clear bits in one go (the bits as the game has them).
void flags_or(uint32_t ea, uint32_t bits) { __atomic_fetch_or((uint32_t*)(vm_base + ea), __builtin_bswap32(bits), __ATOMIC_SEQ_CST); }
void flags_and(uint32_t ea, uint32_t bits) { __atomic_fetch_and((uint32_t*)(vm_base + ea), __builtin_bswap32(bits), __ATOMIC_SEQ_CST); }

int32_t simm(uint32_t w) { return (int32_t)(int16_t)(w & 0xFFFFu); }

// A pointer the game could hold (its image or its heap, 0x60000000 and up on GT5).
bool ptr_ok(uint32_t p) { return p >= 0x10000u && p < 0xF0000000u && !(p & 3); }

Lifted lifted(uint32_t code)
{
    for (uint64_t i = 0; code && i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

void run(ppu_context* ctx, Lifted fn)
{
    fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

// ---- which speedometer (GT5_HUD_METER) ------------------------------------------------------------------------

// The view's status object says which view it is: 0 bumper, 1 cockpit, 2 roof, 3 and 4 from outside. The code that
// fills in the race display's state for a frame asks it and keeps the answer (1.00 in other numbers) as the display's
// kind: 0 = the round dials, anything else = the digital row. Other code asks the same thing for other reasons, so
// only that one caller, known by its return address, hears another view. 2.xx asks a second time: a car without a
// cockpit of its own has the dials in the cockpit view.
const int kViewSlot = 26;                 // DirectRaceCameraStatus: which view
const int kBumper = 0, kCockpit = 1, kRoof = 2;

std::atomic<int> s_meter{-1};             // 0 = dials, 1 = digital, -1 = the game's choice
uint32_t s_meter_opd;                     // the function's descriptor; 0 = not found
uint32_t s_meter_ask, s_meter_ask2;       // where it returns to: the display's question, and 2.xx's second one
Lifted s_meter_game;
bool s_meter_wrapped;

void view_kind(ppu_context* ctx)
{
    const uint32_t from = (uint32_t)ctx->lr;
    run(ctx, s_meter_game);
    const int want = s_meter.load(std::memory_order_relaxed);
    if (want < 0) return;
    const int32_t view = (int32_t)ctx->gpr[3];
    if (from == s_meter_ask) {
        if (want == 0) ctx->gpr[3] = kBumper;
        else if (view == kBumper) ctx->gpr[3] = kRoof;
    } else if (from == s_meter_ask2 && want == 1 && view == kCockpit) {
        ctx->gpr[3] = kRoof;
    }
}

// Is the call whose bctrl is at ea one of the table's slot `at`?
bool calls_slot(uint32_t ea, uint32_t at)
{
    for (uint32_t k = 1; k < 10; k++) {
        const uint32_t w = rd32(ea - 4 * k);
        if ((w >> 26) == 32 && (w & 0xFFFFu) == at && ((w >> 16) & 31) > 2) return true;
    }
    return false;
}

// The function: lwz r9,0x14(r3) / lwz r0,0x164(r9) / cmplwi cr7,r0,5, the same on every release. Who asks:
//   1.00   cmpwi r3,1 / beq / bgt / cmpwi r3,0 right after the call;
//   2.xx   the answer goes into the state as it is (stb r3,2(rX)); the second one: cmpwi r3,1 / bne, then
//          stb rY,2(rX) / sth r3,0(rX).
void find_meter()
{
    const uint32_t vt = gt5_find_vtable("N8GTCamera22DirectRaceCameraStatusE");
    const uint32_t opd = vt ? gt5_find_slot_opd(vt, kViewSlot) : 0;
    const uint32_t code = opd ? gt5_find_opd_code(opd) : 0;
    if (!code || rd32(code) != 0x81230014u || rd32(code + 4) != 0x80090164u || rd32(code + 8) != 0x2B800005u) return;
    s_meter_game = lifted(code);
    if (!s_meter_game) return;
    int asks = 0, asks2 = 0;
    const gt5_find_segs* segs = gt5_find_segments();
    for (uint32_t ea = segs->code_lo + 64; ea + 96 <= segs->code_hi; ea += 4) {
        if (rd32(ea) != 0x4E800421u || !calls_slot(ea, 4 * kViewSlot)) continue;   // bctrl
        const uint32_t at = rd32(ea + 4) == 0xE8410028u ? ea + 8 : ea + 4;         // ld r2,0x28(r1)
        bool ask = rd32(at) == 0x2F830001u && (rd32(at + 4) >> 16) == 0x419Eu && (rd32(at + 8) >> 16) == 0x419Du &&
                   rd32(at + 12) == 0x2F830000u;
        for (uint32_t k = 0; !ask && k < 6; k++) ask = (rd32(at + 4 * k) & 0xFFE0FFFFu) == 0x98600002u;
        if (ask) {
            asks++;
            s_meter_ask = ea + 4;
        } else if (rd32(at) == 0x2F830001u && (rd32(at + 4) >> 16) == 0x409Eu) {
            for (uint32_t k = 2; k < 12; k++) {
                const uint32_t w = rd32(at + 4 * k), x = rd32(at + 4 * k + 4);
                if ((w >> 26) != 38 || (w & 0xFFFFu) != 2 || (x & 0xFFE0FFFFu) != 0xB0600000u) continue;
                asks2++;
                s_meter_ask2 = ea + 4;
                break;
            }
        }
    }
    if (asks != 1) return;
    if (asks2 != 1) s_meter_ask2 = 0;
    s_meter_opd = opd;
    ppu_register_function(opd, view_kind);   // under the descriptor's address: nothing calls it until meter_refresh
}

void meter_refresh()
{
    const int want = gt5_setting_is("GT5_HUD_METER", "dials") ? 0 : gt5_setting_is("GT5_HUD_METER", "digital") ? 1 : -1;
    if (want < 0 && !s_meter_wrapped) return;   // the game as it is
    if (!s_meter_opd) {
        static bool said;
        if (!said) fprintf(stderr, "[hud] the views' speedometer isn't found in this executable: GT5_HUD_METER ignored\n");
        said = true;
        return;
    }
    const int was = s_meter.exchange(want);
    if (!s_meter_wrapped) {
        wr32(s_meter_opd, s_meter_opd);
        s_meter_wrapped = true;
    }
    if (was != want)
        fprintf(stderr, "[hud] speedometer: %s\n", want == 0 ? "round dials" : want == 1 ? "digital" : "the game's choice");
}

// ---- the pieces: at the edges (GT5_HUD_WIDE) and as placed ([hudlay]) -------------------------------------------

// The widgets the object keeps for itself (its fill-in code stores what the game's search found for these names).
enum { R_INFOLEFT, R_INFORIGHT, R_INFO, R_MAPCLIP, R_PANEL, R_PARETTE, R_WONGWAY, kRoots };
const char* const k_root_name[kRoots] = { "InfoLeft", "InfoRight", "Info", "MapClip", "Panel", "Parette", "WongWay" };
uint32_t s_root_at[kRoots];               // their places in the implementation object

// A widget that may be moved: one the object keeps, or one found by name under it. side: the edges' group (-1 left,
// 1 right, 0 stays in the middle); piece: [hudlay] the layout's piece (-1 none).
struct Target {
    int root;
    const char* child;
    int side;
    int piece;
    uint32_t name_ea;    // child: the name's address, for the game's search
    uint32_t widget;     // the widget last seen
    // what the game put there and what was put there instead (the game's values come back when the player's go)
    float base_x, out_x, base_y, out_y;
    float base_sx, base_sy, base_cx, base_cy, out_sx, out_sy;
    float base_op, out_op;
    bool moved, sized, faded, hid;
    bool vis_game;       // hidden: whether the game had it shown (what comes back)
};
Target s_t[40];
int s_nt;

void add_target(int root, const char* child, int side, int piece)
{
    for (int i = 0; i < s_nt; i++) {
        Target& t = s_t[i];
        if (t.root == root && ((!t.child && !child) || (t.child && child && !strcmp(t.child, child)))) {
            if (side) t.side = side;
            if (piece >= 0) t.piece = piece;
            return;
        }
    }
    if (s_nt >= (int)(sizeof s_t / sizeof s_t[0])) return;
    Target& t = s_t[s_nt++];
    memset(&t, 0, sizeof t);
    t.root = root;
    t.child = child;
    t.side = side;
    t.piece = piece;
}

void make_targets()
{
    // the edges' pieces, as before: the three groups the object keeps, and the digital row's parts
    add_target(R_INFOLEFT, nullptr, -1, -1);
    add_target(R_MAPCLIP, nullptr, -1, -1);
    add_target(R_INFORIGHT, nullptr, 1, -1);
    for (const char* c : {"Tire", "Gas", "Input", "speed"}) add_target(R_PARETTE, c, -1, -1);
    for (const char* c : {"gear", "Indicator", "Tacho", "Boost"}) add_target(R_PARETTE, c, 1, -1);
    // [hudlay] the layout's pieces of the game
    for (int p = 0; p < gt5_hudlay_count(); p++) {
        const Gt5HudPieceInfo* in = gt5_hudlay_info(p);
        if (in->kind != GT5_HUDP_GAME || !in->widget) continue;
        int root = -1;
        for (int r = 0; r < kRoots; r++)
            if (!strcmp(k_root_name[r], in->widget)) root = r;
        if (root < 0 || !s_root_at[root]) continue;   // not found in this executable: that piece stays as the game has it
        if (!in->child[0]) add_target(root, nullptr, 0, p);
        for (const char* c : in->child)
            if (c) add_target(root, c, 0, p);
    }
}

// Where a widget keeps what the script's attributes set, by release (the attribute setters' code; see the top).
struct Fields {
    uint32_t opacity, center, scale;      // floats (center, scale: x then y)
    uint32_t vis_word, vis_bit;           // the visible flag
    uint32_t dirty_word, dirty_bit;       // "the transform changed" (scale and center setters set it)
    uint32_t vchg_word, vchg_bit;         // "visible changed" (the visible setter sets it)
};
const Fields kFields100 = { 0x114, 0xD0, 0xF0, 0x140, 0x00020000u, 0x140, 0x00400000u, 0x144, 0x200 };
const Fields kFields211 = { 0x6C, 0xCC, 0xDC, 0x10C, 0x4000u, 0x108, 1u, 0x108, 2u };
const Fields kFields201 = { 0x6C, 0xCC, 0xDC, 0x104, 0x4000u, 0x100, 1u, 0x100, 2u };
const Fields* s_f;                        // nullptr: this release's widget code didn't match: no size, fade, hide

// The setters' code. Size: addi rX,r3,<dirty word> next to stfs f1,<scale>(r3) and, a few words on, the dirty bit set
// (1.00: oris rX,rY,0x40; 2.xx: ori rX,rY,1), for scale_x and scale_y and center_x. Opacity: fsel then
// stfs fN,<opacity>(r3) / blr. Visible: 1.00 addi r0,r3,0x140 / cmpwi cr7,r4,0 ... ori r0,r0,0x200 (0x144); 2.xx
// rldimi r0,r4,14,49 / std r0,<flags>(r3) / blr.
bool fields_match(const Fields& f)
{
    const gt5_find_segs* segs = gt5_find_segments();
    const bool v100 = f.dirty_bit == 0x00400000u;
    int sized = 0, opac = 0, vis = 0;
    for (uint32_t ea = segs->code_lo + 8; ea + 48 <= segs->code_hi; ea += 4) {
        const uint32_t w = rd32(ea);
        if ((w & 0xFC1FFFFFu) == (0x38030000u | f.dirty_word)) {                                  // addi rX,r3,dirty
            const uint32_t x = rd32(ea + 4);
            const bool st = x == (0xD0230000u | f.scale) || x == (0xD0230000u | (f.scale + 4)) || x == (0xD0230000u | f.center);
            if (st) {
                for (uint32_t k = 2; k < 10; k++) {
                    const uint32_t y = rd32(ea + 4 * k);
                    if (v100 ? (y & 0xFC00FFFFu) == 0x64000040u : (y & 0xFC00FFFFu) == 0x60000001u) { sized++; break; }
                }
            }
            if (v100 && rd32(ea + 4) == 0x2F840000u)                                              // cmpwi cr7,r4,0
                for (uint32_t k = 2; k < 32; k++)                                                 // (27 words on)
                    if (rd32(ea + 4 * k) == 0x60000200u) { vis++; break; }
        }
        if ((w & 0xFC1FFFFFu) == (0xD0030000u | f.opacity) && rd32(ea + 4) == 0x4E800020u &&    // stfs fN,op(r3); blr
            (rd32(ea - 4) >> 26) == 63 && ((rd32(ea - 4) >> 1) & 0x1F) == 23)                     // fsel
            opac++;
        if (!v100 && w == 0x7880746Cu && rd32(ea + 4) == (0xF8030000u | f.dirty_word) && rd32(ea + 8) == 0x4E800020u)
            vis++;
    }
    return sized >= 3 && opac >= 1 && vis >= 1;
}

void find_fields()
{
    const int rel = gt5_find_release();
    const Fields* f = rel == GT5_REL_EU100 || rel == GT5_REL_AS100 ? &kFields100
                    : rel == GT5_REL_211 || rel == GT5_REL_217    ? &kFields211
                    : rel == GT5_REL_AS201                         ? &kFields201 : nullptr;
    if (!f) {                                 // not one of the five: whichever matches
        for (const Fields* g : {&kFields100, &kFields211, &kFields201})
            if (fields_match(*g)) { s_f = g; break; }
    } else if (fields_match(*f)) {
        s_f = f;
    }
    if (!s_f) fprintf(stderr, "[hudlay] the widgets' size, opacity and visible flag aren't found in this executable: the race "
                              "display's pieces can be moved, not sized, faded or hidden\n");
}

std::atomic<int> s_wide{0};              // percent of the way to the edge
uint32_t s_face_opd;                     // mRaceDisplayFace's update; 0 = not everything was found
Lifted s_face_update, s_find_child;
uint32_t s_impl_at;                      // mRaceDisplayFace: its implementation object
uint32_t s_ui_toc;                       // the race display's TOC
uint32_t s_find_toc;                     // ... and that of the search for a widget by its name
uint32_t s_x_at;                         // in a widget: its x, y, width, height; 0 = not known yet
bool s_face_wrapped;
bool s_active;                           // some widget holds a value put there: it may have to go back
int s_sentinel = -1;                     // a moved target, to tell whether the display is still there
uint32_t s_page_opd, s_page_flags;       // a page's drawing, and its flags in the widget
Lifted s_page_draw;
uint32_t s_parent_at;                    // in a widget: its parent, 0 = not known yet
uint32_t s_above[16];                    // the race display's widgets from the row up to the page they are on
std::atomic<bool> s_lay_any{false};      // [hudlay] some piece of the game's is not as the game has it
Gt5HudEdit s_edit[HUDLAY_PIECES_MAX];   // [hudlay] what is in force (copied when it changes)
uint32_t s_edit_gen;
std::atomic<uint32_t> s_seen{0};         // [hudlay] the pieces whose widget was there at the last update
std::atomic<uint32_t> s_seen_any{0};     // ... at any update so far
uint32_t s_reach;                        // [hudlay] the pieces whose widget this executable lets us reach (set at start)

// In the implementation object: bytes, the same on every release.
const uint32_t kImplDisplay = 4;         // the race display's shared state (a handle: *handle = the state)
const uint32_t kImplBegun = 8, kImplKind = 9;   // kind 2, 3: not the ordinary display of a race
const uint32_t kStateWindows = 3;        // the state: how many players' windows the race has

void call_ui(ppu_context* ctx, Lifted fn, uint32_t toc, uint32_t self, uint32_t arg)
{
    ctx->gpr[2] = toc;
    ctx->gpr[3] = self;
    ctx->gpr[4] = arg;
    run(ctx, fn);
}

// A value the game keeps changing or not: base is the game's, out what was put there; when the widget holds neither
// (another widget, or the game set it itself) what it holds is the game's from now on.
void follow(float now, float* base, float out, bool was_put, bool same_widget)
{
    if (!same_widget || !was_put || now != out) *base = now;
}

// One target: the edges' shift (canvas points), and the player's piece (e = nullptr: none).
void apply(Target& t, uint32_t widget, float shift, const Gt5HudEdit* e)
{
    if (!ptr_ok(widget) || !(rdf(widget + s_x_at + 8) >= 2.0f)) return;   // (a width below 2: in parts of the parent's)
    const bool same = t.widget == widget;
    t.widget = widget;
    // place
    {
        const float nx = rdf(widget + s_x_at), ny = rdf(widget + s_x_at + 4);
        if (!(fabsf(nx) < 100000.0f) || !(fabsf(ny) < 100000.0f)) return;
        follow(nx, &t.base_x, t.out_x, t.moved, same);
        follow(ny, &t.base_y, t.out_y, t.moved, same);
        const float dx = shift * (float)t.side + (e ? (float)e->dx : 0.0f), dy = e ? (float)e->dy : 0.0f;
        t.out_x = t.base_x + dx;
        t.out_y = t.base_y + dy;
        if (nx != t.out_x) wrf(widget + s_x_at, t.out_x);
        if (ny != t.out_y) wrf(widget + s_x_at + 4, t.out_y);
        t.moved = dx != 0.0f || dy != 0.0f;
        if (t.moved && s_sentinel < 0) s_sentinel = (int)(&t - s_t);
    }
    if (!s_f) return;
    const Fields& f = *s_f;
    if (!same) t.sized = t.faded = t.hid = false;   // a widget of another race: nothing of ours in it
    // size: scale around the piece's point
    {
        const float sx = rdf(widget + f.scale), sy = rdf(widget + f.scale + 4);
        const float cx = rdf(widget + f.center), cy = rdf(widget + f.center + 4);
        const bool want = e && e->size != 100;
        if (!t.sized || sx != t.out_sx || sy != t.out_sy) { t.base_sx = sx; t.base_sy = sy; }   // the game's (again)
        if (!t.sized) { t.base_cx = cx; t.base_cy = cy; }
        if (want && fabsf(t.base_sx) < 100.0f && fabsf(t.base_sy) < 100.0f) {
            const Gt5HudPieceInfo* in = gt5_hudlay_info(t.piece);
            const float k = (float)e->size / 100.0f;
            t.out_sx = t.base_sx * k;
            t.out_sy = t.base_sy * k;
            const float ax = in && !t.child ? in->ax : 0.5f, ay = in && !t.child ? in->ay : 0.5f;
            if (sx != t.out_sx || sy != t.out_sy || cx != ax || cy != ay) {
                wrf(widget + f.scale, t.out_sx);
                wrf(widget + f.scale + 4, t.out_sy);
                wrf(widget + f.center, ax);
                wrf(widget + f.center + 4, ay);
                flags_or(widget + f.dirty_word, f.dirty_bit);
            }
            t.sized = true;
        } else if (t.sized) {                                           // back to the game's
            wrf(widget + f.scale, t.base_sx);
            wrf(widget + f.scale + 4, t.base_sy);
            wrf(widget + f.center, t.base_cx);
            wrf(widget + f.center + 4, t.base_cy);
            flags_or(widget + f.dirty_word, f.dirty_bit);
            t.sized = false;
        }
    }
    // opacity
    {
        const float op = rdf(widget + f.opacity);
        const bool want = e && e->opacity != 100;
        follow(op, &t.base_op, t.out_op, t.faded, true);
        if (want && t.base_op >= 0.0f && t.base_op <= 1.0f) {
            t.out_op = t.base_op * (float)e->opacity / 100.0f;
            if (op != t.out_op) wrf(widget + f.opacity, t.out_op);
            t.faded = true;
        } else if (t.faded) {
            if (op == t.out_op) wrf(widget + f.opacity, t.base_op);
            t.faded = false;
        }
    }
    // hidden: the visible flag. Shown by the game (again): that is what comes back.
    {
        const bool shown = (rd32(widget + f.vis_word) & f.vis_bit) != 0;
        const bool want = e && e->hidden;
        if (!t.hid) t.vis_game = shown;
        else if (shown) t.vis_game = true;
        if (want) {
            if (shown) {
                flags_and(widget + f.vis_word, ~f.vis_bit);
                flags_or(widget + f.vchg_word, f.vchg_bit);
            }
            t.hid = true;
        } else if (t.hid) {
            if (t.vis_game && !shown) {
                flags_or(widget + f.vis_word, f.vis_bit);
                flags_or(widget + f.vchg_word, f.vchg_bit);
            }
            t.hid = false;
        }
    }
}

// How far the canvas goes on to each side of the 16:9 middle.
float beyond()
{
    const float d = ps3_display_wide() ? floorf((1080.0f * ps3_display_aspect() - 1920.0f) * 0.5f) : 0.0f;
    return d > 0.0f ? d : 0.0f;
}

// Where a widget keeps its place and its parent differs by release. The place: the first four numbers that are 0, 0,
// 1920, 1080 in both of the widgets that fill the whole canvas.
bool find_place(uint32_t left, uint32_t right)
{
    if (!ptr_ok(left) || !ptr_ok(right)) return false;
    for (uint32_t at = 0x20; at < 0x100; at += 4) {
        bool same = true;
        for (const uint32_t w : {left, right})
            same = same && rd32(w + at) == 0 && rd32(w + at + 4) == 0 && rdf(w + at + 8) == 1920.0f &&
                   rdf(w + at + 12) == 1080.0f;
        if (same) {
            s_x_at = at;
            return true;
        }
    }
    return false;
}

// Fills s_above. The parent: the one word that holds the row in every child of the row.
bool find_above(uint32_t row, const uint32_t* child, int n)
{
    if (!s_parent_at) {
        for (uint32_t at = 0x20; !s_parent_at && at < 0x80 && n >= 3; at += 4) {
            int same = 0;
            for (int i = 0; i < n; i++) same += rd32(child[i] + at) == row;
            if (same == n) s_parent_at = at;
        }
        if (!s_parent_at) return false;
    }
    uint32_t w = row;
    for (uint32_t& a : s_above) {
        a = w;
        w = ptr_ok(w) ? rd32(w + s_parent_at) : 0;
    }
    return true;
}

// Whether the race display is still there with its pieces moved (a race that ended left its widgets' memory to others).
bool still_moved()
{
    if (!s_active || s_sentinel < 0) return false;
    const Target& t = s_t[s_sentinel];
    return t.moved && ptr_ok(t.widget) && (rdf(t.widget + s_x_at) == t.out_x || rdf(t.widget + s_x_at + 4) == t.out_y);
}

std::atomic<int64_t> s_face_ms{0};       // when the race display was last brought up to date
int64_t now_ms() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// A page's drawing (mRootWindow's virtual function: self, render context). With the top bit of its flags set, what it
// holds is cut to its own box, 1920 wide: the race display's page, while its pieces are moved, is drawn without that.
// Other pages: gt5_menufill.cpp, the menus out to the edges of a wide picture.
void page_draw(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    if (gt5_showcar_wanted()) gt5_showcar_page(ctx, self);           // GT5_REVS: a car on show in the menus
    const bool above = ptr_ok(self) && std::find(std::begin(s_above), std::end(s_above), self) != std::end(s_above);
    const bool moved = above && still_moved(), uncut = moved && (vm_base[self + s_page_flags] & 0x80);
    if (uncut) vm_base[self + s_page_flags] &= 0x7F;
    // (some time after the race its page's memory may be another page's)
    if (!gt5_menufill_draw(ctx, moved || (above && now_ms() - s_face_ms.load(std::memory_order_relaxed) < 1000))) run(ctx, s_page_draw);
    if (uncut) vm_base[self + s_page_flags] |= 0x80;
}

void place_pieces(ppu_context* ctx, uint32_t self)
{
    const uint32_t impl = ptr_ok(self) ? rd32(self + s_impl_at) : 0;
    if (!ptr_ok(impl) || !vm_base[impl + kImplBegun] || vm_base[impl + kImplKind] == 2 || vm_base[impl + kImplKind] == 3)
        return;
    const uint32_t handle = rd32(impl + kImplDisplay), state = ptr_ok(handle) ? rd32(handle) : 0;
    if (!ptr_ok(state)) return;
    const bool one = vm_base[state + kStateWindows] == 1;
    float shift = 0.0f;
    if (ps3_display_wide() && one) shift = floorf(beyond() * (float)s_wide.load(std::memory_order_relaxed) / 100.0f);
    if (shift < 0.0f) shift = 0.0f;
    // [hudlay] what is in force, when it changed; only for one player's display (not split screen)
    const uint32_t gen = gt5_hudlay_gen();
    if (gen != s_edit_gen) {
        s_edit_gen = gen;
        for (int p = 0; p < gt5_hudlay_count() && p < HUDLAY_PIECES_MAX; p++) gt5_hudlay_shown(p, &s_edit[p]);
    }
    const bool lay = one && s_lay_any.load(std::memory_order_relaxed);
    if (!(shift > 0.0f) && !lay && !s_active) return;
    uint32_t root[kRoots], child[48];
    for (int r = 0; r < kRoots; r++) root[r] = s_root_at[r] ? rd32(impl + s_root_at[r]) : 0;   // 0: not in this executable
    int n_row = 0;
    uint32_t widget[sizeof s_t / sizeof s_t[0]];
    uint32_t seen = 0;
    for (int i = 0; i < s_nt; i++) {
        const Target& t = s_t[i];
        widget[i] = 0;
        if (!t.child) widget[i] = root[t.root];
        else if (t.name_ea && ptr_ok(root[t.root])) {
            call_ui(ctx, s_find_child, s_find_toc, root[t.root], t.name_ea);
            widget[i] = (uint32_t)ctx->gpr[3];
            // the row's parts the edges move, as before ([hudlay]'s G bar may sit deeper: not used to find the parent)
            if (t.root == R_PARETTE && t.side && ptr_ok(widget[i]) && n_row < 48) child[n_row++] = widget[i];
        }
        if (t.piece >= 0 && ptr_ok(widget[i])) seen |= 1u << t.piece;
    }
    s_seen.store(seen, std::memory_order_relaxed);
    s_seen_any.fetch_or(seen, std::memory_order_relaxed);
    const bool want = shift > 0.0f || lay;
    if (want && !((s_x_at || find_place(root[R_INFOLEFT], root[R_INFORIGHT])) && find_above(root[R_PARETTE], child, n_row))) {
        static int said;
        if (!said++) fprintf(stderr, "[hud] the widgets' places aren't found: the race display stays where it is\n");
        return;
    }
    if (!s_x_at) return;
    s_sentinel = -1;
    bool active = false;
    for (int i = 0; i < s_nt; i++) {
        Target& t = s_t[i];
        const Gt5HudEdit* e = lay && t.piece >= 0 && t.piece < HUDLAY_PIECES_MAX && !gt5_hudlay_is_plain(&s_edit[t.piece])
                                  ? &s_edit[t.piece] : nullptr;
        apply(t, widget[i], shift, e);
        active |= t.moved || t.sized || t.faded || t.hid;
    }
    s_active = active;
}

// ---- GT5_HUD_NAMES=cars on 1.00 ---------------------------------------------------------------------------------
// The list of drivers (InfoRight's RacerPane) holds one RacerItem for each car, in the order the cars entered, one after the other
// (the next one is at +0x50). The game writes a driver's name into the item's "label" once, while that is still out of sight, and
// shows it (Europe 1.00 0x00049D88, Asia 1.00 0x00049D8C). So a row that is shown gets the car's name once, by the function the game
// writes it with; and to have the driver's back, the label is put out of sight: the game then does the same again.
const int kRows = 32;
const uint32_t kNextItem = 0x50;
Lifted s_set_text;                       // the label, the text
uint32_t s_text_toc;                     // it takes a lock its own TOC names
uint32_t s_row[kRows];                   // the labels that hold a car's name
bool s_rows_put;

// clrldi r3,r27,32 ; bl <the driver's name> ; nop ; clrldi r4,r3,32 ; mr r3,r31 ; bl <write it> ; ld r2,40(r1) ; mr r3,r31 ; li r4,1 ; bl
uint32_t name_or_tail(const char* name);
bool find_update();
bool find_rows()
{
    if (!s_ui_toc && !find_update()) return false;   // asked before gt5_hud_start has run
    static const uint32_t w[] = {0x7B630020u, 0x48000001u, 0x60000000u, 0x78640020u, 0x7FE3FB78u, 0x48000001u, 0xE8410028u, 0x7FE3FB78u, 0x38800001u};
    static const uint32_t m[] = {~0u, 0xFC000003u, ~0u, ~0u, ~0u, 0xFC000003u, ~0u, ~0u, ~0u};
    static const bool found = [] {
        uint32_t at[2];
        if (gt5_find_pattern_all(w, m, 9, at, 2) != 1) return false;
        s_text_toc = gt5_find_call_toc(at[0] + 20, s_ui_toc);
        s_set_text = s_text_toc ? lifted(gt5_find_call_target(at[0] + 20)) : nullptr;
        return s_set_text != nullptr;
    }();
    return found;
}

bool row_shown(uint32_t label) { return ptr_ok(label) && (rd32(label + s_f->vis_word) & s_f->vis_bit) != 0; }

// Before the game fills the display in: a label out of sight is about to get its driver's name (a new race's, too).
void rows_before()
{
    if (!s_rows_put || !s_f) return;
    for (uint32_t& r : s_row)
        if (r && !row_shown(r)) r = 0;
}

void rows_after(ppu_context* ctx, uint32_t self)
{
    static uint32_t pane_ea, item_ea, label_ea;
    const bool want = gt5_passcard_rows() != 0;
    if ((!want && !s_rows_put) || !s_set_text || !s_find_child || !s_f || !s_root_at[R_INFORIGHT]) return;
    const uint32_t impl = ptr_ok(self) ? rd32(self + s_impl_at) : 0;
    if (!ptr_ok(impl) || !vm_base[impl + kImplBegun]) return;
    if (!want) {
        for (uint32_t& r : s_row) {
            if (r && row_shown(r)) flags_and(r + s_f->vis_word, ~s_f->vis_bit);
            r = 0;
        }
        s_rows_put = false;
        return;
    }
    if (!pane_ea) { pane_ea = name_or_tail("RacerPane"); item_ea = name_or_tail("RacerItem"); label_ea = name_or_tail("label"); }
    const uint32_t right = rd32(impl + s_root_at[R_INFORIGHT]);
    if (!pane_ea || !item_ea || !label_ea || !ptr_ok(right)) return;
    call_ui(ctx, s_find_child, s_find_toc, right, pane_ea);
    const uint32_t pane = (uint32_t)ctx->gpr[3];
    if (!ptr_ok(pane)) return;
    call_ui(ctx, s_find_child, s_find_toc, pane, item_ea);
    uint32_t item = (uint32_t)ctx->gpr[3];
    for (int i = 0; i < kRows && ptr_ok(item); i++, item = rd32(item + kNextItem)) {
        call_ui(ctx, s_find_child, s_find_toc, item, label_ea);
        const uint32_t label = (uint32_t)ctx->gpr[3];
        char name[32];
        if (label == s_row[i] || !row_shown(label) || !gt5_passcard_row((uint32_t)i, name)) continue;
        const uint64_t r1 = ctx->gpr[1];
        const uint32_t sp = (uint32_t)r1 - 0x100u;       // the text in a frame of our own under the game's
        wr32(sp, (uint32_t)(r1 >> 32));
        wr32(sp + 4, (uint32_t)r1);
        memcpy(vm_base + sp + 0x70, name, sizeof name);
        ctx->gpr[1] = sp;
        call_ui(ctx, s_set_text, s_text_toc, label, sp + 0x70);
        ctx->gpr[1] = r1;
        s_row[i] = label;
        s_rows_put = true;
    }
}

void face_update(ppu_context* ctx)
{
    s_face_ms.store(now_ms(), std::memory_order_relaxed);
    const uint32_t self = (uint32_t)ctx->gpr[3];
    const uint32_t impl = ptr_ok(self) ? rd32(self + s_impl_at) : 0, shared = ptr_ok(impl) ? rd32(impl + kImplDisplay) : 0;
    if (ptr_ok(shared)) gt5_stepblend_hud(rd32(shared));
    rows_before();
    run(ctx, s_face_update);
    if (s_set_text && (s_rows_put || gt5_passcard_rows())) {
        const uint64_t r2 = ctx->gpr[2], r3 = ctx->gpr[3], lr = ctx->lr;
        rows_after(ctx, self);
        ctx->gpr[2] = r2;
        ctx->gpr[3] = r3;
        ctx->lr = lr;
    }
    if (!s_wide.load(std::memory_order_relaxed) && !s_lay_any.load(std::memory_order_relaxed) && !s_active) return;
    const uint64_t r2 = ctx->gpr[2], r3 = ctx->gpr[3], lr = ctx->lr;
    place_pieces(ctx, self);
    ctx->gpr[2] = r2;
    ctx->gpr[3] = r3;
    ctx->lr = lr;
}

// The slot of the update: the one function that reads the object's kind (byte 9) and takes 2 and 3 apart. Its first
// load from r3 is the implementation object.
bool find_update()
{
    const uint32_t vt = gt5_find_vtable("N6GTMENU16mRaceDisplayFaceE");
    if (!vt) return false;
    int found = 0;
    for (int slot = 100; slot < 170; slot++) {
        const uint32_t opd = gt5_find_slot_opd(vt, slot), code = opd ? gt5_find_opd_code(opd) : 0;
        if (!code) continue;
        bool kinds = false;
        uint32_t impl = 0;
        for (uint32_t k = 0; k < 44; k++) {
            const uint32_t w = rd32(code + 4 * k);
            if (!impl && ((w >> 26) == 32 || (w >> 26) == 33)) impl = w & 0xFFFFu;   // lwz / lwzu: 0x150(r3), 0x120(r30)
            if (w == 0x88030009u && rd32(code + 4 * k + 4) == 0x7C000774u && rd32(code + 4 * k + 8) == 0x2F800002u &&
                rd32(code + 4 * k + 16) == 0x2F800003u) {
                kinds = true;
                break;
            }
        }
        if (!kinds || impl < 0x40 || impl > 0x400) continue;
        found++;
        s_face_opd = opd;
        s_impl_at = impl;
    }
    if (found != 1) return false;
    s_face_update = lifted(gt5_find_opd_code(s_face_opd));
    s_ui_toc = gt5_find_opd_toc(s_face_opd);
    return s_face_update && s_ui_toc;
}

// A page's drawing. The drawing of a widget that holds others (mComposite) starts mflr r0 / a register save / stdu /
// ld r0,flags(r3) / two mr / cmpdi cr7,r0,0; a page's (mRootWindow, the same slot) calls that one first.
bool find_page_draw()
{
    const uint32_t group = gt5_find_vtable("10mComposite"), page = gt5_find_vtable("11mRootWindow");
    int found = 0;
    for (int slot = 138; group && page && slot < 165; slot++) {
        const uint32_t opd = gt5_find_slot_opd(group, slot), code = opd ? gt5_find_opd_code(opd) : 0;
        const uint32_t flags = code ? rd32(code + 12) : 0;
        if ((flags & 0xFFFF0003u) != 0xE8030000u || rd32(code) != 0x7C0802A6u || rd32(code + 24) != 0x2FA00000u) continue;
        s_page_opd = gt5_find_slot_opd(page, slot);
        const uint32_t own = s_page_opd ? gt5_find_opd_code(s_page_opd) : 0;
        if (!own || gt5_find_call_target(own + 28) != code) continue;
        found++;
        s_page_flags = flags & 0xFFFCu;
        s_page_draw = lifted(own);
    }
    return found == 1 && s_page_draw;
}

// A widget's name as the executable has it somewhere, if need be as the end of a longer word: 2.xx never asks for "gear"
// itself (the gear is part of "Indicator" there), but has "reversegear".
uint32_t name_or_tail(const char* name)
{
    if (const uint32_t ea = gt5_find_string(name, 0)) return ea;
    const size_t len = strlen(name) + 1;
    for (uint32_t ea = 0x10000; ea < 0x02000000 - len; ea++)
        if (vm_base[ea] == (unsigned char)name[0] && !memcmp(vm_base + ea, name, len)) return ea;
    return 0;
}

// The TOC whose slot named by `lwz rX,d(r2)` at ea holds value, 0 if there is none.
uint32_t toc_with(uint32_t ea, uint32_t value)
{
    uint32_t toc[256];
    const int n = gt5_find_tocs(toc, 256);
    for (int i = 0; i < n && i < 256; i++)
        if (rd32(toc[i] + (uint32_t)simm(rd32(ea))) == value) return toc[i];
    return 0;
}

// Where the object keeps its widgets. The code that fills it in does, for each: the name into r4 (from the TOC, or
// with lis / addi), a call of the game's search for a widget by name, its answer stored (stw r3,at(rX)). "InfoRight"
// is named once in the executable, the others are asked for a few instructions before and after it (all seven in the
// five executables: Panel, Parette, Info, InfoLeft, InfoRight, MapClip, WongWay, in that order).
// The edges (GT5_HUD_WIDE) need only the four they always needed (InfoLeft, InfoRight, MapClip, Parette): a release
// where Info, Panel or WongWay isn't found keeps GT5_HUD_WIDE as before, and [hudlay] leaves those pieces alone.
bool root_needed(int r) { return r == R_INFOLEFT || r == R_INFORIGHT || r == R_MAPCLIP || r == R_PARETTE; }
bool find_places()
{
    const uint32_t name = gt5_find_string("InfoRight", 0);
    uint32_t ref[64];
    const int n = name ? gt5_find_refs(name, ref, 64) : 0;
    uint32_t enough[kRoots] = {}, enough_toc = 0;   // the first answer with the four the edges need, if none has all seven
    Lifted enough_find = nullptr;
    for (int i = 0; i < n && i < 64; i++) {
        const uint32_t toc = (rd32(ref[i]) >> 26) == 32 ? toc_with(ref[i], name) : 0;
        uint32_t find = 0, find_toc = 0;
        for (uint32_t k = 1; !find && k < 8; k++) {
            find = gt5_find_call_target(ref[i] + 4 * k);
            if (find) find_toc = gt5_find_call_toc(ref[i] + 4 * k, toc ? toc : s_ui_toc);
        }
        if (!find) continue;
        uint32_t r4 = 0, asked = 0;
        for (uint32_t ea = ref[i] - 0x80; ea < ref[i] + 0x80; ea += 4) {
            const uint32_t w = rd32(ea), op = w >> 26, rt = (w >> 21) & 31, ra = (w >> 16) & 31;
            if (op == 15 && rt == 4 && ra == 0) r4 = (w & 0xFFFFu) << 16;
            else if (op == 14 && rt == 4 && ra == 4) r4 += (uint32_t)simm(w);
            else if (op == 32 && rt == 4 && ra == 2 && toc) r4 = rd32(toc + (uint32_t)simm(w));
            else if (op == 18) asked = gt5_find_call_target(ea) == find ? r4 : 0;
            else if (op == 36 && rt == 3 && asked) {
                if (gt5_find_in_image(asked & ~3u)) {
                    const char* what = (const char*)vm_base + asked;
                    for (int r = 0; r < kRoots; r++)
                        if (!s_root_at[r] && !strcmp(what, k_root_name[r])) s_root_at[r] = w & 0xFFFFu;
                }
                asked = 0;
            }
        }
        s_find_child = lifted(find);
        s_find_toc = find_toc;
        bool all = s_find_child != nullptr, needed = s_find_child != nullptr;
        for (int r = 0; r < kRoots; r++) {
            all &= s_root_at[r] != 0;
            if (root_needed(r)) needed &= s_root_at[r] != 0;
        }
        if (all) return true;
        if (needed && !enough_find) {
            memcpy(enough, s_root_at, sizeof enough);
            enough_find = s_find_child;
            enough_toc = find_toc;
        }
        memset(s_root_at, 0, sizeof s_root_at);
    }
    if (!enough_find) return false;
    memcpy(s_root_at, enough, sizeof s_root_at);
    s_find_child = enough_find;
    s_find_toc = enough_toc;
    for (int r = 0; r < kRoots; r++)
        if (!s_root_at[r])
            fprintf(stderr, "[hudlay] the race display's \"%s\" isn't found in this executable: that piece stays as the game has it\n",
                    k_root_name[r]);
    return true;
}

// Finds all of it; what is missing, or nullptr.
const char* find_wide()
{
    if (!find_update()) return "the race display's update";
    ppu_register_function(s_face_opd, face_update);
    if (!find_places()) return "the race display's widgets";
    if (!find_page_draw()) return "the drawing of a page";
    make_targets();
    for (int i = 0; i < s_nt; i++) {
        Target& t = s_t[i];
        if (!t.child) continue;
        t.name_ea = name_or_tail(t.child);
        if (!t.name_ea && t.side) return t.child;   // one the edges move: as before, all of them or nothing
    }
    // [hudlay] the pieces that can be reached: their widget is kept by the object, or its name was found
    s_reach = 0;
    for (int i = 0; i < s_nt; i++)
        if (s_t[i].piece >= 0 && s_t[i].piece < 32 && (!s_t[i].child || s_t[i].name_ea)) s_reach |= 1u << s_t[i].piece;
    ppu_register_function(s_page_opd, page_draw);
    return nullptr;
}

const char* s_wide_missing;   // what was not found, nullptr = everything was

void wrap_page() { wr32(s_page_opd, s_page_opd); }

void wrap_face()
{
    if (s_face_wrapped) return;
    wr32(s_face_opd, s_face_opd);
    wrap_page();
    s_face_wrapped = true;
}

// GT5_REVS (gt5_showcar.cpp) looks at the pages as they are drawn.
void showcar_changed(const char*, const char*, const char*, void*) { if (gt5_showcar_wanted()) wrap_page(); }

// The menus out to the edges of a wide picture: gt5_menufill.cpp draws the pages with what was found here.
void menus_start()
{
    if (!s_f) {
        gt5_menufill_start(nullptr, nullptr, nullptr, s_wide_missing);
        return;
    }
    const Gt5MenuFillWidget w = {s_f->opacity, s_f->center, s_f->scale, s_f->vis_word, s_f->vis_bit, s_f->dirty_word, s_f->dirty_bit,
                                 s_f->vchg_word, s_f->vchg_bit, s_page_flags};
    gt5_menufill_start(&w, s_page_draw, wrap_page, s_wide_missing);
    if (s_wide_missing || !s_page_draw || !gt5_showcar_start(s_f->opacity, s_f->vis_word, s_f->vis_bit)) return;
    showcar_changed(nullptr, nullptr, nullptr, nullptr);
    gt5_settings_on_change("GT5_REVS", showcar_changed, nullptr);
}

void wide_refresh()
{
    const int want = gt5_setting_is("GT5_HUD_WIDE", "1") ? 100 : gt5_setting_is("GT5_HUD_WIDE", "half") ? 50 : 0;
    if (!want && !s_face_wrapped) return;   // the game as it is
    if (s_wide_missing) {
        static bool said;
        if (!said) fprintf(stderr, "[hud] %s isn't found in this executable: GT5_HUD_WIDE ignored\n", s_wide_missing);
        said = true;
        return;
    }
    const int was = s_wide.exchange(want);
    if (want) wrap_face();
    if (was != want)
        fprintf(stderr, "[hud] race display: %s%s\n",
                want == 100 ? "out to the edges" : want ? "halfway out to the edges" : "the game's places",
                want && !ps3_display_wide() ? " (the picture is 16:9: nothing to move)" : "");
}

// [hudlay] What is in force changed (the theme, the player's own, the in-game menu's page).
void layout_refresh()
{
    const bool any = gt5_hudlay_any(GT5_HUDP_GAME) != 0;
    if (any == s_lay_any.load() && (!any || s_face_wrapped)) return;
    if (any && s_wide_missing) {
        static bool said;
        if (!said) fprintf(stderr, "[hudlay] %s isn't found in this executable: GT5's own race display stays as it is\n", s_wide_missing);
        said = true;
        return;
    }
    s_lay_any.store(any);
    if (any) wrap_face();
    fprintf(stderr, "[hudlay] race display: %s\n", any ? "pieces placed by the theme or by you" : "the game's places");
}

void meter_changed(const char*, const char*, const char*, void*) { meter_refresh(); }
void wide_changed(const char*, const char*, const char*, void*) { wide_refresh(); }

}  // namespace

// Pictures above 60: the race display's update goes through face_update from now on (gt5_stepblend.cpp).
// Before or after gt5_hud_start, whichever file starts first.
extern "C" void gt5_hud_each_picture(void)
{
    if (s_face_opd && s_face_update && s_ui_toc) wr32(s_face_opd, s_face_opd);
}

// Is the game's race display on the screen? The menus before and after a race have the cars driving behind them (the player's too, by
// itself): the port's own displays (pedals, radar, the car just overtaken) stay away there. 1 also when it can't be known.
extern "C" int gt5_hud_on_screen(void)
{
    if (!s_face_opd || !s_face_update || !s_ui_toc) return 1;
    const int on = now_ms() - s_face_ms.load(std::memory_order_relaxed) < 400;
    static std::atomic<int> was{-1}, said{0};             // the menu's thread asks, and the spotter's
    if (was.exchange(on) != on && said.fetch_add(1) < 40) fprintf(stderr, "[hud] a car drives, the race display is %s\n", on ? "there" : "not there: no pedals, radar, cards or spotter");
    return on;
}

// 1.00: the rows of the running order can be written (gt5_passcard.cpp asks as it starts, before or after gt5_hud_start).
extern "C" int gt5_hud_rows_found(void) { return find_rows() ? 1 : 0; }

// What was found (gt5_features.cpp, the F1 menu): bit 0 = the speedometer, bit 1 = the pieces at the edges, bit 2 =
// [hudlay] the pieces can be moved, bit 3 = ... and sized, faded and hidden.
extern "C" int gt5_hud_found(void)
{
    const bool wide = s_face_opd && !s_wide_missing;
    return (s_meter_opd ? 1 : 0) | (wide ? 2 : 0) | (wide ? 4 : 0) | (wide && s_f ? 8 : 0);
}

// [hudlay] The layout's pieces of the game's whose widget was there at the last update of the race display (bit = piece
// index), and those seen at any update since the start (the menu greys the others).
extern "C" uint32_t gt5_hud_pieces_seen(int ever) { return ever ? s_seen_any.load() : s_seen.load(); }

// [hudlay] The layout's pieces of the game's that this executable lets us reach (bit = piece index); 0 when the race
// display itself isn't found. The menu offers only these.
extern "C" uint32_t gt5_hud_pieces_reach(void) { return s_face_opd && !s_wide_missing ? s_reach : 0; }

// Called once when the executable is loaded (gt5_cockpit.cpp).
extern "C" void gt5_hud_start(void)
{
    gt5_hudlay_start();
    find_meter();
    s_wide_missing = find_wide();
    gt5_hud_each_picture();                  // always: gt5_hud_on_screen
    if (!s_wide_missing) find_fields();
    meter_refresh();
    wide_refresh();
    layout_refresh();
    menus_start();
    gt5_settings_on_change("GT5_HUD_METER", meter_changed, nullptr);
    gt5_settings_on_change("GT5_HUD_WIDE", wide_changed, nullptr);
    gt5_hudlay_listen(layout_refresh);
}
