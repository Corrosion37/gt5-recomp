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
// All follow the settings registry, so the in-game menu changes them while a race runs. Unset, nothing here touches
// the game.
//
// [menubars] With a picture wider than 16:9 (PS3_ASPECT) the menus go out to its edges as well: 2.11 and 2.17, on by default,
// nothing at 16:9. Read at start:
// GT5_MENU_BARS=0      the menus as the game has them; with it on, single parts can be left as they are:
//   GT5_MENU_FADE=0      fades and the dimming behind dialogs      GT5_MENU_PICTURES=0  whole pictures (1: widen every one)
//   GT5_HOME_SIDES=0     columns, titles and texts at the sides    GT5_STATUS_ROW=0     credits, car and clock, top right
//   GT5_RACE_SIDES=0     the pages before a race and replays       GT5_SIDE_FILL=0      Tuning Shop: beside the pictures of parts
//   GT5_RESULTS_DIM=1    keeps the results' dark layer             GT5_SIDE_SHADE=1, 2  lists' side shades: moved out, kept
// Known: with the menus above 60 pictures a second the arrow of GT Life's labels flashes between two places and the pointer
// doesn't get to the left edge (home_sides, label_out). GT5_MENU_CLOCK=0 avoids both.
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
uint32_t s_ui_toc;                       // the widget code's TOC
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

void call_ui(ppu_context* ctx, Lifted fn, uint32_t self, uint32_t arg)
{
    ctx->gpr[2] = s_ui_toc;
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

void page_draw(ppu_context* ctx);   // [menubars] below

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
        for (int p = 0; p < gt5_hudlay_count() && p < HUDLAY_PIECES_MAX; p++) gt5_hudlay_get(p, &s_edit[p]);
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
            call_ui(ctx, s_find_child, root[t.root], t.name_ea);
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

std::atomic<int64_t> s_face_ms{0};       // when the race display was last brought up to date
int64_t now_ms() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

void face_update(ppu_context* ctx)
{
    s_face_ms.store(now_ms(), std::memory_order_relaxed);
    const uint32_t self = (uint32_t)ctx->gpr[3];
    const uint32_t impl = ptr_ok(self) ? rd32(self + s_impl_at) : 0, shared = ptr_ok(impl) ? rd32(impl + kImplDisplay) : 0;
    if (ptr_ok(shared)) gt5_stepblend_hud(rd32(shared));
    run(ctx, s_face_update);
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
    uint32_t enough[kRoots] = {};             // the first answer with the four the edges need, if none has all seven
    Lifted enough_find = nullptr;
    for (int i = 0; i < n && i < 64; i++) {
        const uint32_t toc = (rd32(ref[i]) >> 26) == 32 ? toc_with(ref[i], name) : 0;
        uint32_t find = 0;
        for (uint32_t k = 1; !find && k < 8; k++) find = gt5_find_call_target(ref[i] + 4 * k);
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
        bool all = s_find_child != nullptr, needed = s_find_child != nullptr;
        for (int r = 0; r < kRoots; r++) {
            all &= s_root_at[r] != 0;
            if (root_needed(r)) needed &= s_root_at[r] != 0;
        }
        if (all) return true;
        if (needed && !enough_find) {
            memcpy(enough, s_root_at, sizeof enough);
            enough_find = s_find_child;
        }
        memset(s_root_at, 0, sizeof s_root_at);
    }
    if (!enough_find) return false;
    memcpy(s_root_at, enough, sizeof s_root_at);
    s_find_child = enough_find;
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

void wrap_face()
{
    if (s_face_wrapped) return;
    wr32(s_face_opd, s_face_opd);
    wr32(s_page_opd, s_page_opd);
    s_face_wrapped = true;
}

// ---- [menubars] the menus' bars, out to the edges of a wide picture ---------------------------------------------
//
// Wider than 16:9 a menu keeps its 1920 x 1080 layout in the middle, and the strips behind its buttons (a picture or a
// plain colour, 1920 wide) end there, with the 3D scene beside them. Before a page is drawn its widgets are looked
// through: a visible mColorFace or mImageFace that is a strip as wide as the 16:9 middle gets a horizontal scale that
// takes it to both edges, round its middle. Those widgets hold nothing, so buttons and text stay as they are. The page,
// and the boxes between it and the strip, are drawn without the cut to their own box. Nothing in a scrolling box is
// touched. GT5_MENU_BARS=0 leaves the menus as the game has them.
// A panel the game slides off the 16:9 middle ("remove on-screen data") stops just beyond it, which a wide picture still
// shows once the page isn't cut: a widget that was in the middle and is now wholly beside it goes on to the picture's
// edge, for the drawing only. What was never in the middle stays. A strip that is off the top or bottom widens nothing.
// A plain colour over the whole 16:9 middle (a fade to black, the dimming behind a dialog) is taken out to the edges the
// same way while it can be seen; whole pictures are left alone, they would be stretched. GT5_MENU_FADE=0 leaves both.
// The loading screen's one is zoomed by the game while it comes and goes (1.0 to 1.3 seen), which is wider than 16:9 but not
// than the picture: it is drawn as wide as the picture then, and has the game's own zoom back after each drawing.
// Whole pictures: a dealership covers its 3D view with a still of the backdrop while the next car loads, and the 3D view
// itself shows that backdrop drawn out to a wide picture's shape. So the whole picture of a page that has a 3D view too (a
// mSceneFace, shown or not), was drawn along with one, or has come, gone and come again, is widened as well. GT5_MENU_PICTURES=1: every whole picture (it looks a third wider at 21:9), 0: none.
// Side shades: a list (the dealerships' makes) is darkened towards all four edges of the 16:9 middle by four mColorFaces.
// The ones above and below are strips; the pair at the sides, as high as the picture, would end in it: they are hidden.
// GT5_SIDE_SHADE=1 moves them out to the picture's edges instead, 2 leaves them.
// GT Life's theme colour, a mColorFace from under the picture along the top down to the bottom, goes out like a strip.
// GT Life ("my home"): its two columns on the left (96 and 280 wide, as high as the picture) go out to the left edge, on their
// own x, so that the pointer finds the buttons there; the game's x is kept and added to. Their labels go along, and the buttons at
// the bottom ("Select", "Back") go to the middle of the picture.
// GT5_HOME_SIDES=0 leaves them.
// The status row at the top right of the menus (levels, credits, car, clock) goes to the right edge. Its own x is set by the box
// it is in, with each layout: that box is moved, while the row is all it shows. GT5_STATUS_ROW=0 leaves it.
// The race results: under a black strip 100 high the game darkens the 3D picture, 1920 wide, which ends beside a wide
// picture's edges. That layer (a tall mColorFace that starts under such a strip, or lies behind it) is hidden; the table
// keeps its own. GT5_RESULTS_DIM=1 keeps it.
// The places below were read from the widgets of 2.11 / 2.17 while menus were up; other releases are left alone.
const uint32_t kMbParent = 0x48, kMbNext = 0x50, kMbBox = 0x70;     // box: x, y, width, height
const uint32_t kMbSelf = 0x120, kMbFirst = 0x128;                   // a widget that holds others: itself, its first child
bool s_bars, s_dim_off, s_fade, s_home, s_status, s_race_sides;
int s_side_shade;                                                   // 0 hidden, 1 out to the edges, 2 as they are
int s_pictures = 1;                                                 // whole pictures: 0 none, 1 those that come and go, 2 all
float s_bars_scale = 1.0f;

// A pointer to a widget: in the game's heap (what other kinds of widgets keep in the same places, floats for instance, isn't).
bool wid_ok(uint32_t p) { return ptr_ok(p) && p >= 0x60000000u && p < 0xB0000000u; }

// The type name of a widget's class (vtable[-1] = type info, its second word = the name), "" if it has none.
const char* widget_class(uint32_t w)
{
    const auto in = [](uint32_t p) { return p >= 0x10008u && p < 0x01FFFF00u; };
    const uint32_t vt = rd32(w);
    if (!in(vt) || (vt & 3)) return "";
    const uint32_t ti = rd32(vt - 4);
    if (!in(ti) || (ti & 3)) return "";
    const uint32_t name = rd32(ti + 4);
    return in(name) ? (const char*)vm_base + name : "";
}

struct Tall { uint32_t w; float y, h; bool colour; };
// left: how many widgets may still be looked at; tall: what is as wide as the middle but no strip; head: a strip 100 high on top
// True the first time it is asked about a class and height (the log: one line each, 40 at most).
bool first_time(const char* cls, float h, int what)
{
    static uint32_t seen[40];
    static int n;
    uint32_t k = 2166136261u ^ (uint32_t)what;
    for (; *cls; cls++) k = (k ^ (unsigned char)*cls) * 16777619u;
    k = (k ^ (uint32_t)(int32_t)h) * 16777619u;
    for (int i = 0; i < n; i++) if (seen[i] == k) return false;
    if (n >= 40) return false;
    seen[n++] = k;
    return true;
}

struct Unclip { uint32_t w[24]; int n; int left; Tall tall[16]; int n_tall; bool head; bool pic, wide_pic, scene; uint32_t side[2]; uint32_t zoom[8]; float zoom_x[8]; int n_zoom; };   // pic: a whole picture is seen; wide_pic: widen it; scene: a 3D view is seen

void unclip(Unclip* u, uint32_t w)
{
    if (u->n < (int)(sizeof u->w / sizeof u->w[0]) && (vm_base[w + s_page_flags] & 0x80)) {
        vm_base[w + s_page_flags] &= 0x7F;
        u->w[u->n++] = w;
    }
}

// Looks through what `group` holds; (gx, gy, gw, gh) = its place and size on the canvas. True: a strip is in it.
bool widen_strips(uint32_t group, float gx, float gy, float gw, float gh, int depth, Unclip* u)
{
    if (rd32(group + kMbSelf) != group) return false;               // holds nothing
    bool any = false;
    uint32_t side[2] = {0, 0};
    float side_w[2] = {0.0f, 0.0f};
    float banner = 0.0f;                                            // the height of a picture along the top, seen in this group
    for (uint32_t w = rd32(group + kMbFirst); wid_ok(w) && u->left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != group) break;                    // not the list it looked like
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit)) continue;
        const float bx = rdf(w + kMbBox), by = rdf(w + kMbBox + 4), bw = rdf(w + kMbBox + 8), bh = rdf(w + kMbBox + 12);
        const float x = gx + (bw < 2.0f ? bx * gw : bx), wide = bw < 2.0f ? bw * gw : bw, high = bh < 2.0f ? bh * gh : bh;
        const float y = gy + (bh < 2.0f ? by * gh : by);
        if (fabsf(y) <= 4.0f && high >= 1070.0f && high <= 1100.0f && wide >= 200.0f && wide <= 900.0f &&
            (fabsf(x) <= 4.0f || fabsf(x + wide - 1920.0f) <= 4.0f) && !strcmp(widget_class(w), "10mColorFace")) {
            const int k = fabsf(x) <= 4.0f ? 0 : 1;                 // a side shade, if there is one on the other side too
            side[k] = w;
            side_w[k] = wide;
        }
        if (!(fabsf(x) <= 4.0f) || !(fabsf(wide - 1920.0f) <= 8.0f)) continue;   // not as wide as the middle (or NaN)
        const char* cls = widget_class(w);
        if (!strcmp(cls, "10mColorFace") || !strcmp(cls, "10mImageFace")) {
            if (high > 400.0f && u->n_tall < 16) u->tall[u->n_tall++] = {w, y, high, cls[3] == 'C'};
            const bool fade = s_fade && cls[3] == 'C' && fabsf(y) <= 4.0f && high >= 1070.0f && high <= 1100.0f &&
                              rdf(w + s_f->opacity) > 0.0f;         // a colour over everything, seen now
            bool pic = cls[3] == 'I' && fabsf(y) <= 4.0f && high >= 1070.0f && high <= 1100.0f && rdf(w + s_f->opacity) > 0.01f;
            if (pic) u->pic = true;
            pic = pic && u->wide_pic;
            if (cls[3] == 'I' && fabsf(y) <= 4.0f && high >= 100.0f && high <= 400.0f) banner = high;
            const bool below = cls[3] == 'C' && banner > 0.0f && fabsf(y - banner) <= 2.0f && fabsf(y + high - 1080.0f) <= 4.0f;   // GT Life's theme colour, under it
            if (below && first_time("below", high, 15)) fprintf(stderr, "[menubars] theme colour under the picture: out to the edges\n");
            if (!fade && !pic && !below && !(high >= 8.0f && high <= 400.0f)) {       // a strip, not a whole background
                if (first_time(cls, high, 1)) fprintf(stderr, "[menubars] left as it is: %s y %.0f, %.0f high\n", cls + 2, y, high);
                continue;
            }
            if (fabsf(y) <= 4.0f && high >= 90.0f && high <= 110.0f) u->head = true;
            const float sx = rdf(w + s_f->scale);
            if (sx == 1.0f) {
                wrf(w + s_f->center, 0.5f);
                wrf(w + s_f->scale, s_bars_scale);
                flags_or(w + s_f->dirty_word, s_f->dirty_bit);
                if (first_time(cls, high, 0))
                    fprintf(stderr, "[menubars] %s %.0f high: out to the edges (x %.4f)\n", cls + 2, high, s_bars_scale);
            } else if (sx != s_bars_scale) {
                if (!fade || !(sx > 1.0f)) continue;                // the game sizes this one itself
                if (sx < s_bars_scale && fabsf(rdf(w + s_f->center) - 0.5f) <= 0.01f && u->n_zoom < 8) {
                    u->zoom[u->n_zoom] = w;
                    u->zoom_x[u->n_zoom++] = sx;
                    wrf(w + s_f->scale, s_bars_scale);
                    flags_or(w + s_f->dirty_word, s_f->dirty_bit);
                    if (first_time(cls, high, 37)) fprintf(stderr, "[menubars] a colour over everything, zoomed by the game (x %.3f): never narrower than the picture\n", sx);
                }
            }
            any |= y < 1078.0f && y + high > 2.0f;                  // off the top or bottom: the page is cut as ever
        } else if (rd32(w + kMbSelf) == w && !(rdf(w + s_f->opacity) > 0.01f)) {
            continue;                                               // a group that can't be seen
        } else if (depth < 10 && !strstr(cls, "Scroll") && widen_strips(w, x, y, wide, high, depth + 1, u)) {
            unclip(u, w);
            any = true;
        } else if (strstr(cls, "SceneFace")) {
            u->scene = true;
        } else if (high > 400.0f && rd32(w + kMbSelf) != w && first_time(cls, high, 2)) {
            fprintf(stderr, "[menubars] not known: %s y %.0f, %.0f high\n", cls, y, high);
        }
    }
    if (side[0] && side[1] && fabsf(side_w[0] - side_w[1]) <= 4.0f) {
        u->side[0] = side[0];
        u->side[1] = side[1];
    }
    return any;
}

// The pages and their whole pictures (see above).
struct PageSeen { uint32_t page, last; uint16_t bare; bool had, comes_and_goes; };
PageSeen s_pages[32];
uint32_t s_page_draws, s_scene_at;                                  // s_scene_at: when a page with a 3D view seen was drawn last

PageSeen* page_seen(uint32_t page)
{
    s_page_draws++;
    PageSeen* old = &s_pages[0];
    for (PageSeen& e : s_pages) {
        if (e.page == page) {
            if (s_page_draws - e.last > 2000u) e = {page, 0, 0, false, false};   // not drawn for long: maybe another menu's now
            e.last = s_page_draws;
            return &e;
        }
        if (e.last < old->last) old = &e;
    }
    *old = {page, s_page_draws, 0, false, false};
    return old;
}

// Is there a 3D view in `group`, shown or not?
bool has_scene(uint32_t group, int depth, int* left)
{
    if (rd32(group + kMbSelf) != group) return false;
    for (uint32_t w = rd32(group + kMbFirst); wid_ok(w) && (*left)-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != group) break;
        if (strstr(widget_class(w), "SceneFace") || (depth < 10 && has_scene(w, depth + 1, left))) return true;
    }
    return false;
}

void page_picture(PageSeen* e, bool pic, bool scene)
{
    if (scene) s_scene_at = s_page_draws;
    if (pic && !e->comes_and_goes) {
        int left = 4000;
        const bool near_one = s_scene_at && s_page_draws - s_scene_at <= 16u;
        if (near_one || has_scene(e->page, 0, &left)) {
            e->comes_and_goes = true;
            if (first_time("scene", 0.0f, near_one ? 5 : 6))
                fprintf(stderr, "[menubars] a whole picture %s a 3D view: widened\n", near_one ? "drawn along with" : "on a page with");
        }
    }
    if (pic) {
        e->had = true;
        e->bare = 0;
    } else if (e->had && !e->comes_and_goes && ++e->bare >= 15) {
        e->comes_and_goes = true;
    }
}

// What slid off the middle (see above). A widget's x for one drawing, and the game's own to put back.
struct Pushed { uint32_t at[64]; float x[64]; int n; int left; };
struct Slid { uint32_t w; uint8_t step; };                          // step: 0 = in the middle, then up to kSlidSteps
const int kSlidSteps = 10;
Slid s_slid[1024];

Slid* slid_entry(uint32_t w, bool make)
{
    const uint32_t h = (w >> 4) * 2654435761u >> 22;
    for (uint32_t k = 0; k < 32; k++) {
        Slid& e = s_slid[(h + k) & 1023];
        if (e.w == w) return &e;
        if (!e.w) {
            if (!make) return nullptr;
            e.w = w;
            e.step = 0;
            return &e;
        }
    }
    if (make) memset(s_slid, 0, sizeof s_slid);                     // full: widgets of menus long gone
    return nullptr;
}

// GT Life's columns and status row (see above).
struct Aside { uint32_t w; float base, out; };
const int kRows = 16;
const int kMore = 128;
Aside s_aside[2 + kRows + kMore];                                   // the narrow column, the wide one, the menus' status rows, a replay's pieces
int s_next_row, s_next_more;

bool is_aside(uint32_t w)
{
    for (const Aside& a : s_aside) if (w && a.w == w) return true;
    return false;
}

// The x the game gave a widget, whether it was moved here or not.
float game_x(uint32_t w)
{
    const float x = rdf(w + kMbBox);
    for (const Aside& a : s_aside) if (a.w == w && x == a.out) return a.base;
    return x;
}

void aside(int k, uint32_t w, float shift, float gw = 1920.0f)      // gw: the width of the group it is in
{
    Aside& a = s_aside[k];
    const float base = game_x(w), width = rdf(w + kMbBox + 8);
    a.w = w;
    a.base = base;
    a.out = base + (width < 2.0f ? shift / gw : shift);
    if (rdf(w + kMbBox) != a.out) wrf(w + kMbBox, a.out);
}

// A replay's piece: by `shift` from where the game has it, now and whenever the game moves it.
void move_out(uint32_t w, float shift, float gw)
{
    int k = 2 + kRows;
    while (k < 2 + kRows + kMore && s_aside[k].w != w) k++;
    if (k == 2 + kRows + kMore) {
        k = 2 + kRows + s_next_more;
        s_next_more = (s_next_more + 1) % kMore;
    }
    aside(k, w, shift, gw);
}

// Is the status row all that `w`, a group over the whole middle, shows?
bool shows_row(uint32_t w, float wide, float high, int* left)
{
    int shown = 0;
    bool row = false;
    for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && (*left)-- > 0; c = rd32(c + kMbNext)) {
        if (rd32(c + kMbParent) != w) break;
        if (!(rd32(c + s_f->vis_word) & s_f->vis_bit)) continue;
        const float rw = rdf(c + kMbBox + 8), rh = rdf(c + kMbBox + 12);
        const float cw = rw < 2.0f ? rw * wide : rw, ch = rh < 2.0f ? rh * high : rh;
        const float cx = rw < 2.0f ? rdf(c + kMbBox) * wide : rdf(c + kMbBox), cy = rh < 2.0f ? rdf(c + kMbBox + 4) * high : rdf(c + kMbBox + 4);
        shown++;
        row |= cw >= 150.0f && cw <= 1400.0f && fabsf(cy) <= 2.0f && fabsf(ch - 80.0f) <= 2.0f && fabsf(cx + cw - 1880.0f) <= 6.0f;
    }
    return row && shown == 1;
}

// The status row of any menu, out to the right edge. True: it is out there.
bool status_row(uint32_t page)
{
    int left = 400;
    bool any = false;
    if (rd32(page + kMbSelf) != page) return false;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit) || rd32(w + kMbSelf) != w) continue;
        const float bw = rdf(w + kMbBox + 8), bh = rdf(w + kMbBox + 12);
        const float wide = bw < 2.0f ? bw * 1920.0f : bw, high = bh < 2.0f ? bh * 1080.0f : bh;
        int k = 2;
        while (k < 2 + kRows && s_aside[k].w != w) k++;
        const bool known = k < 2 + kRows;
        const float x = bw < 2.0f ? game_x(w) * 1920.0f : game_x(w);
        if (fabsf(wide - 1920.0f) <= 8.0f && fabsf(x) <= (known ? 1000.0f : 4.0f) && shows_row(w, wide, high, &left)) {
            if (!known) {
                k = 2 + s_next_row;
                s_next_row = (s_next_row + 1) % kRows;
            }
            aside(k, w, beyond());
            any = true;
            if (first_time("row", high, 9)) fprintf(stderr, "[menubars] status row (box %.0f high): to the right edge\n", high);
        } else if (known) {
            if (rdf(w + kMbBox) == s_aside[k].out) wrf(w + kMbBox, s_aside[k].base);   // it shows more than the row now: back
            s_aside[k].w = 0;
        }
    }
    return any;
}

bool home_sides(uint32_t page)
{
    uint32_t found[2] = {0, 0};
    int left = 400;
    if (rd32(page + kMbSelf) != page) return false;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit) || rd32(w + kMbSelf) != w) continue;
        const float bw = rdf(w + kMbBox + 8), bh = rdf(w + kMbBox + 12), gx = game_x(w);
        const float wide = bw < 2.0f ? bw * 1920.0f : bw, high = bh < 2.0f ? bh * 1080.0f : bh, x = bw < 2.0f ? gx * 1920.0f : gx;
        if (fabsf(high - 1080.0f) <= 4.0f && fabsf(wide - 96.0f) <= 2.0f && fabsf(x) <= 2.0f) found[0] = w;
        else if (fabsf(high - 1080.0f) <= 4.0f && fabsf(wide - 280.0f) <= 2.0f && fabsf(x - 96.0f) <= 2.0f) found[1] = w;
    }
    if (!found[0] || !found[1]) return false;
    aside(0, found[0], -beyond() - 1.0f);
    aside(1, found[1], -beyond() - 1.0f);
    if (first_time("home", 0.0f, 8)) fprintf(stderr, "[menubars] GT Life: columns to the left edge (GT5_HOME_SIDES=0 leaves them)\n");
    return true;
}

// GT Life's labels ("GT Life" over its button): a box kept 15 inside the 16:9 middle, in a group over the whole page, that
// holds the label and its arrow (28 x 28), whose x the game takes from the button and then keeps inside the box. With the
// button out at the edge both go over it. The game sets their x all the time, also while they are drawn, so those stay its
// own: the two parts get a horizontal scale of almost 1 round a point far away, which is a shift the game doesn't touch.
struct Label { uint32_t w; float tip; };                            // tip: the button's middle on the canvas, as last seen
Label s_label[8];
int s_next_label;
const float kShiftScale = 0.998f;

// Draws `part` shift further right than it is (0: where it is).
void shift_part(uint32_t part, float shift, float gw = 1920.0f)      // gw: the width of the group it is in
{
    const float own = rdf(part + kMbBox + 8), wide = own > 0.0f && own < 2.0f ? own * gw : own, was = rdf(part + s_f->scale);
    if (!(wide >= 2.0f) || (was != 1.0f && was != kShiftScale) || (shift == 0.0f && was == 1.0f)) return;
    const float scale = shift == 0.0f ? 1.0f : kShiftScale, center = shift == 0.0f ? 0.5f : 0.5f + shift / (wide * (1.0f - kShiftScale));
    if (was == scale && rdf(part + s_f->center) == center) return;
    wrf(part + s_f->center, center);
    wrf(part + s_f->scale, scale);
    flags_or(part + s_f->dirty_word, s_f->dirty_bit);
}

void label_out(uint32_t w, uint32_t body, uint32_t arrow)
{
    const float x = rdf(w + kMbBox), wide = rdf(w + kMbBox + 8), ax = rdf(arrow + kMbBox), edge = 15.0f - beyond();
    Label* l = nullptr;
    for (Label& e : s_label) if (e.w == w) l = &e;
    float tip = 9999.0f;
    bool right = false;
    if (wide >= 28.0f && wide <= 800.0f) {
        if (fabsf(x - 15.0f) <= 1.5f) {                             // where the game keeps it, on the left
            if (ax < -1.0f && ax > -2000.0f) tip = x + ax + 14.0f;  // the button's place
            else if (ax <= 1.0f && l) tip = l->tip;                 // kept inside the box already: as last seen
        } else if (x + wide >= 1885.0f && x + wide <= 1921.0f) {    // and on the right
            if (ax > wide - 27.0f && ax < 2000.0f) tip = x + ax + 14.0f;
            else if (ax >= wide - 29.0f && l) tip = l->tip;
            right = tip < 9000.0f;
        }
    }
    if (tip > 9000.0f) {                                            // over something in the middle
        shift_part(body, 0.0f);
        shift_part(arrow, 0.0f);
        return;
    }
    if (!l) {
        l = &s_label[s_next_label];
        s_next_label = (s_next_label + 1) % 8;
        l->w = w;
    }
    l->tip = tip;
    const float to = right ? floorf(fminf(tip - wide * 0.5f, x + beyond())) : floorf(fmaxf(tip - wide * 0.5f, edge));
    const float in = fmaxf(0.0f, fminf(tip - 14.0f - to, wide - 28.0f));
    float opens = rdf(w + s_f->scale);                              // (it opens and closes by its own scale)
    if (!(opens >= 0.05f && opens <= 4.0f)) opens = 1.0f;
    shift_part(body, (to - x) / opens);
    shift_part(arrow, (to - x) / opens + in - (right ? wide - 28.0f : 0.0f));   // the arrow is drawn at the box's end
    // Out of the box, the arrow is put to its end by the game while it is drawn, but not every time: then it was drawn as far out
    // again. So it is put there here; whether the game does it as well makes no difference then.
    const float end = right ? wide - 28.0f : 0.0f;
    if (right ? ax > end : ax < end) {
        wrf(arrow + kMbBox, end);
        flags_or(arrow + s_f->dirty_word, s_f->dirty_bit);
    }
    if (first_time("label", 0.0f, 10)) fprintf(stderr, "[menubars] GT Life: labels shifted to their buttons\n");
}

void labels_out(uint32_t page)
{
    int left = 400;
    for (uint32_t g = rd32(page + kMbFirst); wid_ok(g) && left-- > 0; g = rd32(g + kMbNext)) {
        if (rd32(g + kMbParent) != page) break;
        if (!(rd32(g + s_f->vis_word) & s_f->vis_bit) || rd32(g + kMbSelf) != g || strcmp(widget_class(g), "10mComposite")) continue;
        for (uint32_t w = rd32(g + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
            if (rd32(w + kMbParent) != g) break;
            if (!(rd32(w + s_f->vis_word) & s_f->vis_bit) || rd32(w + kMbSelf) != w || strcmp(widget_class(w), "5mVBox")) continue;
            uint32_t body = 0, arrow = 0;
            for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != w) break;
                const bool small = fabsf(rdf(c + kMbBox + 8) - 28.0f) <= 1.0f && fabsf(rdf(c + kMbBox + 12) - 28.0f) <= 1.0f;
                (small ? arrow : body) = c;
            }
            if (body && arrow) label_out(w, body, arrow);           // (the arrow may be hidden while the label opens)
        }
    }
}

// The box of a widget that lies on the page itself or on a group over all of it, in pixels: the game has it in those, or in
// parts of the group's (sizes up to 1, the place then too).
struct Box { float x, y, w, h; };
Box page_box(uint32_t w, float gw = 1920.0f, float gh = 1080.0f)
{
    Box b = {rdf(w + kMbBox), rdf(w + kMbBox + 4), rdf(w + kMbBox + 8), rdf(w + kMbBox + 12)};
    if (b.w < 2.0f) { b.x *= gw; b.w *= gw; }
    if (b.h < 2.0f) { b.y *= gh; b.h *= gh; }
    return b;
}

// Draws picture w, `wide` wide, out to the picture's edge on one side (1: the right one), its other end where it was.
void side_out(uint32_t w, int right, float wide)
{
    if (rdf(w + s_f->scale) != 1.0f) return;                        // done, or the game sizes it
    wrf(w + s_f->center, right ? 0.0f : 1.0f);
    wrf(w + s_f->scale, 1.0f + (beyond() + 2.0f) / wide);
    flags_or(w + s_f->dirty_word, s_f->dirty_bit);
}

// GT Auto: a picture in the top left corner and one in the bottom right, on the page itself. Each is drawn out to the picture's
// edge, its other end where it was. GT5_MENU_PICTURES=0 leaves them.
void corners_out(uint32_t page)
{
    uint32_t at[2] = {0, 0};
    int left = 400;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit) || strcmp(widget_class(w), "10mImageFace")) continue;
        const Box b = page_box(w);
        const float x = b.x, y = b.y, wide = b.w, high = b.h;
        if (!(wide >= 400.0f && wide <= 900.0f && high >= 250.0f && high <= 800.0f)) continue;
        if (fabsf(x) <= 2.0f && y >= 0.0f && y <= 130.0f) at[0] = w;
        else if (fabsf(x + wide - 1920.0f) <= 2.0f && y + high >= 880.0f && y + high <= 1082.0f) at[1] = w;
    }
    if (!at[0] || !at[1]) return;
    for (int k = 0; k < 2; k++) side_out(at[k], k, page_box(at[k]).w);
    if (first_time("corners", 0.0f, 11)) fprintf(stderr, "[menubars] corner pictures: out to the edges\n");
}

// The choice of a course (Practice): a row of tabs as wide as the middle, with a picture before the first tab and one after the
// last that end at its edges. Those go out to the picture's edges, and the page's whole picture is widened. True: such a row is
// in `group`, gw x gh at the middle's left end. GT5_MENU_PICTURES=0 leaves them.
bool tabs_out(uint32_t group, float gw, float gh, int depth, int* left)
{
    if (rd32(group + kMbSelf) != group) return false;
    uint32_t end[2] = {0, 0};
    float wide[2] = {0.0f, 0.0f};
    int between = 0;
    bool any = false;
    for (uint32_t w = rd32(group + kMbFirst); wid_ok(w) && (*left)-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != group) break;
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit)) continue;
        const Box b = page_box(w, gw, gh);
        if (rd32(w + kMbSelf) == w) {
            if (gh <= 100.0f) between++;
            else if (depth < 3 && fabsf(b.x) <= 2.0f && fabsf(b.w - 1920.0f) <= 4.0f) any |= tabs_out(w, b.w, b.h, depth + 1, left);
        } else if (gh >= 30.0f && gh <= 100.0f && b.w >= 100.0f && b.w <= 600.0f && !strcmp(widget_class(w), "10mImageFace")) {
            const int k = fabsf(b.x) <= 2.0f ? 0 : fabsf(b.x + b.w - 1920.0f) <= 2.0f ? 1 : -1;
            if (k >= 0) {
                end[k] = w;
                wide[k] = b.w;
            }
        }
    }
    if (!end[0] || !end[1] || between < 2) return any;
    for (int k = 0; k < 2; k++) side_out(end[k], k, wide[k]);
    if (first_time("tabs", 0.0f, 14)) fprintf(stderr, "[menubars] a row of tabs: its ends and the page's picture out to the edges\n");
    return true;
}

// GT Life's buttons ("Select", "Back"): a box 90 high at the bottom, in the middle of what the columns on the left leave free.
// With those out at the edge it goes to the middle of the picture. Each of the three panes (GT Life, Profile, Community) has
// its own; a pane slides in and out, and its box with it.
void buttons_middle(uint32_t page)
{
    int left = 600;
    for (uint32_t pane = rd32(page + kMbFirst); wid_ok(pane) && left-- > 0; pane = rd32(pane + kMbNext)) {
        if (rd32(pane + kMbParent) != page) break;
        const Box pb = page_box(pane);
        if (!(rd32(pane + s_f->vis_word) & s_f->vis_bit) || rd32(pane + kMbSelf) != pane || !(fabsf(pb.w - 1920.0f) <= 4.0f) || !(pb.h >= 1070.0f)) continue;
        for (uint32_t row = rd32(pane + kMbFirst); wid_ok(row) && left-- > 0; row = rd32(row + kMbNext)) {
            if (rd32(row + kMbParent) != pane) break;
            const Box rb = page_box(row, pb.w, pb.h);
            if (!(rd32(row + s_f->vis_word) & s_f->vis_bit) || rd32(row + kMbSelf) != row || strcmp(widget_class(row), "5mHBox") ||
                !(fabsf(rb.h - 1080.0f) <= 4.0f) || !(rb.x >= 200.0f) || !(rb.w >= 1000.0f)) continue;
            const uint32_t b = rd32(row + kMbFirst);
            if (!wid_ok(b) || rd32(b + kMbParent) != row || rd32(b + kMbSelf) != b) continue;
            const Box bb = page_box(b, rb.w, rb.h);
            const float shift = roundf(960.0f - (rb.x + bb.x + bb.w * 0.5f));
            if (!(fabsf(bb.y - 990.0f) <= 2.0f) || !(fabsf(bb.h - 90.0f) <= 2.0f) || !(fabsf(shift) <= 500.0f)) continue;
            shift_part(b, shift, rb.w);
            if (first_time("buttons", 0.0f, 16)) fprintf(stderr, "[menubars] GT Life: buttons to the middle\n");
        }
    }
}

// The choice of a series (A-Spec): a photo over the whole middle, then a group over it with the red panels: large ones, and a
// title bar 200 high that waits wholly beside the middle, on the left, until an event is chosen. The photo is enlarged both ways,
// so the people in it keep their shape (some of the floor goes out at the bottom); the bar waits further out, and is back on
// the game's way when it has come in a good part. The events' own picture (2120 wide, in the first of the large panels, 2040 from
// its left end; it comes to rest at -198) is enlarged both ways as far as it takes to reach both edges, and the series' rows, which
// the game slides out to the left, go on as the bar comes in. True: this is such a page. GT5_MENU_PICTURES=0 leaves it.
bool series_page(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return false;
    uint32_t photo = 0, bar = 0, events = 0, rows = 0;
    int left = 200, large = 0;
    float bar_x = 0.0f;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0 && !rows; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        const Box b = page_box(w);
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit) || !(fabsf(b.x) <= 2.0f) || !(fabsf(b.y) <= 2.0f) || !(fabsf(b.w - 1920.0f) <= 4.0f) ||
            !(fabsf(b.h - 1080.0f) <= 4.0f)) continue;
        if (!photo) {
            if (!strcmp(widget_class(w), "10mImageFace")) photo = w;
            continue;
        }
        if (rd32(w + kMbSelf) != w) continue;
        if (bar) {                                                  // the rows: the group after the panels, with a box wider than the middle
            const uint32_t box = rd32(w + kMbFirst);
            if (wid_ok(box) && rd32(box + kMbParent) == w && !strcmp(widget_class(box), "5mVBox") && page_box(box).w > 2000.0f) rows = w;
            continue;
        }
        if (strcmp(widget_class(w), "5mHBox")) continue;
        large = 0;
        for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
            if (rd32(c + kMbParent) != w) break;
            if (rd32(c + kMbSelf) != c || strcmp(widget_class(c), "10mComposite")) continue;
            const Box k = page_box(c, b.w, b.h);
            if (!(fabsf(k.w - 1920.0f) <= 4.0f)) continue;
            if (fabsf(k.h - 1080.0f) <= 4.0f) {
                large++;
                const uint32_t f = rd32(c + kMbFirst);
                if (events || !wid_ok(f) || rd32(f + kMbParent) != c || strcmp(widget_class(f), "10mImageFace")) continue;
                const Box e = page_box(f);
                if (fabsf(e.x - 2040.0f) <= 4.0f && fabsf(e.w - 2120.0f) <= 4.0f && fabsf(e.h - 1080.0f) <= 4.0f) events = f;
            }
            else if (fabsf(k.h - 200.0f) <= 2.0f) {
                bar = c;
                bar_x = k.x;
            }
        }
        if (large < 2) bar = 0;
    }
    if (!photo || !bar) return false;
    if (rdf(photo + s_f->scale) == 1.0f && rdf(photo + s_f->scale + 4) == 1.0f) {
        wrf(photo + s_f->center, 0.5f);
        wrf(photo + s_f->center + 4, 0.1f);
        wrf(photo + s_f->scale, s_bars_scale);
        wrf(photo + s_f->scale + 4, s_bars_scale);
        flags_or(photo + s_f->dirty_word, s_f->dirty_bit);
    }
    const float out = fminf(1.0f, fmaxf(0.0f, (-bar_x - 1300.0f) / 620.0f));   // 1: waiting, 0: in
    shift_part(bar, -2.0f * (beyond() + 4.0f) * out);               // (twice: a strip in it is itself widened)
    if (rows) shift_part(rows, -(beyond() + 4.0f) * (1.0f - out));
    if (events && rdf(events + s_f->scale) == 1.0f && rdf(events + s_f->scale + 4) == 1.0f) {
        const float l = fmaxf(0.0f, beyond() + 2.0f - 198.0f), g = beyond() + 2.0f, k = 1.0f + (l + g) / 2120.0f;
        wrf(events + s_f->center, l / (l + g));
        wrf(events + s_f->center + 4, 0.5f);
        wrf(events + s_f->scale, k);
        wrf(events + s_f->scale + 4, k);
        flags_or(events + s_f->dirty_word, s_f->dirty_bit);
        if (first_time("events", 0.0f, 18)) fprintf(stderr, "[menubars] choice of an event: picture enlarged (x %.3f)\n", k);
    }
    if (first_time("series", 0.0f, 17)) fprintf(stderr, "[menubars] choice of a series: photo enlarged, title bar waits further out\n");
    return true;
}

// An event's page (Sunday Cup): behind the races along the bottom lies a dark layer, not quite as wide as the middle, under a
// picture strip as high as it (a pattern, which goes out to the edges). The layer is hidden: the pattern shows better without
// it. GT5_RESULTS_DIM=1 keeps it.
void event_shade(uint32_t page)
{
    int left = 300;
    for (uint32_t g = rd32(page + kMbFirst); wid_ok(g) && left-- > 0; g = rd32(g + kMbNext)) {
        if (rd32(g + kMbParent) != page) break;
        const Box gb = page_box(g);
        if (!(rd32(g + s_f->vis_word) & s_f->vis_bit) || rd32(g + kMbSelf) != g || !(fabsf(gb.w - 1920.0f) <= 4.0f)) continue;
        for (uint32_t b = rd32(g + kMbFirst); wid_ok(b) && left-- > 0; b = rd32(b + kMbNext)) {
            if (rd32(b + kMbParent) != g) break;
            const Box bb = page_box(b, gb.w, gb.h);
            if (rd32(b + kMbSelf) != b || !(fabsf(bb.w - 1920.0f) <= 4.0f) || !(fabsf(bb.h - 336.0f) <= 4.0f)) continue;
            const uint32_t dark = rd32(b + kMbFirst), pattern = wid_ok(dark) ? rd32(dark + kMbNext) : 0;
            if (!wid_ok(pattern) || rd32(dark + kMbParent) != b || rd32(pattern + kMbParent) != b) continue;
            const Box d = page_box(dark, bb.w, bb.h), q = page_box(pattern, bb.w, bb.h);
            if (strcmp(widget_class(dark), "10mColorFace") || strcmp(widget_class(pattern), "10mImageFace") || !(d.w >= 1800.0f) || !(d.w <= 1922.0f) ||
                !(fabsf(q.w - 1920.0f) <= 4.0f) || !(fabsf(d.y - q.y) <= 2.0f) || !(fabsf(d.h - q.h) <= 2.0f) || !(d.h <= 400.0f)) continue;
            if (!(rd32(dark + s_f->vis_word) & s_f->vis_bit)) continue;
            flags_and(dark + s_f->vis_word, ~s_f->vis_bit);
            flags_or(dark + s_f->vchg_word, s_f->vchg_bit);
            if (first_time("shade", 0.0f, 19)) fprintf(stderr, "[menubars] an event's page: dark layer under the races hidden (GT5_RESULTS_DIM=1 keeps it)\n");
        }
    }
}

// Before a race: the course's map (768 x 432) and the texts about course and race on the left, the starting grid on the right,
// over the 3D picture. They go out to its edges, with the margins they have at 16:9. GT5_RACE_SIDES=0 leaves them.
// Arcade Mode's time trial and drift trial have the same with other groups: the map 8 higher, the texts 768 wide, and the
// rankings (880 wide) in the grid's place.
void before_race(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return;
    uint32_t map = 0, texts = 0, grid = 0;
    bool trial = false;
    int left = 200;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit) || rd32(w + kMbSelf) != w) continue;
        const Box b = page_box(w);
        const char* cls = widget_class(w);
        if (!strcmp(cls, "10mComposite") && fabsf(b.x) <= 2.0f && fabsf(b.y - 240.0f) <= 2.0f && fabsf(b.w - 768.0f) <= 2.0f && fabsf(b.h - 432.0f) <= 2.0f) map = w;
        else if (!strcmp(cls, "5mHBox") && fabsf(b.x - 100.0f) <= 2.0f && fabsf(b.y) <= 2.0f && b.w >= 700.0f && b.w <= 1300.0f && fabsf(b.h - 1080.0f) <= 4.0f) texts = w;
        else if (!strcmp(cls, "10mComposite") && fabsf(b.x - 1160.0f) <= 2.0f && fabsf(b.y - 80.0f) <= 2.0f && fabsf(b.w - 720.0f) <= 2.0f && b.h >= 400.0f) grid = w;
        if (strcmp(cls, "10mComposite")) continue;
        if (fabsf(b.x) <= 2.0f && fabsf(b.y - 232.0f) <= 2.0f && fabsf(b.w - 768.0f) <= 2.0f && fabsf(b.h - 432.0f) <= 2.0f) { map = w; trial = true; }
        else if (trial && fabsf(b.x - 100.0f) <= 2.0f && fabsf(b.y) <= 2.0f && fabsf(b.w - 768.0f) <= 2.0f && fabsf(b.h - 1080.0f) <= 4.0f) texts = w;
        else if (trial && fabsf(b.x - 1000.0f) <= 2.0f && fabsf(b.y - 80.0f) <= 2.0f && fabsf(b.w - 880.0f) <= 2.0f && b.h >= 400.0f) grid = w;
    }
    if (!map || !texts) return;
    shift_part(map, -beyond());
    shift_part(texts, -beyond());
    if (grid) shift_part(grid, beyond());
    if (first_time("before", trial ? 1.0f : 0.0f, 20))
        fprintf(stderr, "[menubars] before a %s: course and texts to the left edge%s (GT5_RACE_SIDES=0 leaves them)\n", trial ? "trial" : "race", grid ? trial ? ", rankings to the right" : ", grid to the right" : "");
}

// A replay: on the left the tyres' and the map's panels (444 wide), on the right the drivers' (444 wide too), along the top a row
// 120 high with position, lap and times, along the bottom one with buttons. What isn't in the middle goes out by the way the
// picture goes on, on its own x, as in the race display, so that the map's cut goes along. The buttons at the bottom stay, and
// so do the ones under the map, until it is hidden: the pointer doesn't leave the 16:9 middle here.
// True: this is a replay's page. GT5_RACE_SIDES=0 leaves it.
bool replay_page(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return false;
    uint32_t piece[24], bar_left = 0;
    float dir[24], in[24];
    int n = 0, panels[2] = {0, 0}, left = 400;
    bool display = false;
    const auto add = [&](uint32_t w, float d, float gw = 1920.0f) {
        if (n >= 24) return;
        piece[n] = w;
        in[n] = gw;
        dir[n++] = d;
    };
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (rd32(w + kMbSelf) != w || strcmp(widget_class(w), "10mComposite")) continue;
        const Box b = page_box(w);
        if (!(fabsf(b.w - 1920.0f) <= 4.0f)) continue;
        if (fabsf(b.h - 1080.0f) <= 4.0f) {
            const uint32_t g = rd32(w + kMbFirst);                  // the panels: one group further in
            if (!wid_ok(g) || rd32(g + kMbParent) != w || rd32(g + kMbSelf) != g) continue;
            for (uint32_t c = rd32(g + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != g) break;
                if (strstr(widget_class(c), "RaceDisplayFace")) display = true;
                const Box k = page_box(c);
                if (rd32(c + kMbSelf) != c || !(fabsf(k.w - 444.0f) <= 4.0f)) continue;
                const float x = rdf(c + kMbBox + 8) < 2.0f ? game_x(c) * 1920.0f : game_x(c);
                const int side = x + k.w * 0.5f > 960.0f ? 1 : 0;
                panels[side]++;
                if (side || !(fabsf(k.h - 484.0f) <= 4.0f)) {
                    add(c, side ? 1.0f : -1.0f);
                    continue;
                }
                for (uint32_t e = rd32(c + kMbFirst); wid_ok(e) && left-- > 0; e = rd32(e + kMbNext)) {   // the map: all but its buttons
                    if (rd32(e + kMbParent) != c) break;
                    const Box q = page_box(e, k.w, k.h);
                    // the buttons: only as far as the panel has gone (20: in its place, -480: hidden, still in a wide picture)
                    add(e, q.y >= 440.0f ? -fminf(1.0f, fmaxf(0.0f, (20.0f - x) / 400.0f)) : -1.0f, k.w);
                }
            }
        } else if (fabsf(b.h - 120.0f) <= 4.0f) {
            for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != w) break;
                if (rd32(c + kMbSelf) != c) continue;
                const Box k = page_box(c, 1920.0f, b.h);
                const float x = rdf(c + kMbBox + 8) < 2.0f ? game_x(c) * 1920.0f : game_x(c);
                if (!(k.w >= 40.0f) || !(k.w <= 500.0f)) continue;
                if (b.y >= 500.0f) {                                // the buttons stay
                    if (fabsf(k.w - 384.0f) <= 2.0f && x <= 300.0f) bar_left = c;
                } else if (x <= 300.0f) add(c, -1.0f);
                else if (x + k.w >= 1600.0f && x >= 1200.0f && x < 1900.0f && fabsf(k.w - 586.0f) > 4.0f) add(c, 1.0f);
            }
        }
    }
    if (!display || !bar_left || !panels[0] || !panels[1]) return false;
    for (int i = 0; i < n; i++) move_out(piece[i], dir[i] * beyond(), in[i]);
    if (first_time("replay", 0.0f, 21)) fprintf(stderr, "[menubars] a replay: %d pieces out to the edges, all buttons stay (GT5_RACE_SIDES=0 leaves them)\n", n);
    return true;
}

// The licence tests: a book over the whole picture. A colour bar (121 wide, a black one 60 wide beside it) behind the photo on the
// left, and the shade behind the tests along the bottom (2457 wide), start at the middle's left end: both go on to the picture's
// edge. GT5_MENU_PICTURES=0 leaves them.
void license_page(uint32_t page)
{
    const uint32_t none = 0;
    const auto group = [](uint32_t w, float y, float h) {           // a group that is shown, as wide as the middle
        const Box b = page_box(w);
        return rd32(w + kMbSelf) == w && (rd32(w + s_f->vis_word) & s_f->vis_bit) && fabsf(b.x) <= 2.0f && fabsf(b.w - 1920.0f) <= 4.0f &&
               fabsf(b.y - y) <= 2.0f && fabsf(b.h - h) <= 4.0f;
    };
    const auto first = [&](uint32_t g) { const uint32_t c = g ? rd32(g + kMbFirst) : none; return wid_ok(c) && rd32(c + kMbParent) == g ? c : none; };
    int left = 200;
    if (rd32(page + kMbSelf) != page) return;
    for (uint32_t a = first(page); wid_ok(a) && left-- > 0; a = rd32(a + kMbNext)) {
        if (rd32(a + kMbParent) != page) break;
        if (!group(a, 0.0f, 1080.0f)) continue;
        const uint32_t b = first(a), c = b && group(b, 0.0f, 1080.0f) ? first(b) : none;
        if (!c || !group(c, 0.0f, 1080.0f)) continue;
        uint32_t bar = 0, black = 0;
        for (uint32_t w = first(c); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
            if (rd32(w + kMbParent) != c) break;
            const Box q = page_box(w);
            if (strcmp(widget_class(w), "10mColorFace") || !(fabsf(q.y - 108.0f) <= 2.0f) || !(fabsf(q.h - 531.0f) <= 2.0f)) continue;
            if (fabsf(q.x) <= 1.0f && fabsf(q.w - 121.0f) <= 2.0f) bar = w;
            else if (fabsf(q.x - 121.0f) <= 1.0f && fabsf(q.w - 60.0f) <= 2.0f) black = w;
        }
        if (!bar || !black) continue;
        side_out(bar, 0, page_box(bar).w);
        if (first_time("license", 0.0f, 22)) fprintf(stderr, "[menubars] licence tests: colour bar and shade to the left edge\n");
        for (uint32_t t = rd32(b + kMbNext); wid_ok(t) && left-- > 0; t = rd32(t + kMbNext)) {
            if (rd32(t + kMbParent) != a) break;
            if (!group(t, 715.0f, 365.0f)) continue;
            const uint32_t shade = first(t);
            const Box q = shade ? page_box(shade, 1920.0f, 365.0f) : Box{};
            if (!shade || strcmp(widget_class(shade), "10mColorFace") || !(fabsf(q.x) <= 2.0f) || !(q.w >= 1900.0f) || rdf(shade + s_f->scale) != 1.0f) continue;
            const float l = -beyond() - 2.0f, e = fmaxf(q.w, 1920.0f + beyond() + 2.0f), k = (e - l) / q.w;   // from edge to edge at least
            wrf(shade + s_f->center, -l / (q.w * (k - 1.0f)));
            wrf(shade + s_f->scale, k);
            flags_or(shade + s_f->dirty_word, s_f->dirty_bit);
        }
    }
}

// The dealerships: what stands on the left goes to the picture's left edge. The page's title; with one car shown its name and
// colour (a row 72 high) and the times of day (a list 516 wide, set with up and down); in the list of cars the make's logo, the
// number of cars and the chosen one's name. A car's description goes to the right edge. The price stays. What lies in a box that sets its x is shifted, the rest gets
// another x. GT5_HOME_SIDES=0 leaves them.
void dealer_page(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return;
    const auto near_box = [](const Box& b, float x, float y, float w, float h) {
        return fabsf(b.x - x) <= 2.0f && fabsf(b.y - y) <= 2.0f && (w == 0.0f || fabsf(b.w - w) <= 2.0f) && (h == 0.0f || fabsf(b.h - h) <= 2.0f);
    };
    const auto own = [](uint32_t w, float gw, float gh) {           // its box, with the x the game gave it
        Box b = page_box(w, gw, gh);
        b.x = game_x(w) * (rdf(w + kMbBox + 8) < 2.0f ? gw : 1.0f);
        return b;
    };
    uint32_t title = 0, one = 0, times = 0, name[8], list = 0;
    int left = 400, names = 0;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        const char* cls = widget_class(w);
        const Box b = own(w, 1920.0f, 1080.0f);
        if (!strcmp(cls, "9mTextFace") && near_box(b, 72.0f, 15.0f, 768.0f, 112.0f)) title = w;
        if (rd32(w + kMbSelf) != w || !near_box(b, 0.0f, 0.0f, 1920.0f, 1080.0f)) continue;
        if (!strcmp(cls, "5mVBox")) {
            for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != w) break;
                const Box q = page_box(c);
                if (rd32(c + kMbSelf) != c) continue;
                if (!strcmp(widget_class(c), "5mVBox") && near_box(q, 46.0f, 620.0f, 516.0f, 216.0f)) { one = w; times = c; }
                if (!near_box(q, 0.0f, 0.0f, 1920.0f, 1080.0f)) continue;
                // (the row is there twice, dark for the studio and light for the other times; one is shown)
                for (uint32_t h = rd32(c + kMbFirst); wid_ok(h) && left-- > 0; h = rd32(h + kMbNext)) {
                    if (rd32(h + kMbParent) != c) break;
                    if (rd32(h + kMbSelf) != h) continue;
                    for (uint32_t n = rd32(h + kMbFirst); wid_ok(n) && left-- > 0; n = rd32(n + kMbNext)) {
                        if (rd32(n + kMbParent) != h) break;
                        if (names < 8 && !strcmp(widget_class(n), "5mHBox") && near_box(page_box(n), 90.0f, 100.0f, 0.0f, 72.0f)) name[names++] = n;
                    }
                }
            }
        } else if (!strcmp(cls, "5mSBox")) {
            for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != w) break;
                if (!strcmp(widget_class(c), "10mImageFace") && near_box(page_box(c), 99.0f, 130.0f, 192.0f, 108.0f)) list = w;
            }
        }
    }
    if (!title || !one || !times) return;
    const float d = -beyond();
    move_out(title, d, 1920.0f);
    shift_part(times, d);
    for (int i = 0; i < names; i++) shift_part(name[i], d);
    for (uint32_t c = list ? rd32(list + kMbFirst) : 0; wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
        if (rd32(c + kMbParent) != list) break;
        if (!strcmp(widget_class(c), "10mImageFace") && near_box(page_box(c), 99.0f, 130.0f, 192.0f, 108.0f)) shift_part(c, d);
        const Box t = page_box(c);                                  // a car's description, on a shade of its own: to the right edge
        if (rd32(c + kMbSelf) == c && !strcmp(widget_class(c), "5mSBox") && fabsf(t.y) <= 2.0f && fabsf(t.w - 844.0f) <= 2.0f && fabsf(t.h - 1080.0f) <= 2.0f) {
            shift_part(c, beyond() + 2.0f);
            if (first_time("words", 0.0f, 29)) fprintf(stderr, "[menubars] dealerships: a car's description to the right edge\n");
        }
        if (rd32(c + kMbSelf) != c || !near_box(page_box(c), 0.0f, 0.0f, 1920.0f, 1080.0f)) continue;
        for (uint32_t e = rd32(c + kMbFirst); wid_ok(e) && left-- > 0; e = rd32(e + kMbNext)) {
            if (rd32(e + kMbParent) != c) break;
            const Box q = own(e, 1920.0f, 1080.0f);
            const char* cls = widget_class(e);
            if ((!strcmp(cls, "5mHBox") && near_box(q, 72.0f, 750.0f, 0.0f, 66.0f)) || (!strcmp(cls, "9mTextFace") && near_box(q, 100.0f, 732.0f, 1200.0f, 36.0f)))
                move_out(e, d, 1920.0f);
        }
    }
    if (first_time("dealer", 0.0f, 23)) fprintf(stderr, "[menubars] dealerships: title, car, times of day to the left edge (GT5_HOME_SIDES=0 leaves them)\n");
}

// The Tuning Shop: a dark photo over the whole middle, coloured tabs (134 wide) and the title, upright, along the left end, thin
// marks in the four corners (100 x 540 each). The photo is enlarged both ways to fill the picture (GT5_MENU_PICTURES=0 leaves
// it), tabs, title and marks go out to its edges (GT5_HOME_SIDES=0 leaves them); the list stays. The pages of the kinds of parts
// have title and marks too, but no tabs. Their pictures hold parts that the names and prices are laid out to: they are never
// enlarged. 0: another page, 1: the photo is enlarged, 2: the page's picture is to stay as it is.
// Beside such a picture's edges its outermost kFillFrom columns go on, turned round and stretched (fill_sides): what it has there is
// mostly a plain backdrop with some light. GT5_SIDE_FILL=0 leaves the sides black.
uint32_t s_fill;                                                    // the picture to be done so on the page being drawn, 0: none
bool s_side_fill = true;

int tuning_page(uint32_t page)
{
    s_fill = 0;
    if (rd32(page + kMbSelf) != page) return 0;
    uint32_t photo = 0, tabs = 0, title = 0, mark[4];
    float dir[4];
    int marks = 0, left = 200;
    const auto is = [](uint32_t w, float x, float y, float wide, float high) {
        Box b = page_box(w);
        b.x = game_x(w) * (rdf(w + kMbBox + 8) < 2.0f ? 1920.0f : 1.0f);
        return fabsf(b.x - x) <= 2.0f && fabsf(b.y - y) <= 2.0f && fabsf(b.w - wide) <= 2.0f && fabsf(b.h - high) <= 2.0f;
    };
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        const char* cls = widget_class(w);
        if (!strcmp(cls, "10mImageFace") && is(w, 0.0f, 0.0f, 1920.0f, 1080.0f)) photo = w;
        else if (!strcmp(cls, "5mVBox") && is(w, 0.0f, 110.0f, 134.0f, 856.0f)) tabs = w;
        else if (!strcmp(cls, "9mTextFace") && is(w, 0.0f, 966.0f, 816.0f, 91.0f)) title = w;
        else if (rd32(w + kMbSelf) == w && !strcmp(cls, "10mComposite") && is(w, 0.0f, 0.0f, 1920.0f, 1080.0f))
            for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != w) break;
                if (marks >= 4 || strcmp(widget_class(c), "10mImageFace")) continue;
                for (int k = 0; k < 4; k++)
                    if (is(c, k & 1 ? 1820.0f : 0.0f, k & 2 ? 540.0f : 0.0f, 100.0f, 540.0f)) {
                        dir[marks] = k & 1 ? 1.0f : -1.0f;
                        mark[marks++] = c;
                        break;
                    }
            }
    }
    if (!photo || marks != 4 || (!tabs && !title)) return 0;
    if (s_home) {
        if (tabs) move_out(tabs, -beyond() - 1.0f, 1920.0f);        // (beyond() is rounded down: no gap at the edge)
        if (title) move_out(title, -beyond(), 1920.0f);
        for (int k = 0; k < 4; k++) move_out(mark[k], dir[k] * (beyond() + 1.0f), 1920.0f);
    }
    if (first_time("tuning", 0.0f, 24)) fprintf(stderr, "[menubars] Tuning Shop: photo enlarged, tabs and title to the left edge\n");
    if (!tabs) {
        if (first_time("parts", 0.0f, 25)) fprintf(stderr, "[menubars] Tuning Shop: a kind of parts, picture left as it is\n");
        if (s_pictures && s_side_fill && (rd32(photo + s_f->vis_word) & s_f->vis_bit) && rdf(photo + s_f->scale) == 1.0f) s_fill = photo;
        return 2;
    }
    if (!s_pictures) return 0;
    if (rdf(photo + s_f->scale) == 1.0f && rdf(photo + s_f->scale + 4) == 1.0f) {
        wrf(photo + s_f->center, 0.5f);
        wrf(photo + s_f->center + 4, 0.5f);
        wrf(photo + s_f->scale, s_bars_scale);
        wrf(photo + s_f->scale + 4, s_bars_scale);
        flags_or(photo + s_f->dirty_word, s_f->dirty_bit);
    }
    return 1;
}

// Arcade Mode: three pages over each other. One is just a picture, the backdrop. One has the texts on the left, a slanted photo
// in a list as wide as the middle on the right and the modes to choose along the bottom. One has the top: the "5" and the clock
// in one box, and the steps (mode, track, car, options). Texts, "5" and steps go to the left edge, photo and clock to the right
// one; the modes and the way out stay, for the pointer. The backdrop is widened. GT5_HOME_SIDES=0 leaves them, the backdrop
// GT5_MENU_PICTURES=0. True: something of the page is out there.
uint32_t s_arcade_at;                                               // when the page with the top was drawn last

bool arcade_page(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return false;
    const auto near = [](float a, float b) { return fabsf(a - b) <= 2.0f; };
    uint32_t left_part[8], photo = 0, logo = 0, clock = 0, steps = 0;
    int n = 0, texts = 0, left = 200;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        const char* cls = widget_class(w);
        const Box b = page_box(w);
        const bool text = !strcmp(cls, "9mTextFace");
        if (n < 8 && text && ((near(b.y, 234.0f) && near(b.w, 672.0f) && near(b.h, 160.0f)) || (near(b.y, 394.0f) && near(b.w, 760.0f) && near(b.h, 230.0f)))) {
            left_part[n++] = w;
            texts++;
        } else if (n < 8 && text && ((near(b.y, 644.0f) && near(b.w, 1160.0f)) || (near(b.y, 692.0f) && near(b.w, 1200.0f)))) {
            left_part[n++] = w;
        } else if (n < 8 && !strcmp(cls, "10mImageFace") && near(b.y, 634.0f) && near(b.w, 56.0f) && near(b.h, 56.0f)) {
            left_part[n++] = w;
        } else if (!strcmp(cls, "10mListBox3D") && near(b.w, 1918.0f) && near(b.h, 1080.0f)) {
            photo = w;
        } else if (!strcmp(cls, "5mHBox") && near(b.y, 32.0f) && near(b.h, 52.0f) && near(game_x(w) * (rdf(w + kMbBox + 8) < 2.0f ? 1920.0f : 1.0f), 200.0f)) {
            steps = w;
        } else if (!strcmp(cls, "5mSBox") && near(b.w, 1920.0f) && near(b.h, 1080.0f) && rd32(w + kMbSelf) == w) {
            for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != w) break;
                const Box q = page_box(c);
                if (!strcmp(widget_class(c), "10mImageFace") && near(q.x, 44.0f) && near(q.y, 40.0f) && near(q.w, 72.0f) && near(q.h, 88.0f)) logo = c;
                if (!strcmp(widget_class(c), "5mHBox") && near(q.y, 0.0f) && near(q.h, 80.0f) && fabsf(q.x + q.w - 1880.0f) <= 6.0f) clock = c;
            }
        }
    }
    if (steps && logo && clock) {
        s_arcade_at = s_page_draws;
        if (!s_home) return false;
        const bool shown = rd32(logo + s_f->vis_word) & s_f->vis_bit;   // (without it the box is moved as every status row's)
        move_out(steps, -beyond(), 1920.0f);
        shift_part(logo, -beyond());
        shift_part(clock, shown ? beyond() : 0.0f);
        if (first_time("arcade", 0.0f, 26)) fprintf(stderr, "[menubars] Arcade Mode: the top out to the edges (GT5_HOME_SIDES=0 leaves it)\n");
        return true;
    }
    if (texts == 2 && photo && s_home) {
        for (int i = 0; i < n; i++) move_out(left_part[i], -beyond(), 1920.0f);
        move_out(photo, beyond(), 1920.0f);
        if (first_time("arcade", 0.0f, 27)) fprintf(stderr, "[menubars] Arcade Mode: %d texts and the photo out to the edges\n", n);
        return true;
    }
    return false;
}

// The title menu (the "5" with the copyright lines beside it, the modes to choose along the bottom): the "5" and the lines, in a
// group of their own, go to the left edge, the clock to the right one. The game sets the x of the box the clock is in again
// with every picture here, so the clock itself is shifted and status_row leaves the page alone. GT5_HOME_SIDES=0 and
// GT5_STATUS_ROW=0 leave them. True: this is that page.
bool title_page(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return false;
    const auto is = [](const Box& b, float x, float y, float w, float h) {
        return fabsf(b.x - x) <= 2.0f && fabsf(b.y - y) <= 2.0f && fabsf(b.w - w) <= 2.0f && fabsf(b.h - h) <= 2.0f;
    };
    uint32_t head = 0, clock = 0, box = 0;
    int left = 200;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (rd32(w + kMbSelf) != w) continue;
        const char* cls = widget_class(w);
        Box b = page_box(w);
        b.x = game_x(w) * (rdf(w + kMbBox + 8) < 2.0f ? 1920.0f : 1.0f);   // (status_row may have moved it once)
        if (!is(b, 0.0f, 0.0f, 1920.0f, 1080.0f)) continue;
        for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
            if (rd32(c + kMbParent) != w) break;
            if (rd32(c + kMbSelf) != c) continue;
            const Box q = page_box(c);
            if (!strcmp(cls, "5mSBox") && !strcmp(widget_class(c), "5mHBox") && is(q, 1688.0f, 0.0f, 192.0f, 80.0f)) {
                clock = c;
                box = w;
            } else if (!strcmp(cls, "10mComposite") && !strcmp(widget_class(c), "10mComposite") && is(q, 0.0f, 0.0f, 1920.0f, 1080.0f)) {
                bool logo = false, lines = false;
                for (uint32_t e = rd32(c + kMbFirst); wid_ok(e) && left-- > 0; e = rd32(e + kMbNext)) {
                    if (rd32(e + kMbParent) != c) break;
                    const Box k = page_box(e);
                    logo |= !strcmp(widget_class(e), "10mImageFace") && is(k, 44.0f, 40.0f, 72.0f, 88.0f);
                    lines |= !strcmp(widget_class(e), "9mTextFace") && is(k, 136.0f, 36.0f, 400.0f, 60.0f);
                }
                if (logo && lines) head = c;
            }
        }
    }
    if (!head || !clock) return false;
    if (s_home) shift_part(head, -beyond());
    if (s_status) {
        for (Aside& a : s_aside) if (a.w == box) {
            if (rdf(box + kMbBox) == a.out) wrf(box + kMbBox, a.base);
            a.w = 0;
        }
        shift_part(clock, beyond());
    }
    if (first_time("title", 0.0f, 36)) fprintf(stderr, "[menubars] title menu: the 5 and its lines to the left edge, the clock to the right one\n");
    return true;
}

// Is a whole picture all that this page holds, and is it drawn along with Arcade Mode's top?
bool arcade_backdrop(uint32_t page)
{
    if (!s_arcade_at || s_page_draws - s_arcade_at > 16u || rd32(page + kMbSelf) != page) return false;
    const uint32_t w = rd32(page + kMbFirst);
    if (!wid_ok(w) || rd32(w + kMbParent) != page || strcmp(widget_class(w), "10mImageFace")) return false;
    const uint32_t next = rd32(w + kMbNext);
    if (wid_ok(next) && next != w && rd32(next + kMbParent) == page) return false;
    const Box b = page_box(w);
    return fabsf(b.x) <= 2.0f && fabsf(b.y) <= 2.0f && fabsf(b.w - 1920.0f) <= 4.0f && fabsf(b.h - 1080.0f) <= 4.0f;
}

// The pages behind GT Life's round buttons (My Drivers): over GT Life lies a box with a dark texture as a whole picture, a strip
// 108 high along the top and one 136 high along the bottom. The strips go out as all do; is this such a page, the texture is to
// be widened with them.
bool panel_page(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return false;
    const uint32_t g = rd32(page + kMbFirst);                       // it is the first on the page
    if (!wid_ok(g) || rd32(g + kMbParent) != page || rd32(g + kMbSelf) != g || strcmp(widget_class(g), "5mSBox")) return false;
    const Box gb = page_box(g);
    if (!(fabsf(gb.w - 1920.0f) <= 4.0f) || !(fabsf(gb.h - 1080.0f) <= 4.0f)) return false;
    bool texture = false, top = false, bottom = false;
    int left = 24;
    for (uint32_t c = rd32(g + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
        if (rd32(c + kMbParent) != g) break;
        const Box b = page_box(c);
        const char* cls = widget_class(c);
        if (!(fabsf(b.x) <= 2.0f) || !(fabsf(b.w - 1920.0f) <= 4.0f)) continue;
        if (!strcmp(cls, "10mImageFace") && fabsf(b.y) <= 2.0f && fabsf(b.h - 1080.0f) <= 4.0f) texture = true;
        if (strcmp(cls, "10mColorFace")) continue;
        if (fabsf(b.y) <= 2.0f && fabsf(b.h - 108.0f) <= 2.0f) top = true;
        if (fabsf(b.y - 944.0f) <= 2.0f && fabsf(b.h - 136.0f) <= 2.0f) bottom = true;
    }
    if (!texture || !top || !bottom) return false;
    if (first_time("panel", 0.0f, 28)) fprintf(stderr, "[menubars] a page over GT Life: its texture out to the edges\n");
    return true;
}

// The photo album, one photo over the whole screen: the game fits it into the wide shape within a picture 1920 wide, so it has to
// be widened like the picture, from the first photo on. Known by its box with the bar along the bottom and the photo's data.
bool album_page(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return false;
    int left = 200;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        const Box b = page_box(w);
        if (strcmp(widget_class(w), "5mSBox") || !(fabsf(b.w - 1920.0f) <= 4.0f) || !(fabsf(b.h - 1080.0f) <= 4.0f)) continue;
        bool bar = false, data = false;
        for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
            if (rd32(c + kMbParent) != w) break;
            const Box q = page_box(c);
            const char* cls = widget_class(c);
            if (!strcmp(cls, "10mColorFace") && fabsf(q.y - 944.0f) <= 2.0f && fabsf(q.w - 1920.0f) <= 4.0f && fabsf(q.h - 136.0f) <= 2.0f) bar = true;
            if (!strcmp(cls, "5mSBox") && fabsf(q.y - 30.0f) <= 2.0f && fabsf(q.w - 540.0f) <= 2.0f && fabsf(q.h - 260.0f) <= 2.0f) data = true;
        }
        if (!bar || !data) continue;
        if (first_time("album", 0.0f, 35)) fprintf(stderr, "[menubars] photo album: the photo in its own shape\n");
        return true;
    }
    return false;
}

// Photo Travel's list of places: a page of its own over the picture, with a box 520 x 816 (title, list, foot) and a dark shade
// 400 wide behind it. Both go to the left edge. GT5_HOME_SIDES=0 leaves them. True: it is such a page.
bool places_page(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return false;
    uint32_t box = 0, shade = 0;
    int left = 100;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        const char* cls = widget_class(w);
        const Box b = page_box(w);
        if (!strcmp(cls, "10mComposite") && fabsf(b.y) <= 2.0f && fabsf(b.w - 400.0f) <= 2.0f && fabsf(b.h - 1080.0f) <= 2.0f) shade = w;
        if (!strcmp(cls, "5mVBox") && fabsf(b.y - 132.0f) <= 2.0f && fabsf(b.w - 520.0f) <= 2.0f && fabsf(b.h - 816.0f) <= 2.0f) box = w;
    }
    if (!box || !shade) return false;
    static uint32_t last;                                           // should the game set the box's x whenever it draws it: shifted
    static float put;
    static int back;
    if (last != box) back = 0;
    else if (back < 20) back = rdf(box + kMbBox) != put ? back + 1 : 0;
    if (back < 20) {
        move_out(box, -beyond() - 1.0f, 1920.0f);
    } else {
        const float x = game_x(box);
        if (rdf(box + kMbBox) != x) wrf(box + kMbBox, x);
        shift_part(box, -beyond() - 1.0f);
    }
    last = box;
    put = rdf(box + kMbBox);
    move_out(shade, -beyond() - 1.0f, 1920.0f);
    if (first_time("places", 0.0f, 32)) fprintf(stderr, "[menubars] Photo Travel: list of places to the left edge (GT5_HOME_SIDES=0 leaves it)\n");
    return true;
}

// Photo Travel, from one screen to the next: a black layer and over it a picture, 2000 x 1080 (it can glide 80 to the left), in a
// group 2000 wide, which is in one that fades in and out. The picture is a photo: larger both ways. They are made larger before
// they are seen. GT5_MENU_PICTURES=0 leaves them. True: they are seen now.
bool between_screens(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return false;
    bool seen = false;
    int left = 400;
    for (uint32_t g = rd32(page + kMbFirst); wid_ok(g) && left-- > 0; g = rd32(g + kMbNext)) {
        if (rd32(g + kMbParent) != page) break;
        const Box gb = page_box(g);
        if (strcmp(widget_class(g), "10mComposite") || rd32(g + kMbSelf) != g || !(fabsf(gb.w - 1920.0f) <= 4.0f) || !(fabsf(gb.h - 1080.0f) <= 4.0f)) continue;
        for (uint32_t b = rd32(g + kMbFirst); wid_ok(b) && left-- > 0; b = rd32(b + kMbNext)) {
            if (rd32(b + kMbParent) != g) break;
            const Box bb = page_box(b, gb.w, gb.h);
            if (strcmp(widget_class(b), "10mComposite") || rd32(b + kMbSelf) != b || !(fabsf(bb.w - 2000.0f) <= 4.0f) || !(fabsf(bb.h - 1080.0f) <= 4.0f)) continue;
            uint32_t dark = 0, photo = 0;
            for (uint32_t c = rd32(b + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != b) break;
                const Box q = page_box(c, bb.w, bb.h);
                if (!(q.w >= 1910.0f) || !(q.w <= 2004.0f) || !(fabsf(q.h - 1080.0f) <= 4.0f)) continue;
                if (!strcmp(widget_class(c), "10mColorFace")) dark = c;
                else if (!strcmp(widget_class(c), "10mImageFace")) photo = c;
            }
            if (!dark || !photo) continue;
            const float grow = 1.01f + (beyond() + 2.0f) / 1000.0f;
            for (const uint32_t c : {dark, photo}) {
                if (rdf(c + s_f->scale) != 1.0f) continue;          // done, or the game sizes it
                wrf(c + s_f->center, 0.5f);
                wrf(c + s_f->scale, c == photo ? grow : grow + 0.1f);
                if (c == photo && rdf(c + s_f->scale + 4) == 1.0f) {
                    wrf(c + s_f->center + 4, 0.5f);
                    wrf(c + s_f->scale + 4, grow);
                }
                flags_or(c + s_f->dirty_word, s_f->dirty_bit);
            }
            if ((rd32(g + s_f->vis_word) & s_f->vis_bit) && rdf(g + s_f->opacity) > 0.0f) seen = true;
            if (first_time("between", 0.0f, 31)) fprintf(stderr, "[menubars] Photo Travel: the picture between two screens, larger (x %.4f)\n", grow);
        }
    }
    return seen;
}

// Photo Mode: a metal plate round the viewfinder, in four pictures: one on each side, as high as the picture, and two between
// them above and below. They lie in a group of 128 x 128 and are measured in 128ths too: only the proportions are used here. The
// ones at the sides are drawn out to the edges, their inner ends where they were; the two panels with the buttons' names keep
// their places on them. GT5_MENU_PICTURES=0 leaves it. True: this is such a page.
// The finished photo is kept as a picture as wide as the stretched one was, with what is under it at its sides. So while the
// photo has the whole height the plate is not drawn, and the black layer the group has for this is there from the first time on.
struct Plate { uint32_t w; float opacity; } s_plate[5];             // what was made invisible, and what it had
uint32_t s_black;                                                   // the black layer, if shown here

void plate_shown(uint32_t w, bool show)
{
    Plate* e = nullptr;
    for (Plate& q : s_plate) if (q.w == w) e = &q;
    const float now = rdf(w + s_f->opacity);
    if (show) {
        if (!e) return;
        if (now == 0.0f) wrf(w + s_f->opacity, e->opacity);
        *e = {0, 0.0f};
        return;
    }
    if (now == 0.0f) return;
    for (Plate& q : s_plate) if (!e && !q.w) e = &q;
    if (!e) return;
    *e = {w, now};
    wrf(w + s_f->opacity, 0.0f);
}

bool photo_page(uint32_t page, Unclip* u)
{
    if (rd32(page + kMbSelf) != page) return false;
    uint32_t g = 0;                                                 // (not always the first on the page: others can be hidden)
    int seek = 60;
    for (uint32_t w = rd32(page + kMbFirst); !g && wid_ok(w) && seek-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (rd32(w + kMbSelf) != w || !(rd32(w + s_f->vis_word) & s_f->vis_bit) || strcmp(widget_class(w), "10mComposite")) continue;
        const Box b = page_box(w);
        if (fabsf(b.w - 128.0f) <= 1.0f && fabsf(b.h - 128.0f) <= 1.0f && rd32(w + kMbFirst)) g = w;
    }
    if (!g) return false;
    bool full = false;
    seek = 60;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && seek-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        const Box b = page_box(w);
        if (strstr(widget_class(w), "SceneFace") && (rd32(w + s_f->vis_word) & s_f->vis_bit) && b.w >= 1900.0f && b.h >= 1070.0f) full = true;
    }
    uint32_t side[2] = {0, 0}, plate[4] = {0, 0, 0, 0}, black = 0;
    int plates = 0;
    float at = 0.0f, wide = 0.0f;
    bool finder = false;
    int left = 3000;
    for (uint32_t c = rd32(g + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
        if (rd32(c + kMbParent) != g) break;
        const Box b = page_box(c, 128.0f, 128.0f);
        const char* cls = widget_class(c);                          // (not by kMbSelf: the right picture has itself there too)
        if (!strcmp(cls, "10mComposite")) finder |= fabsf(b.w - 1140.0f) <= 2.0f && fabsf(b.h - 700.0f) <= 2.0f;
        if (!strcmp(cls, "10mColorFace") && fabsf(b.w - 15.0f) <= 0.1f && fabsf(b.x) <= 0.1f) black = c;   // behind the finished photo
        if (black == c && rdf(c + s_f->scale) == 1.0f) {
            wrf(c + s_f->center, 0.5f);
            wrf(c + s_f->scale, s_bars_scale);
            flags_or(c + s_f->dirty_word, s_f->dirty_bit);
        }
        if (plates < 4 && !strcmp(cls, "10mImageFace") && ((b.w >= 2.4f && b.w <= 3.6f) || (b.w >= 8.0f && b.w <= 9.0f))) plate[plates++] = c;
        if (strcmp(cls, "10mImageFace") || !(b.w >= 2.4f && b.w <= 3.6f) || !(b.h >= 7.4f && b.h <= 8.6f)) continue;
        if (fabsf(b.x) <= 0.1f) {
            side[0] = c;
            wide = b.w;
        } else if (b.x >= 11.4f && b.x <= 12.6f) {
            side[1] = c;
            at = b.x;
        }
    }
    if (!side[0] || !side[1] || !finder) return false;
    for (int k = 0; k < plates; k++) plate_shown(plate[k], !full);
    if (black && full && !(rd32(black + s_f->vis_word) & s_f->vis_bit)) {
        flags_or(black + s_f->vis_word, s_f->vis_bit);
        flags_or(black + s_f->vchg_word, s_f->vchg_bit);
        s_black = black;
    } else if (black && !full && s_black == black) {
        flags_and(black + s_f->vis_word, ~s_f->vis_bit);
        flags_or(black + s_f->vchg_word, s_f->vchg_bit);
    }
    if (black && full && rdf(black + s_f->opacity) < 1.0f) wrf(black + s_f->opacity, 1.0f);
    if (!full) s_black = 0;
    if (full && first_time("beside", 0.0f, 34)) fprintf(stderr, "[menubars] Photo Mode: black beside the finished photo (%d pictures out, layer %d)\n", plates, black != 0);
    const float px = wide * 1920.0f / (at + wide);                  // a side picture's width in the page's measure
    for (int k = 0; k < 2; k++) side_out(side[k], k, px);
    const float grow = (beyond() + 2.0f) / px;
    for (uint32_t w = rd32(g + kMbNext); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        const Box b = page_box(w);
        if (rd32(w + kMbSelf) != w || !(fabsf(b.w - 1920.0f) <= 4.0f) || !(fabsf(b.h - 1080.0f) <= 4.0f)) continue;
        for (uint32_t h = rd32(w + kMbFirst); wid_ok(h) && left-- > 0; h = rd32(h + kMbNext)) {
            if (rd32(h + kMbParent) != w) break;
            const Box hb = page_box(h);
            if (rd32(h + kMbSelf) != h || strcmp(widget_class(h), "5mHBox") || !(fabsf(hb.w - 1920.0f) <= 4.0f)) continue;
            for (uint32_t c = rd32(h + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != h) break;
                const Box q = page_box(c);
                if (rd32(c + kMbSelf) != c || !(fabsf(q.w - 212.0f) <= 2.0f) || !(fabsf(q.h - 840.0f) <= 2.0f)) continue;
                const float mid = q.x + q.w * 0.5f;
                shift_part(c, floorf(mid < 960.0f ? -(px - mid) * grow : (mid - (1920.0f - px)) * grow));
                unclip(u, h);
            }
        }
    }
    if (first_time("photo", 0.0f, 30)) fprintf(stderr, "[menubars] Photo Mode: plate out to the edges (side pictures %.0f wide)\n", px);
    return true;
}

// Photo Mode's 3D picture. A 3D view's box is taken as parts of 1920, and those of the whole wide picture: it is drawn wider than
// its box, which is right where the camera is given the wide shape. Here it is not (the photo is 3:2, whatever the screen), so the
// photo looked a third too wide and stuck out of the viewfinder. While the page is drawn, and only then, the box is the one that
// ends up where the game meant it. Going back from the finished photo the game lets the box shrink, and it does that while it
// draws the page: what it wrote then stays, and while the box moves it is left alone.
struct SceneBox { uint32_t w; float x, wide, out_x, out_wide; };
struct SceneSeen { uint32_t w; float box[4]; int same; } s_scene_seen;
SceneBox scene_narrow(uint32_t page)
{
    int left = 60;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit) || !strstr(widget_class(w), "SceneFace")) continue;
        SceneBox b = {w, rdf(w + kMbBox), rdf(w + kMbBox + 8), 0.0f, 0.0f};
        SceneSeen now = {w, {b.x, rdf(w + kMbBox + 4), b.wide, rdf(w + kMbBox + 12)}, 0};
        if (now.w == s_scene_seen.w && !memcmp(now.box, s_scene_seen.box, sizeof now.box)) now.same = s_scene_seen.same < 9 ? s_scene_seen.same + 1 : 9;
        s_scene_seen = now;
        const Box all = page_box(w);                                // (the finished photo: from the first time it is drawn)
        if (now.same < 2 && !(all.w >= 1900.0f && all.h >= 1070.0f)) break;   // it moves
        if (!(fabsf(b.x) < 4000.0f) || !(b.wide > 0.0f && b.wide < 4000.0f)) break;
        const float k = 1.0f + beyond() / 960.0f, off = b.wide < 2.0f ? beyond() / 1920.0f : beyond();
        wrf(w + kMbBox, b.out_x = (b.x + off) / k);
        wrf(w + kMbBox + 8, b.out_wide = b.wide / k);
        flags_or(w + s_f->dirty_word, s_f->dirty_bit);
        if (first_time("scene", 0.0f, 33)) fprintf(stderr, "[menubars] Photo Mode: the picture in its own shape (box %g, %g wide -> %g, %g)\n", b.x, b.wide, rdf(w + kMbBox), rdf(w + kMbBox + 8));
        return b;
    }
    return {0, 0.0f, 0.0f, 0.0f, 0.0f};
}

// Speed Test: a frame, a whole picture with a hole, over a 3D view (1248 x 702 at the top left) that reaches the edge of a wide
// picture by itself. The frame is widened; the title and the course's sign, in a group of their own, go left with the part of
// the frame they stand on. True: this is such a page.
bool framed_view(uint32_t page)
{
    if (rd32(page + kMbSelf) != page) return false;
    bool view = false, frame = false;
    uint32_t signs = 0;
    int left = 400;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit)) continue;
        const Box b = page_box(w);
        const float x = b.x, y = b.y, wide = b.w, high = b.h;
        if (!(fabsf(x) <= 2.0f) || !(fabsf(y) <= 2.0f)) continue;
        const char* cls = widget_class(w);
        if (strstr(cls, "RenderControl")) view |= fabsf(wide - 1248.0f) <= 4.0f && fabsf(high - 702.0f) <= 4.0f;
        if (!(fabsf(wide - 1920.0f) <= 4.0f) || !(fabsf(high - 1080.0f) <= 4.0f)) continue;
        if (view && !strcmp(cls, "10mImageFace")) frame = true;
        if (frame && !signs && rd32(w + kMbSelf) == w)
            for (uint32_t c = rd32(w + kMbFirst); wid_ok(c) && left-- > 0; c = rd32(c + kMbNext)) {
                if (rd32(c + kMbParent) != w) break;
                const Box s = page_box(c);
                if (!strcmp(widget_class(c), "10mImageFace") && fabsf(s.x) <= 2.0f && fabsf(s.w - 384.0f) <= 2.0f && fabsf(s.h - 216.0f) <= 2.0f) signs = w;
            }
    }
    if (view && first_time("view", 0.0f, 13)) fprintf(stderr, "[menubars] a page with a view 1248 wide: frame %d, signs %d\n", frame, signs != 0);
    if (!frame) return false;
    // the title starts 113 from the frame's left end, 847 from its middle
    if (signs) shift_part(signs, -floorf(847.0f * (s_bars_scale - 1.0f)));
    if (first_time("frame", 0.0f, 12)) fprintf(stderr, "[menubars] Speed Test: frame and signs out to the edges\n");
    return true;
}

void push_slid(uint32_t group, float gx, float gw, int depth, Pushed* p)
{
    if (rd32(group + kMbSelf) != group) return;
    const float d = beyond() + 4.0f;
    for (uint32_t w = rd32(group + kMbFirst); wid_ok(w) && p->left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != group) break;
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit)) continue;
        if (is_aside(w)) continue;                                  // out there on purpose
        const float bx = rdf(w + kMbBox), bw = rdf(w + kMbBox + 8);
        if (!(fabsf(bx) < 10000.0f) || !(bw >= 0.0f && bw < 10000.0f)) continue;
        const float x = gx + (bw > 0.0f && bw < 2.0f ? bx * gw : bx), wide = bw < 2.0f ? bw * gw : bw;
        if (wide >= 1900.0f) {                                      // a group over the whole middle, itself moved or not
            if (depth < 10) push_slid(w, x, wide, depth + 1, p);
            continue;
        }
        // (without a width, a text: its left edge tells only when its group was moved)
        const bool left = wide > 0.0f ? x + wide <= 0.0f : x < 0.0f && gx < -100.0f, right = x >= 1920.0f;
        Slid* e = slid_entry(w, !left && !right);
        if (!e) continue;                                           // never seen in the middle
        if (!left && !right) { e->step = 0; continue; }
        if (e->step < kSlidSteps) e->step++;
        if (p->n >= 64 || (bw > 0.0f && bw < 2.0f)) continue;       // (in parts of its group's: left alone)
        p->at[p->n] = w + kMbBox;
        p->x[p->n++] = bx;
        wrf(w + kMbBox, bx + (left ? -d : d) * (float)e->step / (float)kSlidSteps);
    }
}

// The race results' dark layer (see above).
void hide_dim(const Unclip& u)
{
    if (!u.head) return;
    for (int i = 0; i < u.n_tall; i++) {
        const Tall& t = u.tall[i];
        const bool dim = t.colour && ((t.y >= 80.0f && t.y <= 120.0f) || (fabsf(t.y) <= 4.0f && t.h >= 1070.0f));
        if (first_time(t.colour ? "c" : "p", t.h, dim ? 3 : 4)) {
            fprintf(stderr, "[menubars] under a strip: %s y %.0f, %.0f high%s\n", t.colour ? "colour" : "picture", t.y, t.h,
                    dim ? ": hidden (GT5_RESULTS_DIM=1 keeps it)" : "");
        }
        if (!dim) continue;
        flags_and(t.w + s_f->vis_word, ~s_f->vis_bit);
        flags_or(t.w + s_f->vchg_word, s_f->vchg_bit);
    }
}

void bars_start()
{
    const char* e = getenv("GT5_MENU_BARS");
    if (!ps3_display_wide() || !(beyond() > 0.0f) || (e && e[0] == '0')) return;
    if (s_wide_missing || s_f != &kFields211) {
        fprintf(stderr, "[menubars] not known for this executable: the menus' bars stay 16:9\n");
        return;
    }
    s_bars_scale = 1.0f + (beyond() + 2.0f) / 960.0f;   // (beyond() is rounded down: no gap at the edge)
    s_bars = true;
    const char* d = getenv("GT5_RESULTS_DIM");
    s_dim_off = !(d && d[0] == '1');
    const char* v = getenv("GT5_MENU_FADE");
    s_fade = !(v && v[0] == '0');
    const char* o = getenv("GT5_HOME_SIDES");
    s_home = !(o && o[0] == '0');
    const char* t = getenv("GT5_STATUS_ROW");
    s_status = !(t && t[0] == '0');
    const char* n = getenv("GT5_RACE_SIDES");
    s_race_sides = !(n && n[0] == '0');
    const char* g = getenv("GT5_SIDE_SHADE");
    s_side_shade = g && (g[0] == '1' || g[0] == '2') ? g[0] - '0' : 0;
    const char* q = getenv("GT5_MENU_PICTURES");
    s_pictures = q && q[0] == '0' ? 0 : q && q[0] == '1' ? 2 : 1;
    const char* l = getenv("GT5_SIDE_FILL");
    s_side_fill = !(l && l[0] == '0');
    wrap_face();
    fprintf(stderr, "[menubars] on: the menus' bars go out to the edges (GT5_MENU_BARS=0 turns this off)\n");
}

// Draws `page` twice with nothing on it but `photo`, turned round and stretched from the middle's left edge to the picture's, then
// from the right one. The page's drawing after it puts the photo itself and all the rest over that. The others are put far beside it for this, as a panel
// that slid off is (push_slid); whatever lies behind the photo covers all, so it is drawn here the first time only and kept away after that.
const float kFillFrom[2] = {90.0f, 60.0f};                          // left (more would show the tires' kerb again), right
const float kFarAway = 9000.0f;
struct Away { uint32_t w[24]; float x[24], put[24]; int n; };

void put_away(Away* a, uint32_t w)
{
    if (a->n >= 24) return;
    const int k = a->n++;
    a->w[k] = w;
    a->x[k] = rdf(w + kMbBox);
    a->put[k] = a->x[k] + (rdf(w + kMbBox + 8) < 2.0f && rdf(w + kMbBox + 8) > 0.0f ? kFarAway / 1920.0f : kFarAway);
    wrf(w + kMbBox, a->put[k]);
}

void bring_back(Away* a)
{
    while (a->n > 0) {
        a->n--;
        if (rdf(a->w[a->n] + kMbBox) == a->put[a->n]) wrf(a->w[a->n] + kMbBox, a->x[a->n]);   // (else the game placed it anew)
    }
}

void fill_sides(ppu_context* ctx, uint32_t page, uint32_t photo, Away* behind)
{
    uint32_t before[24], after[24];
    int nb = 0, na = 0, left = 48;
    bool passed = false;
    for (uint32_t w = rd32(page + kMbFirst); wid_ok(w) && left-- > 0; w = rd32(w + kMbNext)) {
        if (rd32(w + kMbParent) != page) break;
        if (w == photo) { passed = true; continue; }
        if (!(rd32(w + s_f->vis_word) & s_f->vis_bit)) continue;
        int& n = passed ? na : nb;
        if (n >= 24) return;                                        // more than such a page has
        (passed ? after : before)[n++] = w;
    }
    if (!passed) return;
    uint64_t gpr[9];                                                // r2 .. r10: the call is made twice
    double fpr[4];
    memcpy(gpr, &ctx->gpr[2], sizeof gpr);
    memcpy(fpr, &ctx->fpr[1], sizeof fpr);
    const uint64_t lr = ctx->lr;
    Away away;
    away.n = 0;
    for (int i = 0; i < na; i++) put_away(&away, after[i]);
    const float cx = rdf(photo + s_f->center);
    for (int side = 0; side < 2; side++) {
        const float turned = -(beyond() + 3.0f) / kFillFrom[side];
        wrf(photo + s_f->center, side ? 1.0f : 0.0f);
        wrf(photo + s_f->scale, turned);
        flags_or(photo + s_f->dirty_word, s_f->dirty_bit);
        run(ctx, s_page_draw);
        if (rdf(photo + s_f->scale) == turned) wrf(photo + s_f->scale, 1.0f);
        if (!side) for (int i = 0; i < nb; i++) put_away(behind, before[i]);
        memcpy(&ctx->gpr[2], gpr, sizeof gpr);
        memcpy(&ctx->fpr[1], fpr, sizeof fpr);
        ctx->lr = lr;
    }
    wrf(photo + s_f->center, cx);
    flags_or(photo + s_f->dirty_word, s_f->dirty_bit);
    bring_back(&away);
    if (first_time("fill", 0.0f, 39)) fprintf(stderr, "[menubars] Tuning Shop: the picture's sides go on to the edges (GT5_SIDE_FILL=0 leaves them)\n");
}

// A page's drawing (mRootWindow's virtual function: self, render context). With the top bit of its flags set, what it
// holds is cut to its own box, 1920 wide: the race display's page, while its pieces are moved, and a page with a bar out
// to the edges ([menubars]) are drawn without that.
void page_draw(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    SceneBox scene = {0, 0.0f, 0.0f, 0.0f, 0.0f};
    Unclip u;
    u.n = 0;
    u.left = 4000;
    u.n_tall = 0;
    u.n_zoom = 0;
    Pushed p;
    p.n = 0;
    p.left = 4000;
    u.head = false;
    if (ptr_ok(self)) {
        PageSeen* const seen = s_bars ? page_seen(self) : nullptr;
        u.pic = u.scene = false;
        u.side[0] = u.side[1] = 0;
        u.wide_pic = s_pictures == 2 || (s_pictures == 1 && seen && seen->comes_and_goes);
        const int tuning = s_bars ? tuning_page(self) : 0;
        if (tuning == 1) u.wide_pic = true;
        if (s_bars && s_pictures) {
            corners_out(self);
            license_page(self);
            u.wide_pic |= framed_view(self);
            if (series_page(self)) {
                u.wide_pic = true;
                if (s_dim_off) event_shade(self);
            }
            int most = 600;
            u.wide_pic |= tabs_out(self, 1920.0f, 1080.0f, 0, &most);
        }
        if (tuning == 2) u.wide_pic = false;
        const bool arcade = s_bars && arcade_page(self);
        const bool photo = s_bars && s_pictures && photo_page(self, &u);
        const bool places = s_bars && s_home && places_page(self);
        const bool between = s_bars && s_pictures && between_screens(self);
        if (s_bars && s_pictures && (arcade_backdrop(self) || panel_page(self) || album_page(self))) u.wide_pic = true;
        const bool strips = s_bars && widen_strips(self, 0.0f, 0.0f, 1920.0f, 1080.0f, 0, &u);
        if (seen) page_picture(seen, u.pic, u.scene);
        if (strips && s_dim_off) hide_dim(u);
        const bool race = std::find(std::begin(s_above), std::end(s_above), self) != std::end(s_above);   // (its pieces are out there on purpose)
        const bool home = s_bars && s_home && !race && home_sides(self);
        const bool title = s_bars && !race && title_page(self);
        const bool row = s_bars && s_status && !title && status_row(self);
        const bool replay = s_bars && s_race_sides && !race && replay_page(self);
        if (strips || home || title || row || replay || arcade || photo || places || between || (still_moved() && race)) unclip(&u, self);
        if (s_bars && s_race_sides && !race) before_race(self);
        if (s_bars && s_home && !race) dealer_page(self);
        if (replay) labels_out(self);
        if (home) {
            labels_out(self);
            buttons_middle(self);
        }
        if (s_bars && !race) push_slid(self, 0.0f, 1920.0f, 0, &p);
        if (photo) scene = scene_narrow(self);
        if (s_bars && !race && u.side[0] && s_side_shade < 2) {
            if (first_time("side", 0.0f, 7))
                fprintf(stderr, "[menubars] side shades: %s (GT5_SIDE_SHADE)\n", s_side_shade ? "out to the edges" : "hidden");
            for (int k = 0; k < 2; k++) {
                const uint32_t w = u.side[k];
                if (!s_side_shade) {
                    flags_and(w + s_f->vis_word, ~s_f->vis_bit);
                    flags_or(w + s_f->vchg_word, s_f->vchg_bit);
                } else if (strips && p.n < 64) {
                    p.at[p.n] = w + kMbBox;
                    p.x[p.n] = rdf(w + kMbBox);
                    const float d = (beyond() + 1.0f) / (rdf(w + kMbBox + 8) < 2.0f ? 1920.0f : 1.0f);   // (or in parts of the middle)
                    wrf(w + kMbBox, p.x[p.n++] + (k ? d : -d));
                }
            }
        }
    }
    Away behind;
    behind.n = 0;
    if (s_fill) fill_sides(ctx, self, s_fill, &behind);
    run(ctx, s_page_draw);
    s_fill = 0;
    bring_back(&behind);
    if (scene.w) {
        if (rdf(scene.w + kMbBox) == scene.out_x) wrf(scene.w + kMbBox, scene.x);
        if (rdf(scene.w + kMbBox + 8) == scene.out_wide) wrf(scene.w + kMbBox + 8, scene.wide);
        flags_or(scene.w + s_f->dirty_word, s_f->dirty_bit);
    }
    while (u.n_zoom > 0) {
        const uint32_t w = u.zoom[--u.n_zoom];
        if (rdf(w + s_f->scale) != s_bars_scale) continue;          // the game went on with it
        wrf(w + s_f->scale, u.zoom_x[u.n_zoom]);
        flags_or(w + s_f->dirty_word, s_f->dirty_bit);
    }
    while (p.n > 0) {
        p.n--;
        wrf(p.at[p.n], p.x[p.n]);
    }
    while (u.n > 0) vm_base[u.w[--u.n] + s_page_flags] |= 0x80;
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
    bars_start();   // [menubars]
    gt5_settings_on_change("GT5_HUD_METER", meter_changed, nullptr);
    gt5_settings_on_change("GT5_HUD_WIDE", wide_changed, nullptr);
    gt5_hudlay_listen(layout_refresh);
}
