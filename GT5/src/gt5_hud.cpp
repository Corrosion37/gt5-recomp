// The game's own race display: which speedometer it shows, and its pieces out at the edges of a wide picture.
//
// GT5_HUD_METER   dials   = the two round dials (speed, revs), also in the views where the game has its digital row
//                 digital = the digital row (speed, gear, bar rev counter), also where the game has the dials
//                 unset   = the game's choice: the dials in the bumper view, the row in the others
// GT5_HUD_WIDE    1       = with a picture wider than 16:9 the display's left pieces move out to the left edge and
//                           its right pieces to the right edge, with the margin they have at 16:9
//                 half    = half of the way (for a very wide screen)
//                 unset   = the game's own places, in a 16:9 block in the middle
// Both follow the settings registry, so the in-game menu changes them while a race runs. Unset, nothing here touches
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
#include <initializer_list>
#include <iterator>

#include "gt5_find.h"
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

// ---- the pieces at the edges (GT5_HUD_WIDE) --------------------------------------------------------------------

// The pieces. Those of the digital row are children of "Parette", the others have a place of their own in the object.
struct Piece {
    const char* name;
    int side;            // -1 = left group, 1 = right group
    bool in_row;         // a child of Parette
    uint32_t at;         // the widget's place in the object (in_row: the name's address, for the game's search)
    uint32_t widget;     // the widget last moved
    float base, out;     // the game's own x, and what was put there
};
Piece s_piece[] = {
    {"InfoLeft", -1, false},  {"MapClip", -1, false},   {"InfoRight", 1, false},
    {"Tire", -1, true},       {"Gas", -1, true},        {"Input", -1, true},      {"speed", -1, true},
    {"gear", 1, true},        {"Indicator", 1, true},   {"Tacho", 1, true},       {"Boost", 1, true},
};
const int kPieces = (int)(sizeof s_piece / sizeof s_piece[0]);

std::atomic<int> s_wide{0};              // percent of the way to the edge
uint32_t s_face_opd;                     // mRaceDisplayFace's update; 0 = not everything was found
Lifted s_face_update, s_find_child;
uint32_t s_impl_at;                      // mRaceDisplayFace: its implementation object
uint32_t s_row_at;                       // in that: the "Parette" widget
uint32_t s_ui_toc;                       // the widget code's TOC
uint32_t s_x_at;                         // in a widget: its x, y, width, height; 0 = not known yet
bool s_face_wrapped, s_moved;            // s_moved: some piece has been moved and may have to go back
uint32_t s_page_opd, s_page_flags;       // a page's drawing, and its flags in the widget
Lifted s_page_draw;
uint32_t s_parent_at;                    // in a widget: its parent, 0 = not known yet
uint32_t s_above[16];                    // the race display's widgets from the row up to the page they are on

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

void place(Piece& p, uint32_t widget, float shift)
{
    if (!ptr_ok(widget) || !(rdf(widget + s_x_at + 8) >= 2.0f)) return;   // (a width below 2: in parts of the parent's)
    const float now = rdf(widget + s_x_at);
    if (!(fabsf(now) < 100000.0f)) return;
    if (p.widget != widget || now != p.out) p.base = now;   // another widget, or the game moved it itself
    p.widget = widget;
    p.out = p.base + shift;
    if (now != p.out) wrf(widget + s_x_at, p.out);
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
    const Piece& p = s_piece[0];
    return s_moved && p.out != p.base && rdf(p.widget + s_x_at) == p.out;
}

// A page's drawing (mRootWindow's virtual function: self, render context). With the top bit of its flags set, what it
// holds is cut to its own box, 1920 wide: the race display's page, while its pieces are moved, is drawn without that.
void page_draw(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    if (still_moved() && ptr_ok(self) && std::find(std::begin(s_above), std::end(s_above), self) != std::end(s_above) &&
        (vm_base[self + s_page_flags] & 0x80)) {
        vm_base[self + s_page_flags] &= 0x7F;
        run(ctx, s_page_draw);
        vm_base[self + s_page_flags] |= 0x80;
        return;
    }
    run(ctx, s_page_draw);
}

void place_pieces(ppu_context* ctx, uint32_t self)
{
    const uint32_t impl = ptr_ok(self) ? rd32(self + s_impl_at) : 0;
    if (!ptr_ok(impl) || !vm_base[impl + kImplBegun] || vm_base[impl + kImplKind] == 2 || vm_base[impl + kImplKind] == 3)
        return;
    const uint32_t handle = rd32(impl + kImplDisplay), state = ptr_ok(handle) ? rd32(handle) : 0;
    if (!ptr_ok(state)) return;
    float shift = 0.0f;
    if (ps3_display_wide() && vm_base[state + kStateWindows] == 1)
        shift = floorf(beyond() * (float)s_wide.load(std::memory_order_relaxed) / 100.0f);
    if (!(shift > 0.0f)) {
        if (!s_moved) return;
        shift = 0.0f;
    }
    const uint32_t row = rd32(impl + s_row_at);
    uint32_t widget[kPieces], child[kPieces];
    int n = 0;
    for (int i = 0; i < kPieces; i++) {
        widget[i] = 0;
        if (!s_piece[i].in_row) widget[i] = rd32(impl + s_piece[i].at);
        else if (ptr_ok(row)) {
            call_ui(ctx, s_find_child, row, s_piece[i].at);
            widget[i] = (uint32_t)ctx->gpr[3];
            if (ptr_ok(widget[i])) child[n++] = widget[i];
        }
    }
    if (shift > 0.0f && !((s_x_at || find_place(widget[0], widget[2])) && find_above(row, child, n))) {
        static int said;
        if (!said++) fprintf(stderr, "[hud] the widgets' places aren't found: the race display stays where it is\n");
        return;
    }
    s_moved = shift > 0.0f;
    for (int i = 0; i < kPieces; i++) place(s_piece[i], widget[i], shift * (float)s_piece[i].side);
}

void face_update(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    run(ctx, s_face_update);
    if (!s_wide.load(std::memory_order_relaxed) && !s_moved) return;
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
// is named once in the executable, the others are asked for a few instructions before and after it.
bool find_places()
{
    const uint32_t name = gt5_find_string("InfoRight", 0);
    uint32_t ref[64];
    const int n = name ? gt5_find_refs(name, ref, 64) : 0;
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
                    if (!strcmp(what, "Parette")) s_row_at = w & 0xFFFFu;
                    for (Piece& p : s_piece)
                        if (!p.in_row && !strcmp(what, p.name)) p.at = w & 0xFFFFu;
                }
                asked = 0;
            }
        }
        s_find_child = lifted(find);
        bool all = s_find_child && s_row_at;
        for (const Piece& p : s_piece) all &= p.in_row || p.at != 0;
        if (all) return true;
    }
    return false;
}

// Finds all of it; what is missing, or nullptr.
const char* find_wide()
{
    if (!find_update()) return "the race display's update";
    if (!find_places()) return "the race display's widgets";
    if (!find_page_draw()) return "the drawing of a page";
    for (Piece& p : s_piece)
        if (p.in_row && !(p.at = name_or_tail(p.name))) return p.name;
    ppu_register_function(s_face_opd, face_update);
    ppu_register_function(s_page_opd, page_draw);
    return nullptr;
}

const char* s_wide_missing;   // what was not found, nullptr = everything was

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
    if (!s_face_wrapped) {
        wr32(s_face_opd, s_face_opd);
        wr32(s_page_opd, s_page_opd);
        s_face_wrapped = true;
    }
    if (was != want)
        fprintf(stderr, "[hud] race display: %s%s\n",
                want == 100 ? "out to the edges" : want ? "halfway out to the edges" : "the game's places",
                want && !ps3_display_wide() ? " (the picture is 16:9: nothing to move)" : "");
}

void meter_changed(const char*, const char*, const char*, void*) { meter_refresh(); }
void wide_changed(const char*, const char*, const char*, void*) { wide_refresh(); }

}  // namespace

// What was found (gt5_features.cpp, the F1 menu): bit 0 = the speedometer, bit 1 = the pieces at the edges.
extern "C" int gt5_hud_found(void) { return (s_meter_opd ? 1 : 0) | (s_face_opd && !s_wide_missing ? 2 : 0); }

// Called once when the executable is loaded (gt5_cockpit.cpp).
extern "C" void gt5_hud_start(void)
{
    find_meter();
    s_wide_missing = find_wide();
    meter_refresh();
    wide_refresh();
    gt5_settings_on_change("GT5_HUD_METER", meter_changed, nullptr);
    gt5_settings_on_change("GT5_HUD_WIDE", wide_changed, nullptr);
}
