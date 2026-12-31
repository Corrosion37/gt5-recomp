// The menus out to the edges of a picture wider than 16:9 ([menufill]). GT5_MENU_FILL=0: in the 16:9 middle, as the game
// has them. By Corrosion37 (pull request 227), who found what each menu is made of and where it should go; reworked for
// pictures above 60 a second, for being switched while the game runs, and for the other releases.
//
// Wider than 16:9 a menu keeps its 1920 x 1080 layout in the middle of the canvas (gt5_widescreen.cpp), and the strips
// behind its buttons end there. Before a page is drawn (gt5_hud.cpp's page_draw) its widgets are looked through here:
//   - strips as wide as the middle, fades and the dimming behind dialogs get wider, round their middle;
//   - whole pictures do where the page is known to need it (a photo is made larger both ways, a backdrop only wider);
//   - what stands at the sides goes to the picture's edges: GT Life's columns, the credits and the clock, titles, the
//     course and the grid before a race, a replay's panels;
//   - what the game slides off the middle goes on until it is off the picture;
//   - the shades at the sides of a list, which would end in the picture, go away.
// Nothing here knows a menu by its name. Each is recognised by the places and sizes of a few of its widgets, which are
// the same in every release looked at; a page that isn't recognised only gets its strips widened.
//
// How a widget is moved. Not by its x: that is the game's, and its scripts write it in the vertical blank thread, 60
// times a second, also while a picture is drawn. (The first version of this did so, and above 60 pictures a second GT
// Life's labels flickered and the pointer missed the columns.) A widget has a second place, the script attribute
// translate_x, in pixels of what it is in. It is added in the widget's matrix, so everything that asks where the widget is
// gets the moved place: the cut to its box, what is under the pointer, the pointer's way to a button, the scripts' own
// getBoundingBox. No menu uses it for a widget that is moved here. The one thing that doesn't follow it is a text
// drawn from a stored picture ("imaging_cache"), and only the race display's list of drivers is one: what is on its page is
// moved by its x.
//
// What is changed is kept with what the game had there (Kept, a list for each page). A value the game writes meanwhile is
// taken as its new one and changed again. What a page's drawing doesn't ask for any more, because another page of the
// menu came up, the setting was switched or the picture is 16:9 again, gets the game's value back, unless the game has
// written another. Pages that aren't drawn any more are never written to: their memory may be something else's.
//
// The direction keys look for the next button among those inside the boxes of all that holds them and is cut to its box. The
// page's cut is as wide as the picture for them while the page is drawn without it (gt5_pre_menu_nav_cut). That is a build-time
// hook; a build without it (Linux without GT5_PPU_NATIVE) leaves what has buttons in the middle (s_keys).
//
// GT Life's labels ("GT Life" over its button) are placed by a script, which asks the render context how wide the picture
// is (getViewport) and keeps the label inside. While the columns are out at the edge it gets the whole width.
//
// Test switch: GT5_MENU_FILL_LOG=1 says every 5 seconds what the pages cost and what the game wrote over.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "gt5_find.h"
#include "gt5_menufill.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" float ps3_display_aspect(void);
extern "C" int ps3_display_wide(void);
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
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

typedef void (*Lifted)(ppu_context*);

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

uint32_t bits(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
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
    const uint32_t u = __builtin_bswap32(bits(f));
    memcpy(vm_base + ea, &u, 4);
}

// Puts `to` there if `from` still is (the game's scripts write from another thread).
bool swap(uint32_t ea, float from, float to)
{
    uint32_t old = __builtin_bswap32(bits(from));
    return __atomic_compare_exchange_n((uint32_t*)(vm_base + ea), &old, __builtin_bswap32(bits(to)), false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

void flags_or(uint32_t ea, uint32_t b) { __atomic_fetch_or((uint32_t*)(vm_base + ea), __builtin_bswap32(b), __ATOMIC_SEQ_CST); }
void flags_and(uint32_t ea, uint32_t b) { __atomic_fetch_and((uint32_t*)(vm_base + ea), __builtin_bswap32(b), __ATOMIC_SEQ_CST); }

int32_t simm(uint32_t w) { return (int32_t)(int16_t)(w & 0xFFFFu); }

// A pointer to a widget: in the game's heap (what other kinds of widgets keep in the same places, floats for instance, isn't).
bool wid_ok(uint32_t p) { return p >= 0x60000000u && p < 0xB0000000u && !(p & 3); }

void run(ppu_context* ctx, Lifted fn)
{
    fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

int64_t now_ms() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// ---- a widget ---------------------------------------------------------------------------------------------------

// What gt5_hud.cpp doesn't need. The list a widget is in is the same everywhere; what it holds, its box and its second
// place are not. Read in the executables' widget code (2.11: 004F5024 box, 004F54D0 translate_x, 004FF980 the matrix,
// 0061E584 the list; 1.00: 0059ABC4, 0059DBCC).
const uint32_t kParent = 0x48, kNext = 0x50;
struct Places {
    uint32_t box;                         // x, y, width, height
    uint32_t self, first;                 // of a widget that holds others: itself, its first child
    uint32_t unit_word, unit_shift;       // what the box is in: 0 parts of the parent's, 1 pixels, 2 pixels of the canvas
    uint32_t shift;                       // translate_x
};
const Places kPlaces100 = {0x60, 0x154, 0x15C, 0x140, 12, 0x100};   // Europe and Asia 1.00
const Places kPlaces211 = {0x70, 0x120, 0x128, 0x10C, 17, 0xE4};    // 2.11, 2.17
const Places kPlaces201 = {0x70, 0x118, 0x120, 0x104, 17, 0xE4};    // Asia 2.01

Gt5MenuFillWidget s_f;
Places s_p;
Lifted s_draw;                            // the game's drawing of a page

// The kinds of widgets that matter here, by the type name of their class.
enum Kind : uint8_t { K_OTHER, K_COLOR, K_IMAGE, K_TEXT, K_GROUP, K_HBOX, K_VBOX, K_SBOX, K_LIST3D, K_BLUR, K_SCROLL, K_SCENE, K_VIEW, K_RACE };

Kind kind_by_name(uint32_t vt)
{
    const auto in = [](uint32_t p) { return p >= 0x10008u && p < 0x01FFFF00u && !(p & 3); };
    if (!in(vt)) return K_OTHER;
    const uint32_t ti = rd32(vt - 4);     // vtable[-1] = type info, its second word = the name
    if (!in(ti)) return K_OTHER;
    const uint32_t at = rd32(ti + 4);
    if (at < 0x10008u || at >= 0x01FFFF00u) return K_OTHER;
    const char* n = (const char*)vm_base + at;
    static const struct { const char* name; Kind k; } whole[] = {
        {"10mColorFace", K_COLOR}, {"10mImageFace", K_IMAGE}, {"9mTextFace", K_TEXT}, {"10mComposite", K_GROUP}, {"5mHBox", K_HBOX},
        {"5mVBox", K_VBOX}, {"5mSBox", K_SBOX}, {"10mListBox3D", K_LIST3D}, {"9mBlurFace", K_BLUR}};
    for (const auto& e : whole) if (!strcmp(n, e.name)) return e.k;
    if (strstr(n, "Scroll")) return K_SCROLL;
    if (strstr(n, "RaceDisplayFace")) return K_RACE;
    if (strstr(n, "SceneFace")) return K_SCENE;
    if (strstr(n, "RenderControl")) return K_VIEW;
    return K_OTHER;
}

Kind kind(uint32_t w)
{
    static struct { uint32_t vt; Kind k; } seen[256];               // a class's table never moves: looked up once
    const uint32_t vt = rd32(w);
    auto& e = seen[(vt >> 3) & 255u];
    if (e.vt != vt) e = {vt, kind_by_name(vt)};
    return e.k;
}

bool shown(uint32_t w) { return rd32(w + s_f.vis_word) & s_f.vis_bit; }
bool holds(uint32_t w) { return rd32(w + s_p.self) == w; }
bool in_parts(uint32_t w) { return !((rd32(w + s_p.unit_word) >> s_p.unit_shift) & 7u); }

// What a group holds, one after the other: at most *left widgets, and no further than where it stops being this group's
// list. (Lists change while pages are built up, in this thread or another.)
struct Held {
    uint32_t group;
    int* left;
    struct End {};
    struct It {
        uint32_t w, group;
        int* left;
        void check() { if (!wid_ok(w) || (*left)-- <= 0 || rd32(w + kParent) != group) w = 0; }
        uint32_t operator*() const { return w; }
        It& operator++() { w = rd32(w + kNext); check(); return *this; }
        bool operator!=(End) const { return w != 0; }
    };
    It begin() const
    {
        It i = {holds(group) ? rd32(group + s_p.first) : 0, group, left};
        i.check();
        return i;
    }
    End end() const { return {}; }
};

// The first thing in a group, 0 = nothing.
uint32_t first_in(uint32_t group)
{
    const uint32_t c = group && holds(group) ? rd32(group + s_p.first) : 0;
    return wid_ok(c) && rd32(c + kParent) == group ? c : 0;
}

struct Box { float x, y, w, h; };
const float kWide = 1920.0f, kHigh = 1080.0f;

// A widget's box in pixels; gw x gh: the size of the group it is in.
Box box(uint32_t w, float gw = kWide, float gh = kHigh)
{
    Box b = {rdf(w + s_p.box), rdf(w + s_p.box + 4), rdf(w + s_p.box + 8), rdf(w + s_p.box + 12)};
    if (in_parts(w)) {
        b.x *= gw;
        b.w *= gw;
        b.y *= gh;
        b.h *= gh;
    }
    return b;
}

bool near(float a, float b, float d = 2.0f) { return fabsf(a - b) <= d; }                    // (never with what isn't a number)
bool is(const Box& b, float x, float y, float w, float h) { return near(b.x, x) && near(b.y, y) && near(b.w, w) && near(b.h, h); }
bool whole(const Box& b) { return near(b.x, 0.0f) && near(b.y, 0.0f) && near(b.w, kWide, 4.0f) && near(b.h, kHigh, 4.0f); }   // over all of the middle

// ---- what is changed, and what the game had -----------------------------------------------------------------------

enum What : uint8_t { SHIFT, X, WIDTH, CENTER_X, CENTER_Y, SCALE_X, SCALE_Y, OPACITY, SHOWN, kWhats };

struct Kept {
    uint32_t w, vt;                       // the widget, and its class: is it still the same
    uint32_t seen;                        // the drawing that asked for it last
    float game, ours, next;               // what the game has there, what was put there, what is wanted now
    What what;
    bool once;                            // for one drawing only
};
struct Slid { uint32_t w, vt, seen; float x; int64_t since; };      // since: when it left the middle, 0 = it is there, -1 = it never was

struct Menu {                             // a page
    uint32_t last = 0;                    // its last drawing
    uint16_t bare = 0;
    bool had = false, comes_and_goes = false;                       // its whole picture (page_picture)
    std::vector<Kept> kept;
    uint32_t have = 0;                    // which kinds of values are among them (1 << What)
    std::vector<Slid> slid;
    size_t at = 0, slid_at = 0;           // where the next one is likely to be: they are asked for in the same order every time
    uint32_t scene = 0;                   // Photo Mode's 3D picture (scene_narrow)
    float scene_box[4] = {};
    int scene_same = 0;
    bool head = false;                    // it had a strip about 100 high on top
    uint32_t open[24];                    // what was drawn without the cut to its box the last time
    int n_open = 0;
};

std::mutex s_lock;                        // pages are drawn by one thread; should two ever do it, one after the other
std::unordered_map<uint32_t, Menu> s_menus;
Menu* s_m;                                // the page being looked at
uint32_t s_page, s_now;                   // it, and the number of this drawing
float s_beyond, s_bars;                   // the canvas beyond the 16:9 middle on each side; how much wider it makes a strip
uint32_t s_taken[kWhats];                 // values the game wrote over ours (GT5_MENU_FILL_LOG)

// How far the canvas goes on to each side of the 16:9 middle.
float beyond()
{
    const float d = ps3_display_wide() ? floorf((kHigh * ps3_display_aspect() - kWide) * 0.5f) : 0.0f;
    return d > 0.0f && d < 4000.0f ? d : 0.0f;
}

uint32_t place(uint32_t w, What f)
{
    switch (f) {
    case SHIFT: return w + s_p.shift;
    case X: return w + s_p.box;
    case WIDTH: return w + s_p.box + 8;
    case CENTER_X: return w + s_f.center;
    case CENTER_Y: return w + s_f.center + 4;
    case SCALE_X: return w + s_f.scale;
    case SCALE_Y: return w + s_f.scale + 4;
    default: return w + s_f.opacity;
    }
}

float read(uint32_t w, What f) { return f == SHOWN ? (shown(w) ? 1.0f : 0.0f) : rdf(place(w, f)); }

// Is `now` what was put there? An x comes back a little different when the game turned the box into other units and back.
bool is_ours(const Kept& k, float now) { return k.what == X || k.what == WIDTH ? near(now, k.ours, fabsf(k.ours) < 4.0f ? 1e-5f : 0.01f) : bits(now) == bits(k.ours); }

Kept* kept(uint32_t w, What f)
{
    if (!(s_m->have >> f & 1u)) return nullptr;
    std::vector<Kept>& v = s_m->kept;
    const size_t n = v.size();
    for (size_t k = 0, i = s_m->at < n ? s_m->at : 0; k < n; k++, i = i + 1 < n ? i + 1 : 0) {
        if (v[i].w != w || v[i].what != f) continue;
        s_m->at = i + 1;
        return &v[i];
    }
    return nullptr;
}

// What the game has there, whether it was changed here or not.
float game(uint32_t w, What f)
{
    const float now = read(w, f);
    const Kept* k = kept(w, f);
    return k && is_ours(*k, now) ? k->game : now;
}

Kept* ask(uint32_t w, What f)
{
    Kept* k = kept(w, f);
    const float now = read(w, f);
    if (!k) {
        if (s_m->kept.size() >= 2000) return nullptr;               // no menu has that many
        s_m->kept.push_back({w, rd32(w), 0, now, now, now, f, false});
        s_m->have |= 1u << f;
        k = &s_m->kept.back();
        s_m->at = s_m->kept.size();
    }
    if (k->seen != s_now) {                                         // the first time in this picture
        if (!is_ours(*k, now)) {
            k->game = k->ours = now;
            s_taken[f]++;
        }
        k->vt = rd32(w);
        k->seen = s_now;
        k->next = k->game;
        k->once = false;
    }
    return k;
}

void want(uint32_t w, What f, float v, bool once = false)
{
    if (Kept* k = ask(w, f)) {
        k->next = v;
        k->once = once;
    }
}

// Draws a widget and all it holds d further right.
void shift(uint32_t w, float d)
{
    if (Kept* k = ask(w, SHIFT)) k->next += d;
}

bool s_keys;                              // the direction keys reach what is out at the edges
void shift_buttons(uint32_t w, float d)
{
    if (s_keys) shift(w, d);
}

const float kFarAway = 9000.0f;
void away(uint32_t w) { shift(w, kFarAway); }                       // not to be seen (its visible flag is the game's)

bool was_shifted(uint32_t w) { return kept(w, SHIFT) != nullptr; }

bool write(uint32_t w, What f, float from, float to)
{
    if (f == SHOWN) {
        if (to != 0.0f) flags_or(w + s_f.vis_word, s_f.vis_bit);
        else flags_and(w + s_f.vis_word, ~s_f.vis_bit);
        flags_or(w + s_f.vchg_word, s_f.vchg_bit);
        return true;
    }
    if (!swap(place(w, f), from, to)) return false;
    if (f != OPACITY) flags_or(w + s_f.dirty_word, s_f.dirty_bit);
    return true;
}

// Is it still a widget of this page?
bool still_here(const Kept& k)
{
    if (rd32(k.w) != k.vt) return false;
    uint32_t w = k.w;
    for (int up = 0; up < 24; up++) {
        w = rd32(w + kParent);
        if (w == s_page) return true;
        if (!wid_ok(w)) return false;
    }
    return false;
}

void put_back(const Kept& k)
{
    const float now = read(k.w, k.what);
    if (bits(k.game) != bits(now) && is_ours(k, now)) write(k.w, k.what, now, k.game);
}

// Writes what this drawing asked for, and gives back what it didn't.
void settle()
{
    std::vector<Kept>& v = s_m->kept;
    size_t n = 0;
    s_m->have = 0;
    for (size_t i = 0; i < v.size(); i++) {
        Kept& k = v[i];
        if (k.seen != s_now) {
            if (still_here(k)) put_back(k);
            continue;
        }
        for (int again = 0; again < 2; again++) {
            const float now = read(k.w, k.what);
            if (!is_ours(k, now)) {                                 // the game wrote it since
                if (k.what == SHIFT || k.what == X) k.next += now - k.game;
                k.game = now;
            }
            k.ours = k.next;
            if (bits(now) == bits(k.next) || write(k.w, k.what, now, k.next)) break;
        }
        s_m->have |= 1u << k.what;
        if (n != i) v[n] = k;
        n++;
    }
    v.resize(n);
}

// ---- the menus ----------------------------------------------------------------------------------------------------

// One line in the log for each thing seen.
bool first_time(int what)
{
    static std::atomic<uint64_t> said{0};
    if (said.load(std::memory_order_relaxed) >> what & 1u) return false;
    return !(said.fetch_or(1ull << what) >> what & 1u);
}
#define SAY(what, ...) do { if (first_time(what)) fprintf(stderr, "[menufill] " __VA_ARGS__); } while (0)

struct Drawing {                          // what is found out about the page on the way
    uint32_t uncut[24];                   // drawn without the cut to their box
    int n_uncut = 0;
    int left = 4000;                      // how many widgets may still be looked at
    bool head = false;                    // a strip about 100 high is seen on top
    bool pic = false, wide_pic = false;   // a whole picture is seen; it is to be widened
    bool scene = false;                   // a 3D view is seen
    uint32_t side[2] = {0, 0};            // shades at the sides
    uint32_t fill = 0;                    // a picture whose sides go on to the edges (fill_sides)
    bool replay = false;
    bool home = false;                    // GT Life with its columns out at the edge
    bool labels = false;                  // buttons out at the edge have labels there (label)
    int by_x = -1;                        // push_slid moves widgets by their x: not found out yet, no, yes
    size_t unseen = 0;                    // values asked for that can't be seen: strips above or below the picture
};
Drawing* s_d;

void uncut(uint32_t w)
{
    if (s_d->n_uncut < 24 && (rd32(w + s_f.cut_word) & 0x80000000u)) {
        flags_and(w + s_f.cut_word, 0x7FFFFFFFu);
        s_d->uncut[s_d->n_uncut++] = w;
    }
}

bool plain(uint32_t w) { return game(w, SCALE_X) == 1.0f; }         // the game doesn't size it

void wider(uint32_t w, float by, float round_x = 0.5f)
{
    want(w, CENTER_X, round_x);
    want(w, SCALE_X, by);
}

// Out to both edges of the picture, wherever it is in the middle (b: its box there).
void to_edges(uint32_t w, const Box& b)
{
    if (!plain(w) || !(b.w > 0.0f)) return;
    const float l = fminf(b.x, -s_beyond - 2.0f), r = fmaxf(b.x + b.w, kWide + s_beyond + 2.0f), by = (r - l) / b.w;
    wider(w, by, by > 1.0f ? (b.x - l) / (r - l - b.w) : 0.5f);
}

// Larger both ways, so that what is in it keeps its shape.
void larger(uint32_t w, float by, float round_x, float round_y)
{
    if (!plain(w) || game(w, SCALE_Y) != 1.0f) return;
    wider(w, by, round_x);
    want(w, CENTER_Y, round_y);
    want(w, SCALE_Y, by);
}

// A picture `wide` wide, out to the picture's edge on one side (1: the right one), its other end where it was.
void side_out(uint32_t w, int right, float wide)
{
    if (plain(w)) wider(w, 1.0f + (s_beyond + 2.0f) / wide, right ? 0.0f : 1.0f);
}

// The strips: a plain colour or a picture as wide as the middle and up to 400 high, in the page or in a group of it, but in
// nothing that scrolls. A colour over the whole middle (a fade to black, the dimming behind a dialog) is taken along while
// it can be seen; the game zooms the loading screen's a little, by less than a wide picture needs. A whole picture only
// where the page says so. A blur (1.00 has one behind its dialogs and GT Life's popups) with the colour in the same place. True: a strip is in `group`, whose place and size is g.
bool strips(uint32_t group, const Box& g, int depth)
{
    bool any = false;
    uint32_t side[2] = {0, 0};
    float side_w[2] = {0.0f, 0.0f}, banner = 0.0f, pic_y = -9999.0f;   // the height of a picture along the top, the top of the last picture in this group
    uint32_t tint = 0;                                              // the last colour left alone, and its box
    Box tint_box = {}, blur = {};
    for (const uint32_t w : Held{group, &s_d->left}) {
        if (!shown(w)) continue;
        Box b = box(w, g.w, g.h);
        b.x += g.x;
        b.y += g.y;
        const bool tall = near(b.y, 0.0f, 4.0f) && b.h >= 1070.0f && b.h <= 1100.0f;
        if (tall && b.w >= 200.0f && b.w <= 900.0f && (near(b.x, 0.0f, 4.0f) || near(b.x + b.w, kWide, 4.0f)) && kind(w) == K_COLOR) {
            const int k = near(b.x, 0.0f, 4.0f) ? 0 : 1;            // a side shade, if there is one on the other side too
            side[k] = w;
            side_w[k] = b.w;
        }
        if (!near(b.x, 0.0f, 4.0f) || !near(b.w, kWide, 8.0f)) continue;
        const Kind k = kind(w);
        if (k == K_BLUR) {
            if (!near(b.y, 0.0f, 4.0f) || !(b.h >= 100.0f) || !plain(w) || game(w, SCALE_Y) != 1.0f || !(game(w, OPACITY) > 0.01f)) continue;
            wider(w, s_bars);
            if (b.h > kHigh + 2.0f) {                               // the page's cut kept it to the picture: a higher one makes the whole picture smaller
                want(w, CENTER_Y, 0.0f);
                want(w, SCALE_Y, kHigh / b.h);
            }
            blur = b;
            if (tint && plain(tint) && is(tint_box, b.x, b.y, b.w, b.h)) wider(tint, s_bars);
            SAY(27, "a blurred background: out to the edges\n");
            any = true;
        } else if (k == K_COLOR || k == K_IMAGE) {
            const float seen = game(w, OPACITY);
            // (GT Life's garage on 1.00: a sheet 1146 high)
            const bool fade = k == K_COLOR && seen > 0.0f && (tall || (near(b.y, 0.0f, 4.0f) && b.h > 1100.0f && b.h <= 1200.0f));
            const bool pic = k == K_IMAGE && tall && seen > 0.01f;
            s_d->pic |= pic;
            if (k == K_IMAGE && near(b.y, 0.0f, 4.0f) && b.h >= 100.0f && b.h <= 400.0f) banner = b.h;
            // GT Life's theme colour, from under the picture along the top down to the bottom
            bool below = k == K_COLOR && banner > 0.0f && near(b.y, banner) && near(b.y + b.h, kHigh, 4.0f);
            // the same under a strip (race results, which darken the 3D picture); not a picture's tint, which goes with it
            if (k == K_COLOR && s_m->head && b.y >= 80.0f && b.y <= 120.0f && near(b.y + b.h, kHigh, 4.0f) && !near(pic_y, b.y)) below = true;
            if (k == K_COLOR && blur.h > 0.0f && is(b, blur.x, blur.y, blur.w, blur.h)) below = true;
            if (k == K_IMAGE) pic_y = b.y;
            if (!fade && !(pic && s_d->wide_pic) && !below && !(b.h >= 8.0f && b.h <= 400.0f)) {
                if (k == K_COLOR) {
                    tint = w;
                    tint_box = b;
                }
                continue;
            }
            if (near(b.y, 0.0f, 4.0f) && b.h >= 90.0f && b.h <= 110.0f) s_d->head = true;
            const float by = game(w, SCALE_X);
            if (by == 1.0f) wider(w, s_bars);
            else if (!fade || !(by > 1.0f)) continue;               // the game sizes this one itself
            else if (by < s_bars && near(game(w, CENTER_X), 0.5f, 0.01f)) want(w, SCALE_X, s_bars, true);
            if (b.y < 1078.0f && b.y + b.h > 2.0f) any = true;
            else s_d->unseen += by == 1.0f ? 2 : 1;                 // off the top or bottom: the page is cut as ever
        } else if (holds(w)) {
            if (rdf(w + s_f.opacity) > 0.01f && depth < 10 && k != K_SCROLL && strips(w, b, depth + 1)) {
                uncut(w);
                any = true;
            }
        } else if (k == K_SCENE) {
            s_d->scene = true;
        }
    }
    if (side[0] && side[1] && near(side_w[0], side_w[1], 4.0f)) {
        s_d->side[0] = side[0];
        s_d->side[1] = side[1];
    }
    return any;
}

// Whole pictures. A dealership covers its 3D view with a still of the backdrop while the next car loads, and the 3D view
// itself shows that backdrop drawn out to a wide picture's shape. So the whole picture of a page that has a 3D view too
// (shown or not), was drawn along with one, or has come, gone and come again, is widened as well.
uint32_t s_scene_at;                                                // when a page with a 3D view seen was drawn last

bool has(uint32_t group, Kind k, int depth, int* left)
{
    for (const uint32_t w : Held{group, left})
        if (kind(w) == k || (depth < 10 && has(w, k, depth + 1, left))) return true;
    return false;
}

void page_picture()
{
    if (s_d->scene) s_scene_at = s_now;
    if (s_d->pic && !s_m->comes_and_goes) {
        int left = 4000;
        if ((s_scene_at && s_now - s_scene_at <= 16u) || has(s_page, K_SCENE, 0, &left)) s_m->comes_and_goes = true;
    }
    if (s_d->pic) {
        s_m->had = true;
        s_m->bare = 0;
    } else if (s_m->had && !s_m->comes_and_goes && ++s_m->bare >= 15) {
        s_m->comes_and_goes = true;
    }
}

// Is the status row all that `w`, a group over the whole middle, shows?
bool shows_row(uint32_t w, const Box& g, int* left)
{
    int seen = 0;
    bool row = false;
    for (const uint32_t c : Held{w, left}) {
        if (!shown(c)) continue;
        const Box b = box(c, g.w, g.h);
        seen++;
        row |= b.w >= 150.0f && b.w <= 1400.0f && near(b.y, 0.0f) && near(b.h, 80.0f) && near(b.x + b.w, 1880.0f, 6.0f);
    }
    return row && seen == 1;
}

// The status row at the top right of the menus (levels, credits, car, clock), to the right edge: the box it is in (24 further left in
// Seasonal Events).
void status_row()
{
    int left = 400;
    for (const uint32_t w : Held{s_page, &left}) {
        if (!shown(w) || !holds(w)) continue;
        const Box b = box(w);
        if (!near(b.w, kWide, 8.0f) || !(near(b.x, 0.0f, was_shifted(w) ? 1000.0f : 4.0f) || near(b.x, -24.0f)) || !shows_row(w, b, &left)) continue;
        shift(w, s_beyond);
        SAY(0, "status row: to the right edge\n");
    }
}

// [song] The card is on (GT5_SONG_CARD): only then the pages are looked through for the places it stands beside.
bool song_card() { return gt5_setting_is("GT5_SONG_CARD", "1") || gt5_setting_is("GT5_SONG_CARD", "stay"); }

// [song] Where the status row begins, for the song's tab beside it (gt5_menu_ui.cpp). In every menu that has the row it is the
// group HBox, 80 high, ending 40 from the right, in a box of the page as wide as the middle. Reads only.
std::atomic<float> s_row_left{0.0f}, s_row_seen{0.0f}, s_load_black{0.0f};               // from the middle of the canvas; how solid it is
std::atomic<int64_t> s_row_ms{0}, s_load_ms{0};
std::atomic<bool> s_row_gone{false};   // the pages were all drawn again without it
extern bool s_log;
uint32_t s_row_page;
std::chrono::steady_clock::time_point s_row_at;

// What lies over the row: something as big as the whole middle that the row's page draws after it, or another page after that
// page (the black a menu goes out with, a message's dark ground, a picture). How solid it is; the row shows through the rest.
// Kept until the row is drawn again, then it counts anew: at once when it gets darker, with the next picture when it gets lighter.
std::atomic<float> s_over{0.0f};
float s_over_now;
uint32_t s_since[16];                                               // the pages drawn since the row was
int s_n_since;

// w, in a group at y and gw x gh (many boxes are parts of their group's: the home button's picture is "1 x 1"), o solid.
float big_over(uint32_t w, float o, int* left, int depth = 0, float y = 0.0f, float gw = kWide, float gh = kHigh)
{
    if (!shown(w)) return 0.0f;
    o *= rdf(w + s_f.opacity);
    if (!(o > 0.004f)) return 0.0f;
    const Box b = box(w, gw, gh);
    y += b.y;
    if (!(b.w >= 1700.0f && b.h >= 700.0f && y <= 12.0f && y + b.h >= 80.0f)) return 0.0f;   // it, or the group, must be over the row
    const Kind k = kind(w);
    if (k == K_COLOR || k == K_IMAGE || k == K_BLUR) return fminf(o, 1.0f);
    float most = 0.0f;
    if (depth < 2 && holds(w)) for (const uint32_t c : Held{w, left}) most = fmaxf(most, big_over(c, o, left, depth + 1, y, b.w, b.h));
    return most;
}
void over_is(float o)
{
    if (o <= s_over_now) return;
    s_over_now = o;
    if (o > s_over.load(std::memory_order_relaxed)) s_over.store(o, std::memory_order_relaxed);
}

void note_over()
{
    if (!s_row_page || s_page == s_row_page) return;
    if (std::chrono::steady_clock::now() - s_row_at <= std::chrono::milliseconds(3)) {
        const float o = rdf(s_page + s_f.opacity);
        int left = 300;
        float most = 0.0f;
        for (const uint32_t w : Held{s_page, &left}) most = fmaxf(most, big_over(w, o, &left));
        over_is(most);
    }
}
// Called for every page. One that comes a second time since the row was drawn: a whole picture went by without the row.
void note_since()
{
    for (int i = 0; i < s_n_since; i++) {
        if (s_since[i] != s_page) continue;                         // (a page may be drawn twice in one picture: not that)
        if (std::chrono::steady_clock::now() - s_row_at > std::chrono::milliseconds(20)) s_row_gone.store(true, std::memory_order_relaxed);
        return;
    }
    if (s_n_since < 16) s_since[s_n_since++] = s_page;
}

// [song] The race display's gauges at the bottom (tyres, fuel, speed: boxes 152 x 108 at 944) are in one group, which the game
// fades: a pause, the end of a race. How solid it is, for the song's card above them. True: this page is the race display's.
std::atomic<float> s_gauges{0.0f};
std::atomic<int64_t> s_gauges_ms{0};
bool note_gauges()
{
    int left = 3;
    bool race = false;
    for (const uint32_t w : Held{s_page, &left}) race |= kind(w) == K_RACE;
    if (!race) return false;
    left = 400;
    for (const uint32_t w : Held{s_page, &left}) {
        if (kind(w) != K_GROUP || !holds(w)) continue;
        const Box g = box(w);
        if (!near(g.w, kWide, 4.0f) || !near(g.h, kHigh, 4.0f)) continue;
        for (const uint32_t c : Held{w, &left}) {
            const Box b = box(c, g.w, g.h);
            if (!near(b.w, 152.0f) || !near(b.h, 108.0f) || !near(b.y, 944.0f)) continue;
            const float solid = shown(w) ? rdf(s_page + s_f.opacity) * rdf(w + s_f.opacity) : 0.0f;
            s_gauges.store(solid > 0.0f ? fminf(solid, 1.0f) : 0.0f, std::memory_order_relaxed);
            s_gauges_ms.store(now_ms(), std::memory_order_release);
            return true;
        }
    }
    return true;
}

// [song] A replay's data at the left (the car, its tyres and forces: a group 444 x 278 at 120, two groups down), which slides out
// at that side when the player hides the display. Where it is, and how solid. True: this page is the replay's.
std::atomic<float> s_replay_x{0.0f}, s_replay_solid{0.0f};
std::atomic<int64_t> s_replay_ms{0};
bool note_replay()
{
    const auto full = [](uint32_t w, Box* b) {
        *b = box(w);
        return kind(w) == K_GROUP && holds(w) && near(b->x, 0.0f) && near(b->y, 0.0f) && near(b->w, kWide, 4.0f) && near(b->h, kHigh, 4.0f);
    };
    int left = 80;
    Box a, b;
    for (const uint32_t w : Held{s_page, &left}) {
        if (!shown(w) || !full(w, &a)) continue;
        for (const uint32_t g : Held{w, &left}) {
            if (!shown(g) || !full(g, &b)) continue;
            bool race = false;
            for (const uint32_t c : Held{g, &left}) {
                race |= kind(c) == K_RACE;
                if (!race || kind(c) != K_GROUP) continue;
                const Box p = box(c, b.w, b.h);
                if (!near(p.w, 444.0f) || !near(p.h, 278.0f) || !near(p.y, 120.0f)) continue;
                const float o = shown(c) ? rdf(s_page + s_f.opacity) * rdf(w + s_f.opacity) * rdf(g + s_f.opacity) * rdf(c + s_f.opacity) : 0.0f;
                const float x = p.x + rdf(c + s_p.shift);
                if (!(fabsf(x) < 4000.0f)) return true;
                s_replay_x.store(x, std::memory_order_relaxed);
                s_replay_solid.store(o > 0.0f ? fminf(o, 1.0f) : 0.0f, std::memory_order_relaxed);
                s_replay_ms.store(now_ms(), std::memory_order_release);
                return true;
            }
        }
    }
    return false;
}

// The game's short loading picture between two menus: a page with little but its sign, 256 x 160 in the middle, on a black
// ground. black: how solid that is.
bool loading_page(float* black)
{
    int left = 12, seen = 0;
    bool sign = false;
    *black = 0.0f;
    for (const uint32_t w : Held{s_page, &left}) {
        if (++seen > 8) return false;
        if (!shown(w)) continue;
        sign |= kind(w) == K_GROUP && is(box(w), 832.0f, 460.0f, 256.0f, 160.0f);
        if (kind(w) == K_COLOR && whole(box(w))) *black = fmaxf(*black, rdf(s_page + s_f.opacity) * rdf(w + s_f.opacity));
    }
    return sign;
}

void note_row()
{
    note_since();
    float black;
    if (loading_page(&black)) {
        s_load_black.store(black >= 0.0f && black < 1.0f ? black : 1.0f, std::memory_order_relaxed);
        s_load_ms.store(now_ms(), std::memory_order_relaxed);
        return;
    }
    int left = 300;
    bool found = false;
    for (const uint32_t w : Held{s_page, &left}) {
        if (found) {
            over_is(big_over(w, rdf(s_page + s_f.opacity), &left));
            continue;
        }
        if (!shown(w) || !holds(w) || kind(w) != K_SBOX) continue;
        const Box g = box(w);
        if (!near(g.y, 0.0f) || !near(g.w, kWide, 8.0f) || !(g.h >= 78.0f)) continue;   // (1080 high, 280 in the dealerships)
        for (const uint32_t c : Held{w, &left}) {
            if (!shown(c) || kind(c) != K_HBOX) continue;
            const Box b = box(c, g.w, g.h);
            if (!(b.w >= 150.0f && b.w <= 1400.0f) || !near(b.y, 0.0f) || !near(b.h, 80.0f, 4.0f) || !near(b.x + b.w, 1880.0f, 6.0f)) continue;
            const float solid = rdf(s_page + s_f.opacity) * rdf(w + s_f.opacity) * rdf(c + s_f.opacity);
            const float at = g.x + rdf(w + s_p.shift) + b.x + rdf(c + s_p.shift) - kWide * 0.5f;
            if (!(solid >= 0.0f && solid <= 1.01f) || !(fabsf(at) < 4000.0f)) continue;
            // two menus over each other while one goes and one comes: the more solid row counts
            const bool other = s_page != s_row_page;
            if (other && solid < 0.02f) continue;
            if (other && solid < s_row_seen.load(std::memory_order_relaxed) && std::chrono::steady_clock::now() - s_row_at <= std::chrono::milliseconds(3)) continue;
            s_over.store(s_over_now, std::memory_order_relaxed);
            s_over_now = 0.0f;
            s_n_since = 0;
            s_row_gone.store(false, std::memory_order_relaxed);
            s_row_left.store(at, std::memory_order_relaxed);
            s_row_seen.store(solid, std::memory_order_relaxed);
            s_row_ms.store(now_ms(), std::memory_order_release);
            s_row_page = s_page;
            s_row_at = std::chrono::steady_clock::now();
            found = true;
            break;
        }
    }
    if (!found) note_over();
    if (s_log) {
        static float was[4];
        const float is[4] = {found ? s_row_seen.load(std::memory_order_relaxed) : -1.0f, s_over_now, rdf(s_page + s_f.opacity), (float)(s_page & 0xFFFFFu)};
        if (memcmp(was, is, sizeof was)) fprintf(stderr, "[song] %lld page %08X (%.2f): row %.2f, over it %.2f\n", (long long)now_ms(), s_page, is[2], is[0], is[1]);
        memcpy(was, is, sizeof was);
    }
}

std::atomic<int64_t> s_wide_until{0};                               // till when the scripts are told the whole width
std::atomic<float> s_wide_by{0.0f};
Lifted s_viewport;                                                  // the game's getViewport, nullptr = not found

// A button's label may stand out at the edge as the button does.
void labels_wide()
{
    s_d->labels = true;
    s_wide_by.store(s_beyond, std::memory_order_relaxed);
    s_wide_until.store(now_ms() + 250, std::memory_order_relaxed);
}

// GT Life ("my home"): two columns on the left, 96 and 280 wide and as high as the picture.
bool home_sides()
{
    uint32_t found[2] = {0, 0};
    int left = 400;
    for (const uint32_t w : Held{s_page, &left}) {
        if (!shown(w) || !holds(w)) continue;
        const Box b = box(w);
        if (!near(b.h, kHigh, 4.0f)) continue;
        const float slack = was_shifted(w) ? 500.0f : 2.0f;         // (should the game slide them away)
        if (near(b.w, 96.0f) && near(b.x, 0.0f, slack)) found[0] = w;
        else if (near(b.w, 280.0f) && near(b.x, 96.0f, slack)) found[1] = w;
    }
    if (!found[0] || !found[1] || !s_viewport || !s_keys) return false;
    for (const uint32_t w : found) shift(w, -s_beyond - 1.0f);
    labels_wide();
    SAY(1, "GT Life: columns to the left edge\n");
    return true;
}

// GT Life's buttons ("Select", "Back"): a box 90 high at the bottom, in the middle of what the columns leave free. With
// those out at the edge it goes to the middle of the picture. Each of the three panes (GT Life, Profile, Community) has its
// own; a pane slides in and out, and its box with it. 1.00's Profile stands 100 further left.
void buttons_middle()
{
    int left = 600;
    for (const uint32_t pane : Held{s_page, &left}) {
        const Box pb = box(pane);
        if (!shown(pane) || !holds(pane) || !near(pb.w, kWide, 4.0f) || !(pb.h >= 1070.0f)) continue;
        for (const uint32_t row : Held{pane, &left}) {
            const Box rb = box(row, pb.w, pb.h);
            if (!shown(row) || !holds(row) || kind(row) != K_HBOX || !near(rb.h, kHigh, 4.0f) || !(rb.x >= 200.0f) || !(rb.w >= 1000.0f)) continue;
            const uint32_t b = first_in(row);
            if (!b || !holds(b)) continue;
            const Box bb = box(b, rb.w, rb.h);
            const float d = roundf(kWide * 0.5f - (fmaxf(fminf(pb.x, 100.0f), -100.0f) + rb.x + bb.x + bb.w * 0.5f));
            if (near(bb.y, 990.0f) && near(bb.h, 90.0f) && fabsf(d) <= 500.0f) shift(b, d);
        }
    }
}

// GT Auto: a picture in the top left corner and one in the bottom right, on the page itself.
void corners_out()
{
    uint32_t at[2] = {0, 0};
    float wide[2] = {0.0f, 0.0f};
    int left = 400;
    for (const uint32_t w : Held{s_page, &left}) {
        if (!shown(w) || kind(w) != K_IMAGE) continue;
        const Box b = box(w);
        if (!(b.w >= 400.0f && b.w <= 900.0f && b.h >= 250.0f && b.h <= 800.0f)) continue;
        const int k = near(b.x, 0.0f) && b.y >= 0.0f && b.y <= 130.0f                                  ? 0
                    : near(b.x + b.w, kWide) && b.y + b.h >= 880.0f && b.y + b.h <= 1082.0f ? 1 : -1;
        if (k < 0) continue;
        at[k] = w;
        wide[k] = b.w;
    }
    if (!at[0] || !at[1]) return;
    for (int k = 0; k < 2; k++) side_out(at[k], k, wide[k]);
    SAY(2, "corner pictures: out to the edges\n");
}

// The choice of a course (Practice): a row of tabs as wide as the middle, with a picture before the first tab and one after
// the last that end at its edges. True: such a row is in `group`, and the page's whole picture is to be widened.
bool tabs_out(uint32_t group, float gw, float gh, int depth, int* left)
{
    uint32_t end[2] = {0, 0};
    float wide[2] = {0.0f, 0.0f};
    int between = 0;
    bool any = false;
    for (const uint32_t w : Held{group, left}) {
        if (!shown(w)) continue;
        const Box b = box(w, gw, gh);
        if (holds(w)) {
            if (gh <= 100.0f) between++;
            else if (depth < 3 && near(b.x, 0.0f) && near(b.w, kWide, 4.0f)) any |= tabs_out(w, b.w, b.h, depth + 1, left);
        } else if (gh >= 30.0f && gh <= 100.0f && b.w >= 100.0f && b.w <= 600.0f && kind(w) == K_IMAGE) {
            const int k = near(b.x, 0.0f) ? 0 : near(b.x + b.w, kWide) ? 1 : -1;
            if (k < 0) continue;
            end[k] = w;
            wide[k] = b.w;
        }
    }
    if (!end[0] || !end[1] || between < 2) return any;
    for (int k = 0; k < 2; k++) side_out(end[k], k, wide[k]);
    SAY(3, "a row of tabs: its ends out to the edges\n");
    return true;
}

// The choice of a series (A-Spec): a photo over the whole middle, then a group over it with the red panels: large ones, and
// a title bar 200 high that waits wholly beside the middle, on the left, until an event is chosen (back from a race: on the
// right). The photo is enlarged both ways,
// so the people in it keep their shape (some of the floor goes out at the bottom); the bar waits further out, and is back on
// the game's way when it has come in a good part. The events' own picture (2120 wide, in the first of the large panels,
// 2040 from its left end; it comes to rest at -198) is enlarged both ways as far as it takes to reach both edges, and the
// series' rows, which the game slides out to the left, go on as the bar comes in. True: this is such a page.
bool series_page()
{
    uint32_t photo = 0, bar = 0, events = 0, rows = 0;
    int left = 200;
    float bar_x = 0.0f;
    for (const uint32_t w : Held{s_page, &left}) {
        if (!shown(w) || !whole(box(w))) continue;
        if (!photo) {
            if (kind(w) == K_IMAGE) photo = w;
            continue;
        }
        if (!holds(w)) continue;
        if (bar) {                                                  // the rows: the group after the panels, with a box wider than the middle
            const uint32_t c = first_in(w);
            if (!c || kind(c) != K_VBOX || !(box(c).w > 2000.0f)) continue;
            rows = w;
            break;
        }
        if (kind(w) != K_HBOX) continue;
        int large = 0;
        for (const uint32_t c : Held{w, &left}) {
            if (!holds(c) || kind(c) != K_GROUP) continue;
            const Box b = box(c);
            if (!near(b.w, kWide, 4.0f)) continue;
            if (near(b.h, kHigh, 4.0f)) {
                large++;
                const uint32_t f = first_in(c);
                if (events || !f || kind(f) != K_IMAGE) continue;
                const Box e = box(f);
                if (near(e.x, 2040.0f, 4.0f) && near(e.w, 2120.0f, 4.0f) && near(e.h, kHigh, 4.0f)) events = f;
            } else if (near(b.h, 200.0f)) {
                bar = c;
                bar_x = b.x;
            }
        }
        if (large < 2) bar = 0;
    }
    if (!photo || !bar) return false;
    larger(photo, s_bars, 0.5f, 0.1f);
    const float out = fminf(1.0f, fmaxf(0.0f, (-bar_x - 1300.0f) / 620.0f));   // 1: waiting, 0: in
    const float right = fminf(1.0f, fmaxf(0.0f, (bar_x - 1300.0f) / 620.0f));  // 1: waiting on the right
    shift(bar, 2.0f * (s_beyond + 4.0f) * (right - out));           // (twice: a strip in it is itself widened)
    if (rows) shift(rows, -(s_beyond + 4.0f) * (1.0f - out));
    if (events) {
        const float l = fmaxf(0.0f, s_beyond + 2.0f - 198.0f), r = s_beyond + 2.0f;
        larger(events, 1.0f + (l + r) / 2120.0f, l / (l + r), 0.5f);
    }
    SAY(4, "choice of a series: photo enlarged, title bar waits further out\n");
    return true;
}

// The special events: a backdrop made of two halves, and over it the chosen event's photo, over the whole middle; it fades in and
// out. It is enlarged both ways, like the series' photo (the heads are near its top).
void special_event()
{
    const uint32_t back = first_in(s_page), photo = back ? rd32(back + kNext) : 0;
    if (!back || kind(back) != K_GROUP || !holds(back) || !whole(box(back))) return;
    if (!wid_ok(photo) || rd32(photo + kParent) != s_page || kind(photo) != K_IMAGE || !whole(box(photo)) || !shown(photo)) return;
    int left = 8, halves = 0;
    for (const uint32_t c : Held{back, &left}) halves += kind(c) == K_IMAGE && (is(box(c), 0.0f, 0.0f, 960.0f, kHigh) || is(box(c), 960.0f, 0.0f, 960.0f, kHigh)) ? 1 : 9;
    if (halves != 2) return;
    larger(photo, s_bars, 0.5f, 0.1f);
    SAY(28, "a special event: the photo out to the edges\n");
}

// An event's page (Sunday Cup): behind the races along the bottom lies a dark layer, not quite as wide as the middle, under
// a picture strip as high as it (a pattern, which goes out to the edges): the layer goes with it.
void event_shade()
{
    int left = 300;
    for (const uint32_t g : Held{s_page, &left}) {
        const Box gb = box(g);
        if (!shown(g) || !holds(g) || !near(gb.w, kWide, 4.0f)) continue;
        for (const uint32_t b : Held{g, &left}) {
            const Box bb = box(b, gb.w, gb.h);
            if (!near(bb.w, kWide, 4.0f) || !near(bb.h, 336.0f, 4.0f)) continue;
            const uint32_t dark = first_in(b), over = dark ? rd32(dark + kNext) : 0;
            if (!wid_ok(over) || rd32(over + kParent) != b || !shown(dark) || kind(dark) != K_COLOR || kind(over) != K_IMAGE) continue;
            const Box d = box(dark, bb.w, bb.h), q = box(over, bb.w, bb.h);
            if (!(d.w >= 1800.0f) || !(d.w <= 1922.0f) || !near(q.w, kWide, 4.0f) || !near(d.y, q.y) || !near(d.h, q.h) || !(d.h <= 400.0f)) continue;
            to_edges(dark, {gb.x + bb.x + d.x, d.y, d.w, d.h});
            SAY(5, "an event's page: dark layer under the races out to the edges\n");
        }
    }
}

// Before a race: the course's map (768 x 432) and the texts about course and race on the left, the starting grid on the
// right, over the 3D picture. Arcade Mode's time trial and drift trial have the same with other groups: the map 8 higher, the
// texts 768 wide, and the rankings (880 wide) in the grid's place.
void before_race()
{
    uint32_t map = 0, texts = 0, grid = 0;
    bool trial = false;
    int left = 200;
    for (const uint32_t w : Held{s_page, &left}) {
        if (!shown(w) || !holds(w)) continue;
        const Box b = box(w);
        const Kind k = kind(w);
        if (k == K_HBOX && near(b.x, 100.0f) && near(b.y, 0.0f) && b.w >= 700.0f && b.w <= 1300.0f && near(b.h, kHigh, 4.0f)) texts = w;
        if (k != K_GROUP) continue;
        if (is(b, 0.0f, 240.0f, 768.0f, 432.0f)) map = w;
        else if (is(b, 0.0f, 232.0f, 768.0f, 432.0f)) { map = w; trial = true; }
        else if (near(b.x, 1160.0f) && near(b.y, 80.0f) && near(b.w, 720.0f) && b.h >= 400.0f) grid = w;
        else if (trial && near(b.x, 100.0f) && near(b.y, 0.0f) && near(b.w, 768.0f) && near(b.h, kHigh, 4.0f)) texts = w;
        else if (trial && near(b.x, 1000.0f) && near(b.y, 80.0f) && near(b.w, 880.0f) && b.h >= 400.0f) grid = w;
    }
    if (!map || !texts) return;
    shift(map, -s_beyond);
    shift(texts, -s_beyond);
    if (grid) shift(grid, s_beyond);
    SAY(trial ? 6 : 7, "before a %s: course and texts to the left edge%s\n", trial ? "trial" : "race", grid ? ", the list to the right one" : "");
}

// A replay: on the left the tyres' and the map's panels (444 wide), on the right the drivers' (444 wide too), along the top a
// row 120 high with position, lap and times, along the bottom one with buttons. What isn't in the middle goes out, on its own
// x (see the top): the list of drivers is drawn from stored pictures, and the map is cut to its box. The buttons at the
// bottom stay, and so do the ones under the map until it is hidden: the pointer doesn't leave the 16:9 middle here.
float own_x(uint32_t w, float gw) { return game(w, X) * (in_parts(w) ? gw : 1.0f); }

bool replay_page()
{
    uint32_t piece[24], buttons = 0;
    float dir[24], in[24];
    int n = 0, panels[2] = {0, 0}, left = 400;
    bool display = false;
    const auto add = [&](uint32_t w, float d, float gw = kWide) {
        if (n >= 24) return;
        piece[n] = w;
        in[n] = gw;
        dir[n++] = d;
    };
    for (const uint32_t w : Held{s_page, &left}) {
        if (!holds(w) || kind(w) != K_GROUP) continue;
        const Box b = box(w);
        if (!near(b.w, kWide, 4.0f)) continue;
        if (near(b.h, kHigh, 4.0f)) {
            const uint32_t g = first_in(w);                         // the panels: one group further in
            if (!g) continue;
            for (const uint32_t c : Held{g, &left}) {
                display |= kind(c) == K_RACE;
                const Box k = box(c);
                if (!holds(c) || !near(k.w, 444.0f, 4.0f)) continue;
                const float x = own_x(c, kWide);
                const int side = x + k.w * 0.5f > kWide * 0.5f ? 1 : 0;
                panels[side]++;
                if (side || !near(k.h, 484.0f, 4.0f)) {
                    add(c, side ? 1.0f : -1.0f);
                    continue;
                }
                for (const uint32_t e : Held{c, &left})             // the map: all but its buttons
                    // these only as far as the panel has gone (20: in its place, -480: hidden, still in a wide picture)
                    add(e, box(e, k.w, k.h).y >= 440.0f ? -fminf(1.0f, fmaxf(0.0f, (20.0f - x) / 400.0f)) : -1.0f, k.w);
            }
        } else if (near(b.h, 120.0f, 4.0f)) {
            for (const uint32_t c : Held{w, &left}) {
                const Box k = box(c, kWide, b.h);
                const float x = own_x(c, kWide);
                if (!holds(c) || !(k.w >= 40.0f) || !(k.w <= 500.0f)) continue;
                if (b.y >= 500.0f) {                                // the buttons stay
                    if (near(k.w, 384.0f) && x <= 300.0f) buttons = c;
                } else if (x <= 300.0f) add(c, -1.0f);
                else if (x + k.w >= 1600.0f && x >= 1200.0f && x < 1900.0f) add(c, 1.0f);
            }
        }
    }
    if (!display || !buttons || !panels[0] || !panels[1]) return false;
    for (int i = 0; i < n; i++)
        if (Kept* k = ask(piece[i], X)) k->next += dir[i] * s_beyond / (in_parts(piece[i]) ? in[i] : 1.0f);
    SAY(8, "a replay: %d pieces out to the edges, the buttons stay\n", n);
    return true;
}

// The licence tests: a book over the whole picture. A colour bar (121 wide, a black one 60 wide beside it) behind the photo
// on the left, and the shade behind the tests along the bottom (2457 wide), start at the middle's left end. The row of tests
// is as wide as the picture by itself; the tabs to turn it over (128 wide, the ends of a scroll bar over the row) are at the
// middle's ends. The game slides a tab out by its shift when there is nothing more on that side.
void license_page()
{
    const auto over = [](uint32_t w, float y, float h) { const Box b = box(w); return holds(w) && shown(w) && near(b.x, 0.0f) && near(b.w, kWide, 4.0f) && near(b.y, y) && near(b.h, h, 4.0f); };
    int left = 200;
    for (const uint32_t a : Held{s_page, &left}) {
        const uint32_t b = over(a, 0.0f, kHigh) ? first_in(a) : 0, c = b && over(b, 0.0f, kHigh) ? first_in(b) : 0;
        if (!c || !over(c, 0.0f, kHigh)) continue;
        uint32_t bar = 0, black = 0;
        for (const uint32_t w : Held{c, &left}) {
            const Box q = box(w);
            if (kind(w) != K_COLOR || !near(q.y, 108.0f) || !near(q.h, 531.0f)) continue;
            if (near(q.x, 0.0f, 1.0f) && near(q.w, 121.0f)) bar = w;
            else if (near(q.x, 121.0f, 1.0f) && near(q.w, 60.0f)) black = w;
        }
        if (!bar || !black) continue;
        side_out(bar, 0, box(bar).w);
        SAY(9, "licence tests: colour bar and shade to the edges\n");
        for (const uint32_t t : Held{a, &left}) {
            const uint32_t shade = over(t, 715.0f, 365.0f) ? first_in(t) : 0;
            if (!shade || kind(shade) != K_COLOR) continue;
            const Box q = box(shade, kWide, 365.0f);
            if (!near(q.x, 0.0f) || !(q.w >= 1900.0f)) continue;
            to_edges(shade, q);
            for (const uint32_t over_row : Held{t, &left}) {
                const Box r = box(over_row, kWide, 365.0f);
                if (kind(over_row) != K_SCROLL || !holds(over_row) || !near(r.x, 0.0f) || !near(r.w, kWide, 4.0f) || !(r.h <= 100.0f)) continue;
                for (const uint32_t e : Held{over_row, &left}) {
                    const float x0 = own_x(e, r.w), wide = box(e, r.w, r.h).w;
                    const int k = near(x0, 0.0f) ? 0 : near(x0 + wide, r.w) ? 1 : -1;
                    if (k < 0 || !holds(e) || !(wide <= 200.0f)) continue;
                    // By the shift, on top of the game's own (it hides a tab with 200): the bar writes their x while it is drawn.
                    shift_buttons(e, k ? s_beyond + 2.0f : -s_beyond - 2.0f);
                }
                uncut(over_row);
            }
        }
    }
}

// The manual: a grey picture behind the whole page, and over it a light colour from the narrow column (home_sides) to the middle's
// right end; the news have it from the second column on. Both go on to the edges; the colour starts at the column's new place. On
// 1.00 its pages lie over GT Life, a page to read has no such colour: there the picture is known by the two over it, a colour over all
// and a faint picture 924 high. True: this is that page.
bool manual_page()
{
    if (!s_viewport) return false;
    bool found = false;
    int left = 200;
    for (const uint32_t g : Held{s_page, &left}) {
        if (!shown(g) || kind(g) != K_SBOX || !whole(box(g))) continue;
        const uint32_t c = first_in(g);
        if (!c) continue;
        const Box b = box(c);
        if (kind(c) == K_COLOR && (is(b, 96.0f, 0.0f, 1824.0f, kHigh) || is(b, 376.0f, 0.0f, 1544.0f, kHigh)) && plain(c)) {
            if (s_keys) wider(c, 1.0f + 2.0f * (s_beyond + 2.0f) / b.w);
            else side_out(c, 1, b.w);                               // the column stays, and the colour's start beside it
            found = true;
        } else if (kind(c) == K_IMAGE && whole(b)) {
            const uint32_t grid = rd32(c + kNext), faint = wid_ok(grid) && rd32(grid + kParent) == g ? rd32(grid + kNext) : 0;
            if (!wid_ok(faint) || rd32(faint + kParent) != g || kind(grid) != K_COLOR || !whole(box(grid)) || kind(faint) != K_IMAGE || !is(box(faint), 0.0f, 0.0f, kWide, 924.0f)) continue;
            if (plain(faint)) wider(faint, s_bars);
            found = true;
        }
    }
    if (found) SAY(26, "the manual: its grey out to the edges\n");
    return found;
}

// A car's settings: a sheet with its figures on the right (598 x 444), with the edges of the sheets underneath along its foot. These
// go on for up to 71 past the middle's end, where the page cuts them off: here they end with the sheet.
void sheet_ends()
{
    const uint32_t g = first_in(s_page);
    if (!g || kind(g) != K_SBOX || !whole(box(g))) return;
    const auto end = [](uint32_t w) {
        if (!in_parts(w)) return;
        const float x = game(w, X), wide = game(w, WIDTH);
        if (x >= 0.0f && x < 0.1f && x + wide > 1.001f && wide < 1.2f) want(w, WIDTH, 1.0f - x);
    };
    int left = 150;
    for (const uint32_t c : Held{g, &left}) {
        const Box b = box(c);
        if (kind(c) != K_GROUP || !near(b.w, 598.0f) || !near(b.h, 444.0f) || !(b.x > 1200.0f)) continue;
        for (const uint32_t e : Held{c, &left}) {
            if (!holds(e)) end(e);
            else if (near(box(e, b.w, b.h).w, b.w)) for (const uint32_t f : Held{e, &left}) end(f);
        }
        SAY(25, "a car's settings: the sheets on the right end with the page\n");
    }
}

// The same page of a car's settings as a whole: three boxes over each other, as wide as the middle. One is the ground: a texture over
// all of it, on that a plate 420 wide on the left and one 640 wide on the right, each with colours, lines and a shade of its own beside
// it. One is the head: the car's logo, name and colour. One has the kinds of parts (400 x 954) on the left, the list of parts, and the
// figures and buttons (640 x 980) on the right. The left plate goes to the left edge with its buttons, the upright title and what is in
// the head; the right one with all that lies on it to the right edge. The list of parts stays. What the plates leave free is the
// ground's texture, which is seen there first; it gets wider only where the picture is so wide that it would end.
void settings_page()
{
    uint32_t ground = 0, head = 0, body = 0, title = 0, kinds = 0, figures = 0, texture = 0;
    int left = 200;
    for (const uint32_t w : Held{s_page, &left}) {
        const Kind k = kind(w);
        const Box b = box(w);
        if (k == K_TEXT && is(b, 20.0f, 633.0f, 486.0f, 48.0f)) title = w;
        if (!holds(w)) continue;
        if (k == K_SBOX && !ground && whole(b)) {
            bool l = false, r = false;
            for (const uint32_t c : Held{w, &left}) {
                const Box q = box(c);
                if (kind(c) == K_IMAGE && !texture && whole(q)) texture = c;
                if (kind(c) != K_SBOX || !near(q.h, kHigh)) continue;
                l |= near(q.w, 420.0f);
                r |= near(q.w, 640.0f);
            }
            if (l && r) ground = w;
        } else if (k == K_HBOX && !head && whole(b)) {
            head = w;
        } else if (k == K_HBOX && is(b, 0.0f, 100.0f, kWide, 980.0f)) {
            body = w;
            for (const uint32_t c : Held{w, &left}) {
                const Box q = box(c, b.w, b.h);
                if (kind(c) != K_SBOX) continue;
                if (near(q.w, 400.0f) && near(q.h, 954.0f)) kinds = c;
                if (near(q.w, 640.0f) && near(q.h, 980.0f)) figures = c;
            }
        }
    }
    if (!ground || !head || !kinds || !figures || !s_keys) return;  // (both sides have buttons)
    const float d = s_beyond + 1.0f;                                // (beyond() is rounded down: no gap at the edge)
    for (const uint32_t c : Held{ground, &left}) {
        const Box b = box(c);
        if (b.w >= 1000.0f) continue;
        if (b.x + b.w <= 470.0f) shift(c, -d);
        else if (b.x >= 1230.0f) shift(c, d);
    }
    if (texture && plain(texture) && 420.0f - d < 0.0f) wider(texture, s_bars);
    for (const uint32_t c : Held{head, &left}) if (box(c).w < 1000.0f) shift(c, -d);
    shift(kinds, -d);
    shift(figures, d);
    if (title) shift(title, -d);
    if (s_viewport) labels_wide();
    uncut(ground);
    uncut(body);
    SAY(33, "a car's settings: the kinds of parts and the car's name to the left edge, its figures to the right one\n");
}

// Arcade Mode's custom events (the Master Mod's My Game): a list of large cards, one in the middle and its neighbours beside it, over
// a row of small ones as wide as the middle. The neighbours and the row's ends are cut off at the middle's ends, by the page and by
// the row's box: neither cuts now. Nothing is moved.
void custom_events()
{
    int left = 60, looks = 0;
    uint32_t row = 0;
    for (const uint32_t w : Held{s_page, &left}) {
        const Box b = box(w);
        if (kind(w) == K_IMAGE) looks += is(b, 420.0f, 36.0f, 1240.0f, 264.0f) || is(b, 160.0f, 729.0f, 1600.0f, 300.0f);
        else if (holds(w) && is(b, 0.0f, 774.0f, kWide, 306.0f)) row = first_in(w);
    }
    if (looks != 2 || !row || !shown(row) || !is(box(row, kWide, 306.0f), 0.0f, 6.0f, kWide, 192.0f)) return;
    uncut(s_page);
    uncut(row);
    SAY(31, "custom events: the cards whole\n");
}

// Seasonal Events: a backdrop over the whole middle, over it the list of events (a box of cards 864 high as wide as the middle, a scroll
// bar with a tab at each end over it, the title in the top left corner), and the page of the chosen event, which has the title again. The
// backdrop is widened, titles and tabs go out to the edges, and the cards are cut no more at the middle's ends. On an event's page its
// name, picture and prizes go to the left edge under the title, and the dark panel (1040 wide, it ends 40 before the middle does) with all
// that is on it to the right one; the races along the bottom stay. True: this is that page.
void tabs_to_edges(uint32_t bar)                                    // (as the licence tests' tabs)
{
    int left = 20;
    for (const uint32_t e : Held{bar, &left}) {
        const float x0 = own_x(e, kWide), wide = box(e, kWide, 88.0f).w;
        const int k = near(x0, 0.0f) ? 0 : near(x0 + wide, kWide) ? 1 : -1;
        if (k >= 0 && holds(e) && wide <= 200.0f) shift_buttons(e, k ? s_beyond + 2.0f : -s_beyond - 2.0f);
    }
    uncut(bar);
}
void seasonal_event(uint32_t page_of_it)
{
    uint32_t sides = 0, bar = 0;
    int left = 200;
    for (const uint32_t c : Held{page_of_it, &left}) {
        const Box q = box(c);
        if (kind(c) == K_GROUP && whole(q)) {
            const uint32_t f = first_in(c);
            if (f && kind(f) == K_COLOR && is(box(f), 840.0f, 0.0f, 1040.0f, kHigh)) sides = c;
        } else if (kind(c) == K_SBOX && is(q, 0.0f, 715.0f, kWide, 380.0f)) {
            for (const uint32_t e : Held{c, &left}) if (kind(e) == K_SCROLL && holds(e) && near(box(e, q.w, q.h).w, kWide) && near(box(e, q.w, q.h).h, 88.0f)) bar = e;
        }
    }
    if (bar) tabs_to_edges(bar);
    if (!sides) return;
    for (const uint32_t c : Held{page_of_it, &left}) {
        const Box q = box(c);
        if ((kind(c) == K_IMAGE && is(q, 100.0f, 220.0f, 384.0f, 216.0f)) || (kind(c) == K_TEXT && near(q.x, 60.0f) && near(q.w, 768.0f) && q.y < 200.0f)) shift(c, -s_beyond);
    }
    for (const uint32_t c : Held{sides, &left}) {
        const Box q = box(c);
        if (q.x < 830.0f) shift(c, -s_beyond);
        else if (s_keys) shift(c, s_beyond);                        // (there are buttons on it)
    }
    if (s_viewport && s_keys) labels_wide();
}
bool seasonal_page()
{
    uint32_t back = 0, cards = 0, bar = 0, event = 0, title[2] = {0, 0};
    int left = 200, titles = 0;
    for (const uint32_t w : Held{s_page, &left}) {
        const Box b = box(w);
        if (!whole(b)) continue;
        if (kind(w) == K_IMAGE && !back) back = w;
        if (!back || !holds(w) || titles >= 2) continue;
        const uint32_t before = title[0];
        uint32_t box_here = 0, bar_here = 0, text = 0;
        for (const uint32_t c : Held{w, &left}) {
            const Box q = box(c, b.w, b.h);
            const Kind k = kind(c);
            if (k == K_TEXT && is(q, 40.0f, 15.0f, 640.0f, 112.0f)) text = c;
            else if (k == K_SCROLL && holds(c) && is(q, 0.0f, 496.0f, kWide, 88.0f)) bar_here = c;
            else if (k == K_GROUP && whole(q))
                for (const uint32_t e : Held{c, &left}) if (is(box(e, q.w, q.h), 0.0f, 92.0f, kWide, 864.0f)) box_here = e;
        }
        if (!text || (!before && (!box_here || !bar_here))) continue;
        title[titles++] = text;
        if (!before) {
            cards = box_here;
            bar = bar_here;
        } else {
            event = w;
        }
    }
    if (!cards || !bar) return false;
    for (const uint32_t t : title) if (t) shift(t, -s_beyond);
    tabs_to_edges(bar);
    if (event) seasonal_event(event);
    uncut(cards);
    SAY(32, "Seasonal Events: the backdrop, titles and tabs out to the edges\n");
    return true;
}

// The windows a part is set up in (gears, suspension, power limiter ...), pages of their own over that one: the same metal ground as the
// settings sheet's, from under the head to the bottom, with a tint and then the head's shade (20 high). True: it is there.
bool under_head(uint32_t w, float high)
{
    const Box b = box(w);
    return near(b.x, 0.0f) && near(b.y, 100.0f) && near(b.w, kWide, 4.0f) && near(b.h, high, 4.0f);
}
void metal_wide(uint32_t metal, uint32_t tint)                      // (larger both ways: its holes stay round, its top where it was)
{
    larger(metal, s_bars, 0.5f, 0.0f);
    if (plain(tint)) wider(tint, s_bars);
}
void setup_window()
{
    const uint32_t g = first_in(s_page);
    if (!g || !shown(g) || kind(g) != K_SBOX || !whole(box(g))) return;
    const uint32_t metal = first_in(g), tint = metal ? rd32(metal + kNext) : 0, shade = wid_ok(tint) && rd32(tint + kParent) == g ? rd32(tint + kNext) : 0;
    if (!wid_ok(shade) || rd32(shade + kParent) != g) return;
    if (kind(metal) != K_IMAGE || kind(tint) != K_COLOR || kind(shade) != K_COLOR) return;
    if (!under_head(metal, 980.0f) || !under_head(tint, 980.0f) || !under_head(shade, 20.0f)) return;
    metal_wide(metal, tint);
    uncut(g);
    SAY(30, "a part's settings: the ground out to the edges\n");
}

// The settings sheet, a page of its own over that one: a metal ground from under the head to the bottom, with a tint, and on the
// right a sheet of paper with the parts fitted (648 x 824), which goes on past the middle's end, where it is cut. The paper goes on to
// the right edge, and all that is on it stays.
void settings_sheet()
{
    uint32_t metal = 0, tint = 0, frame = 0, paper = 0;
    int left = 300;
    for (const uint32_t a : Held{s_page, &left}) {
        if (!shown(a) || kind(a) != K_SBOX || !whole(box(a))) continue;
        for (const uint32_t b : Held{a, &left}) {
            if (!shown(b) || !holds(b) || !whole(box(b))) continue;
            for (const uint32_t g : Held{b, &left}) {
                if (!shown(g) || !holds(g) || !whole(box(g))) continue;
                for (const uint32_t c : Held{g, &left}) {
                    if (!under_head(c, 980.0f)) continue;
                    if (kind(c) == K_IMAGE) metal = c;
                    else if (kind(c) == K_COLOR && metal) tint = c;
                    if (!holds(c)) continue;
                    for (const uint32_t f : Held{c, &left}) {
                        const Box q = box(f, kWide, 980.0f);
                        if (kind(f) != K_SBOX || !near(q.x, 1242.0f) || !near(q.w, 678.0f)) continue;
                        const uint32_t d = first_in(f);
                        if (d && near(box(d, q.w, q.h).w, 648.0f) && near(box(d, q.w, q.h).h, 824.0f)) { frame = f; paper = d; }
                    }
                }
            }
        }
    }
    if (!metal || !tint || !paper) return;
    metal_wide(metal, tint);
    const auto on = [](uint32_t w, float gw) {
        const Box b = box(w, gw, 824.0f);
        if (b.x >= -10.0f && b.x < 40.0f && b.w >= 600.0f && b.w < 700.0f) side_out(w, 1, b.w);
    };
    for (const uint32_t e : Held{paper, &left}) {
        if (!holds(e)) on(e, 648.0f);
        else for (const uint32_t f : Held{e, &left}) on(f, 648.0f);
    }
    uncut(frame);
    SAY(29, "a car's settings sheet: its ground and the paper out to the edges\n");
}

// The dealerships: what stands on the left goes to the picture's left edge. The page's title; with one car shown its name
// and colour (a row 72 high) and the times of day (a list 516 wide); in the list of cars the make's logo, the number of cars and the
// chosen one's name. A car's description goes to the right edge. The price stays.
void dealer_page()
{
    uint32_t title = 0, one = 0, times = 0, name[8], list = 0;
    int left = 400, names = 0;
    const auto logo = [](uint32_t c) { return kind(c) == K_IMAGE && is(box(c), 99.0f, 130.0f, 192.0f, 108.0f); };
    for (const uint32_t w : Held{s_page, &left}) {
        const Kind k = kind(w);
        const Box b = box(w);
        if (k == K_TEXT && is(b, 72.0f, 15.0f, 768.0f, 112.0f)) title = w;
        if (!holds(w) || !whole(b)) continue;
        if (k == K_SBOX) {
            for (const uint32_t c : Held{w, &left}) if (logo(c)) list = w;
        } else if (k == K_VBOX) {
            for (const uint32_t c : Held{w, &left}) {
                if (!holds(c)) continue;
                const Box q = box(c);
                if (kind(c) == K_VBOX && is(q, 46.0f, 620.0f, 516.0f, 216.0f)) { one = w; times = c; }
                if (!whole(q)) continue;
                // (the row is there twice, dark for the studio and light for the other times; one is shown)
                for (const uint32_t h : Held{c, &left})
                    for (const uint32_t e : Held{h, &left}) {
                        const Box r = box(e);
                        if (names < 8 && kind(e) == K_HBOX && near(r.x, 90.0f) && near(r.y, 100.0f) && near(r.h, 72.0f)) name[names++] = e;
                    }
            }
        }
    }
    if (!title || !one) return;
    const float d = -s_beyond;
    shift(title, d);
    shift_buttons(times, d);
    for (int i = 0; i < names; i++) shift(name[i], d);
    if (list) for (const uint32_t c : Held{list, &left}) {
        const Box t = box(c);
        if (logo(c)) shift(c, d);
        if (!holds(c)) continue;
        if (kind(c) == K_SBOX && near(t.y, 0.0f) && near(t.w, 844.0f) && near(t.h, kHigh)) shift(c, s_beyond + 2.0f);   // a description, on a shade of its own
        if (!whole(t)) continue;
        for (const uint32_t e : Held{c, &left}) {
            const Box q = box(e);
            if ((kind(e) == K_HBOX && near(q.x, 72.0f) && near(q.y, 750.0f) && near(q.h, 66.0f)) || (kind(e) == K_TEXT && is(q, 100.0f, 732.0f, 1200.0f, 36.0f))) shift(e, d);
        }
    }
    SAY(10, "dealerships: title, car and times of day to the left edge\n");
}

// The Tuning Shop: a dark photo over the whole middle, coloured tabs (134 wide) and the title, upright, along the left end,
// thin marks in the four corners (100 x 540 each). The photo is enlarged both ways, tabs, title and marks go out to the
// edges; the list stays. The pages of the kinds of parts have title and marks too, but no tabs. Their pictures hold parts that
// the names and prices are laid out to, so they are never enlarged: beside them their outermost columns go on, turned round
// and stretched (fill_sides). What a picture has there is mostly a plain backdrop with some light.
// 0: another page, 1: the photo is enlarged, 2: the page's picture is to stay as it is.
int tuning_page()
{
    uint32_t photo = 0, tabs = 0, title = 0, mark[4];
    int side[4], marks = 0, left = 200;
    for (const uint32_t w : Held{s_page, &left}) {
        const Kind k = kind(w);
        const Box b = box(w);
        if (k == K_IMAGE && whole(b)) photo = w;
        else if (k == K_VBOX && is(b, 0.0f, 110.0f, 134.0f, 856.0f)) tabs = w;
        else if (k == K_TEXT && is(b, 0.0f, 966.0f, 816.0f, 91.0f)) title = w;
        else if (k == K_GROUP && whole(b))
            for (const uint32_t c : Held{w, &left}) {
                if (marks >= 4 || kind(c) != K_IMAGE) continue;
                const Box q = box(c);
                for (int j = 0; j < 4; j++) {
                    if (!is(q, j & 1 ? 1820.0f : 0.0f, j & 2 ? 540.0f : 0.0f, 100.0f, 540.0f)) continue;
                    side[marks] = j & 1;
                    mark[marks++] = c;
                    break;
                }
            }
    }
    if (!photo || marks != 4 || (!tabs && !title)) return 0;
    if (tabs) shift_buttons(tabs, -s_beyond - 1.0f);                // (beyond() is rounded down: no gap at the edge)
    if (title && (s_keys || !tabs)) shift(title, -s_beyond);        // (it stands on the tabs' foot)
    for (int k = 0; k < 4; k++) shift(mark[k], (side[k] ? 1.0f : -1.0f) * (s_beyond + 1.0f));
    SAY(11, "Tuning Shop: tabs and title to the left edge\n");
    if (tabs) {
        larger(photo, s_bars, 0.5f, 0.5f);
        return 1;
    }
    if (shown(photo) && plain(photo)) s_d->fill = photo;
    return 2;
}

// Arcade Mode: three pages over each other. One is just a picture, the backdrop. One has the texts on the left, a slanted
// photo in a list as wide as the middle on the right and the modes to choose along the bottom. One has the top: the "5" and the
// clock in one box, and the steps (mode, track, car, options). Texts, "5" and steps go to the left edge, the clock to the right
// one; the modes and the way out stay. The backdrop is widened. The photo is a 3D list: its camera is the wide picture's, so it
// stands near the right edge by itself, and only its box cuts it off there (at 21:9 its end, at 32:9 nearly all). A shift is
// wrong: each photo is first drawn into a picture of its own, by the place of the box, and loses at its right what the box moves.
uint32_t s_arcade_at;                                               // when the page with the top was drawn last

void arcade_page()
{
    uint32_t part[8], photo = 0, logo = 0, clock = 0, steps = 0;
    int n = 0, texts = 0, left = 200;
    for (const uint32_t w : Held{s_page, &left}) {
        const Box b = box(w);
        switch (kind(w)) {
        case K_TEXT: {
            const bool main = (near(b.y, 234.0f) && near(b.w, 672.0f) && near(b.h, 160.0f)) || (near(b.y, 394.0f) && near(b.w, 760.0f) && near(b.h, 230.0f));
            if (n < 8 && (main || (near(b.y, 644.0f) && near(b.w, 1160.0f)) || (near(b.y, 692.0f) && near(b.w, 1200.0f)))) part[n++] = w;
            texts += main;
            break;
        }
        case K_IMAGE:
            if (n < 8 && near(b.y, 634.0f) && near(b.w, 56.0f) && near(b.h, 56.0f)) part[n++] = w;
            break;
        case K_LIST3D:
            if (near(b.w, 1918.0f) && near(b.h, kHigh)) photo = w;
            break;
        case K_HBOX:
            if (near(b.x, 200.0f) && near(b.y, 32.0f) && near(b.h, 52.0f)) steps = w;
            break;
        case K_SBOX:
            if (near(b.w, kWide) && near(b.h, kHigh))
                for (const uint32_t c : Held{w, &left}) {
                    const Box q = box(c);
                    if (kind(c) == K_IMAGE && is(q, 44.0f, 40.0f, 72.0f, 88.0f)) logo = c;
                    if (kind(c) == K_HBOX && near(q.y, 0.0f) && near(q.h, 80.0f) && near(q.x + q.w, 1880.0f, 6.0f)) clock = c;
                }
            break;
        default: break;
        }
    }
    if (steps && logo && clock) {
        s_arcade_at = s_now;
        shift(steps, -s_beyond);
        shift(logo, -s_beyond);
        if (shown(logo)) shift(clock, s_beyond);                    // (without it the box is moved as every status row's)
        SAY(12, "Arcade Mode: the top out to the edges\n");
    } else if (texts == 2 && photo) {
        for (int i = 0; i < n; i++) shift(part[i], -s_beyond);
        uncut(photo);
        SAY(13, "Arcade Mode: texts out to the edges, the photo whole\n");
    }
}

// Is a whole picture all that this page holds, and is it drawn along with Arcade Mode's top?
bool arcade_backdrop()
{
    if (!s_arcade_at || s_now - s_arcade_at > 16u) return false;
    const uint32_t w = first_in(s_page);
    if (!w || kind(w) != K_IMAGE || !whole(box(w))) return false;
    const uint32_t next = rd32(w + kNext);
    return !(wid_ok(next) && next != w && rd32(next + kParent) == s_page);
}

// The title menu (the "5" with the copyright lines beside it, the modes to choose along the bottom): the "5" and the lines,
// in a group of their own (1.00: in the one with the strip along the top), go to the left edge, the clock to the right one. True:
// this is that page.
bool title_page()
{
    const auto is_five = [](uint32_t e) { return kind(e) == K_IMAGE && is(box(e), 44.0f, 40.0f, 72.0f, 88.0f); };
    const auto is_lines = [](uint32_t e) { return kind(e) == K_TEXT && is(box(e), 136.0f, 36.0f, 400.0f, 60.0f); };
    uint32_t head[2] = {0, 0}, clock = 0;
    int left = 200;
    for (const uint32_t w : Held{s_page, &left}) {
        const Kind k = kind(w);
        if (!holds(w) || (k != K_SBOX && k != K_GROUP) || !whole(box(w))) continue;
        uint32_t five = 0, text = 0;
        for (const uint32_t c : Held{w, &left}) {
            const Box q = box(c);
            if (k == K_SBOX && kind(c) == K_HBOX && is(q, 1688.0f, 0.0f, 192.0f, 80.0f)) clock = c;
            if (k == K_GROUP && is_five(c)) five = c;
            if (k == K_GROUP && is_lines(c)) text = c;
            if (k != K_GROUP || kind(c) != K_GROUP || !whole(q)) continue;
            bool logo = false, lines = false;
            for (const uint32_t e : Held{c, &left}) {
                logo |= is_five(e);
                lines |= is_lines(e);
            }
            if (logo && lines) head[0] = c;
        }
        if (five && text) {
            head[0] = five;
            head[1] = text;
        }
    }
    if (!head[0] || !clock) return false;
    for (const uint32_t w : head) if (w) shift(w, -s_beyond);
    shift(clock, s_beyond);
    SAY(14, "title menu: the 5 to the left edge, the clock to the right one\n");
    return true;
}

// The pages behind GT Life's round buttons (My Drivers): over GT Life lies a box with a dark texture as a whole picture, a
// strip 108 high along the top and one 136 high along the bottom. True: such a page, the texture is to be widened with them.
bool panel_page()
{
    const uint32_t g = first_in(s_page);                            // it is the first on the page
    if (!g || kind(g) != K_SBOX) return false;
    const Box gb = box(g);
    if (!near(gb.w, kWide, 4.0f) || !near(gb.h, kHigh, 4.0f)) return false;
    bool texture = false, top = false, bottom = false;
    int left = 24;
    for (const uint32_t c : Held{g, &left}) {
        const Box b = box(c);
        texture |= kind(c) == K_IMAGE && whole(b);
        if (kind(c) != K_COLOR || !near(b.x, 0.0f) || !near(b.w, kWide, 4.0f)) continue;
        top |= near(b.y, 0.0f) && near(b.h, 108.0f);
        bottom |= near(b.y, 944.0f) && near(b.h, 136.0f);
    }
    return texture && top && bottom;
}

// The photo album, one photo over the whole screen: the game fits it into the wide shape within a picture 1920 wide, so it
// has to be widened like the picture, from the first photo on. Known by its box with the bar along the bottom and the photo's data.
bool album_page()
{
    int left = 200;
    for (const uint32_t w : Held{s_page, &left}) {
        const Box b = box(w);
        if (kind(w) != K_SBOX || !near(b.w, kWide, 4.0f) || !near(b.h, kHigh, 4.0f)) continue;
        bool bar = false, data = false;
        for (const uint32_t c : Held{w, &left}) {
            const Box q = box(c);
            bar |= kind(c) == K_COLOR && near(q.y, 944.0f) && near(q.w, kWide, 4.0f) && near(q.h, 136.0f);
            data |= kind(c) == K_SBOX && near(q.y, 30.0f) && near(q.w, 540.0f) && near(q.h, 260.0f);
        }
        if (bar && data) return true;
    }
    return false;
}

// Photo Travel's list of places: a page of its own over the picture, with a box 520 x 816 (title, list, foot) and a dark shade
// 400 wide behind it. Both go to the left edge.
void places_page()
{
    uint32_t list = 0, shade = 0;
    int left = 100;
    for (const uint32_t w : Held{s_page, &left}) {
        const Box b = box(w);
        if (kind(w) == K_GROUP && near(b.y, 0.0f) && near(b.w, 400.0f) && near(b.h, kHigh)) shade = w;
        if (kind(w) == K_VBOX && near(b.y, 132.0f) && near(b.w, 520.0f) && near(b.h, 816.0f)) list = w;
    }
    if (!list || !shade || !s_keys) return;
    shift(list, -s_beyond - 1.0f);
    shift(shade, -s_beyond - 1.0f);
    SAY(15, "Photo Travel: list of places to the left edge\n");
}

// Photo Travel, from one screen to the next: a black layer and over it a picture, 2000 x 1080 (it can glide 80 to the left),
// in a group 2000 wide, which is in one that fades in and out. The picture is a photo: larger both ways. They are made larger
// before they are seen.
void between_screens()
{
    int left = 400;
    for (const uint32_t g : Held{s_page, &left}) {
        const Box gb = box(g);
        if (kind(g) != K_GROUP || !near(gb.w, kWide, 4.0f) || !near(gb.h, kHigh, 4.0f)) continue;
        for (const uint32_t b : Held{g, &left}) {
            const Box bb = box(b, gb.w, gb.h);
            if (kind(b) != K_GROUP || !near(bb.w, 2000.0f, 4.0f) || !near(bb.h, kHigh, 4.0f)) continue;
            uint32_t dark = 0, photo = 0;
            for (const uint32_t c : Held{b, &left}) {
                const Box q = box(c, bb.w, bb.h);
                if (!(q.w >= 1910.0f) || !(q.w <= 2004.0f) || !near(q.h, kHigh, 4.0f)) continue;
                if (kind(c) == K_COLOR) dark = c;
                else if (kind(c) == K_IMAGE) photo = c;
            }
            if (!dark || !photo) continue;
            const float by = 1.01f + (s_beyond + 2.0f) / 1000.0f;
            if (plain(dark)) wider(dark, by + 0.1f);
            larger(photo, by, 0.5f, 0.5f);
            SAY(16, "Photo Travel: the picture between two screens is larger\n");
        }
    }
}

// Photo Mode: a metal plate round the viewfinder, in four pictures: one on each side, as high as the picture, and two
// between them above and below. They lie in a group of 128 x 128 and are measured in parts of it, 15 x 8.4 for the picture: only
// the proportions are used here. The ones at the sides are drawn out to the edges, their inner ends where they were; the two panels with the buttons'
// names keep their places on them. True: this is such a page.
// The finished photo is kept as a picture as wide as the stretched one was, with what is under it at its sides. So while
// the photo has the whole height the plate is not drawn, and the black layer the group has for this is there from the first time on.
bool photo_page()
{
    uint32_t g = 0;                                                 // (not always the first on the page: others can be hidden)
    bool full = false;
    int left = 60;
    for (const uint32_t w : Held{s_page, &left}) {
        if (!shown(w)) continue;
        const Kind k = kind(w);
        if (k != K_GROUP && k != K_SCENE) continue;
        const Box b = box(w);
        if (!g && k == K_GROUP && near(b.w, 128.0f, 1.0f) && near(b.h, 128.0f, 1.0f) && first_in(w)) g = w;
        if (k == K_SCENE && b.w >= 1900.0f && b.h >= 1070.0f) full = true;
    }
    if (!g) return false;
    uint32_t side[2] = {0, 0}, plate[4], black = 0;
    int plates = 0;
    float at = 0.0f, wide = 0.0f;
    bool finder = false;
    left = 3000;
    for (const uint32_t c : Held{g, &left}) {
        const Box b = box(c, 1.0f, 1.0f);
        const Kind k = kind(c);
        finder |= k == K_GROUP && near(b.w, 1140.0f) && near(b.h, 700.0f);
        if (k == K_COLOR && near(b.w, 15.0f, 0.1f) && near(b.x, 0.0f, 0.1f)) black = c;   // behind the finished photo
        if (k != K_IMAGE) continue;
        const bool narrow = b.w >= 2.4f && b.w <= 3.6f;
        if (plates < 4 && (narrow || (b.w >= 8.0f && b.w <= 9.0f))) plate[plates++] = c;
        if (!narrow || !(b.h >= 7.4f && b.h <= 8.6f)) continue;
        if (near(b.x, 0.0f, 0.1f)) {
            side[0] = c;
            wide = b.w;
        } else if (b.x >= 11.4f && b.x <= 12.6f) {
            side[1] = c;
            at = b.x;
        }
    }
    if (!side[0] || !side[1] || !finder) return false;
    if (black && plain(black)) wider(black, s_bars);
    if (full) {
        for (int k = 0; k < plates; k++) away(plate[k]);
        if (black) {
            want(black, SHOWN, 1.0f);
            if (game(black, OPACITY) < 1.0f) want(black, OPACITY, 1.0f);
        }
    }
    const float px = wide * kWide / (at + wide);                    // a side picture's width in the page's measure
    for (int k = 0; k < 2; k++) side_out(side[k], k, px);
    const float grow = (s_beyond + 2.0f) / px;
    bool after = false;
    for (const uint32_t w : Held{s_page, &left}) {
        if (w == g) after = true;
        const Box b = box(w);
        if (!after || !holds(w) || !near(b.w, kWide, 4.0f) || !near(b.h, kHigh, 4.0f)) continue;
        for (const uint32_t h : Held{w, &left}) {
            if (kind(h) != K_HBOX || !near(box(h).w, kWide, 4.0f)) continue;
            for (const uint32_t c : Held{h, &left}) {
                const Box q = box(c);
                if (!holds(c) || !near(q.w, 212.0f) || !near(q.h, 840.0f)) continue;
                const float mid = q.x + q.w * 0.5f;
                shift_buttons(c, floorf(mid < kWide * 0.5f ? -(px - mid) * grow : (mid - (kWide - px)) * grow));
                uncut(h);
            }
        }
    }
    SAY(17, "Photo Mode: plate out to the edges\n");
    return true;
}

// Photo Mode's 3D picture. A 3D view's box is taken as parts of 1920, and those of the whole wide picture: it is drawn wider
// than its box, which is right where the camera is given the wide shape. Here it is not (the photo is 3:2, whatever the
// screen), so the photo looked a third too wide and stuck out of the viewfinder. While the page is drawn, and only then, the box
// is the one that ends up where the game meant it. Going back from the finished photo the game lets the box shrink, and it
// does that while it draws the page: while the box moves it is left alone.
void scene_narrow()
{
    int left = 60;
    for (const uint32_t w : Held{s_page, &left}) {
        if (!shown(w) || kind(w) != K_SCENE) continue;
        const float now[4] = {game(w, X), rdf(w + s_p.box + 4), game(w, WIDTH), rdf(w + s_p.box + 12)};
        s_m->scene_same = s_m->scene == w && !memcmp(now, s_m->scene_box, sizeof now) ? s_m->scene_same + (s_m->scene_same < 9) : 0;
        s_m->scene = w;
        memcpy(s_m->scene_box, now, sizeof now);
        const float gw = in_parts(w) ? kWide : 1.0f;
        const bool all = now[2] * gw >= 1900.0f && now[3] * (in_parts(w) ? kHigh : 1.0f) >= 1070.0f;   // (the finished photo: from the first time it is drawn)
        if ((s_m->scene_same < 2 && !all) || !(fabsf(now[0]) < 4000.0f) || !(now[2] > 0.0f && now[2] < 4000.0f)) return;
        const float by = 1.0f + s_beyond / (kWide * 0.5f);
        want(w, X, (now[0] + s_beyond / gw) / by, true);
        want(w, WIDTH, now[2] / by, true);
        SAY(18, "Photo Mode: the picture in its own shape\n");
        return;
    }
}

// Speed Test: a frame, a whole picture with a hole, over a 3D view (1248 x 702 at the top left) that reaches the edge of a
// wide picture by itself. The frame is widened; the title and the course's sign, in a group of their own, go left with the
// part of the frame they stand on. True: this is such a page.
bool framed_view()
{
    bool view = false, frame = false;
    uint32_t signs = 0;
    int left = 400;
    for (const uint32_t w : Held{s_page, &left}) {
        const Box b = box(w);
        if (!shown(w) || !near(b.x, 0.0f) || !near(b.y, 0.0f)) continue;
        const Kind k = kind(w);
        view |= k == K_VIEW && near(b.w, 1248.0f, 4.0f) && near(b.h, 702.0f, 4.0f);
        if (!view || !near(b.w, kWide, 4.0f) || !near(b.h, kHigh, 4.0f)) continue;
        frame |= k == K_IMAGE;
        if (frame && !signs)
            for (const uint32_t c : Held{w, &left}) {
                const Box s = box(c);
                if (kind(c) == K_IMAGE && near(s.x, 0.0f) && near(s.w, 384.0f) && near(s.h, 216.0f)) signs = w;
            }
    }
    if (!frame) return false;
    if (signs) shift(signs, -floorf(847.0f * (s_bars - 1.0f)));     // the title starts 113 from the frame's left end, 847 from its middle
    SAY(19, "Speed Test: frame and signs out to the edges\n");
    return true;
}

// A panel the game slides off the 16:9 middle ("remove on-screen data") stops just beyond it, which a wide picture still
// shows once the page isn't cut: a widget that was in the middle and is now wholly beside it goes on to the picture's edge,
// in a sixth of a second. What was never in the middle stays.
Slid* slid(uint32_t w)
{
    std::vector<Slid>& v = s_m->slid;
    const size_t n = v.size();
    for (size_t k = 0, i = s_m->slid_at < n ? s_m->slid_at : 0; k < n; k++, i = i + 1 < n ? i + 1 : 0) {
        if (v[i].w != w) continue;
        s_m->slid_at = i + 1;
        return &v[i];
    }
    return nullptr;
}

// A button's label (GT Life, a car's settings): a list with a bubble and an arrow of 28 x 28. Over a button out at the edge it is wholly beside the
// middle, and that is where the script put it (viewport): it hasn't slid off.
bool label(uint32_t w)
{
    if (kind(w) != K_VBOX || !holds(w)) return false;
    int left = 8;
    for (const uint32_t c : Held{w, &left}) {
        if (near(rdf(c + s_p.box + 8), 28.0f, 1.0f) && near(rdf(c + s_p.box + 12), 28.0f, 1.0f)) return true;
    }
    return false;
}

void push_slid(uint32_t group, float gx, float gw, int depth, int64_t now, int* left)
{
    for (const uint32_t w : Held{group, left}) {
        if (!shown(w)) continue;
        if (s_d->replay) {                                          // out there on purpose
            const Kept* k = kept(w, X);
            if (k && k->seen == s_now) continue;
        }
        const Box b = box(w, gw);
        if (!(fabsf(b.x) < 10000.0f) || !(b.w >= 0.0f && b.w < 10000.0f)) continue;
        const float x = gx + b.x;
        if (b.w >= 1900.0f) {                                       // a group over the whole middle, itself moved or not
            if (depth < 10) push_slid(w, x, b.w, depth + 1, now, left);
            continue;
        }
        if (s_d->labels && label(w)) continue;
        // (without a width, a text: its left edge tells only when its group was moved)
        const bool off_left = b.w > 0.0f ? x + b.w <= 0.0f : x < 0.0f && gx < -100.0f, off = off_left || x >= kWide;
        Slid* e = slid(w);
        if (!e) {
            if (s_m->slid.size() >= 1000) continue;                 // no menu has that many
            s_m->slid.push_back({w, rd32(w), s_now, x, off ? -1 : 0});
            s_m->slid_at = s_m->slid.size();
            continue;
        }
        // (not shown for a while and elsewhere since, or another widget in the same memory: seen for the first time)
        if (e->vt != rd32(w) || (s_now - e->seen > 16u && e->x != x)) e->since = off ? -1 : 0;
        e->vt = rd32(w);
        e->x = x;
        e->seen = s_now;
        if (!off) e->since = 0;
        if (!off || e->since < 0) continue;
        if (!e->since) e->since = now;
        const float d = (off_left ? -1.0f : 1.0f) * (s_beyond + 4.0f) * fminf(1.0f, (float)(now - e->since) / 167.0f);
        if (s_d->by_x < 0) {                                        // (the race display's page: the list of drivers, see the top)
            int look_at = 4000;
            s_d->by_x = has(s_page, K_RACE, 0, &look_at);
        }
        if (!s_d->by_x) shift(w, d);
        else if (Kept* k = ask(w, X)) k->next += d / (in_parts(w) ? gw : 1.0f);
    }
}

// Looks a page through and asks for all it needs.
void look(bool race)
{
    if (!race) {
        const int tuning = tuning_page();
        corners_out();
        license_page();
        special_event();
        sheet_ends();
        settings_page();
        settings_sheet();
        setup_window();
        custom_events();
        s_d->wide_pic = s_m->comes_and_goes || tuning == 1;
        s_d->wide_pic |= framed_view();
        if (series_page()) {
            s_d->wide_pic = true;
            event_shade();
        }
        int left = 600;
        s_d->wide_pic |= tabs_out(s_page, kWide, kHigh, 0, &left);
        if (tuning == 2) s_d->wide_pic = false;
        arcade_page();
        if (arcade_backdrop() || panel_page() || album_page() || manual_page() || seasonal_page()) s_d->wide_pic = true;
    } else {
        s_d->wide_pic = s_m->comes_and_goes;
    }
    const bool photo = !race && photo_page();
    strips(s_page, {0.0f, 0.0f, kWide, kHigh}, 0);
    page_picture();
    s_m->head = s_d->head;
    if (race) return;
    places_page();
    between_screens();
    if (!title_page()) status_row();
    if (home_sides()) buttons_middle();
    s_d->replay = replay_page();
    before_race();
    dealer_page();
    int left = 4000;
    push_slid(s_page, 0.0f, kWide, 0, now_ms(), &left);
    if (photo) scene_narrow();
    // A list (the dealerships' makes) is darkened towards all four edges of the middle by four colours. The ones above and
    // below are strips; the pair at the sides, as high as the picture, would end in it.
    if (s_d->side[0]) for (const uint32_t w : s_d->side) away(w);
}

// ---- drawing ------------------------------------------------------------------------------------------------------

// What lies on the page isn't seen for one drawing: by its opacity, which the search for the next button on a direction key doesn't
// read (none of the five executables, four calls deep). That runs in another thread, and with the buttons moved away it found none.
struct Aside { uint32_t w[24]; float was[24]; int n = 0; };

void put_aside(Aside* a, uint32_t w)
{
    if (a->n >= 24) return;
    const float seen = rdf(w + s_f.opacity);
    if (!(seen > 0.0f) || !swap(w + s_f.opacity, seen, 0.0f)) return;
    a->w[a->n] = w;
    a->was[a->n++] = seen;
}

void bring_back(Aside* a)
{
    while (a->n > 0) {
        a->n--;
        swap(a->w[a->n] + s_f.opacity, 0.0f, a->was[a->n]);         // (unless the game has written another meanwhile)
    }
}

// Draws the page twice with nothing on it but `photo`, turned round and stretched from the middle's left edge to the
// picture's, then from the right one. The page's drawing after it puts the photo itself and all the rest over that. What lies
// behind the photo covers all, so it is drawn here the first time only and stays away after that.
const float kFillFrom[2] = {90.0f, 60.0f};                          // left (more would show the tires' kerb again), right

void fill_sides(ppu_context* ctx, uint32_t page, uint32_t photo, Aside* behind)
{
    uint32_t under[24], over[24];
    int nu = 0, no = 0, left = 48;
    bool passed = false;
    for (const uint32_t w : Held{page, &left}) {
        if (w == photo) { passed = true; continue; }
        if (!shown(w)) continue;
        int& n = passed ? no : nu;
        if (n >= 24) return;                                        // more than such a page has
        (passed ? over : under)[n++] = w;
    }
    if (!passed) return;
    uint64_t gpr[9];                                                // r2 .. r10: the call is made again
    double fpr[4];
    memcpy(gpr, &ctx->gpr[2], sizeof gpr);
    memcpy(fpr, &ctx->fpr[1], sizeof fpr);
    const uint64_t lr = ctx->lr;
    Aside a;
    for (int i = 0; i < no; i++) put_aside(&a, over[i]);
    const uint32_t cx = photo + s_f.center, sx = photo + s_f.scale;
    const float was = rdf(cx);
    for (int side = 0; side < 2; side++) {
        const float turned = -(beyond() + 3.0f) / kFillFrom[side];
        wrf(cx, side ? 1.0f : 0.0f);
        wrf(sx, turned);
        flags_or(photo + s_f.dirty_word, s_f.dirty_bit);
        run(ctx, s_draw);
        swap(sx, turned, 1.0f);
        if (!side) for (int i = 0; i < nu; i++) put_aside(behind, under[i]);
        memcpy(&ctx->gpr[2], gpr, sizeof gpr);
        memcpy(&ctx->fpr[1], fpr, sizeof fpr);
        ctx->lr = lr;
    }
    wrf(cx, was);
    flags_or(photo + s_f.dirty_word, s_f.dirty_bit);
    bring_back(&a);
    SAY(20, "Tuning Shop: the picture's sides go on to the edges\n");
}

// GT Life's label asks for the picture's place and size: r3 = where the answer goes, a script value that holds an object
// with x, y, width and height.
void viewport(ppu_context* ctx)
{
    const uint32_t to = (uint32_t)ctx->gpr[3];
    run(ctx, s_viewport);
    if (now_ms() >= s_wide_until.load(std::memory_order_relaxed)) return;
    const float by = s_wide_by.load(std::memory_order_relaxed);
    const auto ok = [](uint32_t p) { return p >= 0x10000u && p < 0xF0000000u && !(p & 3); };
    static std::atomic<uint32_t> places{0};                         // where they were last: the object in the value, the numbers in it
    const uint32_t value = ok(to) ? rd32(to) : 0;
    if (!ok(value)) return;
    const auto change = [&](uint32_t a, uint32_t b) {
        const uint32_t p = rd32(value + a);
        if (!ok(p) || rdf(p + b) != 0.0f || rdf(p + b + 4) != 0.0f || rdf(p + b + 8) != kWide || rdf(p + b + 12) != kHigh) return false;
        wrf(p + b, -by);
        wrf(p + b + 8, kWide + 2.0f * by);
        return true;
    };
    const uint32_t last = places.load(std::memory_order_relaxed);
    if (last && change(last >> 16, last & 0xFFFFu)) return;
    for (uint32_t a = 8; a <= 0x24; a += 4)
        for (uint32_t b = 8; b <= 0x20; b += 4) {
            if (!change(a, b)) continue;
            places.store(a << 16 | b, std::memory_order_relaxed);
            SAY(21, "GT Life: its labels may use the whole width\n");
            return;
        }
    SAY(22, "GT Life: the answer of getViewport isn't as expected, its labels stay in the middle\n");
}

// The descriptor of a script function by its name: where it is made known, r4 = the name, r5 = the descriptor.
uint32_t find_native(const char* name)
{
    uint32_t tocs[64], refs[8], found = 0;
    const int n_tocs = gt5_find_tocs(tocs, 64);
    for (uint32_t s = gt5_find_string(name, 0x10000); s; s = gt5_find_string(name, s + 1)) {
        const int n = gt5_find_refs(s, refs, 8);
        for (int i = 0; i < n && i < 8; i++) {
            const uint32_t w = rd32(refs[i]);
            if (((w >> 21) & 31) != 4) continue;
            uint32_t opd = 0;
            if ((w >> 26) == 32) {                                  // both from the table of addresses: 1.00, 2.01
                for (int k = -3; k <= 3 && !opd; k++) {
                    const uint32_t x = rd32(refs[i] + 4 * k);
                    if ((x >> 16) != 0x80A2u) continue;             // lwz r5,d(r2)
                    for (int t = 0; t < n_tocs && t < 64; t++)
                        if (gt5_find_rd32(tocs[t] + simm(w)) == s) opd = gt5_find_rd32(tocs[t] + simm(x));
                }
            } else {                                                // lis / addi: 2.11, 2.17
                uint32_t hi = 0;
                for (int k = -4; k <= 3 && !opd; k++) {
                    const uint32_t x = rd32(refs[i] + 4 * k);
                    if ((x >> 16) == 0x3CA0u) hi = x << 16;
                    else if ((x >> 16) == 0x38A5u && hi) opd = hi + simm(x);
                }
            }
            if (!opd || !gt5_find_opd_code(opd) || (found && found != opd)) continue;
            found = opd;
        }
    }
    return found;
}

Lifted lifted(uint32_t code)
{
    for (uint64_t i = 0; code && i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

// ---- GT5_MENU_FILL_LOG ----------------------------------------------------------------------------------------------

bool s_log = false;
void log_cost(double us)
{
    static double sum, most;
    static int n;
    static int64_t since;
    const int64_t now = now_ms();
    if (!since) since = now;
    sum += us;
    n++;
    if (us > most) most = us;
    if (now - since < 5000) return;
    size_t k = 0;
    for (const auto& m : s_menus) k += m.second.kept.size();
    fprintf(stderr, "[menufill] %d pages drawn in %.1f s, %.1f us each, most %.1f; %zu pages known, %zu values kept; the game wrote over: shift %u, x %u, "
                    "width %u, center %u, scale %u, opacity %u\n", n, (double)(now - since) / 1000.0, sum / n, most, s_menus.size(), k, s_taken[SHIFT], s_taken[X],
            s_taken[WIDTH], s_taken[CENTER_X] + s_taken[CENTER_Y], s_taken[SCALE_X] + s_taken[SCALE_Y], s_taken[OPACITY]);
    memset(s_taken, 0, sizeof s_taken);
    sum = most = 0.0;
    n = 0;
    since = now;
}

// ---- start ----------------------------------------------------------------------------------------------------------

std::atomic<bool> s_on{false};
bool s_known;                             // this executable's widgets are known
void (*s_wrap)(void);

void refresh()
{
    const bool on = !gt5_setting_is("GT5_MENU_FILL", "0");
    if (on && s_wrap) {
        s_wrap();
        s_wrap = nullptr;
    }
    if (s_on.exchange(on) != on) fprintf(stderr, "[menufill] the menus %s\n", on ? "go out to the picture's edges" : "stay in the 16:9 middle");
}
void changed(const char*, const char*, const char*, void*) { refresh(); }
// [song] The card follows the menus' status row, the gauges and a replay's data at every shape of the picture.
void song_changed(const char*, const char*, const char*, void*)
{
    if (!s_wrap || !song_card()) return;
    s_wrap();
    s_wrap = nullptr;
}

}  // namespace

// "Cut what may take the focus to this box" (wrap:menu_nav_cut in src/native/ppu_natives.txt): the game's search for the next
// button, on a direction key, goes through what holds buttons and does this for what cuts its content; r3 the search, r4 -> the
// box in the picture (left, top, right, bottom). A page whose pieces are out at the edges, and what else is drawn without its
// cut, gets the box as wide as the picture: with the middle's the keys never reached GT Life's outer columns.
// Where the holder is, at the game's calls of it:
//   2.11, 2.17   up from the button that has the focus: r30, r27 the search; then down: r27
//   2.01         down from the page: r30, r27 the search
//   1.00         down from the page: r27
extern "C" int gt5_pre_menu_nav_cut(ppu_context* ctx)
{
    if (!s_on.load(std::memory_order_relaxed)) return 0;
    const uint32_t r27 = (uint32_t)ctx->gpr[27], w = r27 == (uint32_t)ctx->gpr[3] ? (uint32_t)ctx->gpr[30] : r27, to = (uint32_t)ctx->gpr[4];
    const float left = rdf(to), right = rdf(to + 8), b = beyond();
    if (!(b > 0.0f) || !(right > left)) return 0;
    std::lock_guard<std::mutex> hold(s_lock);
    for (const auto& m : s_menus) {
        if (s_now - m.second.last > 2000u) continue;
        for (int i = 0; i < m.second.n_open; i++) {
            if (m.second.open[i] != w) continue;
            const float out = b * (right - left) / kWide;
            wrf(to, left - out);
            wrf(to + 8, right + out);
            SAY(24, "the direction keys reach what is out at the edges\n");
            return 0;
        }
    }
    return 0;
}
extern "C" void gt5_hook_menu_nav_cut(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// 1: the menus of this executable can go out to the edges.
extern "C" int gt5_menufill_found(void) { return s_known; }

// [song] The menus' status row was drawn in the last moments: where it begins, in pixels of the 1080 high canvas from the
// middle of the picture, and how solid it is there (0 to 1), with what lies over it.
extern "C" int gt5_menu_status_row(float* left, float* solid)
{
    const int64_t ms = s_row_ms.load(std::memory_order_acquire);
    if (!ms || now_ms() - ms > 100 || s_row_gone.load(std::memory_order_relaxed)) return 0;
    *left = s_row_left.load(std::memory_order_relaxed);
    *solid = fminf(s_row_seen.load(std::memory_order_relaxed), 1.0f) * (1.0f - s_over.load(std::memory_order_relaxed));
    return 1;
}

// [song] How solid the race display's gauges are (0 to 1); 1 where they were never found.
extern "C" float gt5_race_gauges(void)
{
    const int64_t ms = s_gauges_ms.load(std::memory_order_acquire);
    return !ms ? 1.0f : now_ms() - ms > 100 ? 0.0f : s_gauges.load(std::memory_order_relaxed);
}

// [song] A replay's data at the left is drawn: where it ends, in pixels of the 1080 high canvas from the middle of the picture,
// and how solid it is. (It may have slid out of the picture.)
extern "C" int gt5_replay_panel(float* right, float* solid)
{
    const int64_t ms = s_replay_ms.load(std::memory_order_acquire);
    if (!ms || now_ms() - ms > 100) return 0;
    *right = s_replay_x.load(std::memory_order_relaxed) + 444.0f - kWide * 0.5f;
    *solid = s_replay_solid.load(std::memory_order_relaxed);
    return 1;
}

// [song] The loading picture between two menus is on the screen; black: how solid its ground is (0 to 1).
extern "C" int gt5_menu_loading(float* black)
{
    const int64_t ms = s_load_ms.load(std::memory_order_relaxed);
    if (!ms || now_ms() - ms > 40) return 0;
    *black = s_load_black.load(std::memory_order_relaxed);
    return 1;
}

bool gt5_menufill_draw(ppu_context* ctx, bool race)
{
    const uint32_t page = (uint32_t)ctx->gpr[3];
    if (!s_known || !wid_ok(page)) return false;
    if (!holds(page)) {
        SAY(23, "a page isn't as expected: the menus stay in the 16:9 middle\n");
        return false;
    }
    Drawing d;
    uint32_t now;
    {
        std::lock_guard<std::mutex> hold(s_lock);
        const float b = s_on.load(std::memory_order_relaxed) ? beyond() : 0.0f;
        auto m = s_menus.find(page);
        if (!(b > 0.0f) && (m == s_menus.end() || m->second.kept.empty())) {               // as the game has it
            s_page = page;
            if (song_card() && !note_gauges() && !note_replay() && !race) note_row(); // [song]
            return false;
        }
        const auto begun = s_log ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point();
        s_now++;
        if (m == s_menus.end()) {
            if (s_menus.size() >= 1000) {                           // the one not drawn for longest is forgotten: it is long gone
                auto old = s_menus.begin();
                for (auto i = s_menus.begin(); i != s_menus.end(); ++i) if (i->second.last < old->second.last) old = i;
                s_menus.erase(old);
            }
            m = s_menus.emplace(page, Menu()).first;
        }
        s_m = &m->second;
        s_page = page;
        s_d = &d;
        s_beyond = b;
        s_bars = 1.0f + (b + 2.0f) / (kWide * 0.5f);                // (beyond() is rounded down: no gap at the edge)
        if (s_now - s_m->last > 2000u) {                            // not drawn for long: maybe another menu's now
            s_m->had = s_m->comes_and_goes = false;
            s_m->bare = 0;
            s_m->slid.clear();
        } else if (!(s_now & 1023u)) {
            size_t n = 0;
            for (const Slid& e : s_m->slid) if (s_now - e.seen < 2000u) s_m->slid[n++] = e;
            s_m->slid.resize(n);
        }
        s_m->last = s_now;
        if (b > 0.0f) look(race);
        settle();
        if (song_card() && !note_gauges() && !note_replay() && !race) note_row();     // [song] where it is drawn now
        if (s_m->kept.size() > d.unseen) uncut(page);
        s_m->n_open = d.n_uncut;
        memcpy(s_m->open, d.uncut, sizeof d.uncut);
        now = s_now;
        if (s_log) log_cost(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begun).count());
    }
    Aside behind;
    if (d.fill) fill_sides(ctx, page, d.fill, &behind);
    run(ctx, s_draw);
    bring_back(&behind);
    std::lock_guard<std::mutex> hold(s_lock);
    const auto m = s_menus.find(page);
    if (m != s_menus.end()) {
        for (Kept& k : m->second.kept) {
            if (!k.once || k.seen != now) continue;
            put_back(k);
            k.ours = k.game;
        }
    }
    while (d.n_uncut > 0) flags_or(d.uncut[--d.n_uncut] + s_f.cut_word, 0x80000000u);
    return true;
}

void gt5_menufill_start(const Gt5MenuFillWidget* w, void (*draw)(ppu_context*), void (*wrap)(void), const char* missing)
{
    const Places* p = !w ? nullptr : w->vis_word == 0x140 ? &kPlaces100 : w->vis_word == 0x10C ? &kPlaces211 : w->vis_word == 0x104 ? &kPlaces201 : nullptr;
    if (!p || !draw || missing) {
        if (ps3_display_wide()) fprintf(stderr, "[menufill] the menus stay in the 16:9 middle, not found in this executable: %s\n", missing ? missing : "what a widget is made of");
        return;
    }
    s_f = *w;
    s_p = *p;
    s_draw = draw;
    s_wrap = wrap;
    s_known = true;
    song_changed(nullptr, nullptr, nullptr, nullptr);
    gt5_settings_on_change("GT5_SONG_CARD", song_changed, nullptr);
    if (!ps3_display_wide()) return;                                // the shape is chosen at the start: nothing to do
    const char* e = getenv("GT5_MENU_FILL_LOG");
    s_log = e && e[0] == '1';
    s_keys = gt5_ppu_hook_in_build("menu_nav_cut", nullptr, nullptr) != 0;
    if (!s_keys) fprintf(stderr, "[menufill] this build has no hook for the direction keys: what has buttons stays in the middle\n");
    const uint32_t opd = find_native("getViewport");
    s_viewport = opd ? lifted(gt5_find_opd_code(opd)) : nullptr;
    if (s_viewport) {
        ppu_register_function(opd, viewport);
        const uint32_t v = __builtin_bswap32(opd);
        memcpy(vm_base + opd, &v, 4);
    } else {
        fprintf(stderr, "[menufill] getViewport isn't found in this executable: GT Life's columns stay in the middle\n");
    }
    refresh();
    gt5_settings_on_change("GT5_MENU_FILL", changed, nullptr);
}
