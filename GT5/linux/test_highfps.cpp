// test_highfps.cpp - Frame rate above 60 (gt5_highfps.cpp) without the game:
//   - the arithmetic by itself (gt5_highfps.h);
//   - with an executable given: the search, then the real wrappers around stand-ins for the game's functions, in a made-up
//     race on a made-up clock: a race thread that makes a step every beat, a drawing thread that takes two states, and a car
//     whose drawn places are compared with where it was at the time;
//   - the hand-over with two real threads as fast as they can, and the game's script on a third;
//   - all of it again where the menus' clock (gt5_menuclock.cpp) isn't in or only reports: races are what they were.
// Build (from GT5/linux, ps3recomp beside GT5): clang++ -std=c++20 -O2 -pthread -I../src -I../../ps3recomp/runtime/ppu
//   -I../../ps3recomp/include test_highfps.cpp ../src/gt5_highfps.cpp ../src/gt5_find.cpp -o test_highfps
// Run: test_highfps [<EBOOT.elf>], once for each release. Exit 0 = everything right.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "gt5_find.h"
#include "gt5_highfps.h"
#include "ppu_context.h"

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
struct gt5_highfps_places {
    uint32_t step, take, end, held, car, car_status, camera_vt, org_vt;
};

static const double P = 16683.0;

static int s_bad, s_checks;
#define CHECK(ok, ...) do { s_checks++; if (!(ok)) { s_bad++; printf("  WRONG (line %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// ---- the runtime and the rest of GT5\src, by hand -------------------------------------------------------------------

static std::function<void()> s_time;          // the made-up clock: runs what is due
static std::atomic<uint64_t> s_now{1000000}, s_beat_t{1000000};
static bool s_real;                            // two real threads: the clock is the PC's
static std::map<uint32_t, void (*)(ppu_context*)> s_reg;
static void (*s_loaded_fn)(void);
static void (*s_changed)(const char*, const char*, const char*, void*);
static int s_want, s_ready_calls;
static int s_want_menu = -2;                   // -2: the same as a race
static unsigned s_rate_us;
static uint32_t s_app_ea;
static long long s_view_age = 0;
static int s_fast_beat;
static int s_menus = 2;                        // what the menus' clock can do: 2 any rate, 1 it only reports, 0 it isn't in

extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
void ps3_on_loaded(void (*fn)(void)) { s_loaded_fn = fn; }
void ppu_register_function(uint64_t a, void (*fn)(ppu_context*)) { s_reg[(uint32_t)a] = fn; }
void gt5_settings_on_change(const char*, void (*fn)(const char*, const char*, const char*, void*), void*) { s_changed = fn; }
unsigned long long cellGcm_clock_us(void)
{
    if (s_real) return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    s_now++;
    if (s_time) s_time();
    return s_now;
}
unsigned long long cellGcm_beat_time_us(void) { return s_beat_t; }
unsigned cellGcm_refresh_us(void) { return 16683; }
int ps3_host_sleep_on(void*, unsigned us)
{
    for (unsigned i = 0; i < us; i++) { s_now++; if (s_time) s_time(); }
    s_now += 350;                              // a timer is late
    if (s_time) s_time();
    return 0;
}
int rsx_high_rate_want(void) { return s_want; }
int rsx_high_rate_want_menu(void) { return s_want_menu == -2 ? s_want : s_want_menu; }
void gt5_telemetry_org_seen(uint32_t) {}
int rsx_high_rate_asked(void) { return s_want != 0; }
void rsx_high_rate_set(unsigned us) { s_rate_us = us; }
void rsx_high_rate_ready(void) { s_ready_calls++; }
uint32_t gt5_framerate_app(void) { return s_app_ea; }
long long gt5_race_view_age_ms(void) { return s_view_age; }
int cellGcm_fast_beat_on(void) { return s_fast_beat; }
int gt5_menuclock_ready(const char** why) { *why = s_menus == 2 ? "" : "the test's reason"; return s_menus; }

int gt5_highfps_find(gt5_highfps_places* out, const char** missing);
int gt5_highfps_screens(uint32_t out[3]);
void gt5_highfps_interval(int before);
void gt5_highfps_beat(void);
void gt5_highfps_camera(uint32_t status);
unsigned gt5_highfps_serial(void);
int gt5_highfps_late(void);
void gt5_highfps_hold(int at60);
void gt5_highfps_screen(void);
void gt5_highfps_menu_begin(void);
void gt5_highfps_work_read(unsigned long long* us, unsigned* pictures, unsigned* steps, unsigned* menu_pictures);
void gt5_highfps_menu_end(int may);
int gt5_highfps_picture(double* start, double* before);
}

static uint32_t rd(uint32_t ea) { const unsigned char* p = vm_base + ea; return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void wr(uint32_t ea, uint32_t v) { for (int i = 0; i < 4; i++) vm_base[ea + i] = (unsigned char)(v >> (24 - 8 * i)); }
static float rf(uint32_t ea) { const uint32_t u = rd(ea); float f; memcpy(&f, &u, 4); return f; }
static void wf(uint32_t ea, double d) { const float f = (float)d; uint32_t u; memcpy(&u, &f, 4); wr(ea, u); }

// ---- the arithmetic -------------------------------------------------------------------------------------------------

static gt5hf::Pose pose(double x, double y = 0, double z = 0, double yaw_deg = 0)
{
    gt5hf::Pose p = {};
    const double h = yaw_deg * 3.14159265358979 / 360.0;
    p.q[1] = (float)sin(h); p.q[3] = (float)cos(h);
    p.p[0] = (float)x; p.p[1] = (float)y; p.p[2] = (float)z;
    return p;
}

static void arithmetic()
{
    using namespace gt5hf;
    {   // evenly spaced starts, whatever the drawing takes, as long as it fits
        Slots s;
        double now = 1e6, last = 0;
        unsigned r = 1;
        for (int i = 0; i < 500; i++) {
            r = r * 1103515245u + 12345u;
            const double at = s.next(now, 6944.4);
            CHECK(at >= now, "a start in the past");
            if (i > 1) CHECK(fabs(at - last - 6944.4) < 0.01, "start %d: %.1f us after the last", i, at - last);
            last = at;
            now = at + 3000 + (r >> 16) % 3500;
        }
        // one slow picture: the later ones are back on the same places
        const double g = s.grid;
        now = s.last + 6944.4 + 2000;
        const double a = s.next(now, 6944.4);
        CHECK(a == now, "a late picture starts at once");
        const double b = s.next(now + 3000, 6944.4);
        CHECK(fabs(b - g - 2 * 6944.4) < 0.01, "back on the grid after a slow picture: %.1f", b - g);
        // a load: counted from its end
        now = s.last + 400000;
        CHECK(s.next(now, 6944.4) == now, "after a load it starts at once");
        CHECK(fabs(s.next(now + 100, 6944.4) - now - 6944.4) < 0.01, "and goes on from there");
        CHECK(s.next(now + 100, 1.0) >= now + 100, "no limit: no wait");
    }
    {   // the moment a picture shows, when pictures come as they are ready
        Even e;
        double at = 1e6;
        for (int i = 0; i < 600; i++, at += 8000.0) CHECK(fabs(e.next(at) - at) < 0.01, "evenly spaced: shown as it is");
        // Uneven ones (7.1, 9.8, 8.0 and 11.3 ms over and over; made-up ones round 9 ms; a long one now and then): the time between
        // two pictures on the screen against the movement between them. One is on the screen when its drawing ends, and then the next begins.
        for (int kind = 0; kind < 3; kind++) {
            static const double four[4] = {7100, 9800, 8000, 11300};
            double plain = 0, even = 0, was = 0, work = 0, last = 0, most = 0, behind = 0;
            unsigned r = 5;
            const int n = 4000;
            e.reset();
            at = 1e6;
            for (int i = 0; i < n; i++) {
                const double m = e.next(at);
                CHECK(m <= at && m >= at - 8000.0 && (!i || m > last), "picture %d: in order, never ahead, 8 ms behind at most (%.0f)", i, at - m);
                double w = four[i & 3];
                if (kind) { double s = 0; for (int k = 0; k < 6; k++) { r = r * 1103515245u + 12345u; s += (r >> 16 & 1023) / 1023.0 - 0.5; } w = 9000 + 1800 * s; }
                if (kind == 2 && i % 50 == 49) w += 14000;
                if (i > 20) { const double p = w - work, q = (at + w) - was - (m - last); plain += p * p; even += q * q; behind += at - m; }
                most = fmax(most, at - m);
                last = m; was = at + w; work = w; at += w;
            }
            plain = sqrt(plain / (n - 21)); even = sqrt(even / (n - 21));
            printf("  uneven pictures, %s: the movement is off by %.2f ms from picture to picture, %.2f before; %.1f ms behind on average, %.1f at most\n",
                   kind == 0 ? "7.1 9.8 8.0 11.3 ms" : kind == 1 ? "9 ms, give or take" : "with a long one now and then", even / 1000, plain / 1000, behind / (n - 21) / 1000, most / 1000);
            CHECK(even < plain * 0.9 && behind / (n - 21) < 1500.0, "the movement is more even than by the pictures' beginnings: %.0f of %.0f", even, plain);
        }
    }
    {   // the race beside the drawing: real time, slow, a hitch, a slow start, slow without the drawing's doing
        const auto run = [](Behind& b, double& t, double speed, int steps, bool high = true, int hitch = -1) {
            for (int i = 0; i < steps; i++) { t += P / speed + (i == hitch ? 400000.0 : 0.0); if (b.step(t, P, high)) return i + 1; }
            return 0;
        };
        Behind b;
        double t = 1e6;
        CHECK(!run(b, t, 1.0, 6000), "a race at real time isn't behind");
        CHECK(!run(b, t, 0.97, 6000), "nor one at 97 %%");
        CHECK(!run(b, t, 1.0, 6000, true, 3000), "nor one with a hitch of 0.4 s");
        const int at = run(b, t, 0.85, 600);
        CHECK(at >= 60 && at <= 90, "85 %% of real time is found after %d steps", at);
        CHECK(!run(b, t, 0.7, 600, false), "not with 60 pictures a second: that isn't the drawing's doing");
        const int start = run(b, t, 0.7, 600);
        CHECK(start > 120 && start < 240, "a slow start is given 3 s (found after %d steps)", start);
    }
    {   // the fraction
        Track t;
        Track::Pass p;
        CHECK(!t.find(0, &p), "nothing handed over yet");
        t.add(0, 100000);
        CHECK(t.find(0, &p) && fraction(p, 100000 - 500, P) == 0.0, "the first state: never before it");
        t.add(1, 100000 + P);
        CHECK(t.find(1, &p), "state 1");
        CHECK(fabs(fraction(p, 100000 + P + kBehindUs, P)) < 1e-9, "at its time: 0");
        CHECK(fabs(fraction(p, 100000 + P + kBehindUs + P / 2, P) - 0.5) < 1e-9, "half a step later: 0.5");
        CHECK(fraction(p, 100000 + 5 * P, P) == 1.0, "no newer state: the newest place, no guess ahead");
        CHECK(fabs(fraction(p, 100000 + P + kBehindUs - 1500, P) + 1500 / P) < 1e-9, "it came while the picture waited: a little before");
        CHECK(fraction(p, 0, P) == -1.0, "never more than one step before");
        t.add(2, 100000 + 90 * P);
        CHECK(t.find(2, &p) && fraction(p, 100000 + 90 * P - 3000, P) == 0.0, "after a pause: nothing before its first state");
        CHECK(fraction(p, NAN, P) == 0.0, "not a number");
        t.add(3, 0); t.add(4, 0); t.add(0, 777000); t.add(1, 888000);
        CHECK(t.find(1, &p) && p.t == 888000 && p.before == 777000, "a state number used again: its latest time");
        CHECK(!t.find(2, &p), "too long ago");
    }
    {   // jumps
        Jumps j;
        // 300 km/h along x with a slight turn: never
        double x = 0;
        int cuts = 0;
        for (int i = 0; i < 300; i++, x += 1.39) {
            const Pose a = pose(x, 0, 0, i * 0.8), b = pose(x + 1.39, 0, 0, (i + 1) * 0.8);
            for (int k = 0; k < 3; k++) cuts += j.jump(7, a, b);     // several pictures between two states
        }
        CHECK(cuts == 0, "a fast car: %d jumps", cuts);
        // put back on the track, 60 m to the side, then at rest, then off again
        const Pose at = pose(x, 0, 0, 240), to = pose(x + 5, 0, 60, 200);
        CHECK(j.jump(7, at, to) && j.jump(7, at, to), "put back on the track");
        CHECK(!j.jump(7, to, to) && !j.jump(7, to, pose(x + 5.3, 0, 60, 200)), "standing and moving off after it");
        // a short one: 2 m to the side at a steady 30 m/s
        for (int i = 0; i < 5; i++) j.jump(8, pose(i * 0.5), pose(i * 0.5 + 0.5));
        CHECK(j.jump(8, pose(2.5), pose(3.0, 0, 2)), "2 m to the side in one step");
        // a crash: 100 g for a step
        for (int i = 0; i < 5; i++) j.jump(9, pose(i * 1.2), pose(i * 1.2 + 1.2));
        CHECK(!j.jump(9, pose(6.0), pose(6.0 + 1.2 - 0.27)), "a crash is no jump");
        // the camera looks back; a replay's camera changes
        for (int i = 0; i < 5; i++) j.jump(10, pose(i * 1.0), pose(i * 1.0 + 1.0));
        CHECK(j.jump(10, pose(5), pose(6, 0, 0, 180)), "looking back");
        CHECK(j.jump(10, pose(6, 0, 0, 180), pose(400, 20, 90, 30)), "another trackside camera");
        CHECK(!j.jump(10, pose(400, 20, 90, 30), pose(400, 20, 90, 31)), "which then turns slowly");
        CHECK(!j.jump(11, pose(0, 0, 0, 359), pose(0, 0, 0, 1)), "past north is no jump");
        // a replay at four times the speed: long steps but alike
        x = 0;
        for (int i = 0; i < 40; i++) {
            const double to_x = x + 5.5 + 0.1 * i;
            const bool c = j.jump(12, pose(x), pose(to_x));
            if (i > 0) cuts += c;                    // (the very first one isn't known to be a movement)
            x = to_x;
        }
        CHECK(cuts == 0, "fast forward: %d jumps", cuts);
        // 40 pictures a second skip states: only the length counts
        for (int i = 0; i < 60; i += 3) cuts += j.jump(13, pose(i * 1.39), pose(i * 1.39 + 1.39));
        CHECK(cuts == 0, "skipped states: %d jumps", cuts);
        // more things than places
        for (uint32_t o = 100; o < 400; o++) cuts += j.jump(o, pose(o), pose(o + 1));
        CHECK(cuts == 0, "many things: %d jumps", cuts);
    }
    {
        Gate g;
        CHECK(!g.step(1e6, true) && !g.step(1.2e6, true) && g.step(1.26e6, true), "on after a quarter of a second");
        CHECK(!g.step(1.27e6, false) && !g.step(1.28e6, true) && !g.step(1.5e6, true) && g.step(1.54e6, true), "off at once");
    }
}

// ---- the game, by hand ------------------------------------------------------------------------------------------------

static const uint32_t ORG = 0x02100000, APP = 0x02140000, CAR = 0x02150000, STATES = 0x02170000, CAM = 0x02180000;
static const uint32_t MET[2] = {0xA8, 0x188};
static gt5_highfps_places s_p;
static uint32_t s_screens[3];                      // the menus' showroom, paint room and film, found by their code
static std::function<gt5hf::Pose(int)> s_world;    // where the car is after step n
static int s_step_n;                               // steps made
static std::atomic<bool> s_paused{false};
static int s_state_step[5];                        // which step each state is

static void state_write(uint32_t ea, const gt5hf::Pose& p)
{
    for (int i = 0; i < 4; i++) wf(ea + 4 * i, p.q[i]);
    for (int i = 0; i < 3; i++) wf(ea + 16 + 4 * i, p.p[i]);
}
// GT5's hand-over: the step's result becomes the published pair; the next number written is one nobody holds.
static void meter_publish(uint32_t m)
{
    const uint32_t r = m + 0x30, w = rd(r), latest = rd(r + 0xC);
    wr(r + 0xC, w);
    wr(r + 0x10, latest);
    uint32_t n = w;
    do n = (n + 1) % 5; while (n == rd(r + 4) || n == rd(r + 8) || n == latest);
    wr(r, n);
}
static void fake_step(ppu_context* c)
{
    const uint32_t o = (uint32_t)c->gpr[3];
    if (!s_paused) {
        if (!s_real) {
            const uint32_t w = rd(o + MET[0] + 0x30);
            s_step_n++;
            state_write(STATES + 0x100 * w, s_world(s_step_n));
            s_state_step[w] = s_step_n;
        }
        meter_publish(o + MET[0]);
    }
    meter_publish(o + MET[1]);
}
static void fake_take(ppu_context* c)
{
    const uint32_t o = (uint32_t)c->gpr[3];
    if (rd(o + s_p.held)) return;
    for (int i = 0; i < 2; i++) {
        const uint32_t r = o + MET[i] + 0x30;
        const uint32_t a = rd(r + 0xC), b = rd(r + 0x10);
        wr(r + 4, a);
        wr(r + 8, b);
        wf(o + MET[i] + 0x90, 0.0);              // the game's own fraction and time: wrong on purpose
        wf(o + MET[i] + 0x94, 7.0);
    }
    c->gpr[3] = 0;                                 // functions don't keep their arguments
}
static void fake_end(ppu_context*) {}
static void fake_car(ppu_context* c)
{
    const uint32_t st = (uint32_t)c->gpr[3] + s_p.car_status, r = ORG + MET[0] + 0x30;
    const uint32_t n = rd(r + 4), o = rd(r + 8);
    wr(st + 0x10, STATES + 0x100 * o);
    wr(st + 0x14, STATES + 0x100 * n);
    for (int i = 0; i < 4; i++) {
        wr(st + 0x20 + 28 * i + 4, 0x02000000 + 64 * o); wr(st + 0x20 + 28 * i + 8, 0x02000000 + 64 * n);
        wr(st + 0x90 + 20 * i + 4, 0x02001000 + 64 * o); wr(st + 0x90 + 20 * i + 8, 0x02001000 + 64 * n);
    }
    c->gpr[3] = 0;
}

static int s_drawn_screens;
static void fake_screen(ppu_context*) { s_drawn_screens++; }

extern "C" gt5_func_entry function_table[7];
gt5_func_entry function_table[7];
extern "C" uint64_t function_table_count;
uint64_t function_table_count = 7;

static void call(uint32_t opd, uint32_t self)       // as the game calls a vtable's function
{
    ppu_context c = {};
    c.gpr[3] = self;
    const uint32_t code = rd(opd);
    if (code == opd) s_reg.at(opd)(&c);
    else for (const auto& e : function_table) if (e.addr == code) { e.func(&c); break; }
}

// The made-up race: beats, and steps `lag` microseconds after them (the race's thread waking up).
struct World {
    double next_beat = 0, step_at = 0;
    std::function<double(int)> lag = [](int) { return 80.0; };
    std::function<bool(int)> lost = [](int) { return false; };
    int n = 0;
    bool pending = false, busy = false;
    unsigned vblanks = 0;
    void run()
    {
        if (busy) return;
        busy = true;
        if (next_beat == 0) next_beat = (double)s_now + 100;
        while ((double)s_now >= next_beat) {
            s_beat_t = (uint64_t)next_beat;
            vblanks++;
            if (!lost(n)) { pending = true; step_at = next_beat + lag(n); }
            n++;
            next_beat += P;
            gt5_highfps_beat();
        }
        if (pending && (double)s_now >= step_at) { pending = false; call(s_p.step, ORG); }
        busy = false;
    }
};

struct Shot { double start, shows, x, passed; int older, newer; bool cut; };

// `n` pictures; what each shows. draw(i) = how long picture i takes the drawing thread, wait(i) = how long it waits for the card after
// it has started and before it takes the states.
static std::vector<Shot> race(World& w, int n, const std::function<double(int)>& draw, const std::function<double(int)>& wait,
                              const std::function<void(int)>& each = nullptr)
{
    std::vector<Shot> out;
    s_time = [&] { w.run(); };
    unsigned last = w.vblanks;
    auto pass = [&](double us) { const uint64_t t = s_now + (uint64_t)us; while (s_now < t) { s_now++; s_time(); } };
    for (int i = 0; i < n; i++) {
        if (each) each(i);
        const uint32_t interval = rd(APP + 0x1C);     // the game's pacer
        const bool always = vm_base[APP + 0x19] != 0;
        const unsigned until = always && w.vblanks >= last + interval ? w.vblanks + 1 : last + interval;
        while ((int)(until - w.vblanks) > 0) { s_now++; s_time(); }
        last = w.vblanks;
        const double start = (double)s_now;
        pass(wait(i));
        call(s_p.take, ORG);
        call(s_p.car, CAR);
        const uint32_t st = CAR + s_p.car_status;
        const double a = rf(ORG + MET[0] + 0x90);
        const uint32_t o = rd(st + 0x10), nw = rd(st + 0x14);
        Shot s;
        s.start = s.shows = start;
        double shows, before;                       // above 60: the moment it shows, near its start (gt5hf::Even)
        if (gt5_highfps_picture(&shows, &before) && fabs(start - shows) < 8100) s.shows = shows;
        s.x = (1.0 - a) * rf(o + 16) + a * rf(nw + 16);
        s.passed = rf(ORG + MET[0] + 0x94);
        s.older = s_state_step[(o - STATES) / 0x100];
        s.newer = s_state_step[(nw - STATES) / 0x100];
        s.cut = o == nw;
        for (int k = 0; k < 4; k++) {               // the wheels go with the car
            CHECK((rd(st + 0x20 + 28 * k + 4) == rd(st + 0x20 + 28 * k + 8)) == s.cut, "wheel %d", k);
            CHECK((rd(st + 0x90 + 20 * k + 4) == rd(st + 0x90 + 20 * k + 8)) == s.cut, "suspension %d", k);
        }
        out.push_back(s);
        pass(draw(i));
        call(s_p.end, ORG);
    }
    s_time = nullptr;
    return out;
}

static void reset_game()
{
    memset(vm_base + 0x02000000, 0, 0x300000);
    wr(ORG, s_p.org_vt);
    for (uint32_t m : MET) {
        const uint32_t r = ORG + m + 0x30;
        wr(r, 2); wr(r + 4, 1); wr(r + 8, 0); wr(r + 0xC, 1); wr(r + 0x10, 0);
    }
    wr(APP + 0x1C, 1);
    s_app_ea = APP;
    s_paused = false;
    s_view_age = 0;
    s_step_n = 0;
    for (int& i : s_state_step) i = 0;
    for (int i = 0; i < 5; i++) state_write(STATES + 0x100 * i, s_world(0));
    s_now = s_now + 3000000;                       // long after the last test: the wrappers start over
}

// The error of the drawn movement: how much the distance between two pictures differs from speed * the time between them.
static double shake(const std::vector<Shot>& s, size_t from, double v)
{
    double worst = 0;
    for (size_t i = from; i + 1 < s.size(); i++)
        worst = std::max(worst, fabs((s[i + 1].x - s[i].x) - v * (s[i + 1].shows - s[i].shows) / P));
    return worst;
}

static void executable(const char* path)
{
    std::vector<unsigned char> d;
    FILE* f = fopen(path, "rb");
    if (!f) { CHECK(false, "%s: can't open", path); return; }
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    CHECK(fread(d.data(), 1, d.size(), f) == d.size(), "reading %s", path);
    fclose(f);
    auto be = [](const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; };
    memset(vm_base, 0, 0x02400000);
    const uint32_t ph = be(&d[0x24]);
    for (int i = 0; i < d[0x39]; i++) {
        const unsigned char* p = &d[ph + 0x38 * i];
        const uint32_t off = be(p + 12), va = be(p + 20), fs = be(p + 36);
        if (be(p) == 1 && fs && va + fs <= 0x02000000) memcpy(vm_base + va, &d[off], fs);
    }
    const char* missing = nullptr;
    const auto t0 = std::chrono::steady_clock::now();
    const int ok = gt5_highfps_find(&s_p, &missing);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    printf("%s\n  hand-over %08X take %08X end %08X, held +%X; car %08X +%X; camera %08X (%.0f ms)\n", path,
           s_p.step, s_p.take, s_p.end, s_p.held, s_p.car, s_p.car_status, s_p.camera_vt, ms);
    CHECK(ok, "%s", missing ? missing : "?");
    if (!ok) return;
    CHECK(s_p.held == 0x1BFB0 || s_p.held == 0x2E408 || s_p.held == 0x34FD8, "held +%X", s_p.held);
    // the menus' screens, by the code alone: against the drawing of the showroom and of the paint room, and the film's step,
    // in the disassembly
    const int n = gt5_highfps_screens(s_screens);
    static const uint32_t kKnown[5][3] = {{0x355B4, 0x3DAD8, 0x7402C8}, {0x355B8, 0x3DADC, 0x7402CC}, {0x35B8C, 0x3F7A0, 0x7E5B58},
                                          {0x312DC, 0x399DC, 0x684720}, {0x312D4, 0x399D4, 0x6862F4}};
    int same = 0;
    for (const auto& k : kKnown) same += rd(s_screens[0]) == k[0] && rd(s_screens[1]) == k[1] && rd(s_screens[2]) == k[2];
    CHECK(n == 3 && same == 1, "the menus' screens: %d, at %08X %08X %08X", n, rd(s_screens[0]), rd(s_screens[1]), rd(s_screens[2]));
}

// Another class uses this descriptor too, as a mod might have it: not one to wrap.
static void share(uint32_t opd)
{
    const gt5_find_segs* s = gt5_find_segments();
    for (uint32_t a = s->data_hi - 4; a > s->data_lo; a -= 4) if (!rd(a) && !rd(a - 4)) { wr(a, opd); return; }
}

static double speed_x(int n) { return 1.39 * n; }      // 300 km/h
static double rate(const std::vector<Shot>& s, size_t from) { return (double)(s.size() - 1 - from) * 1e6 / (s.back().start - s[from].start); }
static unsigned s_rnd = 1;
static double rnd(double lo, double hi) { s_rnd = s_rnd * 1103515245u + 12345u; return lo + (hi - lo) * ((s_rnd >> 16) & 0x7FFF) / 32767.0; }

static void one_rate(const char* what, int want, double fps_lo, double fps_hi, double draw_lo, double draw_hi, double worst, double lag_hi = 250)
{
    reset_game();
    s_want = want;
    World w;
    w.lag = [=](int) { return rnd(40, lag_hi); };
    const auto s = race(w, 1200, [=](int) { return rnd(draw_lo, draw_hi); }, [](int) { return rnd(100, 900); });
    const double r = rate(s, 300), k = shake(s, 300, 1.39);
    double passed = 0;
    for (size_t i = 301; i < s.size(); i++) passed += s[i].passed;
    printf("  %-58s %6.1f a second, largest error %.3f m\n", what, r, k);
    CHECK(r >= fps_lo && r <= fps_hi, "%s: %.1f pictures a second", what, r);
    CHECK(k <= worst, "%s: the movement is off by %.3f m", what, k);
    CHECK(fabs(passed * P - (s.back().shows - s[300].shows)) < 60, "%s: the time passed adds up to %.0f of %.0f us", what, passed * P,
          s.back().shows - s[300].shows);
    // how old what is shown is: always the same (one step, plus kBehindUs)
    double lo = 1e9, hi = -1e9;
    for (size_t i = 300; i < s.size(); i++) {
        const double at = s[i].shows - (s[i].x / 1.39) * P;
        lo = std::min(lo, at); hi = std::max(hi, at);
    }
    CHECK((hi - lo) / P * 1.39 <= worst * 1.5, "%s: the age of the places varies by %.0f us", what, hi - lo);
}

static void made_up_race()
{
    s_world = [](int n) { return pose(speed_x(n)); };
    const uint32_t opds[7] = {s_p.step, s_p.take, s_p.end, s_p.car, s_screens[0], s_screens[1], s_screens[2]};
    void (*const fakes[7])(ppu_context*) = {fake_step, fake_take, fake_end, fake_car, fake_screen, fake_screen, fake_screen};
    uint32_t code[7];
    for (int i = 0; i < 7; i++) { code[i] = rd(opds[i]); function_table[i].addr = code[i]; function_table[i].func = fakes[i]; }
    // Where the menus' clock isn't in, their screens are wrapped from here, those that were found.
    uint32_t found[3];
    gt5_highfps_screens(found);
    auto wrapped = [&](int i) { return i < 4 || (!s_menus && found[i - 4]); };
    auto a_screen = [&](int i) { if (s_menus) gt5_highfps_screen(); else call(s_screens[i % 3], CAM); };

    // the default: found, offered, and nothing in the game's way
    s_want = 0;
    s_loaded_fn();
    CHECK(s_ready_calls == 1, "the choices are offered");
    s_changed("GT5_SPEED", "", "30", nullptr);
    for (int i = 0; i < 7; i++) CHECK(rd(opds[i]) == code[i], "place %d is touched at 60", i);
    CHECK(gt5_highfps_serial() == 0, "no picture numbers at 60");
    reset_game();
    {
        World w;
        const auto s = race(w, 300, [](int) { return 5000.0; }, [](int) { return 300.0; });
        CHECK(fabs(rate(s, 20) - 59.94) < 0.1, "60 without it: %.2f", rate(s, 20));
        CHECK(s_rate_us == 0, "the runtime is told a rate at 60");
    }
    // chosen in the menu
    s_want = 144000;
    s_changed("GT5_SPEED", "", "144", nullptr);
    for (int i = 0; i < 7; i++) CHECK(rd(opds[i]) == (wrapped(i) ? opds[i] : code[i]), "place %d %s wrapped", i, wrapped(i) ? "isn't" : "is");

    {   // what Automatic measures (gt5_autorate.cpp): the drawing thread's own time, the pictures, the race's steps
        unsigned long long us[3];
        unsigned pics[3], steps[3], menu[3];
        gt5_highfps_work_read(&us[0], &pics[0], &steps[0], &menu[0]);
        one_rate("144, drawing 2.5-5 ms", 144000, 143.5, 144.5, 2500, 5000, 0.012);
        CHECK(s_rate_us == 6944, "the runtime's rate %u", s_rate_us);
        gt5_highfps_work_read(&us[1], &pics[1], &steps[1], &menu[1]);
        const double ms = (us[1] - us[0]) / 1000.0 / (pics[1] - pics[0]), per = (double)(pics[1] - pics[0]) / (steps[1] - steps[0]);
        CHECK(ms > 2.5 && ms < 5.0, "measured at 144: %.2f ms a picture", ms);
        CHECK(per > 2.3 && per < 2.45 && menu[1] == menu[0], "measured at 144: %.2f pictures a step", per);
        reset_game();
        s_want = 0;
        { World w; race(w, 300, [](int) { return rnd(2500, 5000); }, [](int) { return 300.0; }); }
        s_want = 144000;
        gt5_highfps_work_read(&us[2], &pics[2], &steps[2], &menu[2]);
        const double ms60 = (us[2] - us[1]) / 1000.0 / (pics[2] - pics[1]), per60 = (double)(pics[2] - pics[1]) / (steps[2] - steps[1]);
        CHECK(ms60 > 2.5 && ms60 < 5.0, "measured at 60: %.2f ms a picture", ms60);
        CHECK(per60 > 0.97 && per60 < 1.03, "measured at 60: %.2f pictures a step", per60);
    }
    one_rate("100, drawing 4-7 ms", 100000, 99.7, 100.3, 4000, 7000, 0.012);
    {   // the race falls behind while 100 are drawn: 60 from then on, until the next race
        CHECK(!gt5_highfps_late() && gt5_highfps_serial(), "100 are drawn, and the race keeps time");
        for (int i = 0; i < 400 && !gt5_highfps_late(); i++) { s_now += 21000; call(s_p.step, ORG); }
        CHECK(gt5_highfps_late() > 70 && gt5_highfps_late() < 90, "it is found: %d %% of real time", gt5_highfps_late());
        reset_game();
        { World w; const auto s = race(w, 300, [](int) { return 4000.0; }, [](int) { return 300.0; }); CHECK(fabs(rate(s, 20) - 59.94) < 0.1, "60 for the rest of it: %.2f", rate(s, 20)); }
        gt5_highfps_hold(1);
        reset_game();
        { World w; const auto s = race(w, 300, [](int) { return 4000.0; }, [](int) { return 300.0; }); CHECK(fabs(rate(s, 20) - 59.94) < 0.1, "a race that begins at 60: %.2f", rate(s, 20)); }
        gt5_highfps_hold(0);
        one_rate("the next race: 100 again", 100000, 99.7, 100.3, 4000, 7000, 0.012);
    }
    one_rate("120, drawing 3-6 ms", 120000, 119.6, 120.4, 3000, 6000, 0.012);
    one_rate("165, drawing 2-4 ms", 165000, 164.5, 165.5, 2000, 4000, 0.012);
    one_rate("240, drawing 1.5-2.5 ms", 240000, 239, 241, 1500, 2500, 0.012);
    one_rate("no limit, drawing 2-6 ms", -1, 190, 270, 2000, 6000, 0.012);
    CHECK(s_rate_us == 1, "no limit: the runtime's rate %u", s_rate_us);
    one_rate("240 chosen, drawing 6-8 ms", 240000, 120, 140, 6000, 8000, 0.012);
    one_rate("120 chosen, drawing 7.5-8.5 ms (just about)", 120000, 114, 120.5, 7500, 8500, 0.012);
    one_rate("120 chosen, drawing 20-24 ms: below 60", 120000, 43, 46, 20000, 24000, 0.012);
    one_rate("144, the race's thread up to 0.9 ms late", 144000, 143.5, 144.5, 2500, 5000, 0.012, 900);
    // 3 ms late: a picture shows the newest place instead (2 ms = 0.17 m short), never one ahead
    one_rate("144, the race's thread up to 3 ms late", 144000, 143.5, 144.5, 2500, 5000, 0.2, 3000);

    auto fast = [](int) { return 3500.0; };
    auto soon = [](int) { return 300.0; };
    {   // steps lost (the PC too slow for the race): it stands still for a moment, and goes on without a jump or a step back
        reset_game();
        World w;
        w.lost = [](int n) { return n % 50 == 30; };
        const auto s = race(w, 1500, fast, soon);
        double back = 0, far = 0;
        for (size_t i = 100; i + 1 < s.size(); i++) { back = std::max(back, s[i].x - s[i + 1].x); far = std::max(far, s[i + 1].x - s[i].x); }
        CHECK(back < 1e-3 && far < 1.4, "lost steps: %.3f back, %.3f on", back, far);
    }
    {   // paused, and on
        reset_game();
        World w;
        const auto s = race(w, 1200, fast, soon, [](int i) { s_paused = i >= 400 && i < 800; });
        double back = 0, still = 0, far = 0;
        for (size_t i = 100; i + 1 < s.size(); i++) {
            const double d = s[i + 1].x - s[i].x;
            back = std::max(back, -d);
            far = std::max(far, d);
            if (i > 410 && i < 798) still = std::max(still, fabs(d));
        }
        CHECK(still == 0, "paused: it moves by %.3f", still);
        CHECK(back < 1e-3 && far < 1.45, "pause: %.3f back, %.3f on", back, far);
        CHECK(fabs(rate(s, 450) - 144) < 1, "paused: %.1f pictures a second", rate(s, 450));
    }
    {   // put back on the track 60 m away: drawn on one side or the other, never in between, whatever the rate
        for (const int want : {144000, 240000, 120000}) {
            reset_game();
            s_want = want;
            s_world = [](int n) { return pose(speed_x(n), 0, n >= 200 ? 60 : 0); };
            World w;
            std::vector<double> z;
            const auto s = race(w, 1200, fast, soon, [&](int) {
                const double a = rf(ORG + MET[0] + 0x90);
                const uint32_t st = CAR + s_p.car_status, o = rd(st + 0x10), n = rd(st + 0x14);
                if (o) z.push_back((1.0 - a) * rf(o + 24) + a * rf(n + 24));
            });
            int between = 0, there = 0, cuts = 0;
            for (const double v : z) { between += v > 0.001 && v < 59.999; there += v >= 59.999; }
            for (const Shot& q : s) cuts += q.cut;
            CHECK(!between && there > 100, "put back on the track: %d pictures in between, %d after", between, there);
            CHECK(cuts >= 1 && cuts <= 5, "%d pictures not blended", cuts);
        }
        s_want = 144000;
        s_world = [](int n) { return pose(speed_x(n)); };
    }
    // where it isn't for: 60, with the game's own pacer as it was
    auto sixty = [&](const char* what, const std::function<void(int)>& each, double fps = 59.94) {
        const auto s = [&] { World w; return race(w, 900, fast, soon, each); }();
        CHECK(fabs(rate(s, 500) - fps) < 0.3, "%s: %.1f pictures a second", what, rate(s, 500));
        CHECK(s_rate_us == 0 && !gt5_highfps_serial(), "%s: the runtime's rate %u", what, s_rate_us);
        CHECK(rd(APP + 0x1C) == (fps < 40 ? 2u : 1u) && vm_base[APP + 0x19] == 1, "%s: the pacer isn't the game's: %u %u", what, rd(APP + 0x1C), vm_base[APP + 0x19]);
    };
    auto fresh = [&] { reset_game(); vm_base[APP + 0x19] = 1; s_want = 144000; };
    fresh(); sixty("no race view", [](int i) { s_view_age = i < 300 ? 0 : 5000; });
    fresh(); sixty("race view not known", [](int) { s_view_age = -1; });
    fresh(); sixty("a menu step holds the race", [](int i) { wr(ORG + s_p.held, i < 300 ? 0 : 0x02000100); });
    s_drawn_screens = 0;
    fresh(); sixty("a showroom over it", [&](int i) { if (i >= 300 && i % 5 == 0) a_screen(0); });
    if (!s_menus) CHECK(s_drawn_screens == 120, "the showroom is still drawn: %d", s_drawn_screens);
    if (s_menus || found[2]) { fresh(); sixty("a film over it", [&](int i) { if (i >= 300 && i % 5 == 0) a_screen(2); }); }
    fresh(); sixty("switched off", [](int i) { s_want = i < 300 ? 144000 : 0; });
    fresh(); sixty("the game asks for 30", [](int i) { if (i == 300) wr(APP + 0x1C, 2); }, 29.97);
    {   // the race goes away between a picture's end and the next one's start
        fresh();
        World w;
        race(w, 300, fast, soon);
        CHECK(rd(APP + 0x1C) == 0 && vm_base[APP + 0x19] == 0 && s_rate_us, "ready for the next picture");
        s_time = [&] { w.run(); };
        for (int i = 0; i < 400000; i++) cellGcm_clock_us();
        CHECK(rd(APP + 0x1C) == 0, "a long load isn't the end");
        for (int i = 0; i < 200000; i++) cellGcm_clock_us();
        s_time = nullptr;
        CHECK(rd(APP + 0x1C) == 1 && vm_base[APP + 0x19] == 1 && !s_rate_us && !gt5_highfps_serial(), "the pacer is put back");
    }
    {   // ... and a menu's screen follows at once
        fresh();
        World w;
        race(w, 300, fast, soon);
        CHECK(rd(APP + 0x1C) == 0, "ready for the next picture");
        a_screen(0);
        CHECK(rd(APP + 0x1C) == 1 && vm_base[APP + 0x19] == 1 && !s_rate_us && !gt5_highfps_serial(), "a showroom after the race");
    }
    {   // the game's script reads and sets the refreshes a picture, whenever it likes: it never sees the 0 that is there
        // between two pictures, and costs no picture
        auto script = [&](uint32_t set) {
            gt5_highfps_interval(1);
            const uint32_t got = rd(APP + 0x1C);
            if (set) wr(APP + 0x1C, set > 1 ? 1 : set);                          // (gt5_framerate.cpp makes 2 to 4 a 1)
            gt5_highfps_interval(0);
            return got;
        };
        for (const uint32_t set : {0u, 1u, 2u}) {
            fresh();
            World w;
            uint32_t least = 9;
            const auto s = race(w, 1200, fast, soon, [&](int i) { if (i > 100) least = std::min(least, script(set)); });
            CHECK(least == 1, "the script reads %u", least);
            CHECK(fabs(rate(s, 300) - 144) < 1, "a script that asks in every picture (%u): %.1f", set, rate(s, 300));
            CHECK(rd(APP + 0x1C) == 0, "ready for the next picture");
            script(0);
            CHECK(rd(APP + 0x1C) == 0 && vm_base[APP + 0x19] == 0, "still ready");
            const uint32_t kept = script(0);
            call(s_p.take, ORG);
            CHECK(rd(APP + 0x1C) == 1, "the picture has the game's number");
            wr(APP + 0x1C, kept);                                                // set again later
            call(s_p.end, ORG); call(s_p.take, ORG);
            CHECK(kept == 1 && rd(APP + 0x1C) == 1 && vm_base[APP + 0x19] == 1, "what it kept is the game's: %u", kept);
        }
        // GT5_GAME_30FPS=1: its 30 stays, and the pacer goes by it
        call(s_p.end, ORG);
        CHECK(rd(APP + 0x1C) == 0, "ready");
        gt5_highfps_interval(1); wr(APP + 0x1C, 2); gt5_highfps_interval(0);
        CHECK(rd(APP + 0x1C) == 2, "the script's 30");
        call(s_p.take, ORG);
        CHECK(rd(APP + 0x1C) == 2 && vm_base[APP + 0x19] == 1, "and it stays");
        // a picture ends, or the next one starts, while the script is at it
        auto on_again = [&] { fresh(); World w; race(w, 300, fast, soon); call(s_p.take, ORG); };
        on_again();
        gt5_highfps_interval(1);
        call(s_p.end, ORG);
        CHECK(rd(APP + 0x1C) == 1 && vm_base[APP + 0x19] == 0, "a picture ends meanwhile: %u", rd(APP + 0x1C));
        gt5_highfps_interval(0);
        CHECK(rd(APP + 0x1C) == 0, "then the pacer is told: %u", rd(APP + 0x1C));
        gt5_highfps_interval(1);
        call(s_p.take, ORG);
        gt5_highfps_interval(0);
        CHECK(rd(APP + 0x1C) == 1 && vm_base[APP + 0x19] == 1, "a picture starts meanwhile: %u", rd(APP + 0x1C));
        // it never comes back from it (an exception in the game): a few pictures, no more
        on_again();
        gt5_highfps_interval(1);
        World w;
        CHECK(fabs(rate(race(w, 1200, fast, soon), 300) - 144) < 1, "a script that never came back");
        gt5_highfps_interval(0);
    }
    if (s_menus) {   // the menus' object paces where no race view is drawn: before or after the race's object, which is there or not
        for (const int order : {0, 1, 2}) {
            fresh();
            s_view_age = 5000;
            World w;
            s_time = [&] { w.run(); };
            unsigned last = w.vblanks, n = 0, known = 0, wrong = 0;
            double t0 = 0, sum = 0, first = 0;
            for (int i = 0; i < 1200; i++) {
                const uint32_t interval = rd(APP + 0x1C);
                const bool always = vm_base[APP + 0x19] != 0;
                const unsigned until = always && w.vblanks >= last + interval ? w.vblanks + 1 : last + interval;
                while ((int)(until - w.vblanks) > 0) { s_now++; w.run(); }
                last = w.vblanks;
                if (order != 2) call(s_p.take, ORG);
                gt5_highfps_menu_begin();
                CHECK(rd(APP + 0x1C) == 1 && vm_base[APP + 0x19] == 1, "the pacer is the game's while a menu is drawn");
                double a = 0, b = 0;
                if (i > 200) {
                    n++;
                    if (gt5_highfps_picture(&a, &b)) { known++; sum += a - b; wrong += fabs(a - b - 6944.4) > 1.0; if (first == 0) first = b; }
                }
                if (i == 200) t0 = (double)s_now;
                for (const uint64_t t = s_now + 2500; s_now < t;) { s_now++; w.run(); }
                if (order == 0) call(s_p.end, ORG);
                gt5_highfps_menu_end(1);
                if (order == 1) call(s_p.end, ORG);
            }
            s_time = nullptr;
            const double fps = n * 1e6 / ((double)s_now - t0);
            CHECK(fabs(fps - 144) < 1, "menus at 144, order %d: %.1f", order, fps);
            CHECK(known == n && !wrong, "menus, order %d: %u of %u pictures with their distance, %u of them uneven", order, known, n, wrong);
            CHECK(fabs(sum - n * 1e6 / 144) < 2, "menus: the distances add up to %.0f", sum);
            CHECK(s_rate_us == 6944 && gt5_highfps_serial(), "menus: the runtime's rate %u", s_rate_us);
        }
        // a race view, a load on faster beats, counters that aren't right, no such setting: 60, or the race's own pace
        auto menu60 = [&](const char* what, const std::function<void()>& set, int may = 1) {
            gt5_highfps_menu_begin(); gt5_highfps_menu_end(1);
            set();
            for (int i = 0; i < 3; i++) { gt5_highfps_menu_begin(); gt5_highfps_menu_end(may); }
            double a, b;
            CHECK(!s_rate_us && !gt5_highfps_serial() && !gt5_highfps_picture(&a, &b) && rd(APP + 0x1C) == 1, "menus: %s", what);
            s_view_age = 5000; s_fast_beat = 0; s_want = 144000;
            for (int i = 0; i < 100; i++) { s_now += 6000; gt5_highfps_menu_begin(); gt5_highfps_menu_end(1); }
            CHECK(s_rate_us == 6944 && gt5_highfps_serial(), "menus: back after %s", what);
        };
        menu60("a race view", [] { s_view_age = 5; });
        menu60("race view not known", [] { s_view_age = -1; });
        menu60("a load's beats", [] { s_fast_beat = 1; });
        menu60("counters not right", [] {}, 0);
        menu60("60 chosen", [] { s_want = 0; });
        // Automatic: a race and the menus each have their own
        s_want = 0; s_want_menu = 120000;
        for (int i = 0; i < 100; i++) { s_now += 6000; gt5_highfps_menu_begin(); gt5_highfps_menu_end(1); }
        CHECK(s_rate_us == 8333 && gt5_highfps_serial(), "menus at 120, races at 60: %u us", s_rate_us);
        s_want = 144000; s_want_menu = 0;
        for (int i = 0; i < 3; i++) { gt5_highfps_menu_begin(); gt5_highfps_menu_end(1); }
        CHECK(!s_rate_us && !gt5_highfps_serial(), "menus at 60, races at 144: %u us", s_rate_us);
        s_want_menu = -2;
        for (int i = 0; i < 100; i++) { s_now += 6000; gt5_highfps_menu_begin(); gt5_highfps_menu_end(1); }
        s_want = -1;
        for (int i = 0; i < 50; i++) { gt5_highfps_menu_begin(); gt5_highfps_menu_end(1); }
        CHECK(s_rate_us == 4167, "no limit: menus at 240, not %u us", s_rate_us);
        gt5_highfps_menu_begin();
        s_view_age = 0;
        gt5_highfps_menu_end(1);
    }
    {   // two ends without a start between them: the game's own numbers come back all the same
        fresh();
        World w;
        race(w, 300, fast, soon);
        call(s_p.end, ORG);
        CHECK(rd(APP + 0x1C) == 0, "ready again");
        call(s_p.take, ORG);
        CHECK(rd(APP + 0x1C) == 1 && vm_base[APP + 0x19] == 1, "the game's own pacer after two ends: %u", rd(APP + 0x1C));
    }
    {   // another object of the same class doesn't disturb the race's
        fresh();
        memcpy(vm_base + 0x02200000, vm_base + ORG, 0x100);
        World w;
        const auto s = race(w, 900, [](int i) { if (i > 100) call(s_p.end, 0x02200000); return 3500.0; },
                            [](int i) { if (i > 100) call(s_p.take, 0x02200000); return 300.0; });
        CHECK(fabs(rate(s, 300) - 144) < 1, "with a second Organizer: %.1f", rate(s, 300));
    }
    {   // cameras: a cut isn't blended, a movement is, another class isn't touched
        fresh();
        World w;
        race(w, 200, fast, soon);
        state_write(CAM + 0x100, pose(0)); state_write(CAM + 0x140, pose(1.2)); state_write(CAM + 0x180, pose(2.4, 0, 0, 180));
        auto at = [&](uint32_t vt, uint32_t o, uint32_t n) { wr(CAM, vt); wr(CAM + 4, CAM + o); wr(CAM + 8, CAM + n); gt5_highfps_camera(CAM); return rd(CAM + 4) == CAM + n; };
        CHECK(!at(s_p.camera_vt, 0x100, 0x140), "a camera that moves");
        CHECK(at(s_p.camera_vt, 0x140, 0x180) && at(s_p.camera_vt, 0x140, 0x180), "a camera that looks back");
        CHECK(!at(s_p.camera_vt + 4, 0x140, 0x180), "not a race camera's status");
        const unsigned a = gt5_highfps_serial();
        race(w, 10, fast, soon);
        CHECK(gt5_highfps_serial() == a + 10, "pictures are numbered one by one");
        s_want = 0;
        race(w, 2, fast, soon);
        CHECK(!at(s_p.camera_vt, 0x140, 0x180), "at 60 no camera is touched");
    }
}

// Two real threads: the hand-over as fast as it goes against pictures as fast as they go. Whatever is taken must be of one pass,
// with that pass's time.
static void two_threads()
{
    reset_game();
    for (uint32_t m : MET) for (int i = 0; i < 5; i++) wr(ORG + m + 0x30, 2);
    s_want = -1;
    s_real = true;
    static std::atomic<uint32_t> of[2][5];         // which pass each number was handed over in
    std::atomic<bool> stop{false};
    std::atomic<uint32_t> passes{0};
    for (auto& r : of) for (auto& a : r) a = 0;
    s_beat_t = 1000000;
    // on first (a quarter of a second of pictures)
    const auto t0 = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(300)) { call(s_p.take, ORG); call(s_p.end, ORG); }
    CHECK(gt5_highfps_serial() != 0, "on");
    // ... and the game's script, on a third thread, reads the refreshes a picture as often as it can.
    unsigned asked = 0, zeros = 0;
    std::thread script([&] {
        while (!stop) {
            const uint64_t t = cellGcm_clock_us();
            gt5_highfps_interval(1);
            const bool zero = rd(APP + 0x1C) == 0;
            zeros += zero && cellGcm_clock_us() - t < 40000;                    // (this thread wasn't stopped for longer than that in between)
            gt5_highfps_interval(0);
            asked++;
            for (unsigned k = 200; k; k--) std::atomic_signal_fence(std::memory_order_seq_cst);
        }
    });
    std::thread race([&] {
        for (uint32_t n = 1; !stop; n++) {
            for (int i = 0; i < 2; i++) of[i][rd(ORG + MET[i] + 0x30)] = n;    // what is about to be handed over
            s_beat_t = 1000000 + (uint64_t)n * 100;                             // the pass's own time
            call(s_p.step, ORG);
            passes = n;
            for (unsigned k = (n * 7919u) & 255u; k; k--) std::atomic_signal_fence(std::memory_order_seq_cst);
        }
    });
    unsigned mixed = 0, known = 0;
    const unsigned total = 300000;
    for (unsigned k = 0; k < total; k++) {
        call(s_p.take, ORG);
        const uint32_t a = of[0][rd(ORG + MET[0] + 0x34)], b = of[1][rd(ORG + MET[1] + 0x34)];
        // (nobody writes over the numbers a picture holds, so what `of` says about them stays)
        mixed += a != b;
        known += rf(ORG + MET[0] + 0x90) != 0.0f || rf(ORG + MET[1] + 0x90) != 0.0f;
        call(s_p.end, ORG);
    }
    stop = true;
    race.join();
    script.join();
    s_real = false;
    call(s_p.take, ORG);
    printf("  the script asked %u times meanwhile\n", asked);
    CHECK(!zeros && asked > 1000, "the script read a 0 %u of %u times", zeros, asked);
    CHECK(rd(APP + 0x1C) == 1, "the game's number after it all: %u", rd(APP + 0x1C));
    printf("  two threads: %u pictures against %u passes, %u of two passes\n", total, passes.load(), mixed);
    CHECK(mixed <= total / 1000, "%u pictures took two passes", mixed);
    CHECK(known > total / 2, "only %u had their time", known);
}

// Something of the race isn't as expected: nothing goes in, and nothing is offered.
static void nothing()
{
    share(s_p.end);
    const uint32_t opds[7] = {s_p.step, s_p.take, s_p.end, s_p.car, s_screens[0], s_screens[1], s_screens[2]};
    uint32_t code[7];
    for (int i = 0; i < 7; i++) code[i] = rd(opds[i]);
    s_want = 144000;
    s_loaded_fn();
    CHECK(!s_ready_calls && s_reg.empty() && !s_changed, "offered all the same");
    for (int i = 0; i < 7; i++) CHECK(rd(opds[i]) == code[i], "place %d is touched", i);
}

// The start is made once a run, so what a version of the game or a mod can lack has a run each.
struct Mode { const char* name; const char* what; };
static const Mode kModes[] = {
    {"unknown", "the menus' clock isn't in: a version it doesn't know, or a mod changed one of its places"},
    {"film", "the same, and the film's place isn't found either"},
    {"off", "the menus' clock is in and only says when a screen is drawn (GT5_MENU_CLOCK=0, or a number a mod changed)"},
    {"nothing", "a place of the race isn't as expected"},
};

int main(int argc, char** argv)
{
    vm_base = (unsigned char*)calloc(1, 0x02400000);
    arithmetic();
    const std::string mode = argc > 2 ? argv[2] : "";
    if (mode.empty()) printf("arithmetic: %d checks, %d wrong\n", s_checks, s_bad);
    if (argc > 1) {
        executable(argv[1]);
        for (const Mode& m : kModes) if (mode == m.name) printf("  [%s] %s\n", m.name, m.what);
        fflush(stdout);
        s_menus = mode.empty() || mode == "nothing" ? 2 : mode == "off" ? 1 : 0;
        if (!s_bad && mode == "film") {
            share(s_screens[2]);
            uint32_t two[3];
            CHECK(gt5_highfps_screens(two) == 2 && two[0] == s_screens[0] && two[1] == s_screens[1] && !two[2], "two of the menus' screens");
        }
        if (!s_bad && mode == "nothing") nothing();
        else {
            if (!s_bad) made_up_race();
            if (!s_bad) two_threads();
        }
    }
    if (argc == 2 && !s_bad)
        for (const Mode& m : kModes) {
            std::string run = "\"" + std::string(argv[0]) + "\" \"" + argv[1] + "\" " + m.name;
#ifdef _WIN32
            run = "\"" + run + "\"";                                             // cmd /c takes the outer pair away
#endif
            CHECK(!system(run.c_str()), "%s: %s", m.name, m.what);
        }
    if (s_bad) printf("%d of %d WRONG\n", s_bad, s_checks);
    else printf("ok, %d checks\n", s_checks);
    return s_bad != 0;
}
