// Ultrawide (wider than 16:9): GT5's own view setup, given the wider shape.
//
// GT5 draws for the shape of the TV. At start-up it reads the PS3's TV setting and hands its view
// setup a shape constant (16:9, or 4:3 for an old TV). The 3D cameras widen their view to that
// shape, keeping the height (Hor+), and the 2D layer (HUD, menus) keeps its 16:9 layout centred
// in it. The picture stays 1280x720, squeezed sideways, ready to be stretched by the TV. So a wider
// screen needs only those constants changed; the renderer then shows the picture across the wider
// window (display_aspect.c, rsx_live_draw.c).
//
// The constants are FOUND by the code that reads them, on every release (Europe / Asia 1.00, Asia 2.01,
// Europe 2.11 / 2.17 checked offline, n_shaders round 5); the value 16/9 alone occurs a dozen times. Right after
// the call of the TV-shape getter G (1 = 4:3, 2 = 16:9) the game picks a float in two places:
//  - the screen setup, a three-way pick: cmpwi r3,1 / cmpwi r3,2 / beq / bne, then the 16:9, 1.0 and 4:3
//    constants (in that order: r3 == 2, any other, r3 == 1);
//  - the 3D view setup, a two-way pick into f1: cmpwi r3,1 / bne, then the 4:3 and the 16:9 constant, then a call
//    of the view function S1. The same function also calls a second view function S2 with f1 = that constant.
//    Every float load into f1 from a 16:9 word that is passed to S1 or S2 is the 3D view's shape: Europe 2.11 /
//    2.17 keep it in two words (one of the S2 calls reads its own copy), the other releases in one.
// A load is lfs fX,d(r2) (the TOC: the one whose words at those places hold exactly those values; both picks
// must lead to the same TOC for G through their call's TOC change) or lis rY,h ... lfs fX,l(rY). Exactly one of
// each pick, both calling the same G, or nothing is changed. Europe 1.00's: screen 0x0186E2CC (read at
// 0x008CE594), 3D view 0x0186F910 (0x0092D358, 0x0092D3BC, 0x0092E388).
//
// PS3_ASPECT or PS3_WINDOW_SIZE (play.bat) choose the shape. At 16:9, the default, nothing here
// touches the game.
//
// Text clip boxes (GitHub #70). The 2D layer widens to both sides: its canvas is 1080 x shape wide and starts
// at -(width - 1920) / 2 (2560 from -320 at 2560x1080), and its projection follows (x / 1280 - 0.75), so the
// 16:9 menus stay centred. One thing the game places without that left edge: a box that clips its menu text
// (a dialog's MessageBox::clip, a car's description in ScrolledWindow::clip). Those are not scissors. The
// vector-font renderer fades every glyph against a rectangle in clip space in its vertex program: vertex
// constants c[133] (left, right, top, bottom) and c[134] (how sharp each edge is) go to TEXCOORD2, and its
// fragment program multiplies the glyph's alpha by them. The game makes c[133] as x / (width / 2) - 1
// (Europe 1.00: 0x00A1BEA8 into its block at 0x0193E700 + 0x50, the canvas at *0x01941900: +0x00 left edge,
// +0x08 width, +0x20 the box), which is only right while the canvas starts at 0, as it always did on a PS3.
// Wider, the box lands a quarter of clip space left of its text at 21:9 (216 pixels in a 1080p frame) and
// cuts the text at about half its width. Measured on Europe 1.00 at 2560x1080 in 1080p mode: the licence
// centre's Information box c[133].xy = -0.4703, 0.0609 where its text and scroll bar are -0.2203, 0.3109;
// the NSX's description -0.0563, 0.4281 for 0.1938, 0.6781.
// So, wider than 16:9 only, before each draw (rsx_dispatch.c g_rsx_draw_constants_hook): a draw whose vertex
// program is that font's (an ADD of c[133] and a MUL by c[134] into TEXCOORD2; no other GT5 program seen
// reads c[133]) and whose c[133] holds a box, not the no-box value -1, 1, 1, -1, gets c[133].xy moved right
// by the canvas's left edge in clip space, 1 - (16/9) / shape. The scissor boxes (placed right by the game),
// the y edges and every other draw are left as they are, and every renderer gets the same constants.
// The same font has a second box for the text in a list that scrolls, c[131], made the same way and moved the same
// way (list_mask below).
// GT5_TEXT_CLIP=0 leaves the game's boxes as they are.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <initializer_list>
#include <vector>

#include "ppu_context.h"
#include "rsx_dispatch.h"

extern "C" unsigned char* vm_base;
extern "C" float ps3_display_aspect(void);
extern "C" int ps3_display_wide(void);
extern "C" void ps3_display_title_widens(void);
extern "C" void ps3_on_loaded(void (*fn)(void));

struct gt5_func_entry {   // the lifted functions (as gt5_volread.cpp has them; only their addresses are read here)
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

const uint32_t kShape16x9 = 0x3FE38E39;  // 16/9 as a big-endian float
const uint32_t kShape4x3 = 0x3FAAAAAB;   // 4/3
const uint32_t kOne = 0x3F800000;        // 1.0
const uint32_t kImageLo = 0x00010000, kImageHi = 0x02000000;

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

int32_t simm(uint32_t w) { return (int32_t)(int16_t)(w & 0xFFFFu); }

// The function a bl at ea calls (through a cross-TOC stub: std r2,40(r1); addis; addi; b), and the TOC change.
uint32_t bl_target(uint32_t ea, uint32_t* delta)
{
    const uint32_t w = rd32(ea);
    if (delta) *delta = 0;
    if ((w >> 26) != 18 || (w & 3) != 1) return 0;
    int32_t off = (int32_t)(w & 0x03FFFFFCu);
    if (off & 0x02000000) off -= 0x04000000;
    uint32_t t = ea + (uint32_t)off;
    if (t >= kImageLo && t < kImageHi - 16 && rd32(t) == 0xF8410028u && (rd32(t + 12) >> 26) == 18) {
        if (delta) *delta = (uint32_t)(simm(rd32(t + 4)) << 16) + (uint32_t)simm(rd32(t + 8));
        int32_t o2 = (int32_t)(rd32(t + 12) & 0x03FFFFFCu);
        if (o2 & 0x02000000) o2 -= 0x04000000;
        t = t + 12 + (uint32_t)o2;
    }
    return t >= kImageLo && t < kImageHi ? t : 0;
}

// lfs fX,d(rB) at ea: rB = r2 (toc: value = d) or set by lis rB,h within the 8 instructions before it, none of them
// naming rB or branching (abs: value = the address).
struct Load { bool ok, toc; uint32_t value, freg, words; };
Load lfs_at(uint32_t ea)
{
    Load l = {};
    const uint32_t w = rd32(ea);
    if ((w >> 26) != 48) return l;
    const uint32_t rb = (w >> 16) & 31;
    l.freg = (w >> 21) & 31;
    l.words = 1;
    if (rb == 2) { l.ok = l.toc = true; l.value = (uint32_t)simm(w); return l; }
    if (rb == 0) return l;
    for (uint32_t k = 1; k <= 8; k++) {
        const uint32_t p = rd32(ea - 4 * k), op = p >> 26;
        if (op == 15 && ((p >> 16) & 31) == 0 && ((p >> 21) & 31) == rb) {
            l.ok = true;
            l.value = ((p & 0xFFFFu) << 16) + (uint32_t)simm(w);
            return l;
        }
        if (rb == ((p >> 21) & 31) || rb == ((p >> 16) & 31) || rb == ((p >> 11) & 31) || op == 16 || op == 18 || op == 19)
            return l;
    }
    return l;
}
// A pick's slot: [lis rY,h;] lfs fX,...
Load slot_at(uint32_t ea)
{
    Load l = lfs_at(ea);
    if (l.ok) return l;
    if ((rd32(ea) >> 26) != 15) return l;
    l = lfs_at(ea + 4);
    if (l.ok && !l.toc) { l.words = 2; return l; }
    l.ok = false;
    return l;
}
uint32_t bc_target(uint32_t ea, uint32_t bo, uint32_t bi)
{
    const uint32_t w = rd32(ea);
    if ((w >> 26) != 16 || ((w >> 21) & 31) != bo || ((w >> 16) & 31) != bi || (w & 3)) return 0;
    return ea + (uint32_t)simm(w & 0xFFFCu);
}
// b forward (no link): its target, else 0
uint32_t b_target(uint32_t ea)
{
    const uint32_t w = rd32(ea);
    if ((w >> 26) != 18 || (w & 3)) return 0;
    int32_t off = (int32_t)(w & 0x03FFFFFCu);
    if (off & 0x02000000) off -= 0x04000000;
    return ea + (uint32_t)off;
}

// The places a pick's loads can mean: all TOC-relative (every TOC whose words there hold `want`, found from the first
// value's words) or all absolute. Each result: the TOC (0 for absolute) and the addresses.
struct Res { uint32_t toc; uint32_t addr[3]; };
std::vector<Res> resolve(const Load* l, const uint32_t* want, int n)
{
    std::vector<Res> out;
    bool all_toc = true, all_abs = true;
    for (int i = 0; i < n; i++) { all_toc &= l[i].toc; all_abs &= !l[i].toc; }
    if (all_abs) {
        Res r = {0, {0, 0, 0}};
        for (int i = 0; i < n; i++) { r.addr[i] = l[i].value; if (rd32(r.addr[i]) != want[i]) return out; }
        out.push_back(r);
        return out;
    }
    if (!all_toc) return out;
    for (uint32_t a = 0x01000000u; a + 4 <= kImageHi; a += 4) {
        if (rd32(a) != want[0]) continue;
        Res r = {a - l[0].value, {0, 0, 0}};
        bool ok = (r.toc & 3) == 0 && r.toc >= 0x01000000u && r.toc < kImageHi;
        for (int i = 0; ok && i < n; i++) {
            r.addr[i] = r.toc + l[i].value;
            ok = r.addr[i] >= kImageLo && r.addr[i] + 4 <= kImageHi && rd32(r.addr[i]) == want[i];
        }
        if (ok) out.push_back(r);
    }
    return out;
}

struct Pick { uint32_t at, getter, delta; std::vector<Res> res; uint32_t end; };   // end: after the 2-way's last slot

// What was found: the screen constant, the 3D view's (one or two), and why not.
struct Found {
    uint32_t screen = 0, view[4] = {0, 0, 0, 0}, n_view = 0;
    uint32_t pick3 = 0, pick2 = 0, s1 = 0, s2 = 0, readers = 0, unresolved = 0;
    const char* why = nullptr;
};

Found find_shape_constants()
{
    Found f;
    // the code: the lifted functions' range
    uint32_t lo = kImageHi, hi = 0;
    for (uint64_t j = 0; j < function_table_count; j++) {
        const uint64_t a = function_table[j].addr;
        if (a < kImageLo || a >= kImageHi) continue;
        if (a < lo) lo = (uint32_t)a;
        if (a > hi) hi = (uint32_t)a;
    }
    if (lo >= hi) { f.why = "no code"; return f; }
    hi = hi + 0x10000u < kImageHi ? hi + 0x10000u : kImageHi;
    std::vector<Pick> three, two;
    for (uint32_t ea = lo + 16; ea + 32 <= hi; ea += 4) {
        const uint32_t w = rd32(ea);
        if ((w & 0xFC7FFFFFu) != 0x2C030001u) continue;   // cmpwi crA, r3, 1
        const uint32_t cra = (w >> 23) & 7;
        uint32_t g = 0, delta = 0;
        for (uint32_t k = 1; k <= 3 && !g; k++) {         // bl G just before (a nop / ld r2,40(r1) between)
            const uint32_t p = rd32(ea - 4 * k);
            if ((p >> 26) == 18 && (p & 3) == 1) { g = bl_target(ea - 4 * k, &delta); break; }
            if (p != 0x60000000u && p != 0xE8410028u) break;
        }
        if (!g) continue;
        const uint32_t w2 = rd32(ea + 4);
        if ((w2 & 0xFC7FFFFFu) == 0x2C030002u) {           // the screen's three-way pick
            const uint32_t crb = (w2 >> 23) & 7;
            const uint32_t l1 = bc_target(ea + 8, 12, 4 * cra + 2), l2 = bc_target(ea + 12, 4, 4 * crb + 2);
            if (!l1 || !l2) continue;
            Load s[3];
            s[0] = slot_at(ea + 16);
            if (!s[0].ok) continue;
            const uint32_t b1 = ea + 16 + 4 * s[0].words;
            if (!b_target(b1) || l2 != b1 + 4) continue;
            s[1] = slot_at(l2);
            s[2] = slot_at(l1);
            if (!s[1].ok || !s[2].ok) continue;
            const uint32_t want[3] = {kShape16x9, kOne, kShape4x3};
            three.push_back({ea, g, delta, resolve(s, want, 3), 0});
        } else {                                           // the 3D view's two-way pick into f1
            const uint32_t l = bc_target(ea + 4, 4, 4 * cra + 2);
            if (!l) continue;
            Load s[2];
            s[0] = slot_at(ea + 8);
            if (!s[0].ok || s[0].freg != 1) continue;
            const uint32_t b1 = ea + 8 + 4 * s[0].words;
            if (!b_target(b1) || l != b1 + 4) continue;
            s[1] = slot_at(l);
            if (!s[1].ok || s[1].freg != 1) continue;
            const uint32_t want[2] = {kShape4x3, kShape16x9};
            two.push_back({ea, g, delta, resolve(s, want, 2), l + 4 * s[1].words});
        }
    }
    // the getter both picks call, exactly one pick of each, and one TOC for G through both
    std::vector<uint32_t> gs;
    for (const Pick& p : three)
        if (!p.res.empty())
            for (const Pick& q : two)
                if (!q.res.empty() && q.getter == p.getter) gs.push_back(p.getter);
    std::sort(gs.begin(), gs.end());
    gs.erase(std::unique(gs.begin(), gs.end()), gs.end());
    if (gs.size() != 1) { f.why = gs.empty() ? "no pick after the TV-shape getter" : "more than one getter"; return f; }
    const Pick* p3 = nullptr;
    const Pick* p2 = nullptr;
    int n3 = 0, n2 = 0;
    for (const Pick& p : three) if (p.getter == gs[0] && !p.res.empty()) { p3 = &p; n3++; }
    for (const Pick& p : two) if (p.getter == gs[0] && !p.res.empty()) { p2 = &p; n2++; }
    if (n3 != 1 || n2 != 1) { f.why = "more than one pick"; return f; }
    // one TOC each, and G's the same through both calls (absolute picks need none)
    const Res* r3 = nullptr;
    const Res* r2 = nullptr;
    int pairs = 0;
    for (const Res& a : p3->res)
        for (const Res& b : p2->res) {
            if (a.toc && b.toc && a.toc + p3->delta != b.toc + p2->delta) continue;
            r3 = &a; r2 = &b; pairs++;
        }
    if (pairs != 1) { f.why = pairs ? "the constants' TOC is not clear" : "the picks' TOCs do not agree"; return f; }
    f.screen = r3->addr[0];
    f.view[f.n_view++] = r2->addr[1];
    f.pick3 = p3->at; f.pick2 = p2->at;
    // S1: the first call after the two-way pick; S2: the other view function its function calls with that constant
    for (uint32_t k = 0; k < 12 && !f.s1; k++) {
        const uint32_t w = rd32(p2->end + 4 * k);
        if ((w >> 26) == 18 && (w & 3) == 1) f.s1 = bl_target(p2->end + 4 * k, nullptr);
    }
    if (!f.s1) { f.why = "no view call after the pick"; return f; }
    struct User { uint32_t at; Load l; uint32_t callee; };
    std::vector<User> users;
    for (uint32_t ea = lo + 32; ea + 32 <= hi; ea += 4) {
        const Load l = lfs_at(ea);
        if (!l.ok || l.freg != 1) continue;
        uint32_t callee = 0;
        for (uint32_t k = 1; k <= 6; k++) {   // the call it feeds: nothing in between writes f1 or branches
            const uint32_t w = rd32(ea + 4 * k), op = w >> 26;
            if (op == 18 && (w & 3) == 1) { callee = bl_target(ea + 4 * k, nullptr); break; }
            if ((op == 48 || op == 50 || op == 59 || op == 63) && ((w >> 21) & 31) == 1) break;
            if (op == 16 || op == 18 || op == 19) break;
        }
        if (callee) users.push_back({ea, l, callee});
    }
    auto addr_of = [&](const Load& l, uint32_t* out) -> int {   // the 16:9 words the load can mean
        if (!l.toc) { *out = l.value; return rd32(l.value) == kShape16x9 ? 1 : 0; }
        int n = 0;
        uint32_t seen = 0;
        for (uint32_t t : {r2->toc, r3->toc}) {
            if (!t) continue;
            const uint32_t a = t + l.value;
            if (a >= kImageLo && a + 4 <= kImageHi && rd32(a) == kShape16x9 && a != seen) { seen = *out = a; n++; }
        }
        return n;
    };
    std::vector<uint32_t> s2;
    for (const User& u : users) {
        uint32_t a = 0;
        if (u.at + 0x400u < p2->at || u.at > p2->at + 0x400u || u.callee == f.s1) continue;
        if (addr_of(u.l, &a) == 1 && a == f.view[0]) s2.push_back(u.callee);
    }
    std::sort(s2.begin(), s2.end());
    s2.erase(std::unique(s2.begin(), s2.end()), s2.end());
    if (s2.size() != 1) { f.why = s2.empty() ? "no second view call" : "more than one second view call"; return f; }
    f.s2 = s2[0];
    for (const User& u : users) {
        if (u.callee != f.s1 && u.callee != f.s2) continue;
        uint32_t a = 0;
        const int n = addr_of(u.l, &a);   // 0: another value (S1 / S2 are called with other shapes too)
        if (n > 1) { f.unresolved++; continue; }
        if (n != 1) continue;
        f.readers++;
        bool have = false;
        for (uint32_t i = 0; i < f.n_view; i++) have |= f.view[i] == a;
        if (!have) {
            if (f.n_view == 4) { f.why = "too many 3D view constants"; return f; }
            f.view[f.n_view++] = a;
        }
    }
    if (f.unresolved) { f.why = "a 3D view load could mean two words"; return f; }
    for (uint32_t i = 0; i < f.n_view; i++)
        if (f.view[i] == f.screen) { f.why = "the screen and the 3D view share a word"; return f; }
    std::sort(f.view, f.view + f.n_view);
    return f;
}

// ---- the text clip boxes (see the top) ----------------------------------------------------------------------

const uint32_t kClipBox = 133, kClipEdge = 134, kTextBounds = 128, kListMask = 131;   // the font's vertex constants
const uint32_t kNoBox[4] = {0xBF800000u, 0x3F800000u, 0x3F800000u, 0xBF800000u};   // -1, 1, 1, -1
float s_box_shift;                       // the canvas's left edge in clip space
uint32_t s_box_done[4], s_bounds_done[4];   // c[133] as moved here last, and c[128] then (the text's own size)
uint32_t s_mask_done[4];                 // c[131] as moved here last
const rsx_dispatch* s_vp_rsx;            // the font test, kept for one program: its dispatcher, start slot and
uint32_t s_vp_start = ~0u, s_vp_loads;   // how many program words had been loaded when it was made
bool s_vp_font;
unsigned s_box_logged, s_mask_logged;

// The font's vertex program: an ADD reading c[133] (position - box) and a MUL by c[134] whose vector result
// goes to output o[9] (TEXCOORD2). NV40 transform program words as rsx_vp_decompiler.c reads them: D1
// const_src [12:21], vec_opcode [22:26] (2 MUL, 3 ADD); D0 vec_result [30]; D3 end [0], dst [2:6]; a
// source's reg_type [0:1] is 3 for a constant (src0 = D2 [23:31] | D1 [0:7] << 9, src1 = D2 [6:22],
// src2 = D3 [21:31] | D2 [0:5] << 11; a vector ADD reads src0 and src2).
bool font_program(const rsx_dispatch* rsx)
{
    uint32_t loads = 0;   // every program word loaded counts on its window register (0x0B80..0x0BFC)
    for (uint32_t m = 0x0B80u; m < 0x0C00u; m += 4u) loads += rsx->seen[m >> 2];
    const uint32_t start = rsx_dsp_vp_start(rsx);
    if (rsx == s_vp_rsx && start == s_vp_start && loads == s_vp_loads) return s_vp_font;
    bool add = false, mul = false;
    for (uint32_t i = start; i < RSX_DSP_VP_INSTR; i++) {
        const uint32_t* w = &rsx->vp[i * 4u];
        const uint32_t d0 = w[0], d1 = w[1], d2 = w[2], d3 = w[3];
        const uint32_t op = (d1 >> 22) & 0x1Fu, csrc = (d1 >> 12) & 0x3FFu;
        const bool c0 = ((((d2 >> 23) & 0x1FFu) | ((d1 & 0xFFu) << 9)) & 3u) == 3u;
        const bool c1 = (((d2 >> 6) & 0x1FFFFu) & 3u) == 3u;
        const bool c2 = ((((d3 >> 21) & 0x7FFu) | ((d2 & 0x3Fu) << 11)) & 3u) == 3u;
        if (op == 3u && csrc == kClipBox && (c0 || c2)) add = true;
        if (op == 2u && csrc == kClipEdge && (c0 || c1) && ((d0 >> 30) & 1u) && ((d3 >> 2) & 0x1Fu) == 9u) mul = true;
        if (d3 & 1u) break;
    }
    s_vp_rsx = rsx; s_vp_start = start; s_vp_loads = loads; s_vp_font = add && mul;
    return s_vp_font;
}

// Text inside a list that scrolls has a second box, c[131] = left, top, 1 / width, -1 / height: the program
// hands (position - c[131].xy) * c[131].zw on as the place in a mask that fades the list's edges, and the mask is
// empty outside 0..1. The game works out its left edge for a 16:9 canvas as well, so in a wider one the text to the
// right of it was gone while its row and buttons were there (Giovana's report, the Master Mod's debug menu at
// 21:9). Moved alone, the text was still cut at 0.12 and 0.88 of the box's width: the mask is a picture the game
// draws on the same canvas, so what fills it at 16:9 fills only its middle, 16:9 / shape of it, in a wider one. So
// the box is made wider by that much too, round the same middle. Text without a list has zeros there, and the same
// constant holds other numbers for other text effects: only a box with a size that makes sense is changed.
void list_mask(rsx_dispatch* rsx)
{
    uint32_t* mask = rsx->constants[kListMask];
    if (!(mask[3] >> 31) || !memcmp(mask, s_mask_done, 16)) return;   // no height, or moved already
    float v[4];
    memcpy(v, mask, sizeof v);
    if (!(fabsf(v[0]) <= 4.0f) || !(fabsf(v[1]) <= 4.0f)) return;     // not a place on the screen (or NaN)
    if (!(v[2] >= 0.1f && v[2] <= 1000.0f) || !(v[3] <= -0.1f && v[3] >= -1000.0f)) return;
    if (!font_program(rsx)) return;
    const float left = v[0] + s_box_shift, wide = 1.0f / v[2], k = 1.0f - s_box_shift;   // k: 16:9 / shape
    const float was = v[0];
    v[0] = left - 0.5f * s_box_shift / k * wide;
    v[2] *= k;
    memcpy(mask, v, sizeof v);
    memcpy(s_mask_done, mask, 16);
    rsx->const_gen++;
    if (s_mask_logged < 4) {
        s_mask_logged++;
        fprintf(stderr, "[widescreen] text list box x %.4f..%.4f -> %.4f..%.4f (its mask's picture %.4f..%.4f)%s\n", was,
                was + wide, left, left + wide, v[0], v[0] + 1.0f / v[2], s_mask_logged == 4 ? " (no more of these lines)" : "");
    }
}

void text_clip_hook(rsx_dispatch* rsx)
{
    list_mask(rsx);
    uint32_t* box = rsx->constants[kClipBox];
    if (!memcmp(box, kNoBox, sizeof kNoBox)) return;               // no box: the whole screen
    const uint32_t* bounds = rsx->constants[kTextBounds];
    if (!memcmp(box, s_box_done, 16) && !memcmp(bounds, s_bounds_done, 16)) return;   // moved already
    float v[4];
    memcpy(v, box, sizeof v);
    for (float f : v)
        if (!(fabsf(f) <= 4.0f)) return;                           // not a box (or NaN)
    if (!(v[0] < v[1]) || !(v[3] < v[2])) return;                  // left < right, bottom < top
    if (!font_program(rsx)) return;
    const float was0 = v[0], was1 = v[1];
    v[0] += s_box_shift;
    v[1] += s_box_shift;
    memcpy(box, v, 2 * sizeof(float));
    memcpy(s_box_done, box, 16);
    memcpy(s_bounds_done, bounds, 16);
    rsx->const_gen++;
    if (s_box_logged < 4) {
        s_box_logged++;
        fprintf(stderr, "[widescreen] text clip box x %.4f..%.4f -> %.4f..%.4f (y %.4f..%.4f kept)%s\n", was0, was1,
                v[0], v[1], v[3], v[2], s_box_logged == 4 ? " (no more of these lines)" : "");
    }
}

void text_clip_install(float aspect)
{
    const char* e = getenv("GT5_TEXT_CLIP");
    if (e && e[0] == '0') {
        fprintf(stderr, "[widescreen] text clip boxes left as the game places them (GT5_TEXT_CLIP=0)\n");
        return;
    }
    s_box_shift = 1.0f - (16.0f / 9.0f) / aspect;
    if (!(s_box_shift > 0.001f)) return;
    g_rsx_draw_constants_hook = text_clip_hook;
    fprintf(stderr, "[widescreen] text clip boxes moved by the canvas's left edge, %.4f of clip space\n", s_box_shift);
}

bool s_found;   // the shape constants were found (gt5_widescreen_found, for gt5_features.cpp)

void gt5_widescreen_apply()
{
    const Found f = find_shape_constants();
    s_found = !f.why;
    if (f.why) {
        // Another release this finder does not know: the runtime keeps the picture 16:9 rather than show a
        // stretched one.
        fprintf(stderr, "[widescreen] the shape constants were not found in this executable (%s): 16:9 only\n", f.why);
        return;
    }
    char views[64] = "";
    for (uint32_t i = 0; i < f.n_view; i++)
        snprintf(views + strlen(views), sizeof views - strlen(views), "%s0x%08X", i ? ", " : "", f.view[i]);
    fprintf(stderr, "[widescreen] shape constants: screen 0x%08X (pick 0x%08X), 3D view %s (pick 0x%08X, %u loads "
                    "for its view calls 0x%08X / 0x%08X)\n", f.screen, f.pick3, views, f.pick2, f.readers, f.s1, f.s2);
    ps3_display_title_widens();
    if (!ps3_display_wide()) return;   // 16:9 asked (the default): the game is left as it is
    const float aspect = ps3_display_aspect();
    uint32_t bits;
    memcpy(&bits, &aspect, 4);
    wr32(f.screen, bits);
    for (uint32_t i = 0; i < f.n_view; i++) wr32(f.view[i], bits);
    fprintf(stderr, "[widescreen] game shape %.4f (16:9 is 1.7778): %u constants set\n", aspect, 1u + f.n_view);
    text_clip_install(aspect);
}

const int s_registered = (ps3_on_loaded(gt5_widescreen_apply), 0);

}  // namespace

// Whether a shape wider than 16:9 can be given to the game here (the constants were found), whatever the player
// picked. For gt5_features.cpp, after the start-up.
extern "C" int gt5_widescreen_found(void) { return s_found ? 1 : 0; }
