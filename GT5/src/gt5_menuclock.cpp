// The menus' own clock: nothing in GT5's menus depends on how many pictures are drawn a second. GT5_MENU_CLOCK=0: as the
// game has it (then the menus aren't drawn above 60 either).
//
// GT5's races step by time already (gt5_highfps.cpp), and so does most of its menus: the scripts wait for a time, the
// animations are given the time since the last picture. A few things count pictures instead, sixty to the second: on a PC
// that reaches 40 they are slow, at 120 they would run twice as fast. Here each of them gets the time or the number of
// beats (refreshes, 59.94 a second) that the picture covers. At 60 pictures a second that is one, and everything is what
// the game does by itself: the numbers in its code are its own then, and nothing is called more or less often.
//
//   once a picture (MENU::MenuGameObject's start of one): how much it covers, and from it the numbers below
//   by a number in the game's code (one word each, read by nothing else)
//     bars, sliders, option rows, the text field, the tool tip, models: a part of the way that is left, every picture
//     loading bar: speed / 60 every picture
//     garage cards, chasing actors: a spring stepped by 1/60 s
//     showroom and paint room: their time step isn't shorter than 1/60 s, the paint room's not longer than 1/30 s
//   by its call
//     lists: the time step the menu's context has for them is app+0x1C, "refreshes a picture"
//     films: one refresh of film time a call: called for every beat (and a picture on the screen is given back no earlier
//     than with one call: film_keeps)
//     text cursor: shown in 15 pictures of 30: its count goes on by the beats
//     showroom and paint room: the car's own step (1/60 s, whatever the time step is): made for every beat; the held
//     buttons' counters: moved on by the beats
// Whole beats where a shorter step would be another result (the car's physics) or can't be made (a film's pictures, button
// repeat); the true time where the game's sum is a straight one. Above 60 the time is the distance between the evenly
// spaced starts of gt5_highfps.cpp, not the one measured.
//
// What stays at 60 steps a second at any rate: the scripts and the scrolling of a page, which the game steps in its vertical
// blank thread. Their speed is right; two pictures between two beats show them in the same place.
//
// Every place is known by class, slot and address for the five releases at hand (kLayout, kNumbers), the numbers of 2.11 and
// 2.17 by the instructions that load them: North America's copies have the same code and the numbers elsewhere. Another
// release is left alone, and so are the menus when one of the places isn't as expected: they count pictures as the game does
// and stay at 60 (races don't, gt5_highfps.cpp). Where only a number isn't, a mod's for instance, that thing alone counts
// pictures, and the menus stay at 60 as well. How they were found: wip_v0102\deck1221\mf\NOTES.md. Tested by
// GT5\linux\test_menuclock.cpp on each executable.
#include <atomic>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gt5_find.h"
#include "gt5_menuclock.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" volatile unsigned g_gt5_settings_gen;
// ps3recomp
extern "C" unsigned long long cellGcm_clock_us(void);
extern "C" unsigned cellGcm_refresh_us(void);
extern "C" int cellGcm_fast_beat_on(void);                  // cellGcmSys.c: a load's faster beats
// GT5\src
extern "C" uint32_t gt5_framerate_app(void);                // gt5_framerate.cpp: the application object, 0 = none
extern "C" int gt5_highfps_picture(double* start, double* before);   // gt5_highfps.cpp: 1 = more than 60 a second now
extern "C" void gt5_highfps_menu_begin(void);
extern "C" void gt5_highfps_menu_end(int may);
extern "C" void gt5_highfps_screen(void);

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

using gt5mc::Kind;

// What the search finds (GT5\linux\test_menuclock.cpp prints it for each executable).
enum { MC_BEGIN, MC_END, MC_LISTS, MC_SCENE, MC_PAINT, MC_FILM, MC_CARD, MC_CHASE, MC_CAR_READ, MC_CAR_STEP, MC_TEXT, MC_CALLS };
enum { MC_NUMBERS = 20 };
struct gt5_menuclock_places {
    uint32_t opd[MC_CALLS];        // descriptors
    uint32_t number[MC_NUMBERS];   // the words in the game's code, 0 = isn't what it should be
    uint32_t refreshes;            // display: refreshes counted at this picture's start (8 bytes)
    uint32_t lists;                // update context: the lists' time step
    uint32_t scene, pad;           // showroom's face: its object; there: sticks and buttons
    uint32_t chase_eased, chase_part;   // chasing actor: byte "eases, no spring" and the part of the way
    uint32_t blink;                // text field: its cursor's count of pictures
    uint32_t film_streams, film_queue;   // film: how many picture streams it has; the first one's queue of decoded pictures
};
extern "C" int gt5_menuclock_find(gt5_menuclock_places* out, const char** missing);

namespace {

// ---- where things are ------------------------------------------------------------------------------------------------

struct Layout { uint16_t slot[MC_CALLS]; uint16_t refreshes, lists, scene, pad, chase_eased, chase_part, blink, film_streams, film_queue; };
const char* const kClass[MC_CALLS] = {
    "N4MENU14MenuGameObjectE", "N4MENU14MenuGameObjectE", "17mUpdateContextPS3", "N6GTMENU10mSceneFaceE",
    "N6GTMENU14mPaintingBoothE", "9mMoviePS3", "N6GTMENU13mDynamicActorE", "11mChaseActor", "N9GTVehicle10CarControlE",
    "N9GTVehicle10CarControlE", "14mInputTextFace",
};
const char* const kWhat[MC_CALLS] = {
    "a menu picture's start", "a menu picture's end", "the lists' time step", "the showroom", "the paint room", "films",
    "the garage's cards", "chasing actors", "a car's step", "a car's step", "the text cursor",
};
const Layout kLayout[3] = {
    {{0x30, 0x38, 0x128, 0x238, 0x238, 0x20, 0x1C0, 0x1C0, 0x14, 0x18, 0x240}, 0x2A0, 0x2A4, 0x2B0, 0x330, 0x9C, 0xA8, 0xF38, 0x5E4, 0x6C0},   // 1.00
    {{0x30, 0x38, 0x12C, 0x220, 0x220, 0x24, 0x1C8, 0x1C8, 0x1C, 0x20, 0x228}, 0x2A0, 0x2BC, 0x21C, 0x710, 0xA4, 0xB0, 0xCA0, 0x664, 0x740},   // Asia 2.01
    {{0x30, 0x38, 0x12C, 0x224, 0x224, 0x24, 0x1C8, 0x1C8, 0x1C, 0x20, 0x22C}, 0x2B0, 0x2BC, 0x224, 0x710, 0xA4, 0xB0, 0xCA8, 0x664, 0x740},   // 2.11, 2.17
};
// (a release's column, its layout)
struct Release { int id, column, layout; };
const Release kRelease[] = {
    {GT5_REL_EU100, 0, 0}, {GT5_REL_AS100, 1, 0}, {GT5_REL_AS201, 2, 1}, {GT5_REL_211, 3, 2}, {GT5_REL_217, 4, 2}, {GT5_REL_JP211, 3, 2},
};
// Where a number is: its address, or for 2.11 and 2.17 the two instructions that load it.
struct Load { uint32_t lis, lfs; };
struct Number { const char* what; Kind kind; float is; uint32_t at[3]; Load by[2]; };
const Number kNumbers[] = {
    //                                       Europe 1.00  Asia 1.00   Asia 2.01    2.11                  2.17
    {"showroom", gt5mc::LEAST, 1.0f / 60, {0x0183FA5C, 0x0183FA58, 0x019D71CC}, {{0x0314BC, 0x0314C0}, {0x0314B4, 0x0314B8}}},
    {"paint room", gt5mc::LEAST, 1.0f / 60, {0x0183FCC0, 0x0183FCBC, 0x019D7494}, {{0x039A60, 0x039A64}, {0x039A58, 0x039A5C}}},
    {"paint room", gt5mc::MOST, 1.0f / 30, {0x0183FCC4, 0x0183FCC0, 0x019D7498}, {{0x039A48, 0x039A54}, {0x039A40, 0x039A4C}}},
    {"loading bar", gt5mc::PER, 60.0f, {0x018630E8, 0x018630E0, 0x019FCA84}, {{0x58B42C, 0x58B434}, {0x58D000, 0x58D008}}},
    {"loading bar", gt5mc::EASE, 0.01f, {0x018737A0, 0x01873798, 0x01A0E774}, {{0x96E650, 0x96E654}, {0x970794, 0x970798}}},
    {"loading bar", gt5mc::EASE, 0.3f, {0x018737A4, 0x0187379C, 0x01A0E778}, {{0x96E668, 0x96E66C}, {0x9707AC, 0x9707B0}}},
    {"text field", gt5mc::EASE, 0.2f, {0x01868908, 0x01868900, 0x01A02864}, {{0x678494, 0x6784A0}, {0x67A068, 0x67A074}}},
    {"garage card", gt5mc::MOVE, 1.0f / 60, {0x0183F154, 0x0183F150, 0x019D68A0}, {{0x0181C8, 0x0181D4}, {0x0181C0, 0x0181CC}}},
    {"chasing actor", gt5mc::MOVE, 1.0f / 60, {0x01866DC8, 0x01866DC0, 0x01A00AEC}, {{0x630A10, 0x630A1C}, {0x6325E4, 0x6325F0}}},
    {"scale bar", gt5mc::EASE, 0.3f, {0x01862238, 0x01862230, 0x019FBA30}, {{0x5519C4, 0x5519D4}, {0x553598, 0x5535A8}}},
    {"option row", gt5mc::EASE, 0.4f, {0x01863220, 0x01863218, 0x019FCBBC}, {{0x58CC64, 0x58CC6C}, {0x58E838, 0x58E840}}},
    {"option row", gt5mc::STEP, 0.1f, {0x0186321C, 0x01863214, 0x019FCBB8}, {{0x58CC1C, 0x58CC24}, {0x58E7F0, 0x58E7F8}}},
    {"slider", gt5mc::EASE, 0.4f, {0x01867734, 0x0186772C, 0x01A015D8}, {{0x64670C, 0x646710}, {0x6482E0, 0x6482E4}}},
    {"model", gt5mc::EASE, 0.05f, {0x0186803C, 0x01868034, 0x01A01F30}, {{0x6641A4, 0x6641B0}, {0x665D78, 0x665D84}}},
    {"tool tip", gt5mc::EASE, 0.1f, {0x0186116C, 0x01861164, 0x019FA63C}, {{0x51C1D8, 0x51C1E4}, {0x51DDAC, 0x51DDB8}}},
    {"tool tip", gt5mc::EASE, 0.3f, {0x01861170, 0x01861168, 0x019FA640}, {{0x51C1EC, 0x51C200}, {0x51DDC0, 0x51DDD4}}},
};
const int kCount = (int)(sizeof kNumbers / sizeof kNumbers[0]);
static_assert(kCount <= MC_NUMBERS, "more numbers than places");

// The display object, from the application: its own clock ({..., +0x30 when, +0x38 microseconds since the last picture}).
const uint32_t kDisplay = 0x9C, kSince = 0x190 + 0x38;
const uint32_t kInterval = 0x1C;               // application: refreshes a picture, what the button repeat counts by
// Sticks and buttons of the showroom: three repeat counters (down to 0 by kInterval), four of held directions (up to 60).
const uint32_t kRepeat = 0x4C, kHeld = 0x58;
// A film's queue of decoded pictures, a ring: where the first one is, how many there are, the array, an entry's size, the
// array's length. In an entry: how often the film was asked since this one was shown.
const uint32_t kFirst = 8, kCountOf = 0xC, kArray = 0x10, kEntry = 0x14, kLength = 0x18, kAge = 0x14;

// ---- guest memory -----------------------------------------------------------------------------------------------------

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
uint64_t rd64(uint32_t ea) { return (uint64_t)rd32(ea) << 32 | rd32(ea + 4); }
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
void wrf(uint32_t ea, double v) { wr32(ea, bits((float)v)); }
bool guest_ok(uint32_t ea, uint32_t len) { return ea >= 0x10000u && !(ea & 3) && ea + len > ea && ea + len <= 0xD0000000u; }

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

gt5_menuclock_places s_at;
void (*s_fn[MC_CALLS])(ppu_context*);

void run(int which, ppu_context* ctx)
{
    s_fn[which](ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

// What a caller sets for a call, to make the same one again (a function doesn't keep it).
struct Call {
    uint64_t gpr[9], lr;           // r2 .. r10
    double fpr[4];                 // f1 .. f4
    explicit Call(const ppu_context* c) : lr(c->lr)
    {
        memcpy(gpr, &c->gpr[2], sizeof gpr);
        memcpy(fpr, &c->fpr[1], sizeof fpr);
    }
    void put(ppu_context* c) const
    {
        memcpy(&c->gpr[2], gpr, sizeof gpr);
        memcpy(&c->fpr[1], fpr, sizeof fpr);
        c->lr = lr;
    }
};
void times(int which, ppu_context* ctx, int n)
{
    if (n <= 0) return;
    const Call call(ctx);
    run(which, ctx);
    while (--n > 0) {
        call.put(ctx);
        run(which, ctx);
    }
}

// ---- this picture (the drawing thread's) --------------------------------------------------------------------------------

bool wanted()                      // GT5_MENU_CLOCK, live
{
    static unsigned gen = ~0u;
    static bool on = true;
    const unsigned g = g_gt5_settings_gen;
    if (gen != g) {
        gen = g;
        on = gt5_setting_float("GT5_MENU_CLOCK", 1.0) != 0.0;
    }
    return on;
}

gt5mc::Clock s_clock;
gt5mc::Picture s_pic;              // what the picture being made covers
bool s_right;                      // everything here counts by it (GT5_MENU_CLOCK is on)
bool s_all;                        // every number was as expected, so nothing in the menus is left counting pictures
bool s_may;                        // both: the menus may be drawn at any rate
uint32_t s_word[MC_NUMBERS];       // what each number is now

void numbers(const gt5mc::Picture& p, bool on)
{
    for (int i = 0; i < kCount; i++) {
        if (!s_at.number[i]) continue;
        const Number& n = kNumbers[i];
        bool at60 = false;
        const double v = gt5mc::number(n.kind, n.is, p, &at60);
        const uint32_t w = !on || at60 ? bits(n.is) : bits((float)v);
        if (w != s_word[i]) { wr32(s_at.number[i], w); s_word[i] = w; }
    }
}

// Now and then a line for the log, when pictures covered more than a beat.
void say(const gt5mc::Picture& p)
{
    static unsigned n, longer, beats;
    static unsigned long long t0;
    static const char* const e = getenv("PS3_FRAME_LOG");
    n++;
    if (!p.fast && p.beats > 1) { longer++; beats += p.beats; }
    const unsigned long long now = cellGcm_clock_us();
    if (now - t0 < 60000000ull) return;
    if (t0 && longer * 20u > n && !(e && *e == '0'))
        fprintf(stderr, "[menu-clock] %u of %u pictures in %.0f s took %.1f refreshes on average: menus and films were moved on by as many\n",
                longer, n, (now - t0) / 1e6, (double)beats / longer);
    t0 = now;
    n = longer = beats = 0;
}

void begin(ppu_context* ctx)
{
    gt5_highfps_menu_begin();
    const uint32_t app = gt5_framerate_app(), display = app ? rd32(app + kDisplay) : 0;
    s_right = wanted();
    s_may = s_right && s_all;
    s_pic = gt5mc::Picture();
    if (guest_ok(display, 0x400)) {
        const uint64_t refreshes = rd64(display + s_at.refreshes);
        double start = 0.0, before = 0.0;
        if (!s_right || cellGcm_fast_beat_on()) s_pic = s_clock.as_it_is(refreshes);
        else if (gt5_highfps_picture(&start, &before)) {
            s_pic = s_clock.fast(refreshes, (start - before) / (double)cellGcm_refresh_us());
            // The game measured when its thread happened to run; what is drawn goes by the even starts.
            const uint32_t us = (uint32_t)((uint64_t)(start + 0.5) - (uint64_t)(before + 0.5));
            wr32(display + kSince, 0);
            wr32(display + kSince + 4, us);
        } else s_pic = s_clock.slow(refreshes);
    }
    numbers(s_pic, s_right);
    say(s_pic);
    run(MC_BEGIN, ctx);
}

void end(ppu_context* ctx)
{
    run(MC_END, ctx);
    gt5_highfps_menu_end(s_may ? 1 : 0);
}

bool one() { return !s_pic.fast && s_pic.beats == 1; }

// ---- what goes by its call -----------------------------------------------------------------------------------------------

// The update context's step: its two time steps have just been written, seconds and "refreshes a picture".
void lists(ppu_context* ctx)
{
    const uint32_t context = (uint32_t)ctx->gpr[3];
    if (!one() && guest_ok(context, 0x300)) wrf(context + s_at.lists, s_pic.time);
    run(MC_LISTS, ctx);
}

thread_local int s_car_steps = -1;      // while the showroom or the paint room makes its step: how many of its cars'

template <int WHICH>
void room(ppu_context* ctx)
{
    if (!s_may) gt5_highfps_screen();        // it counts pictures: 60 a second while it is drawn
    if (one()) { run(WHICH, ctx); return; }
    if (WHICH == MC_SCENE) {
        // Its sticks and buttons are looked at inside: each counter is moved there by one picture (the repeat's by app+0x1C),
        // so by the rest of the beats before.
        const uint32_t face = (uint32_t)ctx->gpr[3], scene = guest_ok(face, 0x400) ? rd32(face + s_at.scene) : 0;
        const uint32_t pad = scene + s_at.pad, app = gt5_framerate_app();
        if (guest_ok(scene, 0x1000) && app) {
            const int32_t interval = (int32_t)rd32(app + kInterval);
            for (uint32_t i = 0; i < 3; i++) wr32(pad + kRepeat + 4 * i, rd32(pad + kRepeat + 4 * i) + (uint32_t)(interval - s_pic.beats));
            for (uint32_t i = 0; i < 4; i++) wr32(pad + kHeld + 4 * i, rd32(pad + kHeld + 4 * i) + (uint32_t)(s_pic.beats - 1));
        }
    }
    s_car_steps = s_pic.beats;
    run(WHICH, ctx);
    s_car_steps = -1;
}

// A car's step is two calls, "read" and "step 1/60 s". The race's thread makes its own through here as they are.
void car_read(ppu_context* ctx)
{
    if (s_car_steps != 0) run(MC_CAR_READ, ctx);
}
void car_step(ppu_context* ctx)
{
    const int n = s_car_steps;
    if (n == 0) return;
    const Call step(ctx);
    run(MC_CAR_STEP, ctx);
    for (int i = 1; i < n; i++) {
        step.put(ctx);
        ctx->gpr[2] = rd32(s_at.opd[MC_CAR_READ] + 4);
        run(MC_CAR_READ, ctx);
        step.put(ctx);
        run(MC_CAR_STEP, ctx);
    }
}

// The graphics card reads a picture's textures until the end of the NEXT picture: the game hands a picture's commands over
// at the start of the next one and waits for them at its end. A film gives a decoded picture back by its calls: the one it
// shows has the age 1, the first call that has gone on to another makes that 2, the call after it frees it and the decoder
// writes the next one there. With one call a picture that is two pictures after it was last drawn, just late enough; with
// two calls in one picture the decoder would write into what the card still draws. So the calls between a picture's first
// and its last don't make anything older: what is 2 goes back to 1 before each. (With no call in some pictures, above 60,
// it takes longer than two, never less.) Nothing else in the film's own sums changes. Only this thread sets and frees by
// the ages. false: the queue isn't as expected.
bool film_keeps(uint32_t film)
{
    if (!guest_ok(film, 0x800)) return false;
    if ((int32_t)rd32(film + s_at.film_streams) <= 0) return true;        // no pictures yet
    const uint32_t queue = rd32(film + s_at.film_queue);
    if (!guest_ok(queue, kLength + 4)) return false;
    const uint32_t first = rd32(queue + kFirst), n = rd32(queue + kCountOf), array = rd32(queue + kArray), size = rd32(queue + kEntry),
                   length = rd32(queue + kLength);
    if (!length || length > 64 || first >= length || n > length || size < kAge + 4 || size > 0x100 || !guest_ok(array, size * length)) return false;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t age = array + (first + i) % length * size + kAge;
        if (rd32(age) == 2) wr32(age, 1);
    }
    return true;
}
void film(ppu_context* ctx)
{
    if (!s_may) gt5_highfps_screen();
    int n = s_pic.beats;
    if (n <= 0) return;
    const uint32_t self = (uint32_t)ctx->gpr[3];
    const Call call(ctx);
    run(MC_FILM, ctx);
    while (--n > 0 && film_keeps(self)) {
        call.put(ctx);
        run(MC_FILM, ctx);
    }
}

void card(ppu_context* ctx) { times(MC_CARD, ctx, moves(s_pic)); }

void chase(ppu_context* ctx)
{
    const int n = moves(s_pic);
    const uint32_t actor = (uint32_t)ctx->gpr[3];
    if (one() || !guest_ok(actor, 0x100) || !vm_base[actor + s_at.chase_eased]) { times(MC_CHASE, ctx, n); return; }
    const uint32_t part = rd32(actor + s_at.chase_part), ours = bits((float)gt5mc::part_of(rdf(actor + s_at.chase_part), s_pic, n));
    wr32(actor + s_at.chase_part, ours);
    times(MC_CHASE, ctx, n);
    if (rd32(actor + s_at.chase_part) == ours) wr32(actor + s_at.chase_part, part);
}

// The cursor shows in 15 of 30 pictures. Its count goes on by one inside, and from 29 to 0; here by the beats. (The newer
// releases count only in the first of two passes over a picture: what hasn't gone on isn't touched.)
void text(ppu_context* ctx)
{
    const uint32_t count = (uint32_t)ctx->gpr[3] + s_at.blink;
    if (one() || !guest_ok(count, 4)) { run(MC_TEXT, ctx); return; }
    const uint32_t before = rd32(count);
    run(MC_TEXT, ctx);
    if (before < 30 && rd32(count) != before) wr32(count, (before + (uint32_t)s_pic.beats) % 30);
}

void (*const kWrapper[MC_CALLS])(ppu_context*) = {begin, end, lists, room<MC_SCENE>, room<MC_PAINT>, film, card, chase, car_read, car_step, text};

// ---- start ----------------------------------------------------------------------------------------------------------------

bool s_in;
char s_why[160];                   // what isn't as expected, for the log

void loaded()
{
    static bool done;
    if (done) return;
    done = true;
    const char* missing = nullptr;
    if (!gt5_menuclock_find(&s_at, &missing)) snprintf(s_why, sizeof s_why, "not as expected in this game version: %s", missing ? missing : "something");
    for (int i = 0; i < MC_CALLS && !*s_why; i++)
        if (!(s_fn[i] = lifted(rd32(s_at.opd[i])))) snprintf(s_why, sizeof s_why, "not in the lifted code: %s (0x%08X)", kWhat[i], rd32(s_at.opd[i]));
    if (*s_why) {
        fprintf(stderr, "[menu-clock] menus count pictures as the game does, %s\n", s_why);
        return;
    }
    s_all = true;
    for (int i = 0; i < kCount; i++) {
        s_word[i] = s_at.number[i] ? rd32(s_at.number[i]) : 0;
        if (s_at.number[i]) continue;
        s_all = false;
        fprintf(stderr, "[menu-clock] the %s counts pictures as the game does: its number isn't as expected\n", kNumbers[i].what);
        if (!*s_why) snprintf(s_why, sizeof s_why, "a number isn't as expected, the %s's (a mod?)", kNumbers[i].what);
    }
    // The descriptor's own address stands in for the function: the vtable call lands in the wrapper.
    for (int i = 0; i < MC_CALLS; i++) {
        ppu_register_function(s_at.opd[i], kWrapper[i]);
        wr32(s_at.opd[i], s_at.opd[i]);
    }
    s_in = true;
}

const int s_loaded = (ps3_on_loaded(loaded), 0);

// A descriptor that only this class uses (a wrapper on a shared one would be called for other objects too).
bool own(uint32_t opd)
{
    const gt5_find_segs* s = gt5_find_segments();
    const uint32_t a = opd ? gt5_find_word(opd, s->data_lo, s->data_hi) : 0;
    return a && !gt5_find_word(opd, a + 4, s->data_hi);
}

// Where a number is in a release (a column of kNumbers), its code `back` bytes further back; 0 = isn't what it should be.
uint32_t place(const Number& n, int column, uint32_t back)
{
    uint32_t at;
    if (column < 3) at = n.at[column];
    else {
        const Load& by = n.by[column - 3];
        const uint32_t hi = gt5_find_rd32(by.lis - back), lo = gt5_find_rd32(by.lfs - back);
        // lis rX,hi and lfs f,lo(rX)
        if (hi >> 26 != 15 || (hi >> 16 & 31) || lo >> 26 != 48 || (lo >> 16 & 31) != (hi >> 21 & 31)) return 0;
        at = (hi << 16) + (uint32_t)(int32_t)(int16_t)lo;
    }
    return gt5_find_rd32(at) == bits(n.is) ? at : 0;
}

}  // namespace

// gt5_highfps.cpp asks once at the start, whichever of the two comes first. 2: the menus can be drawn at any rate. 1: they
// can't, but their screens say when they are drawn (gt5_highfps_screen, gt5_highfps_menu_end). 0: nothing here is in the
// game's way, and nothing says so. *why: what is in the way, for the log.
extern "C" int gt5_menuclock_ready(const char** why)
{
    loaded();
    *why = s_why;
    if (!s_in) return 0;
    if (!s_all) return 1;
    if (gt5_setting_float("GT5_MENU_CLOCK", 1.0) != 0.0) return 2;
    *why = "GT5_MENU_CLOCK=0";
    return 1;
}

// Every place, or 0 and the name of the first one that isn't as expected. Reads the executable only.
extern "C" int gt5_menuclock_find(gt5_menuclock_places* out, const char** missing)
{
    gt5_menuclock_places p;
    memset(&p, 0, sizeof p);
    *missing = nullptr;
    const int id = gt5_find_release();
    const Release* r = nullptr;
    for (const Release& x : kRelease) if (x.id == id) r = &x;
    if (!r) { *out = p; *missing = "the version itself"; return 0; }
    const Layout& l = kLayout[r->layout];
    for (int i = 0; i < MC_CALLS; i++) {
        const uint32_t vt = gt5_find_vtable(kClass[i]);
        const uint32_t opd = vt ? gt5_find_slot_opd(vt, l.slot[i] / 4) : 0;
        if (gt5_find_opd_code(opd) && own(opd)) p.opd[i] = opd;
        else if (!*missing) *missing = kWhat[i];
    }
    p.refreshes = l.refreshes; p.lists = l.lists; p.scene = l.scene; p.pad = l.pad;
    p.chase_eased = l.chase_eased; p.chase_part = l.chase_part; p.blink = l.blink;
    p.film_streams = l.film_streams; p.film_queue = l.film_queue;
    // A mod may have changed one of the numbers: that one stays as the mod has it.
    for (int i = 0; i < kCount; i++) {
        p.number[i] = place(kNumbers[i], r->column, 0);
        if (!p.number[i] && id == GT5_REL_JP211) p.number[i] = place(kNumbers[i], r->column, GT5_JP211_BACK);
    }
    *out = p;
    return !*missing;
}
