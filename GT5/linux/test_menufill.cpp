// test_menufill.cpp - The menus out to the edges of a wide picture (gt5_menufill.cpp) without the game: made-up pages with
// widgets in the places and sizes the menus have, for each layout of a widget in memory (1.00, 2.01, 2.11), drawn through
// the real gt5_menufill_draw. The game's drawing is a stand-in that works out where each widget ends up, from the same
// fields and in the same order as the game's matrix code (2.11: 004FF63C), and can write to the widgets meanwhile, as the game's
// scripts do from their own thread. Checked:
//   - 16:9: not a byte of the pages is written;
//   - GT Life, the title menu, before a race, the results, a replay, the Tuning Shop: what goes out does, the rest stays;
//   - what the game writes before, during and after a drawing: every picture shows the widgets in the same place;
//   - the setting switched off, a widget hidden, another page of the menu, the shape changed: all is as the game had it;
//   - many pages one after the other in the same memory, more pages than are remembered;
//   - what slides off the middle, by time and not by pictures;
//   - A-Spec: the title bar that waits beside the picture, on either side; the licence tests' tabs; a car's settings; the manual;
//   - Photo Mode: the plate round the viewfinder, in the measures the game has;
//   - the cut the direction keys' search makes; no button moves while a page is drawn; a build without the keys' hook;
//   - getViewport's answer, the time a page costs.
// With an executable: the widgets' classes and getViewport are found in it.
// Build (from GT5/linux, ps3recomp beside GT5): clang++ -std=c++20 -O2 -pthread -I../src -I../../ps3recomp/runtime/ppu
//   -I../../ps3recomp/include test_menufill.cpp ../src/gt5_menufill.cpp ../src/gt5_find.cpp -o test_menufill
// Run: test_menufill [<EBOOT.elf>]. Exit 0 = everything right.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "gt5_find.h"
#include "gt5_menufill.h"
#include "ppu_context.h"

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};

static int s_bad, s_checks;
#define CHECK(ok, ...) do { s_checks++; if (!(ok) && ++s_bad <= 25) { printf("  WRONG (line %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static float s_aspect = 64.0f / 27.0f;                 // 2560 x 1080: 320 beyond the middle on each side
static bool s_off;
static std::map<uint32_t, void (*)(ppu_context*)> s_reg;
static void (*s_changed)(const char*, const char*, const char*, void*);
static void game_viewport(ppu_context* ctx);

extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
void ppu_register_function(uint64_t a, void (*fn)(ppu_context*)) { s_reg[(uint32_t)a] = fn; }
float ps3_display_aspect(void) { return s_aspect; }
int ps3_display_wide(void) { return s_aspect > 1.79f; }
int gt5_setting_is(const char* key, const char* value) { return !strcmp(key, "GT5_MENU_FILL") && s_off && !strcmp(value, "0"); }
void gt5_settings_on_change(const char*, void (*fn)(const char*, const char*, const char*, void*), void*) { s_changed = fn; }
static bool s_hooked = true;                           // the build has the direction keys' hook
int gt5_ppu_hook_in_build(const char* name, unsigned*, int*) { return s_hooked && !strcmp(name, "menu_nav_cut"); }
int gt5_menufill_found(void);
int gt5_pre_menu_nav_cut(ppu_context* ctx);
extern gt5_func_entry function_table[1];
gt5_func_entry function_table[1] = {{0, game_viewport, "getViewport"}};
extern const uint64_t function_table_count;
const uint64_t function_table_count = 1;
}

static uint32_t rd(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
static void wr(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
static float rf(uint32_t ea) { const uint32_t u = rd(ea); float f; memcpy(&f, &u, 4); return f; }
static void wf(uint32_t ea, float f) { uint32_t u; memcpy(&u, &f, 4); wr(ea, u); }

// ---- widgets --------------------------------------------------------------------------------------------------------

struct Layout {                                        // where a release's widgets keep things (gt5_hud.cpp, gt5_menufill.cpp)
    const char* name;
    Gt5MenuFillWidget f;
    uint32_t box, self, first, unit_word, unit_shift, shift;
};
static const Layout kLayouts[3] = {
    {"1.00", {0x114, 0xD0, 0xF0, 0x140, 0x20000, 0x140, 0x400000, 0x144, 0x200, 0x178}, 0x60, 0x154, 0x15C, 0x140, 12, 0x100},
    {"2.01", {0x6C, 0xCC, 0xDC, 0x104, 0x4000, 0x100, 1, 0x100, 2, 0x130}, 0x70, 0x118, 0x120, 0x104, 17, 0xE4},
    {"2.11", {0x6C, 0xCC, 0xDC, 0x10C, 0x4000, 0x108, 1, 0x108, 2, 0x138}, 0x70, 0x120, 0x128, 0x10C, 17, 0xE4},
};
static const Layout* L;
static const uint32_t HEAP = 0x60000000u, HEAP_SIZE = 0x01800000u;
static uint32_t s_top;
static std::map<std::string, uint32_t> s_vt;           // class -> its table
static uint32_t s_data = 0x01000000u;

static uint32_t text(const char* s) { const uint32_t a = s_data; strcpy((char*)vm_base + a, s); s_data += ((uint32_t)strlen(s) + 8) & ~3u; return a; }
static uint32_t table(const std::string& cls)
{
    uint32_t& vt = s_vt[cls];
    if (vt) return vt;
    const uint32_t name = text((std::to_string(cls.size()) + cls).c_str()), ti = s_data;
    wr(ti + 4, name);
    wr(ti + 8, ti);
    s_data += 16;
    return vt = ti + 12;                               // the word before the table: the type info
}

static uint32_t make(const char* cls, uint32_t parent, float x, float y, float w, float h, bool parts = false)
{
    const uint32_t e = s_top;
    s_top += 0x200;
    memset(vm_base + e, 0, 0x200);
    wr(e, table(cls));
    const float b[4] = {x, y, w, h};
    for (int i = 0; i < 4; i++) wf(e + L->box + 4 * i, b[i]);
    wf(e + L->f.opacity, 1.0f);
    wf(e + L->f.center, 0.5f);
    wf(e + L->f.center + 4, 0.5f);
    wf(e + L->f.scale, 1.0f);
    wf(e + L->f.scale + 4, 1.0f);
    wr(e + L->unit_word, rd(e + L->unit_word) | (parts ? 0u : 1u) << L->unit_shift);
    wr(e + L->f.vis_word, rd(e + L->f.vis_word) | L->f.vis_bit);
    if (strcmp(cls, "mColorFace") && strcmp(cls, "mImageFace") && strcmp(cls, "mTextFace") && strcmp(cls, "mBlurFace") && !strstr(cls, "Scene") && !strstr(cls, "RaceDisplay")) wr(e + L->self, e);
    if (parent) {
        wr(e + 0x48, parent);
        uint32_t q = rd(parent + L->first);
        if (!q) wr(parent + L->first, e);
        else {
            while (rd(q + 0x50)) q = rd(q + 0x50);
            wr(q + 0x50, e);
        }
    } else {
        wr(e + L->f.cut_word, 0x80000000u);
    }
    return e;
}
static uint32_t page() { return make("mRootWindow", 0, 0, 0, 1920, 1080); }
static void show(uint32_t w, bool on) { wr(w + L->f.vis_word, on ? rd(w + L->f.vis_word) | L->f.vis_bit : rd(w + L->f.vis_word) & ~L->f.vis_bit); }
static void set_x(uint32_t w, float x) { wf(w + L->box, x); }
static float get_x(uint32_t w) { return rf(w + L->box); }

// ---- the game's drawing, by hand --------------------------------------------------------------------------------------

struct Rect { float x, y, w, h; };
static std::map<uint32_t, std::vector<Rect>> s_drawn;  // where each widget was drawn, once for each time the page was
static std::function<void(uint32_t)> s_meanwhile;      // called before each widget: the scripts' thread
static bool s_page_cut;

static void draw_tree(uint32_t w, Rect g, float zx, float zy, float ox, float oy)   // g: the parent's box on the canvas, before its matrix
{
    if (s_meanwhile) s_meanwhile(w);
    if (!(rd(w + L->f.vis_word) & L->f.vis_bit) || !(rf(w + L->f.opacity) > 0.0f)) return;
    Rect b = {rf(w + L->box), rf(w + L->box + 4), rf(w + L->box + 8), rf(w + L->box + 12)};
    if (!((rd(w + L->unit_word) >> L->unit_shift) & 7u)) b = {b.x * g.w, b.y * g.h, b.w * g.w, b.h * g.h};
    // a point (px, py) of the parent's becomes ox + px * zx; the widget's own matrix: moved by shift, scaled round its center
    const float cx = rf(w + L->f.center) * b.w, cy = rf(w + L->f.center + 4) * b.h, sx = rf(w + L->f.scale), sy = rf(w + L->f.scale + 4);
    const float tx = rf(w + L->shift), ty = rf(w + L->shift + 4);
    const float nx = ox + zx * (b.x + tx + cx - cx * sx), ny = oy + zy * (b.y + ty + cy - cy * sy);
    const float mx = zx * sx, my = zy * sy;
    s_drawn[w].push_back({mx < 0 ? nx + b.w * mx : nx, ny, fabsf(b.w * mx), b.h * my});
    if (rd(w + L->self) != w) return;
    for (uint32_t c = rd(w + L->first); c; c = rd(c + 0x50)) draw_tree(c, b, mx, my, nx, ny);
}
static void game_draw(ppu_context* ctx)
{
    const uint32_t p = (uint32_t)ctx->gpr[3];
    s_page_cut = rd(p + L->f.cut_word) >> 31;
    draw_tree(p, {0, 0, 1920, 1080}, 1, 1, 0, 0);
}
static void no_draw(ppu_context*) {}
static void wrap() {}

static ppu_context* s_ctx;
static void picture(uint32_t p, bool race = false)
{
    s_drawn.clear();
    s_ctx->gpr[3] = p;
    if (!gt5_menufill_draw(s_ctx, race)) game_draw(s_ctx);
}
static Rect at(uint32_t w) { return s_drawn.count(w) ? s_drawn[w].back() : Rect{NAN, NAN, NAN, NAN}; }
static bool is(uint32_t w, float x, float wide, float d = 0.6f) { const Rect r = at(w); return fabsf(r.x - x) <= d && fabsf(r.w - wide) <= d; }
static bool gone(uint32_t w) { const Rect r = at(w); return !(r.x < 1920.0f + 1000.0f && r.x + r.w > -1000.0f); }
static bool edges(uint32_t w) { const Rect r = at(w); return r.x <= -320.0f && r.x >= -326.0f && r.x + r.w >= 2240.0f && r.x + r.w <= 2246.0f; }

static std::vector<unsigned char> heap() { return std::vector<unsigned char>(vm_base + HEAP, vm_base + HEAP + (s_top - HEAP)); }
// Are the pages as they were, but for the "changed" bits, which the game clears itself?
static bool same_heap(std::vector<unsigned char> a, std::vector<unsigned char> b)
{
    if (a.size() != b.size()) return false;
    for (std::vector<unsigned char>* v : {&a, &b})
        for (size_t e = 0; e + 0x200 <= v->size(); e += 0x200)
            for (const auto& f : {std::pair<uint32_t, uint32_t>(L->f.dirty_word, L->f.dirty_bit), std::pair<uint32_t, uint32_t>(L->f.vchg_word, L->f.vchg_bit)})
                for (int i = 0; i < 4; i++) (*v)[e + f.first + i] &= (unsigned char)~(f.second >> (24 - 8 * i));
    return a == b;
}
static void setting(bool on) { s_off = !on; s_changed("GT5_MENU_FILL", "", "", nullptr); }
static void new_heap() { memset(vm_base + HEAP, 0, HEAP_SIZE); s_top = HEAP + 0x1000; s_meanwhile = nullptr; }

// ---- the menus ----------------------------------------------------------------------------------------------------------

struct Home { uint32_t page, back, banner, color, narrow, wide, button, grid, row_box, row, foot, pane, hbox, select; };
static Home home(bool parts = false)
{
    Home h;
    h.page = page();
    h.back = make("mColorFace", h.page, 0, 0, 1920, 1080);
    const uint32_t bg = make("mSBox", h.page, 0, 0, 1920, 1080);
    h.banner = make("mImageFace", bg, 0, 0, 1920, 220);
    h.color = make("mColorFace", bg, 0, 220, 1920, 860);
    h.pane = make("mComposite", h.page, 0, 0, 1920, 1080);
    h.hbox = make("mHBox", h.pane, 376, 0, 1544, 1080);
    h.select = make("mHBox", h.hbox, 500, 990, 400, 90);
    h.grid = make("mSBox", h.page, 600, 300, 200, 200);
    const float k = parts ? 1 / 1920.0f : 1.0f, v = parts ? 1 / 1080.0f : 1.0f;
    h.narrow = make("mSBox", h.page, 0, 0, 96 * k, 1080 * v, parts);
    h.wide = make("mSBox", h.page, 96 * k, 0, 280 * k, 1080 * v, parts);
    h.button = make("mSBox", h.wide, 20, 300, 240, 120);
    h.row_box = make("mSBox", h.page, 0, 0, 1920 * k, 1080 * v, parts);
    h.row = make("mHBox", h.row_box, 1000, 0, 880, 80);
    h.foot = make("mColorFace", h.page, 0, 990, 1920, 90);
    return h;
}

static void test_home()
{
    for (const bool parts : {false, true}) {
        new_heap();
        const Home h = home(parts);
        const auto before = heap();
        const float wide_x = get_x(h.wide);
        s_aspect = 16.0f / 9.0f;
        for (int i = 0; i < 3; i++) picture(h.page);
        CHECK(heap() == before && s_page_cut, "%s: 16:9 leaves GT Life alone", L->name);
        s_aspect = 64.0f / 27.0f;
        for (int i = 0; i < 4; i++) {
            picture(h.page);
            CHECK(is(h.narrow, -321, 96) && is(h.wide, -225, 280) && is(h.button, -205, 240), "%s: columns at %.1f, %.1f, button %.1f", L->name, at(h.narrow).x, at(h.wide).x, at(h.button).x);
            CHECK(is(h.row, 1320, 880) && is(h.grid, 600, 200), "%s: status row at %.1f, grid %.1f", L->name, at(h.row).x, at(h.grid).x);
            CHECK(edges(h.banner) && edges(h.color) && edges(h.foot) && edges(h.back), "%s: strips from %.1f, %.1f, %.1f, %.1f", L->name, at(h.banner).x, at(h.color).x, at(h.foot).x, at(h.back).x);
            CHECK(is(h.select, 760, 400), "%s: buttons at %.1f", L->name, at(h.select).x);
            CHECK(!s_page_cut && rd(h.page + L->f.cut_word) >> 31, "%s: the page is cut only outside its drawing", L->name);
            CHECK(get_x(h.narrow) == 0.0f, "%s: the game's x is written", L->name);
        }
        // the game writes a column's x whenever it likes: the same place in every picture, and the game's own when it is moved
        for (int i = 0; i < 200; i++) {
            const uint32_t when = std::vector<uint32_t>{h.back, h.narrow, h.wide, h.button, h.foot}[i % 5];
            s_meanwhile = [&](uint32_t w) { if (w == when) { set_x(h.narrow, 0); set_x(h.wide, wide_x); wr(h.wide + L->f.dirty_word, rd(h.wide + L->f.dirty_word) & ~L->f.dirty_bit); } };
            picture(h.page);
            CHECK(is(h.narrow, -321, 96) && is(h.wide, -225, 280) && is(h.button, -205, 240), "%s: picture %d, columns at %.1f, %.1f", L->name, i, at(h.narrow).x, at(h.wide).x);
        }
        s_meanwhile = nullptr;
        setting(false);
        picture(h.page);
        CHECK(same_heap(heap(), before) && s_page_cut, "%s: switched off, GT Life is as the game had it", L->name);
        const auto off = heap();
        picture(h.page);
        CHECK(heap() == off, "%s: switched off, nothing is written", L->name);
        setting(true);
        picture(h.page);
        CHECK(is(h.narrow, -321, 96), "%s: and on again", L->name);
        show(h.narrow, false);                         // another page of the menu comes up: no columns
        show(h.wide, false);
        picture(h.page);
        CHECK(is(h.foot, at(h.foot).x, at(h.foot).w) && edges(h.foot) && rf(h.wide + L->shift) == 0.0f && is(h.select, 876, 400), "%s: without the columns %.1f, buttons at %.1f", L->name, rf(h.wide + L->shift), at(h.select).x);
        show(h.narrow, true);
        show(h.wide, true);
        s_aspect = 32.0f / 9.0f;
        picture(h.page);
        CHECK(is(h.narrow, -961, 96) && is(h.row, 1960, 880), "%s: 32:9, columns at %.1f", L->name, at(h.narrow).x);
        s_aspect = 16.0f / 9.0f;
        picture(h.page);
        CHECK(same_heap(heap(), before), "%s: 16:9 again, GT Life is as the game had it", L->name);
        s_aspect = 64.0f / 27.0f;
    }
}

// What the game writes over: a value it sets itself is its new one.
static void test_written_over()
{
    new_heap();
    const uint32_t p = page(), strip = make("mColorFace", p, 0, 900, 1920, 100), fade = make("mColorFace", p, 0, 0, 1920, 1080);
    picture(p);
    CHECK(edges(strip) && edges(fade), "%s: strip and fade", L->name);
    wf(strip + L->f.scale, 0.5f);                      // the game sizes the strip now
    picture(p);
    CHECK(rf(strip + L->f.scale) == 0.5f && rf(strip + L->f.center) == 0.5f, "%s: the game's own size %.2f", L->name, rf(strip + L->f.scale));
    wf(strip + L->f.scale, 1.0f);
    picture(p);
    CHECK(edges(strip), "%s: and not any more", L->name);
    for (float zoom = 1.3f; zoom > 0.99f; zoom -= 0.01f) {   // the loading screen's zoom, narrower than the picture
        const float z = zoom < 1.0f ? 1.0f : zoom;
        wf(fade + L->f.scale, z);
        picture(p);
        CHECK(at(fade).x <= -320.0f && at(fade).x + at(fade).w >= 2240.0f, "%s: zoom %.2f from %.1f", L->name, z, at(fade).x);
        CHECK(z == 1.0f || rf(fade + L->f.scale) == z, "%s: the game's zoom %.2f stays (%.3f)", L->name, z, rf(fade + L->f.scale));
    }
    // while the page is looked through and drawn, from another thread: nothing is lost
    const uint32_t row_box = make("mSBox", p, 0, 0, 1920, 1080);
    make("mHBox", row_box, 1000, 0, 880, 80);
    std::atomic<bool> stop{false};
    std::thread beat([&] { while (!stop) { set_x(row_box, 0); __atomic_fetch_or((uint32_t*)(vm_base + row_box + L->f.dirty_word), 0x01000000u, __ATOMIC_SEQ_CST); } });
    int wrong = 0;
    for (int i = 0; i < 20000; i++) { picture(p); wrong += !is(row_box, 320, 1920); }
    stop = true;
    beat.join();
    CHECK(!wrong, "%s: %d pictures of 20000 with the row elsewhere", L->name, wrong);
}

static void test_pages()
{
    new_heap();
    // before a race
    const uint32_t p = page(), map = make("mComposite", p, 0, 240, 768, 432), texts = make("mHBox", p, 100, 0, 900, 1080), grid = make("mComposite", p, 1160, 80, 720, 800);
    picture(p);
    CHECK(is(map, -320, 768) && is(texts, -220, 900) && is(grid, 1480, 720), "%s: before a race %.1f %.1f %.1f", L->name, at(map).x, at(texts).x, at(grid).x);
    // the results: the 3D picture is darkened, over all of it or from under the strip on top
    for (const float y : {0.0f, 100.0f}) {
        const uint32_t r = page(), dim = make("mColorFace", r, 0, y, 1920, 1080 - y), head = make("mColorFace", r, 0, 0, 1920, 100), list = make("mSBox", r, 300, 200, 1300, 700);
        for (int i = 0; i < 3; i++) picture(r);
        CHECK(edges(head) && edges(dim) && is(list, 300, 1300), "%s: results: layer at %.1f", L->name, at(dim).x);
        show(head, false);
        picture(r);
        picture(r);
        CHECK(y > 0 ? is(dim, 0, 1920) : edges(dim), "%s: without the strip the layer is at %.1f", L->name, at(dim).x);
    }
    // a picture under a strip, and its tint
    const uint32_t sp = page(), sh = make("mColorFace", sp, 0, 0, 1920, 100), metal = make("mImageFace", sp, 0, 100, 1920, 980), tint = make("mColorFace", sp, 0, 100, 1920, 980);
    for (int i = 0; i < 3; i++) picture(sp);
    CHECK(edges(sh) && is(metal, 0, 1920) && is(tint, 0, 1920), "%s: a picture and its tint %.1f %.1f", L->name, at(metal).x, at(tint).x);
    // the title menu
    const uint32_t t = page(), g = make("mComposite", t, 0, 0, 1920, 1080), five = make("mComposite", g, 0, 0, 1920, 1080), sb = make("mSBox", t, 0, 0, 1920, 1080);
    make("mImageFace", five, 44, 40, 72, 88);
    make("mTextFace", five, 136, 36, 400, 60);
    const uint32_t clock = make("mHBox", sb, 1688, 0, 192, 80);
    picture(t);
    CHECK(is(five, -320, 1920) && is(clock, 2008, 192), "%s: title %.1f, clock %.1f", L->name, at(five).x, at(clock).x);
    // a list with shades on all four sides
    const uint32_t d = page(), top = make("mColorFace", d, 0, 0, 1920, 60), l = make("mColorFace", d, 0, 0, 400, 1080), rr = make("mColorFace", d, 1520, 0, 400, 1080);
    picture(d);
    CHECK(edges(top) && gone(l) && gone(rr), "%s: side shades %.1f %.1f", L->name, at(l).x, at(rr).x);
    // an ordinary page: a dialog's window and a text stay where they are; so does a whole picture, unless there is a 3D view
    const uint32_t o = page(), whole = make("mImageFace", o, 0, 0, 1920, 1080), box = make("mSBox", o, 500, 300, 900, 500), word = make("mTextFace", box, 20, 20, 300, 40);
    picture(o);
    CHECK(is(whole, 0, 1920) && is(box, 500, 900) && is(word, 520, 300), "%s: an ordinary page", L->name);
    make("mSceneFace", o, 0, 0, 1920, 1080);
    picture(o);
    picture(o);
    CHECK(edges(whole) && is(box, 500, 900), "%s: a whole picture with a 3D view %.1f", L->name, at(whole).x);
}

static void test_replay()
{
    new_heap();
    const uint32_t p = page(), a = make("mComposite", p, 0, 0, 1920, 1080), g = make("mComposite", a, 0, 0, 1920, 1080);
    make("N6GTMENU16mRaceDisplayFaceE", g, 0, 0, 1920, 1080);
    const uint32_t tyres = make("mSBox", g, 20, 100, 444, 200), map = make("mSBox", g, 20, 500, 444, 484), course = make("mSBox", map, 0, 0, 444, 430), keys = make("mSBox", map, 0, 440, 444, 44);
    const uint32_t drivers = make("mSBox", g, 1456 / 1920.0f, 100 / 1080.0f, 444 / 1920.0f, 600 / 1080.0f, true);
    const uint32_t bar = make("mComposite", p, 0, 960, 1920, 120), buttons = make("mHBox", bar, 200, 0, 384, 120);
    const uint32_t top = make("mComposite", p, 0, 0, 1920, 120), lap = make("mSBox", top, 100, 0, 300, 120);
    const auto before = heap();
    for (int i = 0; i < 5; i++) {
        picture(p);
        CHECK(is(tyres, -300, 444) && is(course, -300, 444) && is(keys, 20, 444) && is(drivers, 1776, 444, 1.0f) && is(buttons, 200, 384) && is(lap, -220, 300),
              "%s: replay: tyres %.1f, map %.1f, its keys %.1f, drivers %.1f, buttons %.1f, lap %.1f", L->name, at(tyres).x, at(course).x, at(keys).x, at(drivers).x, at(buttons).x, at(lap).x);
        CHECK(fabsf(get_x(tyres) + 300.0f) < 0.1f && rf(tyres + L->shift) == 0.0f, "%s: a replay's panels are moved by their x", L->name);
    }
    set_x(tyres, -480);                                // hidden by the game
    set_x(map, -480);
    picture(p);
    picture(p);
    CHECK(is(tyres, -800, 444) && at(keys).x <= -760.0f, "%s: hidden: tyres %.1f, keys %.1f", L->name, at(tyres).x, at(keys).x);
    set_x(tyres, 20);
    set_x(map, 20);
    picture(p);
    setting(false);
    picture(p);
    CHECK(same_heap(heap(), before), "%s: the replay is as the game had it", L->name);
    setting(true);
}

static void test_slid()
{
    new_heap();
    const uint32_t other = page();
    for (int i = 0; i < 20; i++) picture(other);       // (the pages before this one are gone for a while)
    const uint32_t p = page(), strip = make("mColorFace", p, 0, 900, 1920, 100), panel = make("mSBox", p, 100, 200, 400, 300), never = make("mSBox", p, -500, 200, 400, 300);
    picture(p);
    set_x(panel, -400);
    picture(p);
    const float first = at(panel).x;
    CHECK(first <= -400.0f && first > -470.0f, "%s: slid off, first picture %.1f", L->name, first);
    for (int i = 0; i < 300; i++) picture(p);          // many pictures, hardly any time
    CHECK(at(panel).x > -724.0f + 1.0f || at(panel).x <= first, "%s: slid off %.1f", L->name, at(panel).x);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    picture(p);
    CHECK(is(panel, -724, 400) && is(never, -500, 400) && edges(strip), "%s: gone on to %.1f, the other %.1f", L->name, at(panel).x, at(never).x);
    set_x(panel, 100);
    picture(p);
    CHECK(is(panel, 100, 400) && rf(panel + L->shift) == 0.0f, "%s: and back at %.1f", L->name, at(panel).x);
}

static void test_tuning()
{
    new_heap();
    for (const bool kinds : {false, true}) {
        const uint32_t p = page(), back = make("mColorFace", p, 0, 0, 1920, 1080), photo = make("mImageFace", p, 0, 0, 1920, 1080);
        const uint32_t marks = make("mComposite", p, 0, 0, 1920, 1080);
        uint32_t m[4];
        for (int k = 0; k < 4; k++) m[k] = make("mImageFace", marks, k & 1 ? 1820 : 0, k & 2 ? 540 : 0, 100, 540);
        const uint32_t tabs = kinds ? 0 : make("mVBox", p, 0, 110, 134, 856), title = make("mTextFace", p, 0, 966, 816, 91), list = make("mSBox", p, 400, 200, 1000, 600);
        // the direction keys' search runs in another thread, at any moment of a drawing: the buttons are where they always are
        const uint32_t button = make("mSBox", list, 20, 20, 300, 60);
        picture(p);
        const float list_at = rf(list + L->shift), tabs_at = tabs ? rf(tabs + L->shift) : 0.0f;
        int moments = 0, moved = 0;
        s_meanwhile = [&](uint32_t) {
            moments++;
            moved += rf(list + L->shift) != list_at || rf(button + L->shift) != 0.0f || !(rd(list + L->f.vis_word) & L->f.vis_bit) || rf(list + L->f.scale) != 1.0f || (tabs && rf(tabs + L->shift) != tabs_at);
        };
        for (int i = 0; i < 3; i++) picture(p);
        CHECK(moments > 10 && !moved, "%s: the Tuning Shop's buttons were elsewhere at %d of %d moments of a drawing", L->name, moved, moments);
        s_meanwhile = nullptr;
        for (int i = 0; i < 3; i++) {
            const auto before = heap();
            picture(p);
            CHECK(is(m[0], -321, 100) && is(m[3], 2141, 100) && is(title, -320, 816) && is(list, 400, 1000), "%s: Tuning Shop: marks %.1f %.1f, title %.1f", L->name, at(m[0]).x, at(m[3]).x, at(title).x);
            if (tabs) {
                CHECK(is(tabs, -321, 134) && edges(photo) && at(photo).y < -170.0f, "%s: tabs %.1f, photo %.1f", L->name, at(tabs).x, at(photo).x);
                continue;
            }
            // a kind of parts: the picture's sides first, with nothing on them, then the page
            const std::vector<Rect>& r = s_drawn[photo];
            CHECK(r.size() == 3 && r[0].x <= -322.0f && r[0].x + r[0].w >= 0.0f && r[1].x <= 1920.0f && r[1].x + r[1].w >= 2242.0f && fabsf(r[2].w - 1920.0f) < 0.1f,
                  "%s: the picture's sides: %zu drawings, %.1f + %.1f, %.1f + %.1f", L->name, r.size(), r[0].x, r[0].w, r.size() > 1 ? r[1].x : 0.0f, r.size() > 1 ? r[1].w : 0.0f);
            if (r.size() != 3) continue;
            CHECK(s_drawn[title].size() == 1 && s_drawn[list].size() == 1 && s_drawn[marks].size() == 1, "%s: nothing else on them (%zu)", L->name, s_drawn[title].size());
            CHECK(s_drawn[back].size() == 1 && s_drawn[back][0].x < 0.0f, "%s: what is behind is drawn once", L->name);
            if (i) CHECK(same_heap(heap(), before), "%s: all is where it was after it", L->name);
        }
        if (tabs) continue;
        int n = 0;                                     // the game fades the list meanwhile: its value stays
        s_meanwhile = [&](uint32_t w) { if (w == photo && !n++) wf(list + L->f.opacity, 0.25f); };
        picture(p);
        CHECK(n >= 3 && rf(list + L->f.opacity) == 0.25f && rf(title + L->f.opacity) == 1.0f && rf(back + L->f.opacity) == 1.0f, "%s: the game's own fade meanwhile, %.2f", L->name, rf(list + L->f.opacity));
        s_meanwhile = nullptr;
    }
}

// A build without the hook for the direction keys: what has buttons stays in the middle, all else goes out.
static void test_no_hook()
{
    new_heap();
    const Home h = home();
    const uint32_t shop = page(), photo = make("mImageFace", shop, 0, 0, 1920, 1080), marks = make("mComposite", shop, 0, 0, 1920, 1080);
    uint32_t m[4];
    for (int k = 0; k < 4; k++) m[k] = make("mImageFace", marks, k & 1 ? 1820 : 0, k & 2 ? 540 : 0, 100, 540);
    const uint32_t tabs = make("mVBox", shop, 0, 110, 134, 856), upright = make("mTextFace", shop, 0, 966, 816, 91);
    const uint32_t deal = page(), title = make("mTextFace", deal, 72, 15, 768, 112), one = make("mVBox", deal, 0, 0, 1920, 1080), times = make("mVBox", one, 46, 620, 516, 216);
    const uint32_t places = page(), shade = make("mComposite", places, 0, 0, 400, 1080), list = make("mVBox", places, 80, 132, 520, 816);
    const uint32_t man = page(), bg = make("mSBox", man, 0, 0, 1920, 1080), g = make("mSBox", man, 0, 0, 1920, 1080), grey = make("mColorFace", g, 96, 0, 1824, 1080), column = make("mSBox", man, 0, 0, 96, 1080);
    make("mImageFace", bg, 0, 0, 1, 1, true);
    for (int i = 0; i < 3; i++) for (const uint32_t p : {h.page, shop, deal, places, man}) picture(p);
    picture(h.page);
    CHECK(is(h.narrow, 0, 96) && is(h.wide, 96, 280) && is(h.select, 876, 400) && edges(h.banner) && is(h.row, 1320, 880), "%s: no hook: columns at %.1f, %.1f, buttons at %.1f", L->name, at(h.narrow).x, at(h.wide).x, at(h.select).x);
    picture(shop);
    CHECK(is(tabs, 0, 134) && is(upright, 0, 816) && edges(photo) && is(m[0], -321, 100), "%s: no hook: the Tuning Shop's tabs at %.1f", L->name, at(tabs).x);
    picture(deal);
    CHECK(is(times, 46, 516) && is(title, 72 - 320, 768), "%s: no hook: the times of day at %.1f", L->name, at(times).x);
    picture(places);
    CHECK(is(list, 80, 520) && is(shade, 0, 400), "%s: no hook: the places at %.1f", L->name, at(list).x);
    picture(man);
    CHECK(is(column, 0, 96) && fabsf(at(grey).x - 96.0f) < 1.0f && at(grey).x + at(grey).w >= 2240.0f, "%s: no hook: the manual's grey from %.1f", L->name, at(grey).x);
}

// Pages come and go in the same memory, and more of them than are remembered.
static void test_series()
{
    new_heap();
    const uint32_t p = page(), photo = make("mImageFace", p, 0, 0, 1, 1, true), panels = make("mHBox", p, 0, 0, 1920, 1080);
    const uint32_t left = make("mComposite", panels, 0, 0, 1920, 1080);
    make("mImageFace", left, 1.0625f, 0, 1.10417f, 1, true);
    make("mColorFace", left, -0.3125f, 0, 1.625f, 1, true);
    make("mColorFace", make("mComposite", panels, 0, 0, 1920, 1080), 0.475f, 0, 1, 1, true);
    const uint32_t bar = make("mComposite", panels, -1920, 40, 1920, 200), stripe = make("mColorFace", bar, 0, 0, 1, 1, true);
    make("mVBox", make("mSBox", p, 0, 0, 1920, 1080), 408, 220, 2256, 732);
    for (const float x : {-1920.0f, 1920.0f}) {        // the list of series; back from a race
        set_x(bar, x);
        for (int i = 0; i < 4; i++) picture(p);
        const Rect b = at(bar), t = at(stripe);
        CHECK(edges(photo) && (x < 0 ? b.x + b.w <= -320.0f && t.x + t.w <= -320.0f : b.x >= 2240.0f && t.x >= 2240.0f), "%s: the title bar waits at %.1f, its colour from %.1f to %.1f", L->name, b.x, t.x, t.x + t.w);
    }
    set_x(bar, 0);
    for (int i = 0; i < 4; i++) picture(p);
    CHECK(is(bar, 0, 1920), "%s: the title bar is in at %.1f", L->name, at(bar).x);
    // the special events: a photo over a backdrop of two halves; it comes, goes and comes again
    const uint32_t s = page(), back = make("mComposite", s, 0, 0, 1920, 1080), half = make("mImageFace", back, 0.5f, 0, 0.5f, 1, true), other = make("mImageFace", back, 0, 0, 0.5f, 1, true);
    const uint32_t kart = make("mImageFace", s, 0, 0, 1920, 1080), list = make("mSBox", s, 642, 800, 636, 138);
    for (int i = 0; i < 90; i++) {
        const float seen = i % 40 < 20 ? 1.0f : 0.0f;
        wf(kart + L->f.opacity, seen);
        picture(s);
        const Rect k = at(kart);
        CHECK((seen == 0.0f || (edges(kart) && fabsf(k.w / k.h - 16.0f / 9.0f) < 0.01f && k.y <= 0.0f && k.y + k.h >= 1080.0f)) && is(half, 960, 960) && is(other, 0, 960) && is(list, 642, 636),
              "%s: a special event's photo, %.1f %.1f, %.1f x %.1f", L->name, k.x, k.y, k.w, k.h);
    }
}

static void test_manual()
{
    new_heap();
    const uint32_t p = page(), behind = make("mSBox", p, 0, 0, 1920, 1080), photo = make("mImageFace", behind, 0, 0, 1, 1, true);
    const uint32_t g = make("mSBox", p, 0, 0, 1920, 1080), grey = make("mColorFace", g, 0.05f, 0, 0.95f, 1, true), list = make("mSBox", g, 848, 0, 1072, 1080);
    const uint32_t narrow = make("mSBox", p, 0, 0, 96, 1080);
    make("mSBox", p, 96, 0, 280, 1080);
    for (int i = 0; i < 4; i++) {
        picture(p);
        CHECK(at(photo).x <= -320.0f && at(photo).x + at(photo).w >= 2240.0f, "%s: the manual's picture from %.1f", L->name, at(photo).x);
        const Rect a = at(grey), n = at(narrow);
        CHECK(fabsf(n.x + n.w - a.x) < 3.0f && n.x <= -320.0f && a.x + a.w >= 2240.0f && is(list, 848, 1072), "%s: the manual's grey from %.1f to %.1f, the column to %.1f", L->name, a.x, a.x + a.w, n.x + n.w);
    }
}

// What only 1.00 has: blurs behind popups and dialogs, a sheet higher than the picture, the title's "5" loose in the strip's group,
// Profile 100 further left, the manual's page to read and the news.
static void test_first_release()
{
    new_heap();
    const uint32_t p = page(), g = make("mSBox", p, 0, 0, 1920, 1146), blur = make("mBlurFace", g, 0, 0, 1, 1, true), tint = make("mColorFace", g, 0, 0, 1, 1, true), sheet = make("mSBox", g, 168, 0, 1540, 1146);
    const auto before = heap();
    for (int i = 0; i < 4; i++) {
        picture(p);
        CHECK(edges(blur) && edges(tint) && is(sheet, 168, 1540) && at(sheet).h == 1146.0f, "%s: the garage's blur from %.1f, its tint from %.1f, the sheet at %.1f", L->name, at(blur).x, at(tint).x, at(sheet).x);
        CHECK(fabsf(at(blur).y) < 0.01f && fabsf(at(blur).h - 1080.0f) < 0.01f, "%s: the blur goes from %.1f to %.1f", L->name, at(blur).y, at(blur).y + at(blur).h);
    }
    setting(false);
    picture(p);
    CHECK(same_heap(heap(), before), "%s: switched off, the garage is as the game had it", L->name);
    setting(true);
    // a dialog's blur fades in; the shade over an event's upper half, before or after its blur; without one it stays
    const uint32_t d = page(), all = make("mBlurFace", d, 0, 0, 1920, 1080), window = make("mSBox", d, 500, 300, 900, 500);
    for (const float seen : {0.0f, 0.02f, 0.5f, 1.0f}) {
        wf(all + L->f.opacity, seen);
        picture(d);
        CHECK((seen > 0.0f ? edges(all) : rf(all + L->f.scale) == 1.0f) && rf(all + L->f.scale + 4) == 1.0f && is(window, 500, 900), "%s: a dialog's blur at %.2f from %.1f", L->name, seen, at(all).x);
    }
    for (const int first : {0, 1, 2}) {
        const uint32_t e = page(), up = make("mComposite", e, 0, 0, 1920, 1080), b0 = first == 0 ? make("mBlurFace", up, 0, 0, 1, 0.48611f, true) : 0;
        const uint32_t shade = make("mColorFace", up, 0, 0, 1, 0.48611f, true), b1 = first == 1 ? make("mBlurFace", up, 0, 0, 1, 0.48611f, true) : 0;
        make("mColorFace", up, 0, 0.81481f, 1, 0.18519f, true);
        for (int i = 0; i < 3; i++) picture(e);
        CHECK(first == 2 ? is(shade, 0, 1920) : edges(shade) && edges(b0 + b1) && at(b0 + b1).h < 530.0f, "%s: an event's shade %d from %.1f", L->name, first, at(shade).x);
    }
    // the title menu
    const uint32_t t = page(), top = make("mComposite", t, 0, 0, 1920, 1080), strip = make("mColorFace", top, 0, 0, 1, 0.12963f, true), sb = make("mSBox", t, 0, 0, 1920, 1080);
    const uint32_t five = make("mImageFace", top, 0.022917f, 0.037037f, 0.0375f, 0.081481f, true), other = make("mTextFace", top, 0.075f, 0.0324f, 0.20833f, 0.055556f, true);
    const uint32_t lines = make("mTextFace", top, 0.070833f, 0.033333f, 0.20833f, 0.055556f, true), clock = make("mHBox", sb, 1688, 0, 192, 80);
    wf(other + L->f.opacity, 0.0f);
    for (int i = 0; i < 3; i++) picture(t);
    CHECK(is(five, 44 - 320, 72) && is(lines, 136 - 320, 400) && is(clock, 2008, 192) && edges(strip), "%s: title, the 5 at %.1f, the lines at %.1f, the clock at %.1f", L->name, at(five).x, at(lines).x, at(clock).x);
    // GT Life's Profile
    const Home h = home();
    set_x(h.pane, -100);
    picture(h.page);
    CHECK(fabsf(at(h.select).x + at(h.select).w * 0.5f - 960.0f) < 1.0f, "%s: Profile's buttons at %.1f", L->name, at(h.select).x);
    // the manual's page to read over GT Life, and the news
    for (const bool news : {false, true}) {
        const uint32_t m = page(), bg = make("mSBox", m, 0, 0, 1920, 1080), photo = make("mImageFace", bg, 0, 0, 1, 1, true), grid = make("mColorFace", bg, 0, 0, 1, 1, true);
        const uint32_t faint = make("mImageFace", bg, 0, 0, 1, 0.85556f, true), logo = make("mImageFace", bg, 0.5875f, 0.8037f, 0.36042f, 0.055556f, true);
        const uint32_t pane = make("mSBox", m, 0, 0, 1920, 1080), shadow = news ? make("mColorFace", pane, 376, 0, 1544, 1080) : 0;
        for (int i = 0; i < 3; i++) picture(m);
        CHECK(edges(photo) && edges(grid) && edges(faint) && is(logo, 1128, 692), "%s: the manual's page %.1f %.1f %.1f, the logo %.1f", L->name, at(photo).x, at(grid).x, at(faint).x, at(logo).x);
        CHECK(!news || (fabsf(at(shadow).x - (376 - 322)) < 1.0f && at(shadow).x + at(shadow).w >= 2240.0f), "%s: the news' shade from %.1f", L->name, at(shadow).x);
    }
}

// Seasonal Events: the widgets as the game had them (2.11 with the Master Mod).
static void test_seasonal()
{
    new_heap();
    const uint32_t p = page(), back = make("mImageFace", p, 0, 0, 1920, 1080), a = make("mComposite", p, 0, 0, 1920, 1080);
    const uint32_t column = make("mComposite", a, 660, 0, 300, 1080), foot = make("mColorFace", a, 0, 880, 1920, 200), title = make("mTextFace", a, 40, 15, 640, 112);
    const uint32_t in = make("mComposite", a, 0, 0, 1920, 1080), cards = make("mIconBox", in, 0, 92, 1920, 864);
    const uint32_t bar = make("mHScrollbar", a, 0, 496, 1920, 88), l = make("mComposite", bar, 0, 0, 128, 88), r = make("mComposite", bar, 1792, 0, 128, 88);
    const uint32_t dots = make("mListBox", a, 150, 938, 1620, 40), one = make("mSBox", p, 0, 0, 1920, 1080), sides = make("mComposite", one, 0, 0, 1920, 1080), panel = make("mColorFace", sides, 840, 0, 1040, 1080);
    const uint32_t prizes = make("mComposite", sides, 120, 563, 683, 80), name = make("mTextFace", sides, 880, 154, 960, 46), buttons = make("mSBox", sides, 870, 606, 1002, 110);
    const uint32_t races = make("mSBox", one, 0, 715, 1920, 380), row_of = make("mIconBox", races, 84, 24, 1752, 212), bar2 = make("mHScrollbar", races, 0, 90, 1920, 88), r2 = make("mComposite", bar2, 1792, 0, 128, 88);
    const uint32_t sign = make("mImageFace", one, 100, 220, 384, 216), event = make("mTextFace", one, 60, 104, 768, 50);
    const uint32_t title2 = make("mTextFace", one, 40, 15, 640, 112);
    const uint32_t top = make("mSBox", p, -24, 0, 1920, 1080), row = make("mHBox", top, 713, 0, 1167, 80);
    wr(bar + L->f.cut_word, 0x80000000u);
    wr(cards + L->f.cut_word, 0x80000000u);
    wf(l + L->shift, -200);                            // the first events: nothing on the left
    bool cut = false;
    s_meanwhile = [&](uint32_t w) { if (w == cards || w == r) cut |= rd(w == r ? bar + L->f.cut_word : cards + L->f.cut_word) >> 31; };
    for (int i = 0; i < 3; i++) {
        picture(p);
        CHECK(edges(back) && edges(foot), "%s: Seasonal Events, backdrop at %.1f, foot at %.1f", L->name, at(back).x, at(foot).x);
        CHECK(is(title, -280, 640) && is(title2, -280, 640) && is(row, 1009, 1167), "%s: Seasonal Events, titles at %.1f, %.1f, row at %.1f", L->name, at(title).x, at(title2).x, at(row).x);
        CHECK(is(r, 2114, 128) && at(l).x + 128 < -320.0f && !cut, "%s: Seasonal Events, tabs at %.1f, %.1f, cut %d", L->name, at(l).x, at(r).x, cut);
        CHECK(is(column, 660, 300) && is(cards, 0, 1920) && is(dots, 150, 1620) && is(row_of, 84, 1752), "%s: Seasonal Events, the middle stays", L->name);
        CHECK(is(panel, 1160, 1040) && is(name, 1200, 960) && is(buttons, 1190, 1002) && is(r2, 2114, 128), "%s: a seasonal event, the panel at %.1f, buttons at %.1f, tab at %.1f", L->name, at(panel).x, at(buttons).x, at(r2).x);
        CHECK(is(prizes, -200, 683) && is(sign, -220, 384) && is(event, -260, 768), "%s: a seasonal event, prizes at %.1f, picture at %.1f, name at %.1f", L->name, at(prizes).x, at(sign).x, at(event).x);
        CHECK(rd(bar + L->f.cut_word) >> 31 && rd(cards + L->f.cut_word) >> 31, "%s: Seasonal Events, cut again after the drawing", L->name);
    }
    s_meanwhile = nullptr;
    setting(false);
    picture(p);
    CHECK(is(back, 0, 1920) && is(title, 40, 640) && is(row, 689, 1167) && is(r, 1792, 128) && is(panel, 840, 1040) && is(prizes, 120, 683), "%s: Seasonal Events, switched off", L->name);
    setting(true);
}

// A car's settings in the Tuning Shop as a whole, a part's window, and Arcade Mode's custom events.
static void test_settings()
{
    new_heap();
    const uint32_t p = page(), g = make("mSBox", p, 0, 0, 1920, 1080), texture = make("mImageFace", g, 0, 0, 1920, 1080);
    const uint32_t pl = make("mSBox", g, 0, 0, 420, 1080), pr = make("mSBox", g, 1280, 0, 640, 1080), head = make("mHBox", p, 0, 0, 1920, 1080), logo = make("mImageFace", head, 40, 10, 80, 80);
    const uint32_t body = make("mHBox", p, 0, 100, 1920, 980), kinds = make("mSBox", body, 0, 0, 400, 954), parts = make("mSBox", body, 440, 0, 800, 954), figures = make("mSBox", body, 1280, 0, 640, 980);
    const uint32_t upright = make("mTextFace", p, 20, 633, 486, 48);
    wr(g + L->f.cut_word, 0x80000000u);
    wr(body + L->f.cut_word, 0x80000000u);
    for (int i = 0; i < 3; i++) {
        picture(p);
        CHECK(is(pl, -321, 420) && is(kinds, -321, 400) && is(logo, -281, 80) && is(upright, -301, 486), "%s: a car's settings, the left at %.1f, %.1f, %.1f, %.1f", L->name, at(pl).x, at(kinds).x, at(logo).x, at(upright).x);
        CHECK(is(pr, 1601, 640) && is(figures, 1601, 640) && is(parts, 440, 800) && at(texture).w >= 1920.0f, "%s: a car's settings, the right at %.1f, %.1f, the parts at %.1f", L->name, at(pr).x, at(figures).x, at(parts).x);
        CHECK(rd(g + L->f.cut_word) >> 31 && rd(body + L->f.cut_word) >> 31, "%s: a car's settings, cut again after the drawing", L->name);
    }
    setting(false);
    picture(p);
    CHECK(is(pl, 0, 420) && is(kinds, 0, 400) && is(logo, 40, 80) && is(upright, 20, 486) && is(pr, 1280, 640) && is(figures, 1280, 640), "%s: a car's settings, switched off", L->name);
    setting(true);
    const uint32_t q = page(), b = make("mSBox", q, 0, 0, 1920, 1080), metal = make("mImageFace", b, 0, 100, 1920, 980), tint = make("mColorFace", b, 0, 100, 1920, 980), shade = make("mColorFace", b, 0, 100, 1920, 20);
    const uint32_t gears = make("mSBox", q, 400, 200, 1120, 700);
    for (int i = 0; i < 3; i++) {
        picture(q);
        CHECK(edges(metal) && edges(tint) && edges(shade) && fabsf(at(metal).y - 100.0f) < 0.6f && is(gears, 400, 1120), "%s: a part's window, the ground from %.1f, %.1f down, the tint %.1f, the shade %.1f", L->name, at(metal).x, at(metal).y, at(tint).x, at(shade).x);
    }
    const uint32_t c = page(), big = make("mImageFace", c, 420, 36, 1240, 264), low = make("mImageFace", c, 160, 729, 1600, 300), under = make("mSBox", c, 0, 774, 1920, 306), row = make("mIconBox", under, 0, 6, 1920, 192);
    wr(c + L->f.cut_word, 0x80000000u);
    wr(row + L->f.cut_word, 0x80000000u);
    bool cut = true;
    s_meanwhile = [&](uint32_t w) { if (w == row) cut = rd(row + L->f.cut_word) >> 31; };
    for (int i = 0; i < 3; i++) picture(c);
    CHECK(!cut && is(big, 420, 1240) && is(low, 160, 1600) && is(row, 0, 1920) && rd(row + L->f.cut_word) >> 31, "%s: custom events, the row cut %d", L->name, cut);
    s_meanwhile = nullptr;
}

static void test_sheets()
{
    new_heap();
    const uint32_t p = page(), g = make("mSBox", p, 0, 0, 1920, 1080), photo = make("mImageFace", g, 0, 0, 1, 1, true), s = make("mComposite", g, 1322, 0, 598, 444);
    const uint32_t under = make("mComposite", s, 0, 452, 598, 8), shade = make("mColorFace", under, 0.0301003f, 0, 1.01338f, 2, true), edge = make("mImageFace", under, 0.0351171f, 0, 1.08361f, 1, true);
    const uint32_t sheet = make("mImageFace", s, 0, 0, 1, 0.981982f, true), foot = make("mImageFace", s, 0, 0.981982f, 1.08361f, 0.018018f, true);
    make("mColorFace", p, 0, 0, 1920, 100);
    for (int i = 0; i < 4; i++) {
        picture(p);
        for (const uint32_t w : {under, shade, edge, sheet, foot}) CHECK(fabsf(at(w).x + at(w).w - 1920.0f) < 0.6f, "%s: a sheet's edge ends at %.1f", L->name, at(w).x + at(w).w);
        CHECK(is(sheet, 1322, 598) && at(photo).w >= 1920.0f, "%s: the sheet itself, %.1f", L->name, at(sheet).x);
    }
    setting(false);
    picture(p);
    CHECK(rf(edge + L->box + 8) == 1.08361f && rf(shade + L->box + 8) == 1.01338f && rf(foot + L->box + 8) == 1.08361f, "%s: switched off, the edges are the game's", L->name);
    setting(true);
}

static void test_arcade()
{
    new_heap();
    const uint32_t p = page(), list = make("mListBox3D", p, 1, 0, 1918, 1080);
    const uint32_t name = make("mTextFace", p, 0.052083f, 0.21667f, 0.35f, 0.14815f, true), text = make("mTextFace", p, 0.072917f, 0.36481f, 0.39583f, 0.21296f, true);
    const uint32_t modes = make("mComposite", p, 0, 774, 1920, 306);
    wr(list + L->f.cut_word, 0x80000001u);
    bool cut = true;
    s_meanwhile = [&](uint32_t w) { if (w == list) cut = rd(list + L->f.cut_word) >> 31; };
    for (int i = 0; i < 3; i++) {
        picture(p);
        CHECK(at(name).x < -200.0f && at(text).x < -160.0f && is(modes, 0, 1920), "%s: Arcade Mode, texts at %.1f, %.1f", L->name, at(name).x, at(text).x);
        CHECK(is(list, 1, 1918) && !cut && rd(list + L->f.cut_word) == 0x80000001u, "%s: Arcade Mode's photo at %.1f, cut %d", L->name, at(list).x, cut);
    }
    setting(false);
    picture(p);
    CHECK(is(list, 1, 1918) && cut, "%s: Arcade Mode's photo, switched off", L->name);
    setting(true);
    s_meanwhile = nullptr;
}
static void test_licence()
{
    new_heap();
    const uint32_t p = page(), a = make("mComposite", p, 0, 0, 1920, 1080), b = make("mComposite", a, 0, 0, 1920, 1080), c = make("mComposite", b, 0, 0, 1920, 1080);
    const uint32_t black = make("mColorFace", c, 0.0630208f, 0.1f, 0.03125f, 0.491667f, true), bar = make("mColorFace", c, 0, 0.1f, 0.0630208f, 0.491667f, true);
    const uint32_t low = make("mSBox", a, 0, 715, 1920, 365), shade = make("mColorFace", low, 0, 0, 1.27983f, 1, true), row = make("mComposite", low, 0, 41, 1920, 212);
    const uint32_t scroll = make("mHScrollbar", low, 0, -43, 1920, 88), back = make("mComposite", scroll, 0, 0, 128, 88), on = make("mComposite", scroll, 1792, 0, 128, 88);
    wr(scroll + L->f.cut_word, 0x80000000u);
    wf(back + L->shift, -200);                         // the first tests: nothing on the left
    bool cut = false;
    s_meanwhile = [&](uint32_t w) {
        if (w == on) cut = rd(scroll + L->f.cut_word) >> 31;
        if (w == scroll) { set_x(back, 0.0f); set_x(on, 1792.0f); }     // as the game's bar does in every picture
    };
    for (int i = 0; i < 4; i++) {
        picture(p);
        CHECK(at(bar).x <= -320.0f && is(black, 121, 60) && at(shade).x <= -320.0f && is(row, 0, 1920), "%s: licence tests, bar %.1f, shade %.1f", L->name, at(bar).x, at(shade).x);
        CHECK(is(on, 2114, 128) && !cut && rd(scroll + L->f.cut_word) >> 31, "%s: the tab on the right at %.1f", L->name, at(on).x);
        CHECK(at(back).x + 128 < -320.0f, "%s: the tab on the left at %.1f", L->name, at(back).x);
    }
    wf(back + L->shift, 0);
    picture(p);
    CHECK(is(back, -322, 128), "%s: the tab on the left at %.1f", L->name, at(back).x);
    s_meanwhile = nullptr;
    setting(false);
    picture(p);
    CHECK(get_x(on) == 1792.0f && get_x(back) == 0.0f && is(on, 1792, 128) && is(back, 0, 128), "%s: switched off, the tabs at %.1f, %.1f", L->name, get_x(back), get_x(on));
    setting(true);
}

static void test_photo()
{
    new_heap();
    const uint32_t p = page(), g = make("mComposite", p, 0, 0, 128, 128);
    const uint32_t right = make("mImageFace", g, 11.75f, 0, 3.25f, 8.4375f, true), left = make("mImageFace", g, 0, 0, 3.25f, 8.4375f, true);
    const uint32_t top = make("mImageFace", g, 3.25f, 0, 8.5f, 0.96875f, true), foot = make("mImageFace", g, 3.25f, 7.40625f, 8.5f, 1.03125f, true);
    make("mComposite", g, 390, 132, 1140, 700);
    const uint32_t black = make("mColorFace", g, 0, 0, 15, 8.4375f, true);
    show(black, false);
    const uint32_t keys = make("mSBox", p, 0, 0, 1920, 1080), row = make("mHBox", keys, 0, 0, 1920, 1080);
    const uint32_t names = make("mSBox", row, 54, 120, 212, 840), more = make("mSBox", row, 1654, 120, 212, 840);
    const uint32_t scene = make("mSceneFace", p, 0.2f, 0.17f, 0.6f, 0.55f, true);
    for (int i = 0; i < 5; i++) picture(p);
    Rect l = at(left), r = at(right);
    CHECK(l.x <= -320.0f && l.x > -326.0f && fabsf(l.x + l.w - 416.0f) < 1.0f, "%s: Photo Mode's plate, left %.1f to %.1f", L->name, l.x, l.x + l.w);
    CHECK(fabsf(r.x - 1504.0f) < 1.0f && r.x + r.w >= 2240.0f && r.x + r.w < 2246.0f, "%s: Photo Mode's plate, right %.1f to %.1f", L->name, r.x, r.x + r.w);
    CHECK(is(top, 416, 1088) && is(foot, 416, 1088) && at(names).x < -100.0f && at(more).x > 1800.0f, "%s: Photo Mode, names at %.1f and %.1f", L->name, at(names).x, at(more).x);
    CHECK(is(scene, 960 - 576 / (s_aspect * 9 / 16), 1152 / (s_aspect * 9 / 16), 2.0f), "%s: Photo Mode's picture %.1f, %.1f wide", L->name, at(scene).x, at(scene).w);
    wf(scene + L->box, 0); wf(scene + L->box + 4, 0); wf(scene + L->box + 8, 1); wf(scene + L->box + 12, 1);   // the finished photo
    for (int i = 0; i < 3; i++) picture(p);
    CHECK(gone(left) && gone(right) && edges(black), "%s: the finished photo has black beside it, %.1f", L->name, at(black).x);
}

// The box the direction keys' search cuts to: that of a page with pieces out at the edges is as wide as the picture.
static void test_keys()
{
    new_heap();
    s_top += 0x10000;                                  // (where no page was yet)
    const Home h = home();
    const uint32_t plain = page(), to = make("mSBox", 0, 0, 0, 0, 0);
    make("mSBox", plain, 600, 300, 200, 200);
    const auto once = [&](uint32_t w, bool up) {       // up: the holder is in r30 and the search in r27, else it is in r27
        const float box[4] = {0, 0, 1920, 1080};
        for (int i = 0; i < 4; i++) wf(to + 4 * i, box[i]);
        s_ctx->gpr[3] = HEAP + 0x40;                   // the search; with the holder in r27, r30 is another widget's
        s_ctx->gpr[27] = up ? HEAP + 0x40 : w;
        s_ctx->gpr[30] = up ? w : w == h.page ? plain : h.page;
        s_ctx->gpr[4] = to;
        const int done = gt5_pre_menu_nav_cut(s_ctx);
        CHECK(!done && rf(to + 4) == 0.0f && rf(to + 12) == 1080.0f, "%s: the keys' cut, the game goes on", L->name);
        return rf(to + 8) - rf(to) == 1920.0f && rf(to) == 0.0f ? 0 : rf(to) == -320.0f && rf(to + 8) == 2240.0f ? 1 : 2;
    };
    const auto cut = [&](uint32_t w) {                 // the game's calls: 2.11 has both, 2.01 the first, 1.00 the second
        const int a = once(w, true), b = once(w, false);
        CHECK(a == b, "%s: the keys' cut, %d with the holder in r30, %d in r27", L->name, a, b);
        return a;
    };
    CHECK(cut(h.page) == 0, "%s: the keys' cut before the first picture", L->name);
    picture(h.page);
    picture(plain);
    CHECK(cut(h.page) == 1 && cut(plain) == 0 && cut(h.grid) == 0, "%s: the keys' cut: %d, %d, %d", L->name, cut(h.page), cut(plain), cut(h.grid));
    setting(false);
    CHECK(cut(h.page) == 0, "%s: the keys' cut, switched off", L->name);
    setting(true);
    CHECK(cut(h.page) == 1, "%s: the keys' cut, on again", L->name);
    show(h.narrow, false);
    show(h.wide, false);
    show(h.row_box, false);
    for (const uint32_t w : {h.back, h.banner, h.color, h.foot, h.pane}) show(w, false);
    picture(h.page);
    CHECK(cut(h.page) == 0, "%s: the keys' cut when nothing is out", L->name);
    s_aspect = 16.0f / 9.0f;
    CHECK(cut(h.page) == 0, "%s: the keys' cut at 16:9", L->name);
    s_aspect = 64.0f / 27.0f;
}

static void test_memory()
{
    new_heap();
    const uint32_t start = s_top;
    for (int i = 0; i < 600; i++) {
        if (i % 3 == 0) { s_top = start; memset(vm_base + HEAP, 0, 0x40000); }
        for (int k = 0; k < i % 4; k++) make("mTextFace", 0, 0, 0, 10, 10);
        const Home h = home(i & 1);
        for (int j = 0; j < 3; j++) {
            picture(h.page);
            CHECK(is(h.narrow, -321, 96) && is(h.wide, -225, 280) && is(h.row, 1320, 880) && edges(h.foot), "%s: page %d: %.1f %.1f %.1f", L->name, i, at(h.narrow).x, at(h.row).x, at(h.foot).x);
        }
    }
    new_heap();
    std::vector<Home> all;
    for (int i = 0; i < 260; i++) all.push_back(home());
    for (int round = 0; round < 3; round++)
        for (const Home& h : all) {
            picture(h.page);
            CHECK(is(h.narrow, -321, 96) && is(h.row, 1320, 880) && edges(h.foot), "%s: one of 260 pages: %.1f %.1f %.1f", L->name, at(h.narrow).x, at(h.row).x, at(h.foot).x);
        }
    for (int i = 0; i < 1300; i++) {                   // new ones all the time: the oldest are forgotten
        const Home h = home();
        for (int j = 0; j < 2; j++) picture(h.page);
        CHECK(is(h.narrow, -321, 96) && is(h.row, 1320, 880) && edges(h.foot), "%s: new page %d: %.1f %.1f %.1f", L->name, i, at(h.narrow).x, at(h.row).x, at(h.foot).x);
    }
    // a page that is gone: its memory is something else's, which isn't written to
    new_heap();
    const Home h = home();
    picture(h.page);
    const uint32_t end = s_top;
    for (uint32_t e = h.page + 0x200; e < end; e += 4) wr(e, 0xBFA0C49Cu ^ e);
    const auto other = std::vector<unsigned char>(vm_base + h.page + 0x200, vm_base + end);
    wr(h.page + L->first, 0);
    for (int i = 0; i < 3; i++) picture(h.page);
    CHECK(other == std::vector<unsigned char>(vm_base + h.page + 0x200, vm_base + end), "%s: other memory is written to", L->name);
}

static float s_view[4] = {0, 0, 1920, 1080};
static void game_viewport(ppu_context* ctx)            // the answer: a script value with the numbers in an object of it
{
    const uint32_t v = HEAP + 0x100, o = HEAP + 0x200;
    for (int i = 0; i < 4; i++) wf(o + 0x10 + 4 * i, s_view[i]);
    wr(v + 0x14, o);
    wr((uint32_t)ctx->gpr[3], v);
    ctx->gpr[3] = 0;                                   // (a call leaves nothing of it)
}

static void test_cost()
{
    new_heap();
    const Home h = home();
    for (int i = 0; i < 40; i++) {                     // as many widgets as GT Life has
        const uint32_t b = make("mSBox", h.grid, 0, 0, 200, 200);
        for (int k = 0; k < 20; k++) make(k % 3 ? "mImageFace" : "mTextFace", b, (float)k, 0, 50, 50);
    }
    std::vector<double> us;
    gt5_menufill_start(&L->f, no_draw, wrap, nullptr);
    for (int i = 0; i < 4000; i++) {
        const auto a = std::chrono::steady_clock::now();
        s_ctx->gpr[3] = h.page;
        gt5_menufill_draw(s_ctx, false);
        us.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - a).count());
    }
    std::sort(us.begin(), us.end());
    printf("  %s: %u widgets, %.1f us a picture (one in ten more than %.1f)\n", L->name, (s_top - HEAP - 0x1000) / 0x200, us[us.size() / 2], us[us.size() * 9 / 10]);
}

static bool load(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    std::vector<unsigned char> b;
    unsigned char part[65536];
    for (size_t n; (n = fread(part, 1, sizeof part, f)) > 0;) b.insert(b.end(), part, part + n);
    fclose(f);
    const auto be = [&](size_t o, int k) { uint64_t v = 0; for (int i = 0; i < k; i++) v = v << 8 | b[o + i]; return v; };
    if (b.size() < 64 || be(0, 4) != 0x7F454C46) return false;
    for (int i = 0; i < (int)be(56, 2); i++) {
        const size_t p = (size_t)be(32, 8) + 56 * i;
        if (be(p, 4) == 1 && be(p + 32, 8)) memcpy(vm_base + (uint32_t)be(p + 16, 8), &b[(size_t)be(p + 8, 8)], (size_t)be(p + 32, 8));
    }
    return true;
}

// The code that makes getViewport known, as 2.11 has it: lis r4 / lis r5 / addi r4,name / addi r5,descriptor.
static void made_up_code()
{
    const uint32_t name = text("getViewport"), opd = s_data, code = 0x10100;
    s_data += 16;
    const auto ha = [](uint32_t v) { return (v + 0x8000) >> 16; };
    // an ELF header with one code and one data segment (gt5_find_segments reads it)
    const unsigned char id[16] = {0x7F, 'E', 'L', 'F', 2, 2, 1};
    memcpy(vm_base + 0x10000, id, 16);
    wr(0x10010, 0x00020015);
    wr(0x1001C, opd);
    wr(0x10024, 64);
    wr(0x10034, 0x00400038);
    wr(0x10038, 0x00020000);
    const uint32_t seg[2][3] = {{5, 0x10000, 0x10000}, {6, 0x01000000, 0x10000}};
    for (int i = 0; i < 2; i++) {
        const uint32_t p = 0x10040 + 56 * i;
        wr(p, 1); wr(p + 4, seg[i][0]); wr(p + 12, seg[i][1] - 0x10000); wr(p + 20, seg[i][1]); wr(p + 28, seg[i][1]); wr(p + 36, seg[i][2]); wr(p + 44, seg[i][2]);
    }
    wr(code, 0x3C800000u | ha(name));
    wr(code + 4, 0x3CA00000u | ha(opd));
    wr(code + 8, 0x38840000u | (name & 0xFFFF));
    wr(code + 12, 0x38A50000u | (opd & 0xFFFF));
    wr(code + 0x40, 0x4E800020);
    wr(opd, code + 0x40);
    wr(opd + 4, 0x01008000);
    function_table[0].addr = code + 0x40;
}

int main(int argc, char** argv)
{
    vm_base = (unsigned char*)calloc(1, (size_t)HEAP + HEAP_SIZE);     // (only what is touched takes memory)
    s_ctx = (ppu_context*)calloc(1, sizeof(ppu_context) + 64);
    s_ctx = (ppu_context*)(((uintptr_t)s_ctx + 63) & ~(uintptr_t)63);
    if (!vm_base) return 2;
    if (argc > 1) {
        if (!load(argv[1])) { printf("can't read %s\n", argv[1]); return 2; }
        const int rel = gt5_find_release();
        L = &kLayouts[rel == GT5_REL_EU100 || rel == GT5_REL_AS100 ? 0 : rel == GT5_REL_AS201 ? 1 : 2];
        for (const char* c : {"10mColorFace", "10mImageFace", "9mTextFace", "10mComposite", "5mHBox", "5mVBox", "5mSBox", "10mListBox3D", "11mRootWindow"})
            CHECK(gt5_find_vtable(c), "class %s", c);
        
        static const struct { int rel; uint32_t opd, code; } known[] = {
            {GT5_REL_EU100, 0x0181FB28, 0x00624854}, {GT5_REL_AS100, 0x0181FB28, 0x00624858}, {GT5_REL_211, 0x01749810, 0x0057671C},
            {GT5_REL_217, 0x01749818, 0x005782F0}, {GT5_REL_AS201, 0x019B57C0, 0x006BFFDC}};
        uint32_t opd = 0;
        for (const auto& k : known) if (k.rel == rel) { opd = k.opd; function_table[0].addr = k.code; }
        CHECK(opd && rd(opd) == function_table[0].addr, "getViewport's descriptor in %s", gt5_find_release_name());
        const uint32_t was = rd(opd);
        gt5_menufill_start(&L->f, game_draw, wrap, nullptr);
        CHECK(s_reg.count(opd) && s_reg.size() == 1 && rd(opd) == opd, "getViewport found in %s", gt5_find_release_name());
        printf("%s: getViewport %08X (%08X)\n", gt5_find_release_name(), opd, was);
        // the direction keys' cut: the game's calls of it, and the word there that says which register has what cuts
        static const struct { int rel; uint32_t cut, call, at, word; const char* what; } keys[] = {
            {GT5_REL_EU100, 0x00749A00, 0x0074A1B4, 0x0074A148, 0x7F63DB78, "r27 asked for its flag"},
            {GT5_REL_AS100, 0x00749A04, 0x0074A1B8, 0x0074A14C, 0x7F63DB78, "r27 asked for its flag"},
            {GT5_REL_AS201, 0x007EE5AC, 0x007EEE64, 0x007EED4C, 0xE81E0130, "flag of r30"},
            {GT5_REL_AS201, 0x007EE5AC, 0x007EEE64, 0x007EE758, 0x7C7B1B78, "r27 the search"},
            {GT5_REL_211, 0x0068E10C, 0x0068E49C, 0x0068E494, 0x7F63DB78, "up: r27 the search"},
            {GT5_REL_211, 0x0068E10C, 0x0069105C, 0x00691034, 0xE81B0138, "down: flag of r27"},
            {GT5_REL_217, 0x0068FCE0, 0x00690070, 0x00690068, 0x7F63DB78, "up: r27 the search"},
            {GT5_REL_217, 0x0068FCE0, 0x00692C30, 0x00692C08, 0xE81B0138, "down: flag of r27"}};
        int calls = 0;
        for (const auto& k : keys) {
            if (k.rel != rel) continue;
            calls++;
            CHECK(gt5_find_call_target(k.call) == k.cut && rd(k.at) == k.word, "the keys' cut in %s, %s: %08X calls %08X, %08X is %08X", gt5_find_release_name(), k.what, k.call, gt5_find_call_target(k.call), k.at, rd(k.at));
        }
        CHECK(calls, "the keys' cut in %s", gt5_find_release_name());
        printf("%s: %d checks, %d wrong\n", gt5_find_release_name(), s_checks, s_bad);
        return s_bad != 0;
    }
    made_up_code();
    for (const Layout& l : kLayouts) {
        L = &l;
        s_reg.clear();
        wr((uint32_t)0x01000000, rd(0x01000000));
        gt5_menufill_start(&l.f, game_draw, wrap, nullptr);
        CHECK(gt5_menufill_found() && s_reg.size() == 1, "%s: started, getViewport found", l.name);
        if (s_reg.empty()) break;
        const uint32_t opd = s_reg.begin()->first;
        void (*const view)(ppu_context*) = s_reg.begin()->second;
        test_home();
        new_heap();
        picture(home().page);
        s_ctx->gpr[3] = HEAP + 0x80;
        view(s_ctx);                                   // just after GT Life was drawn
        CHECK(rf(HEAP + 0x210) == -320.0f && rf(HEAP + 0x218) == 2560.0f && rf(HEAP + 0x21C) == 1080.0f, "%s: getViewport says %.0f, %.0f wide", l.name, rf(HEAP + 0x210), rf(HEAP + 0x218));
        s_view[2] = 640;
        s_ctx->gpr[3] = HEAP + 0x80;
        view(s_ctx);
        CHECK(rf(HEAP + 0x210) == 0.0f && rf(HEAP + 0x218) == 640.0f, "%s: another view stays", l.name);
        s_view[2] = 1920;
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        s_ctx->gpr[3] = HEAP + 0x80;
        view(s_ctx);
        CHECK(rf(HEAP + 0x210) == 0.0f && rf(HEAP + 0x218) == 1920.0f, "%s: getViewport in other menus: %.0f, %.0f wide", l.name, rf(HEAP + 0x210), rf(HEAP + 0x218));
        test_written_over();
        test_pages();
        test_replay();
        test_slid();
        test_tuning();
        test_series();
        test_manual();
        test_first_release();
        test_sheets();
        test_seasonal();
        test_settings();
        test_licence();
        test_arcade();
        test_photo();
        test_keys();
        test_memory();
        test_cost();
        wr(opd, function_table[0].addr);
        s_hooked = false;
        gt5_menufill_start(&l.f, game_draw, wrap, nullptr);
        test_no_hook();
        s_hooked = true;
        wr(opd, function_table[0].addr);
    }
    printf("%d checks, %d wrong\n", s_checks, s_bad);
    return s_bad != 0;
}
