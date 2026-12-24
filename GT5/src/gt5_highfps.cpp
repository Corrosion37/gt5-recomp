// Frame rate above 60 (GT5_SPEED = 120, 144, 165, 240, "display", "max", or Automatic, the screen's own: gt5_autorate.cpp): the
// race drawn more often than it is worked out, and the menus as well.
// At 60 or 30 nothing below is in the game's way: the wrappers go in the first time the setting may be above 60.
//
// GT5's race doesn't run by its pictures. A thread of its own makes one step of 1/59.94 s at every vertical blank
// (gt5_ticks.cpp) and hands the new state over through a ring of five; the drawing thread takes the two latest states and
// blends them: cars, wheels, suspension, drivers, cameras, the pit crew. What holds the drawing at 60 is only its
// frame pacer, which waits for the next vertical blank before each picture. So, while a race view is drawn:
//   - the pacer is told to wait for nothing, and the drawing thread waits here instead, for evenly spaced starts at the
//     chosen distance;
//   - the blend's fraction comes from when the picture starts and when the state came, both on the beat's clock. The
//     game's own is taken from when two threads happened to run: at 60 that is always near 0, between two states it
//     would shake by milliseconds;
//   - the time passed since the last picture (particles, exposure, smoke) comes from the same clock;
//   - two states that are not one movement (a car put back on the track, a camera that looks back or changes) are not
//     blended.
// Everything that counts by the step (the race's clock, sound, controller, force feedback, replays, ghosts, LAN) is not
// touched: the beat stays at 59.94 a second.
//
// Menus: the same pacing, from the menus' own object (MENU::MenuGameObject) where no race view is drawn. They have no states
// to blend; what they count in pictures gets each picture's own time from gt5_menuclock.cpp, and without that they stay at
// 60: GT5_MENU_CLOCK=0, a version of the game it doesn't know, a mod that changed one of its places. Then the menu's
// screens that count pictures are watched, so that one of them isn't drawn at a race's rate right after it or over it.
// With no limit chosen the menus are drawn 240 times a second: more shows nothing there.
//
// At 60 all the same: while a menu step holds a race that is drawn (pit work, Photo Travel, GT Auto), a load on faster beats,
// at Frame rate 30 and in watch mode (rsx_frame_rate.c decides those). Below the chosen rate the
// pictures come as they are ready, not in steps of whole refreshes, and the same clock places them.
//
// Found by class names and by what the code looks like, so every release works the same way (Europe 1.00, 2.11 and 2.17,
// Asia 1.00 and 2.01 checked by GT5\linux\test_highfps.cpp). Where something of the race isn't found there is no rate above
// 60 and the menus' choices stay greyed out. One log line says what is above 60: races and menus, races only, or nothing.
// The evidence for all this: wip_v0102\deck1221\hf\NOTES.md.
#include <atomic>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gt5_find.h"
#include "gt5_highfps.h"
#include "gt5_moves.h"
#include "ppu_context.h"

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#define HF_PAUSE() _mm_pause()
#else
#define HF_PAUSE() ((void)0)
#endif

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_v, const char* new_v, void* user), void* user);
// ps3recomp
extern "C" unsigned long long cellGcm_clock_us(void);       // cellGcmSys.c: the performance counter in microseconds
extern "C" unsigned long long cellGcm_beat_time_us(void);   // ... when the latest vertical blank was due
extern "C" unsigned cellGcm_refresh_us(void);               // ... their distance
extern "C" int cellGcm_fast_beat_on(void);                  // ... a load runs on faster beats
extern "C" int ps3_host_sleep_on(void* ev, unsigned us);    // sys_ppu_thread.c
extern "C" int rsx_high_rate_want(void);                    // rsx_frame_rate.h
extern "C" int rsx_high_rate_asked(void);
extern "C" void rsx_high_rate_set(unsigned interval_us);
extern "C" void rsx_high_rate_ready(void);
// GT5\src
extern "C" uint32_t gt5_framerate_app(void);                // gt5_framerate.cpp: the application object, 0 = none
extern "C" void gt5_telemetry_org_seen(uint32_t org);       // gt5_telemetry.cpp: whose race data it reads
extern "C" long long gt5_race_view_age_ms(void);            // gt5_freecam.cpp: since a race view was drawn
extern "C" void gt5_stepblend_start(void);                  // gt5_stepblend.cpp: cones, boards and the race display's needles
extern "C" int gt5_menuclock_ready(const char** why);       // gt5_menuclock.cpp: 2 = the menus can be drawn at any rate, 1 =
                                                            // not, but their screens report, 0 = nothing of it is in

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

// What the search finds (GT5\linux\test_highfps.cpp prints it for each executable).
extern "C" {
struct gt5_highfps_places {
    uint32_t step, take, end;      // GTFramework::Organizer::Impl: descriptors of the state's hand-over (the race's
                                   // thread), of taking it (a picture's start) and of a picture's end
    uint32_t held;                 // its field: a menu step holds the race while this isn't 0
    uint32_t car, car_status;      // GTRender::AsyncCarRenderer: the descriptor that sets up a car's blended status, and
                                   // where in the car that status is
    uint32_t camera_vt;            // GTEngine::InterpolatedRaceCameraStatus: what an object of it starts with
    uint32_t org_vt;               // what an Organizer::Impl starts with
};
int gt5_highfps_find(gt5_highfps_places* out, const char** missing);
int gt5_highfps_screens(uint32_t out[3]);
void gt5_highfps_screen(void);
}

namespace {

// The exchange object ("meter") the Organizer has two of: +0xA8 (steps that moved the race) and +0x188 (every pass).
const uint32_t kMeter[2] = {0xA8, 0x188};
const uint32_t kTaken = 0x34;      // the newer of the two states the drawing took; the older behind it
const uint32_t kHanded = 0x3C;     // the latest state handed over
const uint32_t kFraction = 0x90;   // 0 older .. 1 newer
const uint32_t kPassed = 0x94;     // vertical blanks since the last picture
// The application object: refreshes per picture, and "wait for one in any case".
const uint32_t kInterval = 0x1C, kAlways = 0x19;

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
void wrf(uint32_t ea, double v)
{
    const float f = (float)v;
    uint32_t u;
    memcpy(&u, &f, 4);
    wr32(ea, u);
}
bool guest_ok(uint32_t ea, uint32_t len) { return ea >= 0x10000u && !(ea & 3) && ea + len > ea && ea + len <= 0xD0000000u; }

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

void run(void (*fn)(ppu_context*), ppu_context* ctx)
{
    fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

struct Lock {
    std::atomic_flag& f;
    explicit Lock(std::atomic_flag& x) : f(x) { while (f.test_and_set(std::memory_order_acquire)) HF_PAUSE(); }
    ~Lock() { f.clear(std::memory_order_release); }
};

gt5_highfps_places s_at;
void (*s_step)(ppu_context*);
void (*s_take)(ppu_context*);
void (*s_end)(ppu_context*);
void (*s_car)(ppu_context*);
uint32_t s_screen_at[3];                   // without gt5_menuclock.cpp: the menu's showroom, paint room and film (gt5_highfps_screens)
void (*s_screen[3])(ppu_context*);
bool s_ready;                              // everything found and lifted
int s_menus;                               // gt5_menuclock_ready's answer
const char* s_menus_why = "";
std::atomic<bool> s_in{false};             // the wrappers are in

// ---- the race's thread: when each state was handed over -------------------------------------------------------------

std::atomic<uint32_t> s_org{0};            // the Organizer that draws the race
std::atomic<unsigned> s_turn{0};           // odd while a state is being handed over
gt5hf::Behind s_behind;                    // the race's thread only
std::atomic<int> s_late{0};                // the race fell behind real time with more than 60 pictures a second: its speed, 100 = real time
std::atomic<bool> s_hold{false};           // races are drawn at 60 (gt5_autorate.cpp)
std::atomic<bool> s_on{false};             // this picture is one of the evenly spaced ones, and a race's
gt5hf::Track s_track[2];                   // written between two moves of s_turn, by the race's thread only
uint32_t s_before[2];                      // that thread's, during a hand-over

}  // namespace

// The race's thread: around the game's hand-over function (Organizer::Impl, slot 0x3C). gt5_ticks.cpp's extra passes call the game's function
// themselves and put these around it.
extern "C" void gt5_highfps_step_begin(uint32_t org)
{
    if (!s_in.load(std::memory_order_relaxed) || org != s_org.load(std::memory_order_relaxed)) return;
    for (int i = 0; i < 2; i++) s_before[i] = rd32(org + kMeter[i] + kHanded);
    s_turn.fetch_add(1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);   // odd is seen before anything of the hand-over is
}
extern "C" void gt5_highfps_step_end(uint32_t org)
{
    if (!(s_turn.load(std::memory_order_relaxed) & 1u)) return;
    const double t = (double)cellGcm_beat_time_us();
    for (int i = 0; i < 2; i++) {
        const uint32_t now = rd32(org + kMeter[i] + kHanded);
        if (now != s_before[i]) s_track[i].add(now, t);
    }
    s_turn.fetch_add(1, std::memory_order_release);
    if (s_behind.step((double)cellGcm_clock_us(), (double)cellGcm_refresh_us(), s_on.load(std::memory_order_relaxed)))
        s_late.store((int)(s_behind.speed * 100.0), std::memory_order_relaxed);
    if (gt5_moves_on()) gt5_moves_step(rd32(org + kMeter[0] + kHanded), rd32(org + kMeter[1] + kHanded), t, (double)cellGcm_refresh_us());
}

namespace {

void org_step(ppu_context* ctx)
{
    const uint32_t org = (uint32_t)ctx->gpr[3];
    gt5_highfps_step_begin(org);
    run(s_step, ctx);
    gt5_highfps_step_end(org);
}

// ---- the application object, for one pacer call ---------------------------------------------------------------------

std::atomic<uint32_t> s_app{0};            // set to "no wait" by app_open, 0 = as the game has it
std::atomic<uint64_t> s_app_t{0};
uint32_t s_app_interval;
unsigned char s_app_always;
// The game's script reads and sets the number too, on other threads (gt5_highfps_interval): all of it under this lock.
std::atomic_flag s_app_lock = ATOMIC_FLAG_INIT;
uint64_t s_script_t;                       // the script is at it since then, 0 = it isn't
bool s_lent;                               // the number is the game's meanwhile

// Back as it was. What the game itself wrote in between stays.
void app_close()
{
    if (!s_app.load(std::memory_order_acquire)) return;
    Lock lock(s_app_lock);
    const uint32_t app = s_app.exchange(0, std::memory_order_acq_rel);
    if (!app) return;
    s_lent = false;
    if (rd32(app + kInterval) == 0) wr32(app + kInterval, s_app_interval);
    if (vm_base[app + kAlways] == 0) vm_base[app + kAlways] = s_app_always;
}

void app_open(uint32_t app)
{
    app_close();               // two ends without a start between them: never keep our own 0 as the game's
    const uint64_t now = cellGcm_clock_us();
    Lock lock(s_app_lock);
    s_app_interval = rd32(app + kInterval);
    s_app_always = vm_base[app + kAlways];
    s_app_t.store(now, std::memory_order_relaxed);
    s_app.store(app, std::memory_order_release);
    // (Its thread can be held up; one that never came back doesn't count for long. Signed: it may have come after `now`.)
    s_lent = s_script_t && (int64_t)(now - s_script_t) < 50000;
    if (!s_lent) wr32(app + kInterval, 0);
    vm_base[app + kAlways] = 0;
}

// ---- the drawing thread ----------------------------------------------------------------------------------------------

gt5hf::Slots s_slots;
gt5hf::Even s_even;
gt5hf::Gate s_gate;
std::atomic<bool> s_menu{false};           // ... and the menus'
std::atomic<unsigned> s_serial{0};         // its number, for what may happen once a picture (gt5_freecam.cpp)
double s_start, s_start_before;            // the moment it shows, near its start, and the one before it (0 = not one of ours)
std::atomic<uint64_t> s_screen_t{0};       // when one of the menu's per-picture screens was last drawn
std::atomic<uint64_t> s_org_t{0};
std::atomic_flag s_jump_lock = ATOMIC_FLAG_INIT;
gt5hf::Jumps s_jumps;
// The log's line every 5 s.
struct Count { unsigned n, late, clamped, unknown, again; double t0, late_ms; } s_n;
std::atomic<unsigned> s_n_jump{0};
int s_said_rate = 0;

void say_menu(double now, double interval)
{
    if (s_n.t0 <= 0.0) s_n.t0 = now;
    if (now - s_n.t0 < 30e6) return;
    static const char* const e = getenv("PS3_FRAME_LOG");
    static const bool quiet = e && *e == '0';
    if (!quiet)
        fprintf(stderr, "[high-rate] %.0f s: %.1f pictures of the menus a second (%.1f chosen), %u of %u began late (%.2f ms on average)\n",
                (now - s_n.t0) / 1e6, s_n.n * 1e6 / (now - s_n.t0), 1e6 / interval, s_n.late, s_n.n, s_n.late ? s_n.late_ms / s_n.late : 0.0);
    s_n = Count();
    s_n.t0 = now;
}

void say(double now, double interval)
{
    if (s_n.t0 <= 0.0) s_n.t0 = now;
    if (now - s_n.t0 < 5e6) return;
    static const char* const e = getenv("PS3_FRAME_LOG");
    static const bool quiet = e && *e == '0';
    if (!quiet) {
        char goal[32] = "no limit";
        if (interval > 1.0) snprintf(goal, sizeof goal, "%.1f chosen", 1e6 / interval);
        fprintf(stderr, "[high-rate] %.1f s: %.1f pictures of the race a second (%s), %u of %u began late (%.2f ms on average), "
                        "%u had no newer step to go to, %u no step time, %u took the step twice, %u jumps not blended\n",
                (now - s_n.t0) / 1e6, s_n.n * 1e6 / (now - s_n.t0), goal, s_n.late, s_n.n,
                s_n.late ? s_n.late_ms / s_n.late : 0.0, s_n.clamped, s_n.unknown, s_n.again, s_n_jump.exchange(0));
    }
    s_n = Count();
    s_n.t0 = now;
}

// A picture's start (slot 0x40): the pacer has let go. The game takes the two states and works out its fraction; then the
// fraction and the time passed are put right.
void org_take(ppu_context* ctx)
{
    app_close();
    const uint32_t org = (uint32_t)ctx->gpr[3];
    if (!s_on.load(std::memory_order_relaxed) || org != s_org.load(std::memory_order_relaxed)) {
        run(s_take, ctx);
        return;
    }
    gt5hf::Track track[2];
    const uint64_t r2 = ctx->gpr[2], lr = ctx->lr;
    bool whole = false;
    for (int tries = 0; tries < 6 && !whole; tries++) {
        // Both exchange objects taken from the same pass, with its time known: not while a state is being handed over
        // (well under a microsecond, unless that thread lost its processor: then no longer than 0.2 ms).
        unsigned turn = s_turn.load(std::memory_order_acquire);
        if (turn & 1u) {
            const unsigned long long until = cellGcm_clock_us() + 200;
            while (((turn = s_turn.load(std::memory_order_acquire)) & 1u) && cellGcm_clock_us() < until) HF_PAUSE();
        }
        if (tries) { ctx->gpr[3] = org; ctx->gpr[2] = r2; ctx->lr = lr; s_n.again++; }
        run(s_take, ctx);
        if (turn & 1u) break;      // it hangs: whatever was taken, without its time
        memcpy(&track, &s_track, sizeof track);
        std::atomic_thread_fence(std::memory_order_acquire);
        whole = s_turn.load(std::memory_order_relaxed) == turn;
    }
    if (rd32(org + s_at.held) != 0) return;      // a menu step has the race: its own clock
    const double period = (double)cellGcm_refresh_us();
    for (int i = 0; i < 2; i++) {
        gt5hf::Track::Pass p;
        if (!whole || !track[i].find(rd32(org + kMeter[i] + kTaken), &p)) {   // the game's own fraction, this once
            if (!i) s_n.unknown++;
            continue;
        }
        const double a = gt5hf::fraction(p, s_start, period);
        if (!i && a >= 1.0) s_n.clamped++;
        wrf(org + kMeter[i] + kFraction, a);
    }
    if (s_start_before > 0.0) {
        double passed = (s_start - s_start_before) / period;
        if (passed > 8.0) passed = 8.0;
        for (int i = 0; i < 2; i++) wrf(org + kMeter[i] + kPassed, passed);
    }
}

void wait_until(double t)
{
    for (;;) {
        const double left = t - (double)cellGcm_clock_us();
        if (left <= 0.0) return;
        if (left > 500.0) ps3_host_sleep_on(nullptr, (unsigned)(left - 300.0));   // a timer is a few tenths of a ms late
        else HF_PAUSE();
    }
}

void off(std::atomic<bool>& which = s_on)
{
    if (!which.exchange(false)) return;
    s_slots.reset();
    s_start = s_start_before = 0.0;
    rsx_high_rate_set(0);
}

// The next picture is one of ours: wait for its place, then the pacer may not.
void next_start(std::atomic<bool>& which, double now, double interval, bool goal, uint32_t app)
{
    if (!which.exchange(true)) { s_slots.reset(); s_even.reset(); s_start = 0.0; s_n = Count(); }
    const double last = s_slots.last, at = s_slots.next(now, interval);
    if (at > now) wait_until(at);
    else if (last > 0.0 && goal && at - last - interval > 200.0) { s_n.late++; s_n.late_ms += (at - last - interval) / 1000.0; }
    s_start_before = s_start;
    s_start = s_even.next(at);
    s_n.n++;
    s_serial.fetch_add(1, std::memory_order_relaxed);
    if (&which == &s_on) say(now, interval); else say_menu(now, interval);
    app_open(app);
}

// A picture's end (slot 0x38): is the next one one of ours, and when does it start?
void org_end(ppu_context* ctx)
{
    const uint32_t org = (uint32_t)ctx->gpr[3];
    run(s_end, ctx);
    const unsigned long long now = cellGcm_clock_us();
    if (!guest_ok(org, 4) || rd32(org) != s_at.org_vt) return;
    if (gt5_moves_on()) gt5_moves_end(rd32(org + kMeter[1] + kTaken + 4), rd32(org + kMeter[1] + kTaken));
    if (org != s_org.load(std::memory_order_relaxed)) {
        // Another Organizer (there is one at a time as a rule): it takes over once the one before is gone.
        if (s_org.load(std::memory_order_relaxed) && now - s_org_t.load(std::memory_order_relaxed) < 500000) return;
        off();
        s_gate = gt5hf::Gate();
        s_org.store(org, std::memory_order_relaxed);
        gt5_telemetry_org_seen(org);
    }
    // Nothing drawn for a while (a menu, a load): it starts over.
    if (now - s_org_t.exchange(now, std::memory_order_relaxed) > 250000) { off(); s_gate = gt5hf::Gate(); }
    // thousandths of a picture a second, -1 no limit, 0 the game's own 60
    const int want = s_late.load(std::memory_order_relaxed) || s_hold.load(std::memory_order_relaxed) ? 0 : rsx_high_rate_want();
    if (!want) { off(); s_gate = gt5hf::Gate(); return; }
    if (s_menu.load(std::memory_order_relaxed) && s_app.load(std::memory_order_relaxed)) { s_gate = gt5hf::Gate(); return; }   // the menus' picture
    const uint32_t app = gt5_framerate_app();
    const long long age = gt5_race_view_age_ms();
    // Nor while a load runs on faster beats: it takes a step a picture, and nobody sees the ones behind its screen. At 80 a second
    // the second race of a session took 4.2 s to its first picture, the first one (not above 60 yet) 0.6 s.
    const bool can = app && rd32(app + kInterval) <= 1u && rd32(org + s_at.held) == 0 && age >= 0 && age < 250 &&
                     now - s_screen_t.load(std::memory_order_relaxed) > 500000 && !cellGcm_fast_beat_on();
    if (!s_gate.step((double)now, can)) { off(); return; }
    const double interval = want < 0 ? 1.0 : 1e9 / want;
    rsx_high_rate_set(want < 0 ? 1u : (unsigned)(interval + 0.5));
    if (s_said_rate != want) {
        s_said_rate = want;
        if (want < 0) fprintf(stderr, "[frame-rate] the race is drawn as often as the PC can; its 60 steps a second stay\n");
        else fprintf(stderr, "[frame-rate] the race is drawn up to %.2f times a second; its 60 steps a second stay\n", want / 1000.0);
    }
    next_start(s_on, (double)now, interval, want > 0, app);
}

// It went away between a picture's end and the next one's start, so nobody put the pacer back.
void gone()
{
    app_close();
    s_on.store(false, std::memory_order_relaxed);
    s_menu.store(false, std::memory_order_relaxed);
    rsx_high_rate_set(0);
}

gt5hf::Gate s_menu_gate;

// The menu's screens that count pictures, where gt5_menuclock.cpp isn't in: 60 a second while one is drawn.
template <int I>
void screen(ppu_context* ctx)
{
    gt5_highfps_screen();
    run(s_screen[I], ctx);
}
void (*const kScreen[3])(ppu_context*) = {screen<0>, screen<1>, screen<2>};

// ---- jumps -------------------------------------------------------------------------------------------------------------

void rd_pose(uint32_t ea, gt5hf::Pose* p)
{
    for (int i = 0; i < 4; i++) p->q[i] = rdf(ea + 4 * i);
    for (int i = 0; i < 3; i++) p->p[i] = rdf(ea + 16 + 4 * i);
}
bool jumps(uint32_t obj, uint32_t older, uint32_t newer)
{
    if (older == newer || !guest_ok(older, 32) || !guest_ok(newer, 32)) return false;
    gt5hf::Pose a, b;
    rd_pose(older, &a);
    rd_pose(newer, &b);
    Lock lock(s_jump_lock);
    return s_jumps.jump(obj, a, b);
}
void same_state(uint32_t older_at, uint32_t newer_at)
{
    const uint32_t v = rd32(newer_at);
    if (v) wr32(older_at, v);
}

// A car's blended status has just been set up for this picture: the older state at +16 and the newer at +20, and the same for
// its four wheels (+0x20, 28 bytes each) and suspensions (+0x90, 20 bytes each), older at +4, newer at +8.
void car(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    run(s_car, ctx);
    const uint32_t st = self + s_at.car_status;
    if (gt5_moves_on())
        if (const uint32_t org = s_org.load(std::memory_order_relaxed)) gt5_moves_car(self, st, rd32(org + kMeter[0] + kTaken + 4), rd32(org + kMeter[0] + kTaken));
    if (!s_on.load(std::memory_order_relaxed)) return;
    if (!guest_ok(st, 0x100) || !jumps(self, rd32(st + 16), rd32(st + 20))) return;
    same_state(st + 16, st + 20);
    for (uint32_t i = 0; i < 4; i++) {
        same_state(st + 0x20 + 28 * i + 4, st + 0x20 + 28 * i + 8);
        same_state(st + 0x90 + 20 * i + 4, st + 0x90 + 20 * i + 8);
    }
    s_n_jump.fetch_add(1, std::memory_order_relaxed);
}

// ---- start -------------------------------------------------------------------------------------------------------------

void put_in()
{
    if (!s_ready || !(rsx_high_rate_asked() || gt5_moves_on()) || s_in.exchange(true)) return;
    // The descriptor's own address stands in for the function: the vtable call lands in the wrapper. One aligned word each.
    const uint32_t opd[] = {s_at.step, s_at.take, s_at.end, s_at.car, s_screen_at[0], s_screen_at[1], s_screen_at[2]};
    for (const uint32_t o : opd) if (o) wr32(o, o);
    gt5_stepblend_start();
    if (s_menus == 2) fprintf(stderr, "[frame-rate] above 60: races and menus\n");
    else fprintf(stderr, "[frame-rate] above 60: races only, the menus stay at 60 (%s)\n", s_menus_why);
    if (!s_menus && !(s_screen_at[0] && s_screen_at[1] && s_screen_at[2]))
        fprintf(stderr, "[frame-rate] not found in the menus:%s%s%s. Right after a race that may run too fast for a quarter of a second\n",
                s_screen_at[0] ? "" : " showroom", s_screen_at[1] ? "" : " paint room", s_screen_at[2] ? "" : " films");
}
void setting_changed(const char*, const char*, const char*, void*) { put_in(); }

void loaded()
{
    const char* missing = nullptr;
    if (!gt5_highfps_find(&s_at, &missing)) {
        if (rsx_high_rate_asked())
            fprintf(stderr, "[frame-rate] above 60: nothing, races and menus stay at 60 (not as expected in this game version: %s)\n",
                    missing ? missing : "something");
        return;
    }
    struct { uint32_t opd; void (**fn)(ppu_context*); void (*wrapper)(ppu_context*); } w[] = {
        {s_at.step, &s_step, org_step}, {s_at.take, &s_take, org_take}, {s_at.end, &s_end, org_end}, {s_at.car, &s_car, car}};
    for (auto& x : w)
        if (!(*x.fn = lifted(rd32(x.opd)))) {
            fprintf(stderr, "[frame-rate] above 60: nothing, races and menus stay at 60 (0x%08X isn't in the lifted code)\n", rd32(x.opd));
            return;
        }
    // The menus: right at any rate, or at least their screens say when they are drawn (gt5_highfps_screen). Whatever is
    // missing there costs the menus only.
    s_menus = gt5_menuclock_ready(&s_menus_why);
    if (!s_menus) {
        gt5_highfps_screens(s_screen_at);
        for (int i = 0; i < 3; i++) {
            if (s_screen_at[i] && !(s_screen[i] = lifted(rd32(s_screen_at[i])))) s_screen_at[i] = 0;
            if (s_screen_at[i]) ppu_register_function(s_screen_at[i], kScreen[i]);
        }
    }
    for (auto& x : w) ppu_register_function(x.opd, x.wrapper);   // nothing calls them until put_in
    s_ready = true;
    rsx_high_rate_ready();
    gt5_settings_on_change("GT5_SPEED", setting_changed, nullptr);
    put_in();
}

const int s_loaded = (ps3_on_loaded(loaded), 0);

// ---- the search ----------------------------------------------------------------------------------------------------------

const uint32_t ANY = 0, ALL = ~0u, HI = 0xFFFF0000u, BL = 0xFC000003u;

// The slot (byte offset from the first function) below `end` whose code reads like this; its descriptor, 0 if there isn't one
// or there are two.
template <int N>
uint32_t slot_like(uint32_t vt, uint32_t end, const uint32_t (&w)[N], const uint32_t (&m)[N], uint32_t* slot = nullptr, uint32_t from = 0)
{
    uint32_t found = 0;
    for (uint32_t k = from; vt && k < end; k += 4) {
        const uint32_t opd = gt5_find_slot_opd(vt, (int)(k / 4)), code = gt5_find_opd_code(opd);
        if (!opd) break;           // the vtable's end
        if (!code) continue;
        int i = 0;
        while (i < N && (gt5_find_rd32(code + 4 * i) & m[i]) == (w[i] & m[i])) i++;
        if (i < N || opd == found) continue;
        if (found) return 0;
        found = opd;
        if (slot) *slot = k;
    }
    return found;
}
template <int N>
int how_many(const uint32_t (&w)[N], uint32_t* at, const uint32_t (*m)[N] = nullptr)
{
    uint32_t all[N];
    for (int i = 0; i < N; i++) all[i] = m ? (*m)[i] : ALL;
    uint32_t a[2] = {0, 0};
    const int n = gt5_find_pattern_all(w, all, N, a, 2);
    if (at) *at = a[0];
    return n;
}
// A descriptor that only this class uses (a wrapper on a shared one would be called for other objects too).
bool own(uint32_t opd)
{
    const gt5_find_segs* s = gt5_find_segments();
    const uint32_t a = opd ? gt5_find_word(opd, s->data_lo, s->data_hi) : 0;
    return a && !gt5_find_word(opd, a + 4, s->data_hi);
}

}  // namespace

// The race's view is about to be made from this camera status (gt5_freecam.cpp, before the game's own function): the older
// state's address at +4, the newer's at +8.
extern "C" void gt5_highfps_camera(uint32_t status)
{
    if (gt5_moves_on() && guest_ok(status, 20) && rd32(status) == s_at.camera_vt)
        if (const uint32_t org = s_org.load(std::memory_order_relaxed)) gt5_moves_camera(status, rd32(org + kMeter[1] + kTaken + 4), rd32(org + kMeter[1] + kTaken));
    if (!s_on.load(std::memory_order_relaxed) || !guest_ok(status, 20) || rd32(status) != s_at.camera_vt) return;
    if (!jumps(status, rd32(status + 4), rd32(status + 8))) return;
    same_state(status + 4, status + 8);
    s_n_jump.fetch_add(1, std::memory_order_relaxed);
}

// A driver's pose is about to be made from this blended status (gt5_drivers.cpp, before the game's own function): the older
// state's address at +4, the newer's at +8. Put back on the track with its car, it isn't drawn half way either.
extern "C" void gt5_highfps_driver(uint32_t status)
{
    if (!s_on.load(std::memory_order_relaxed) || !guest_ok(status, 20)) return;
    if (jumps(status, rd32(status + 4), rd32(status + 8))) same_state(status + 4, status + 8);
}

// ---- the menus (gt5_menuclock.cpp; the drawing thread) -------------------------------------------------------------------

// The menus' object at a picture's start: the pacer has let go.
extern "C" void gt5_highfps_menu_begin(void) { app_close(); }

// ... and at its end. may: what the menus count in pictures is made right. Where a race view is drawn the race's own end
// (above) decides, before or after this one.
extern "C" void gt5_highfps_menu_end(int may)
{
    if (!s_ready) return;
    const int want = rsx_high_rate_want();
    const long long age = gt5_race_view_age_ms();       // below 0: not known, so neither a race nor a menu
    if (age < 0 || age >= 250) off();                    // the race is over, whether its object still says so or not
    const uint32_t app = gt5_framerate_app();
    const double now = (double)cellGcm_clock_us();
    const bool can = want && may && age >= 250 && app && rd32(app + kInterval) <= 1u && !cellGcm_fast_beat_on();
    if (!s_menu_gate.step(now, can)) { off(s_menu); return; }
    const double interval = want < 0 ? 1e6 / 240 : 1e9 / want;
    rsx_high_rate_set((unsigned)(interval + 0.5));
    static int said;
    if (said != want) {
        said = want;
        fprintf(stderr, "[frame-rate] the menus are drawn up to %.2f times a second\n", 1e6 / interval);
    }
    next_start(s_menu, now, interval, true, app);
}

// The race that is on fell behind real time, so it is drawn at 60 from then on: its speed then, 100 = real time; 0 = it keeps time.
// hold: a new race begins (or none is on); 1 = at 60 from its start. Any thread.
extern "C" int gt5_highfps_late(void) { return s_late.load(std::memory_order_relaxed); }
extern "C" void gt5_highfps_hold(int at60) { s_hold.store(at60 != 0, std::memory_order_relaxed); s_late.store(0, std::memory_order_relaxed); }

// 1 for a picture of more than 60 a second whose start and the one before it are known, in microseconds.
extern "C" int gt5_highfps_picture(double* start, double* before)
{
    if (!s_on.load(std::memory_order_relaxed) && !s_menu.load(std::memory_order_relaxed)) return 0;
    if (!(s_start_before > 0.0) || !(s_start > s_start_before)) return 0;
    *start = s_start;
    *before = s_start_before;
    return 1;
}

// A menu's screen that counts pictures is drawn (the menus stay at 60): 60 a second for the next half second, also with a
// race behind it.
extern "C" void gt5_highfps_screen(void)
{
    s_screen_t.store(cellGcm_clock_us(), std::memory_order_relaxed);
    if (s_app.load(std::memory_order_relaxed)) gone();     // a race's own picture has put it back by now
}

// The game's script reads or sets the refreshes a picture (gt5_framerate.cpp: 1 before its function, 0 after it), on any
// thread. Between a picture's end and the next one's start our 0 is there; a script that keeps what it read and sets it
// again later would set that 0 for good. So it sees the game's own number, and what it leaves there is the game's from then
// on.
extern "C" void gt5_highfps_interval(int before)
{
    const uint64_t now = cellGcm_clock_us();
    Lock lock(s_app_lock);
    const uint32_t app = s_app.load(std::memory_order_relaxed);
    s_script_t = before ? now : 0;
    if (before) {
        if (app && rd32(app + kInterval) == 0) { wr32(app + kInterval, s_app_interval); s_lent = true; }
        return;
    }
    if (!app || !s_lent) return;           // the next picture has begun meanwhile: it put things right itself
    s_lent = false;
    const uint32_t v = rd32(app + kInterval);
    if (v > 1) return;                     // the game's own 30 (GT5_GAME_30FPS=1)
    s_app_interval = v;
    wr32(app + kInterval, 0);
}

// For gt5_stepblend.cpp: the race's Organizer (any thread), and the exchange object whose two states, with its fraction, this
// picture of the race is drawn between (the drawing thread); 0 at 60 pictures a second and while a menu step has the race.
extern "C" uint32_t gt5_highfps_race(void) { return s_org.load(std::memory_order_relaxed); }
extern "C" uint32_t gt5_highfps_pair(void)
{
    const uint32_t org = s_on.load(std::memory_order_relaxed) ? s_org.load(std::memory_order_relaxed) : 0;
    return org && rd32(org + s_at.held) == 0 ? org + kMeter[0] : 0;
}
// The number of this picture while more than 60 are drawn, else 0.
extern "C" unsigned gt5_highfps_serial(void)
{
    if (!s_on.load(std::memory_order_relaxed) && !s_menu.load(std::memory_order_relaxed)) return 0;
    const unsigned n = s_serial.load(std::memory_order_relaxed);
    return n ? n : 1u;
}

// At every vertical blank (gt5_framerate.cpp's beat): half a second without a picture of the race. Without this the menus
// after it would run without any pace.
extern "C" void gt5_highfps_beat(void)
{
    if (!s_in.load(std::memory_order_relaxed) && gt5_moves_on()) put_in();    // the renderer wants the steps (gt5_moves.cpp)
    if (!s_app.load(std::memory_order_relaxed)) return;
    if ((int64_t)(cellGcm_clock_us() - s_app_t.load(std::memory_order_relaxed)) < 500000) return;   // (signed: opened just now)
    gone();
}

// The menu's screens that count pictures, by what their code looks like, whatever the version: the showroom's drawing (mflr /
// bl / stdu / addi r5,r6,r7 of three locals), the paint room's (the same slot: hands on to an object of its own) and a
// film's step; each runs once in every picture that shows one. Descriptors, 0 for one that isn't found or that another class
// uses too; returns how many there are. Reads the executable only.
extern "C" int gt5_highfps_screens(uint32_t out[3])
{
    static const uint32_t kScene[] = {0x7C0802A6, 0x48000001, 0xF821FF00, 0x38A1007C, 0x38C10078, 0x38E10074};
    static const uint32_t kSceneM[] = {ALL, BL, 0xFFFFFF00, ALL, ALL, ALL};
    static const uint32_t kFilm[] = {0x7C0802A6, 0x48000001, 0x38030018, 0x7C7F1B78, 0x78000020, 0x7C7D1B78, 0xF821FEF1};
    static const uint32_t kFilmM[] = {ALL, BL, ALL, ALL, 0xFF00FFFF, ALL, ALL};
    static const uint32_t kPaint[] = {0x80630000, 0x48000000}, kPaintM[] = {HI, BL};
    uint32_t k = 0;
    out[0] = slot_like(gt5_find_vtable("N6GTMENU10mSceneFaceE"), 0x280, kScene, kSceneM, &k);
    out[1] = out[0] ? slot_like(gt5_find_vtable("N6GTMENU14mPaintingBoothE"), k + 4, kPaint, kPaintM, nullptr, k) : 0;
    out[2] = slot_like(gt5_find_vtable("9mMoviePS3"), 0x30, kFilm, kFilmM);
    int n = 0;
    for (int i = 0; i < 3; i++) { if (!own(out[i])) out[i] = 0; n += out[i] != 0; }
    return n;
}

// Every place, or 0 and the name of the first one that isn't as expected. Reads the executable only.
extern "C" int gt5_highfps_find(gt5_highfps_places* out, const char** missing)
{
    gt5_highfps_places p;
    memset(&p, 0, sizeof p);
    *missing = nullptr;
    auto need = [&](bool ok, const char* what) { if (!ok && !*missing) *missing = what; };

    // The Organizer. Its slot 0x40 tells where the "a menu step holds the race" field is, and that the two exchange objects
    // are at +0xA8 and +0x188.
    const uint32_t org = gt5_find_vtable("N11GTFramework9Organizer4ImplE");
    if (org) {
        p.org_vt = org + 8;
        p.end = gt5_find_slot_opd(org, 0x38 / 4);
        p.step = gt5_find_slot_opd(org, 0x3C / 4);
        p.take = gt5_find_slot_opd(org, 0x40 / 4);
        const uint32_t c = gt5_find_opd_code(p.take);
        static const uint32_t w[] = {0x3D230000, 0x7C0802A6, 0xF821FF81, 0xFBE10078, 0xF8010090, 0x7C7F1B78, 0x80090000, 0x386300A8, 0x2F800000};
        static const uint32_t m[] = {HI, ALL, ALL, ALL, ALL, ALL, HI, ALL, ALL};
        bool same = c != 0;
        for (int i = 0; same && i < 9; i++) same = (gt5_find_rd32(c + 4 * i) & m[i]) == w[i];
        bool second = false;
        for (int i = 9; same && i < 20; i++) second |= gt5_find_rd32(c + 4 * i) == 0x387F0188u;
        if (same && second)
            p.held = (gt5_find_rd32(c) << 16) + (uint32_t)(int32_t)(int16_t)(gt5_find_rd32(c + 24) & 0xFFFF);
    }
    need(p.held > 0 && p.held < 0x100000 && !(p.held & 3), "the race's Organizer");
    need(gt5_find_opd_code(p.end) && gt5_find_opd_code(p.step) && own(p.end) && own(p.step) && own(p.take), "the race's Organizer");

    // The exchange object's ring: handing over (the new pair goes to +0xC and +0x10, counted by five), and taking (from there
    // to +4 and +8). Both as they are, or the numbers in kTaken and kHanded are wrong.
    static const uint32_t kHand[] = {0x81030000, 0x3D206666, 0x80A3000C, 0x39680001, 0x80C30004, 0x61296667,
                                     0x80E30008, 0x7D6AFE70, 0x7D244B78, 0x9103000C, 0x90A30010};
    static const uint32_t kTake[] = {0x8003000C, 0x81230010, 0x90030004, 0x91230008, 0x4E800020};
    need(how_many(kHand, nullptr) >= 1 && how_many(kTake, nullptr) >= 1, "the race's exchange of states");

    // The pacer's call: refreshes a picture from +0x1C, "wait for one" from +0x19. (The first word is what the half-rate mod
    // replaces in the lifted code.)
    static const uint32_t kPacer[] = {0x8089001C, 0x88A90019, 0x7C8407B4, 0x68A50001, 0x7C802214, 0x48000001};
    static const uint32_t kPacerM[] = {ANY, ALL, ALL, ALL, ALL, BL};
    need(how_many(kPacer, nullptr, &kPacerM) == 1, "the frame pacer");

    // A car's per-picture function: where it copies the two wheel pointers and fractions into the blended status.
    static const uint32_t kCar[] = {0x38FD0000, 0x8121007C, 0x38000004, 0xC0010088, 0xC1A1008C,
                                    0x387D0000, 0x7C0903A6, 0x80010078, 0x9127000C, 0x90070008};
    static const uint32_t kCarM[] = {HI, ALL, ALL, ALL, ALL, HI, ALL, ALL, ALL, ALL};
    uint32_t at = 0;
    if (how_many(kCar, &at, &kCarM) == 1) {
        const uint32_t status = gt5_find_rd32(at) & 0xFFFF, wheels = gt5_find_rd32(at + 20) & 0xFFFF;
        uint32_t c = at;
        while (c > at - 0x400 && gt5_find_rd32(c) >> 16 != 0xF821) c -= 4;
        const uint32_t vt = gt5_find_vtable("N8GTRender16AsyncCarRendererE");
        for (int k = 0; vt && k < 64 && !p.car; k++) {
            const uint32_t opd = gt5_find_slot_opd(vt, k);
            if (!opd) break;
            if (gt5_find_opd_code(opd) == c) p.car = opd;
        }
        if (wheels == status + 0x20 && status >= 0x1000 && status < 0x8000 && !(status & 3)) p.car_status = status;
    }
    need(own(p.car) && p.car_status, "the cars' blending");

    const uint32_t cam = gt5_find_vtable("N8GTEngine28InterpolatedRaceCameraStatusE");
    p.camera_vt = cam ? cam + 8 : 0;
    need(cam != 0, "the race camera's blending");
    *out = p;
    return !*missing;
}
