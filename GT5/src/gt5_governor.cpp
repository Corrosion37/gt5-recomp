// GT5 automatic detail ("the detail governor", lowend60 ledger D1): while the player drives, the least visible detail
// is held down one step at a time when the PC can't keep up, and given back slowly when it can (built into gt5:
// CMakeLists.txt). Design and reasons: wip_v0102\lowend60\designs\governor\DESIGN.md; what can go wrong: RISKS.md there;
// what changed when it went into the tree: APPLIED.md there.
//
// Kind: hand-written code in GT5\src, gt5_ticks.cpp style. No hook of its own: gt5_ticks.cpp's Organizer update wrapper
// (org_update, once per vblank pass of the thread that runs the race) calls gt5_governor_pass, and only once
// GT5_AUTO_DETAIL has been on (gt5_ticks_wrap_for_governor). The detail is changed through caps that gt5_carlod.cpp,
// gt5_carshadow.cpp and gt5_envshadow.cpp read on every render call next to the player's own settings: the lower detail
// of the two is drawn, so a lever the player has set lower is never raised. Nothing here writes a setting (settings.bat
// stays the player's), changes the frame rate (GT5_SPEED: an automatic 60/30 switch was rejected by the owner), the
// number of cars (PS3_RACE_CARS) or anything the race simulation reads: replays, lap times, ghosts and LAN races see
// the same race.
//
// GT5_AUTO_DETAIL=1        on (default off). On Linux too, in a build with the Detail settings (GT5_LINUX_DETAIL).
// GT5_AUTO_DETAIL_FLOOR=N  the deepest step it may take, 1..12 (default 12: all of kSteps).
// GT5_AUTO_DETAIL_CEIL=N   the most detail it gives back, 0..11 (default 0: all the way back to the player's own).
// GT5_AUTO_DETAIL_START=N  the step the first race of a session starts at (default on 4 logical processors or fewer:
//                          8, only your car's shadow, or 9, no car shadows, where the nearest-cars rule can't be used;
//                          else 4). Later races start where the last race's first 30 s said.
// GT5_AUTO_DETAIL_LOG=1    also a [gov-log] line every 5 s while driving.
// GT5_HEAVY_TRACKS=1..3    [heavy] lighter detail on heavy tracks (default off; on its own or with GT5_AUTO_DETAIL):
//                          while you drive on a track of the list, at least step 2 / 4 / 9 of the ladder below, and
//                          the track's own detail (as PS3_WORLD_DETAIL) at most 75 / 50 / 50 %. Your own detail again
//                          as soon as you stop driving (the same rule as below: a pause, a replay, the race's end) and
//                          on every other track.
// GT5_HEAVY_TRACK_LIST=... the tracks, in place of the built-in list (kHeavy): its names or the game's track codes
//                          (c066 = Rome), comma separated. The log's [heavy] line names the code of each track driven.
// Which track (the [heavy] part): while the setting is on, gt5_modfiles.cpp's hook on the game's path lookup hands every
// path here (gt5_heavy_path_seen, any thread, no allocation). A track's files are crs/<code>.<kind>, the code being the
// first string of its row in the COURSE table (specdb UnistrDB: c066 rome, c163 r_rome): the skies .sky / .envsky of
// every layout are such files [V: the collect pass's file list]; that a race's own load passes the hook with them is
// [I], not seen in a race. The last code seen when driving starts is taken as the race's track. Its levers are the
// ones this file already changes in a race, plus a cap on the track's detail (gt5_carlod_gov_world), which the
// player's PS3_WORLD_DETAIL changes the same way in a race from the menu.
//
// What it watches, every half second of the race thread's passes (DESIGN.md (b)):
//   frames   cellGcm_flip_present_count(): the game's frames put on the display, either renderer, frame generation
//            not counted; against the beat (cellGcm_refresh_us, 59.94 a second), halved for the 30 fps game.
//   clock    the vblank passes that reach the Organizer against the beat: under 1 the race runs in slow motion
//            (the figure gt5_ticks.cpp's tick_auto uses to raise the tick thread).
//   cars     car render calls a frame (gt5_carlod.cpp's counter): high while the field is together on screen.
//   driving  gt5_car_state_fresh(): the telemetry's hook on the player's human driver updated within 0.5 s.
//   (logged only) the whole game's processor time, for tuning from players' logs.
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>   // GetProcessTimes, GetProcessAffinityMask: the processor figure in the log; GetCurrentThreadId
#else
#include <pthread.h>
#include <sched.h>
#include <time.h>
#endif

#include "gt5_telemetry.h"   // gt5_telemetry_found, gt5_car_state_fresh, gt5_car_state_read

#include <atomic>   // [heavy] the track seen by the path hook (another thread)

extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" volatile unsigned g_gt5_settings_gen;   // counts every change of a setting (one load to test)
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_v, const char* new_v, void* user),
                                       void* user);
extern "C" uint32_t cellGcm_flip_present_count(void);   // cellGcmSys.c (u32): frames put on the display (any renderer)
extern "C" int rsx_frame_rate_has_switch(void);          // rsx_frame_rate.c: 1 = this build has the 30 fps switch
extern "C" int rsx_frame_rate_chosen30(void);            // rsx_frame_rate.c: [cool] Frame rate 30, or Run cooler 3
extern "C" int rsx_rate_requests(void);                  // rsx_frame_rate.c: [idle] who holds the game at 30 for a while
extern "C" int gt5_cool_level(void);                     // gt5_settings.c: [cool] Run cooler, 0 = off
// gt5_carlod.cpp
extern "C" int gt5_car_detail_found(void);
extern "C" int gt5_car_passes_found(void);
extern "C" int gt5_world_shadow_found(void);
extern "C" void gt5_carlod_gov_attach(int on);                                 // [gov] wrappers in; caps read or not
extern "C" void gt5_carlod_gov_caps(float car, float shadow_car, float shadow_dist, int layers, int no_car_shadow,
                                    int shadow_near);
extern "C" unsigned gt5_carlod_gov_draws(void);                                // [gov] car render calls so far
extern "C" int gt5_car_shadow_rough_found(void);                               // [rough] the roughest-level bit is found
extern "C" void gt5_carlod_gov_rough(int on);                                  // [rough] cap: roughest models in shadows
// gt5_carshadow.cpp
extern "C" int gt5_carshadow_found(void);                                      // the nearest-cars rule can act here
// gt5_envshadow.cpp
extern "C" int gt5_envshadow_found(void);
extern "C" int gt5_envshadow_gov_attach(void);                                 // [gov] 0 = the rate can't act here
extern "C" void gt5_envshadow_gov_rate(int rate);
extern "C" int gt5_envshadow_gov_far(int n);                                   // [far] 0 = can't act here
// gt5_ticks.cpp
extern "C" void gt5_ticks_wrap_for_governor(void);                             // [gov] org_update calls us each pass
// [heavy]
extern "C" int gt5_world_detail_found(void);                                   // gt5_carlod.cpp: the track's detail
extern "C" void gt5_carlod_gov_world(float f);                                 // gt5_carlod.cpp: cap on it (0 = none)
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);

namespace {

// ---- tuning (DESIGN.md (c)); every number here is a first guess to be checked against players' [gov] lines ----------
const double kWindowUs = 500000.0;     // one verdict every half second of the race thread's passes
const int kHist = 8;                   // windows kept: 4 s
const float kBehind = 0.95f;           // frames against the beat over 1 s AND over the newest half second: under = behind
const float kClockBehind = 0.97f;      // the race clock (vblank passes against the beat), the same way
const float kBadly = 0.75f;            // over 1 s: two steps at once
const float kClockBadly = 0.90f;
const float kSteady = 0.985f;          // over 4 s: keeping up ...
const float kClockSteady = 0.99f;
const float kSteadyWorst = 0.93f;      // ... with no half second that lost more than two frames
const double kDownGap = 1.0;           // seconds of driving between two steps down
const double kUpAfterDown = 6.0;       // ... from a step down to the next step up
const double kUpGap = 4.0;             // ... between two steps up
const double kWaitSmall = 20.0;        // a step's first try back while the field hasn't spread out; doubles per failed try
const double kWaitVisible = 40.0;      // the same for a step the eye sees at once (shadow layers, car shadows)
const double kWaitMax = 240.0;
const float kLighter = 0.80f;          // cars drawn a frame down to this share of what they were at the step down: try back
const double kFailWithin = 8.0;        // a step down this soon after a step up: that try failed
const double kHeldFor = 30.0;          // a step up that held this long takes one failure off its step
const int kStreak = 3;                 // steps down in a run, then a look at whether they helped
const double kStreakLook = 2.5;        // seconds after the last of them
const float kStreakGain = 0.03f;       // what the run must have won: frames (share of the beat) ...
const float kStreakClockGain = 0.02f;  // ... or race clock
const double kStallFirst = 60.0;       // no step down for this long after a run that didn't help; doubles, per race
const double kStallMax = 480.0;
const double kReleaseAfter = 3.0;      // not driving this long: the caps come off (pause, replay, Photo Mode, race end)
const double kRaceOverAfter = 120.0;   // ... this long: the race is over (its summary line)
const double kLearnAt = 30.0;          // the first seconds of a race, which set where the next race starts
const float kRampDown = 0.6f;          // car detail and shadow distance slide: factor per second going down ...
const float kRampUp = 0.25f;           // ... and coming back
const int kMaxLines = 300;             // step lines a session (race summaries are always written)

// ---- the ladder: least visible first; each step holds down what the one above it does, and more ---------------------
// Gains measured by JohnnyGusta (i5-9400F + GTX 1650, first 85 s of a 12-car race, each lever ALONE, from 20-21 fps):
// car shadows off 29.8-30.0, shadow layers 1 25.2, car detail 10 24.3, shadow distance 10 24.1, shadow rate 8 26.4.
// Steps 1-4 use milder values than those, and steps 6-8 (the nearest-cars rule of gt5_carshadow.cpp, PS3_CAR_SHADOW_NEAR)
// are between "every car" and "no car shadows": their gains are not measured (guesses in DESIGN.md (c), APPLIED.md).
struct Step {
    float car;           // car detail factor, every pass (as PS3_CAR_DETAIL / 100); 0 = not held down
    float shadow_car;    // car detail factor in the shadow pass only (new lever, gt5_carlod.cpp [gov]); 0 = not held down
    float shadow_dist;   // sun shadow distance factor (as PS3_SHADOW_DIST / 100); 0 = not held down
    int layers;          // at most this many sun shadow layers (as PS3_SHADOW_CASCADES 1..8); -1 = not held down
    int shadow_near;     // only your car and this many nearest cast shadows (as PS3_CAR_SHADOW_NEAR); -1 = not held down
    int no_car_shadow;   // 1 = the cars are left out of the shadow pass (as PS3_CAR_NO_SHADOW)
    int rate;            // sun shadows redrawn at most every rate/60 s (as PS3_SHADOW_RATE); 1 = not held down
    int visible;         // 1 = a change the eye sees at once: a try back from it waits twice as long
    const char* what;    // for the log
    // Overhaul job `shadow` (wip_v0102\overhaul\shadow\DESIGN.md; gains not measured): after `what` so the rows above
    // keep their columns.
    int shadow_rough = 0;  // 1 = the cars' roughest models in the shadow pass (as PS3_CAR_SHADOW_ROUGH, gt5_carlod.cpp)
    int far_rate = 1;      // the farther sun shadow layers drawn every far_rate-th run (as PS3_SHADOW_FAR_RATE); 1 = not
};
const Step kSteps[] = {
    {0.00f, 0.00f, 0.00f, -1, -1, 0, 1, 0, "your own detail"},
    {0.70f, 0.00f, 0.00f, -1, -1, 0, 1, 0, "far cars simpler (car detail 70 %)"},
    {0.70f, 0.00f, 0.75f, -1, -1, 0, 1, 0, "shorter sun shadows (75 %)"},
    {0.70f, 0.25f, 0.75f, -1, -1, 0, 1, 0, "simpler cars in the shadow pass (25 %, or their simplest models)", 1},
    {0.50f, 0.25f, 0.50f, -1, -1, 0, 1, 0, "car detail 50 %, sun shadows 50 %, far shadow layers every 2nd run", 1, 2},
    {0.50f, 0.25f, 0.50f,  2, -1, 0, 1, 1, "2 sun shadow layers", 1, 2},
    {0.50f, 0.25f, 0.50f,  2,  3, 0, 1, 1, "car shadows: yours and the 3 nearest", 1, 2},
    {0.50f, 0.25f, 0.50f,  2,  1, 0, 1, 1, "car shadows: yours and the nearest", 1, 2},
    {0.50f, 0.25f, 0.50f,  2,  0, 0, 1, 1, "car shadows: only yours", 1, 2},
    {0.50f, 0.00f, 0.50f,  2, -1, 1, 1, 1, "no car shadows", 0, 2},
    {0.50f, 0.00f, 0.50f,  1, -1, 1, 1, 1, "1 sun shadow layer", 0, 2},
    {0.50f, 0.00f, 0.50f,  1, -1, 1, 2, 0, "sun shadows redrawn 30 times a second", 0, 2},
    {0.20f, 0.00f, 0.25f,  1, -1, 1, 2, 0, "the lowest: car detail 20 %, sun shadows 25 %", 0, 2},
};
const int kNSteps = (int)(sizeof kSteps / sizeof kSteps[0]);
const int kStepOnlyYours = 8;          // default_start
const int kStepNoCarShadow = 9;

// ---- [heavy] lighter detail on heavy tracks ---------------------------------------------------------------------------
// The city tracks players name as the heaviest (wip_v0102\lowend60 pass 5: "worst at Rome and city tracks"; the wants
// list of 17 Dec): a guess, not measured here. Codes from Europe 1.00's COURSE table, each layout with its reverse; the
// 2.xx releases are expected to use the same files (not checked). "nurburgring" is a name for GT5_HEAVY_TRACK_LIST only.
struct HeavyTrack { const char* name; const char* shown; bool builtin; int codes[4]; };
const HeavyTrack kHeavy[] = {
    {"london", "London", true, {2, 63, -1, -1}},
    {"madrid", "Circuito de Madrid", true, {3, 69, 155, 156}},
    {"rome", "Rome", true, {66, 163, -1, -1}},
    {"tokyo", "Tokyo R246", true, {68, 164, -1, -1}},
    {"azur", "Cote d'Azur", true, {124, -1, -1, -1}},
    {"route5", "Special Stage Route 5", true, {116, 165, -1, -1}},
    {"clubman5", "Clubman Stage Route 5", true, {117, 166, -1, -1}},
    {"nurburgring", "Nurburgring Nordschleife", false, {65, 119, 178, 180}},
};
// GT5_HEAVY_TRACKS 1..3: at least this step of kSteps, and the track's own detail at most this factor.
struct HeavyLevel { int step; float world; };
const HeavyLevel kHeavyLevel[] = {{0, 1.0f}, {2, 0.75f}, {4, 0.50f}, {9, 0.50f}};
const int kCodes = 2000;                    // 0..999 = cNNN, 1000..1999 = gNNN (the Course Maker's tracks)
std::atomic<int> s_course{-1};              // the track whose files the game opened last (-1: none seen); any thread
std::atomic<int> s_heavy_watch{0};          // 1: the path hook hands its paths here
int s_heavy_lvl;                            // GT5_HEAVY_TRACKS, 0 = off
bool s_heavy_on_list[kCodes];
bool s_heavy_own;                           // the list is GT5_HEAVY_TRACK_LIST's
char s_heavy_list_was[512] = "\x01";        // the list's text when last read (its notes once per change)
bool s_have_world;                          // the track's detail can be capped here (gt5_world_detail_found)
bool s_heavy_here;                          // the race driven now is on a listed track
int s_heavy_said = -2;                      // the track of the last [heavy] line
float s_world_tgt = 1.0f, s_world_cur = 1.0f, s_h_world = -1.0f;   // track detail factor: aimed at, drawn, handed over
bool s_live_auto;                           // automatic detail itself is on (the file can be live for [heavy] alone)

// What is drawn for the levers the governor uses (factors: 1 = the game's own; layers and shadow_near -1 = the game's).
struct Caps {
    float car, shadow_car, shadow_dist;
    int layers, shadow_near, no_car_shadow, rate;
    int rough, far_n;                    // [shadow job] roughest models in the shadow pass (0/1); far layers' rate (1 = each run)
};
bool same(const Caps& a, const Caps& b)
{
    return fabsf(a.car - b.car) < 1e-4f && fabsf(a.shadow_car - b.shadow_car) < 1e-4f &&
           fabsf(a.shadow_dist - b.shadow_dist) < 1e-4f && a.layers == b.layers && a.shadow_near == b.shadow_near &&
           a.no_car_shadow == b.no_car_shadow && a.rate == b.rate && a.rough == b.rough && a.far_n == b.far_n;
}

// ---- state: all of it on the race thread (gt5_governor_pass) ---------------------------------------------------------
// Settings, read when the settings generation moves.
unsigned s_gen = ~0u;
bool s_on;
int s_floor = kNSteps - 1, s_ceil = 0, s_start_set = -1;
bool s_log;
bool s_half;                       // the 30 fps game: GT5_SPEED=30 in a build with the switch (rsx_frame_rate.c)
// What this executable can change, asked once the game runs (every ps3_on_loaded finder has run by then).
bool s_attached, s_usable, s_live;
bool s_can_tell_driving, s_have_car, s_have_car_shadow, s_have_near, s_have_shadow, s_have_rate;
bool s_have_rough, s_have_far;     // [shadow job] gt5_carlod.cpp [rough], gt5_envshadow.cpp [far]
int s_lp;                          // logical processors this process may use (0 = not known)
// The player's own settings, as gt5_carlod.cpp / gt5_carshadow.cpp / gt5_envshadow.cpp read them, and the steps that
// change something.
Caps s_pl = {1.0f, 1.0f, 1.0f, -1, -1, 0, 1, 0, 1};
bool s_pl_rough, s_pl_sun_off;
int s_list[kNSteps], s_n;          // steps in use, least held down first (s_list[0] = the ceiling)
int s_pos;                         // where in s_list the race is now
// The caps: aimed at, drawn now (car detail and shadow distances slide), last handed over.
Caps s_tgt = {1.0f, 1.0f, 1.0f, -1, -1, 0, 1, 0, 1}, s_cur = {1.0f, 1.0f, 1.0f, -1, -1, 0, 1, 0, 1};
bool s_capped;                     // the caps are on: a race is being driven (or stopped for under kReleaseAfter)
float s_h_car = -1.0f, s_h_scar = -1.0f, s_h_sdist = -1.0f;
int s_h_layers = -2, s_h_near = -2, s_h_ncs = -1, s_h_rate = -1, s_h_rough = -1, s_h_far = -1;
// The half second being collected.
double s_w_t0, s_last_pass_us;
unsigned s_w_passes, s_w_held;
uint32_t s_w_frames0;
unsigned s_w_draws0;
double s_w_cpu0;
float s_aim = 59.94f;              // frames a second aimed at (for the log)
// The windows before it, newest last.
struct Win {
    double span_s;                 // seconds
    float frames;                  // game frames put on the display
    float want;                    // frames the beat allows in the span (halved for the 30 fps game)
    float passes;                  // vblank passes that reached the Organizer
    float beats;                   // beats in the span
    float draws;                   // car render calls (normal and with wheels, outermost)
    float cpu;                     // processor seconds of the whole game (-1 = not measured)
};
Win s_h[kHist];
int s_hn;
// The race.
bool s_in_race;
int s_race_n;
double s_stop_us;                  // host time driving stopped (0 = driving)
double s_drive;                    // seconds driven in this race: every wait counts these, so a pause doesn't count
float s_last_dist;                 // the player's car's metres driven (telemetry): a pause from a new race
bool s_said_stop, s_said_bottom;
double s_last_down, s_last_up;
int s_up_from = -1;                // the step the last step up left (its failure check), -1 = none pending
double s_down_at[kNSteps];         // when each step was last reached going down (the race start counts)
float s_ref[kNSteps];              // cars drawn a frame then
int s_fail[kNSteps];               // failed tries back from each step, this race
int s_streak_n, s_streak_from;     // steps down in the current run, and the step before it
float s_streak_r0, s_streak_c0;    // frames and clock just before it
double s_streak_t;                 // the run's last step down
double s_stall_until, s_stall_wait = kStallFirst;
// Learning where the next race starts.
int s_learned = -1, s_start_step, s_early_deepest;
bool s_early_down, s_learned_done;
int s_start_ref_n;
float s_start_ref_draws, s_start_ref_frames;
// For the summary.
double s_step_s[kNSteps];
double s_sum_frames, s_sum_want;
int s_downs, s_ups, s_fails, s_undone, s_deepest;
int s_lines, s_log_n;

void line(const char* fmt, ...)
{
    if (s_lines >= kMaxLines) {
        if (s_lines++ == kMaxLines) fprintf(stderr, "[gov] (no more step lines this session; race summaries still)\n");
        return;
    }
    s_lines++;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

double process_cpu_s()
{
#ifdef _WIN32
    FILETIME c, e, k, u;
    if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) return -1.0;
    ULARGE_INTEGER kk, uu;
    kk.LowPart = k.dwLowDateTime; kk.HighPart = k.dwHighDateTime;
    uu.LowPart = u.dwLowDateTime; uu.HighPart = u.dwHighDateTime;
    return (double)(kk.QuadPart + uu.QuadPart) * 1e-7;
#else
    struct timespec t;
    return clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t) ? -1.0 : (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
#endif
}

int processors()
{
#ifdef _WIN32
    DWORD_PTR proc = 0, sys = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &proc, &sys) && proc) {
        int n = 0;
        for (; proc; proc &= proc - 1) n++;
        return n;
    }
    return (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
#else
    cpu_set_t s;
    CPU_ZERO(&s);
    return sched_getaffinity(0, sizeof s, &s) ? 0 : CPU_COUNT(&s);
#endif
}

// ---- steps -----------------------------------------------------------------------------------------------------------
// The step as this executable and this frame rate can hold it down: what can't act here stays "not held down".
Step usable(const Step& s)
{
    Step u = s;
    if (!s_have_car || s_pl_rough) u.car = u.shadow_car = 0.0f;    // simplest models on: every car is at its roughest
    if (!s_have_shadow || s_pl_sun_off) { u.shadow_dist = 0.0f; u.layers = -1; }
    if (!s_have_car_shadow || s_pl_sun_off) u.no_car_shadow = 0;
    if (!s_have_near || !s_have_car_shadow || s_pl_sun_off) u.shadow_near = -1;
    if (!s_have_rate || s_pl_sun_off || s_half) u.rate = 1;        // at 30 fps frames are 33 ms apart: a rate of 2 skips none
    if (u.no_car_shadow) u.shadow_car = 0.0f;
    if (!s_have_rough || s_pl_rough || s_pl_sun_off || u.no_car_shadow) u.shadow_rough = 0;   // [shadow job]
    if (!s_have_far || s_pl_sun_off) u.far_rate = 1;
    return u;
}

// What is drawn with this step over the player's settings: lever by lever, the lower detail of the two.
Caps drawn(const Step& u)
{
    Caps e = s_pl;
    if (u.car > 0.0f && u.car < e.car) e.car = u.car;
    e.shadow_car = e.car;
    if (u.shadow_car > 0.0f && u.shadow_car < e.shadow_car) e.shadow_car = u.shadow_car;
    if (u.shadow_dist > 0.0f && u.shadow_dist < e.shadow_dist) e.shadow_dist = u.shadow_dist;
    if (u.layers >= 1 && (e.layers < 0 || u.layers < e.layers)) e.layers = u.layers;
    if (u.shadow_near >= 0 && (e.shadow_near < 0 || u.shadow_near < e.shadow_near)) e.shadow_near = u.shadow_near;
    if (u.no_car_shadow) e.no_car_shadow = 1;
    if (u.rate > e.rate) e.rate = u.rate;
    if (u.shadow_rough) e.rough = 1;   // [shadow job]
    if (u.far_rate > e.far_n) e.far_n = u.far_rate;
    if (e.no_car_shadow) {             // the cars aren't in the shadow pass: their factor and count there mean nothing
        e.shadow_car = e.car;
        e.shadow_near = -1;
        e.rough = s_pl.rough;
    }
    return e;
}

// The position of a step: the last one in use at or above it.
int pos_of(int step)
{
    int p = 0;
    for (int i = 0; i < s_n; i++)
        if (s_list[i] <= step) p = i;
    return p;
}

// The steps in use: from the ceiling to the floor, leaving out every step that changes nothing over the one before it
// here (the player's setting is lower already, the lever isn't in this executable, the 30 fps game). So every step
// down changes the picture, and a lever the player set lower is never touched.
void build_list()
{
    const int keep = s_n ? s_list[s_pos] : 0;
    s_n = 0;
    Caps prev = s_pl;
    for (int i = s_ceil; i <= s_floor; i++) {
        const Caps e = drawn(usable(kSteps[i]));
        if (s_n && same(e, prev)) continue;
        s_list[s_n++] = i;
        prev = e;
    }
    s_pos = pos_of(keep);
}

// ---- [heavy] ---------------------------------------------------------------------------------------------------------
// The step a race on a listed track is held at, at least (0 = none now).
int heavy_floor() { return s_heavy_here && s_heavy_lvl > 0 ? kHeavyLevel[s_heavy_lvl].step : 0; }
// The first position in use at or below it: automatic detail's steps up stop there.
int heavy_min_pos()
{
    const int f = heavy_floor();
    if (!f) return 0;
    for (int i = 0; i < s_n; i++)
        if (s_list[i] >= f) return i;
    return s_n ? s_n - 1 : 0;
}
const char* heavy_name(int code, char* buf, size_t cap)
{
    const char k = code >= 1000 ? 'g' : 'c';
    for (const HeavyTrack& t : kHeavy)
        for (int c : t.codes)
            if (c == code) { snprintf(buf, cap, "%s (%c%03d)", t.shown, k, code % 1000); return buf; }
    snprintf(buf, cap, "the track %c%03d", k, code % 1000);
    return buf;
}
// GT5_HEAVY_TRACK_LIST: names of kHeavy and codes (c066, g001), commas or spaces between; unset or nothing usable in it:
// the built-in list.
void heavy_list()
{
    char v[512];
    v[0] = 0;
    gt5_setting_str("GT5_HEAVY_TRACK_LIST", v, sizeof v);
    const bool news = strcmp(v, s_heavy_list_was) != 0;
    if (!news) return;
    snprintf(s_heavy_list_was, sizeof s_heavy_list_was, "%s", v);
    memset(s_heavy_on_list, 0, sizeof s_heavy_on_list);
    s_heavy_own = false;
    for (size_t i = 0; v[i];) {
        while (v[i] == ',' || v[i] == ' ' || v[i] == ';' || v[i] == '\t') i++;
        char tok[40];
        size_t n = 0;
        for (; v[i] && v[i] != ',' && v[i] != ' ' && v[i] != ';' && v[i] != '\t'; i++)
            if (n + 1 < sizeof tok) tok[n++] = (char)(v[i] >= 'A' && v[i] <= 'Z' ? v[i] + 32 : v[i]);
        tok[n] = 0;
        if (!n) continue;
        bool known = false;
        if (n == 4 && (tok[0] == 'c' || tok[0] == 'g') && tok[1] >= '0' && tok[1] <= '9' && tok[2] >= '0' && tok[2] <= '9' &&
            tok[3] >= '0' && tok[3] <= '9') {
            s_heavy_on_list[(tok[0] == 'g' ? 1000 : 0) + (tok[1] - '0') * 100 + (tok[2] - '0') * 10 + (tok[3] - '0')] = true;
            known = true;
        } else {
            for (const HeavyTrack& t : kHeavy)
                if (strcmp(t.name, tok) == 0) {
                    for (int c : t.codes)
                        if (c >= 0) s_heavy_on_list[c] = true;
                    known = true;
                }
        }
        if (known) s_heavy_own = true;
        else fprintf(stderr, "[heavy] GT5_HEAVY_TRACK_LIST: \"%s\" is neither a name of the list (london, madrid, rome, tokyo, "
                             "azur, route5, clubman5, nurburgring) nor a track code like c066: left out\n", tok);
    }
    if (!s_heavy_own)
        for (const HeavyTrack& t : kHeavy)
            if (t.builtin)
                for (int c : t.codes)
                    if (c >= 0) s_heavy_on_list[c] = true;
}

// ---- the caps --------------------------------------------------------------------------------------------------------
// The drawn values turned into caps for the files (a cap only where it is lower than the player's), handed over only
// when something changed. The files read them on every render call.
void hand_over()
{
    if (!s_attached) return;
    const float car = s_cur.car < s_pl.car - 1e-4f ? s_cur.car : 0.0f;
    const float car_now = car > 0.0f ? car : s_pl.car;
    const float scar = !s_cur.no_car_shadow && s_cur.shadow_car < car_now - 1e-4f ? s_cur.shadow_car : 0.0f;
    const float sdist = s_cur.shadow_dist < s_pl.shadow_dist - 1e-4f ? s_cur.shadow_dist : 0.0f;
    const int layers = s_cur.layers != s_pl.layers ? s_cur.layers : -1;
    const int sn = !s_cur.no_car_shadow && s_cur.shadow_near >= 0 &&
                   (s_pl.shadow_near < 0 || s_cur.shadow_near < s_pl.shadow_near) ? s_cur.shadow_near : -1;
    const int ncs = s_cur.no_car_shadow && !s_pl.no_car_shadow ? 1 : 0;
    const int rate = s_cur.rate > s_pl.rate ? s_cur.rate : 1;
    if (car != s_h_car || scar != s_h_scar || sdist != s_h_sdist || layers != s_h_layers || sn != s_h_near ||
        ncs != s_h_ncs) {
        gt5_carlod_gov_caps(car, scar, sdist, layers, ncs, sn);
        s_h_car = car; s_h_scar = scar; s_h_sdist = sdist; s_h_layers = layers; s_h_near = sn; s_h_ncs = ncs;
    }
    if (rate != s_h_rate && s_have_rate) {
        gt5_envshadow_gov_rate(rate);
        s_h_rate = rate;
    }
    // [shadow job] Only where the player's own is lower detail already does nothing.
    const int rough = s_cur.rough && !s_pl.rough && !s_cur.no_car_shadow ? 1 : 0;
    if (rough != s_h_rough && s_have_rough) {
        gt5_carlod_gov_rough(rough);
        s_h_rough = rough;
    }
    const int far_n = s_cur.far_n > s_pl.far_n ? s_cur.far_n : 1;
    if (far_n != s_h_far && s_have_far) {
        gt5_envshadow_gov_far(far_n);
        s_h_far = far_n;
    }
    // [heavy] The track's own detail (gt5_carlod.cpp draws the lower of this and the player's).
    const float world = s_have_world && s_world_cur < 0.999f ? s_world_cur : 0.0f;
    if (world != s_h_world) {
        gt5_carlod_gov_world(world);
        s_h_world = world;
    }
}

// What to aim at now. Not capped: the player's own, at once.
void set_target()
{
    // [heavy] On a listed track at least its step (automatic detail off: that step alone), and its track detail.
    const int st = s_on && s_n ? s_list[s_pos] : 0, hs = s_capped ? heavy_floor() : 0;
    s_tgt = s_capped && ((s_on && s_n) || hs) ? drawn(usable(kSteps[st > hs ? st : hs])) : s_pl;
    s_world_tgt = hs && s_have_world ? kHeavyLevel[s_heavy_lvl].world : 1.0f;
    if (!s_capped) { s_cur = s_tgt; s_world_cur = s_world_tgt; hand_over(); }
}

float slide(float cur, float to, float dt)
{
    const float step = (to < cur ? kRampDown : kRampUp) * dt;
    if (fabsf(to - cur) <= step) return to;
    return to < cur ? cur - step : cur + step;
}

// Every pass: car detail and shadow distance slide toward the aim (a wave of model switches or a jumping shadow edge is
// what the eye catches; spread over a second it isn't), layers, car shadows and the redraw rate switch at once (the
// nearest-cars rule has its own 0.3 s hold per car in gt5_carshadow.cpp).
void ramp(float dt)
{
    s_cur.car = slide(s_cur.car, s_tgt.car, dt);
    s_cur.shadow_car = slide(s_cur.shadow_car, s_tgt.shadow_car, dt);
    s_cur.shadow_dist = slide(s_cur.shadow_dist, s_tgt.shadow_dist, dt);
    s_cur.layers = s_tgt.layers;
    s_cur.shadow_near = s_tgt.shadow_near;
    s_cur.no_car_shadow = s_tgt.no_car_shadow;
    s_cur.rate = s_tgt.rate;
    s_cur.rough = s_tgt.rough;
    s_cur.far_n = s_tgt.far_n;
    s_world_cur = slide(s_world_cur, s_world_tgt, dt);   // [heavy]
    hand_over();
}

// ---- the windows -----------------------------------------------------------------------------------------------------
void push(const Win& w)
{
    if (s_hn == kHist) { memmove(s_h, s_h + 1, sizeof(Win) * (kHist - 1)); s_hn--; }
    s_h[s_hn++] = w;
}
// Over the newest n windows: frames against what the beat allows, passes against beats, cars drawn a frame, the worst
// half second.
float ratio_of(int n)
{
    float f = 0.0f, w = 0.0f;
    for (int i = s_hn - n < 0 ? 0 : s_hn - n; i < s_hn; i++) { f += s_h[i].frames; w += s_h[i].want; }
    return w > 0.0f ? f / w : 1.0f;
}
float clock_of(int n)
{
    float p = 0.0f, b = 0.0f;
    for (int i = s_hn - n < 0 ? 0 : s_hn - n; i < s_hn; i++) { p += s_h[i].passes; b += s_h[i].beats; }
    return b > 0.0f ? p / b : 1.0f;
}
float load_of(int n)
{
    float d = 0.0f, f = 0.0f;
    for (int i = s_hn - n < 0 ? 0 : s_hn - n; i < s_hn; i++) { d += s_h[i].draws; f += s_h[i].frames; }
    return f > 0.0f ? d / f : 0.0f;
}
float worst_of(int n)
{
    float m = 9.0f;
    for (int i = s_hn - n < 0 ? 0 : s_hn - n; i < s_hn; i++)
        if (s_h[i].want > 0.0f && s_h[i].frames / s_h[i].want < m) m = s_h[i].frames / s_h[i].want;
    return m;
}
void cpu_text(char* out, size_t cap)
{
    out[0] = 0;
    double c = 0.0, s = 0.0;
    for (int i = s_hn - 2 < 0 ? 0 : s_hn - 2; i < s_hn; i++)
        if (s_h[i].cpu >= 0.0f) { c += s_h[i].cpu; s += s_h[i].span_s; }
    if (s > 0.0 && s_lp > 0) snprintf(out, cap, ", processor %.1f of %d busy", c / s, s_lp);
}

// ---- a race ----------------------------------------------------------------------------------------------------------
// Guess (DESIGN.md (c) "race start", APPLIED.md): on a small processor the first race starts where the car shadows are
// down to your own, or off where that rule can't be used; pos_of takes the nearest step in use above it.
int default_start()
{
    if (s_lp > 0 && s_lp <= 4) return s_have_near ? kStepOnlyYours : kStepNoCarShadow;
    return 4;
}

void race_over(const char* why)
{
    if (!s_in_race) return;
    if (!s_on) {                           // [heavy] on its own: nothing measured, no summary
        s_in_race = false;
        s_capped = false;
        s_stop_us = 0.0;
        set_target();
        return;
    }
    char at[256];
    size_t n = 0;
    at[0] = 0;
    double total = 0.0;
    for (int i = 0; i < kNSteps; i++) total += s_step_s[i];
    for (int i = 0; i < kNSteps && n + 16 < sizeof at; i++)
        if (s_step_s[i] > 0.0 && total > 0.0)
            n += (size_t)snprintf(at + n, sizeof at - n, "%s%d %.0f%%", n ? ", " : "", i, 100.0 * s_step_s[i] / total);
    fprintf(stderr, "[gov] race %d over (%s): %.0f s driven, %.1f fps on average (aim %.0f); %d steps down, %d up "
                    "(%d tries back failed, %d steps undone: they didn't help); deepest step %d; time at each step: %s; "
                    "the next race starts at step %d\n",
            s_race_n, why, s_drive, s_sum_want > 0.0 ? s_aim * s_sum_frames / s_sum_want : 0.0, s_aim, s_downs, s_ups,
            s_fails, s_undone, s_deepest, at[0] ? at : "-",
            s_start_set >= 0 ? s_start_set : s_learned >= 0 ? s_learned : default_start());
    s_in_race = false;
    s_capped = false;
    s_stop_us = 0.0;
    set_target();
}

void race_begin()
{
    s_in_race = true;
    s_capped = true;
    s_stop_us = 0.0;
    s_race_n++;
    s_drive = 0.0;
    s_hn = 0;
    memset(s_down_at, 0, sizeof s_down_at);
    memset(s_ref, 0, sizeof s_ref);
    memset(s_fail, 0, sizeof s_fail);
    memset(s_step_s, 0, sizeof s_step_s);
    s_last_down = 0.0;                     // the start counts as a step down at 0 s
    s_last_up = -1e9;
    s_up_from = -1;
    s_downs = s_ups = s_fails = s_undone = 0;
    s_streak_n = 0;
    s_stall_until = 0.0;
    s_stall_wait = kStallFirst;
    s_said_stop = s_said_bottom = false;
    s_sum_frames = s_sum_want = 0.0;
    s_learned_done = s_early_down = false;
    s_start_ref_n = 0;
    s_start_ref_draws = s_start_ref_frames = 0.0f;
    // Start low (DESIGN.md (c)): the start, with the field together, is the heaviest part of a race.
    int start = s_start_set >= 0 ? s_start_set : s_learned >= 0 ? s_learned : default_start();
    if (start < s_ceil) start = s_ceil;
    if (start > s_floor) start = s_floor;
    s_pos = pos_of(start);
    if (s_pos < heavy_min_pos()) s_pos = heavy_min_pos();   // [heavy]
    s_start_step = s_early_deepest = s_deepest = s_list[s_pos];
    set_target();
    s_cur = s_tgt;                         // at once: the countdown, not the race, sees the change
    s_world_cur = s_world_tgt;
    hand_over();
    if (s_on)
        line("[gov] race %d: starting at step %d of %d (%s); aim %.0f fps\n", s_race_n, s_list[s_pos], s_floor,
             kSteps[s_list[s_pos]].what, s_aim);
}

// Driving again after a stop: the same race (a pause) goes on where it was; another car is another race.
void went_on(double now_us)
{
    if (s_in_race) {
        const double gap = (now_us - s_stop_us) / 1e6;
        bool same_race = gap < kReleaseAfter;
        if (!same_race) {
            Gt5CarState st;
            // GUESS (DESIGN.md (c)): total_distance_m counts from when this car object was first seen, so it starts again
            // at 0 in a new race or a restart and goes on after a pause.
            same_race = gt5_car_state_read(&st) != 0 && st.total_distance_m + 5.0f >= s_last_dist;
        }
        s_stop_us = 0.0;
        if (same_race) {
            if (!s_capped) {
                s_capped = true;
                set_target();
                s_cur = s_tgt;
                s_world_cur = s_world_tgt;   // [heavy]
                hand_over();
                if (s_on)
                    line("[gov] %5.0f s: driving again: step %d (%s)\n", s_drive, s_list[s_pos], kSteps[s_list[s_pos]].what);
            }
            return;
        }
        race_over("a new race");
    }
    race_begin();
}

// Not driving (a pause, the F1 menu, a replay, Photo Mode, B-Spec, the end of the race, menus): no verdict; after
// kReleaseAfter the picture is the player's own; after kRaceOverAfter the race is over.
void stopped(double now_us)
{
    s_hn = 0;                              // what came before the stop says nothing about after it
    if (!s_in_race) return;
    if (s_stop_us <= 0.0) s_stop_us = now_us;
    const double gap = (now_us - s_stop_us) / 1e6;
    if (gap >= kReleaseAfter && s_capped) {
        s_capped = false;
        set_target();
        if (!s_said_stop && s_on) {
            s_said_stop = true;
            line("[gov] %5.0f s: not driving: the picture as you set it until the car is driven again\n", s_drive);
        }
    }
    if (gap >= kRaceOverAfter) race_over("not driven for 2 minutes");
}

void step_down(int n, double now, float r1, float c1)
{
    const int from = s_list[s_pos];
    // A try back that didn't hold: the step it left waits twice as long next time.
    const int failed = s_up_from >= 0 && now - s_last_up < kFailWithin ? s_up_from : -1;
    if (failed >= 0) { s_fail[failed]++; s_fails++; }
    s_up_from = -1;
    if (failed < 0) {                      // a failed try isn't a step that might not help: it is a known one
        if (s_streak_n == 0) { s_streak_from = from; s_streak_r0 = r1; s_streak_c0 = c1; }
        s_streak_n += n;
        s_streak_t = now;
    }
    s_pos += n;
    if (s_pos >= s_n) s_pos = s_n - 1;
    const int to = s_list[s_pos];
    s_down_at[to] = now;
    s_ref[to] = load_of(2);
    s_last_down = now;
    s_downs++;
    if (to > s_deepest) s_deepest = to;
    if (now < kLearnAt) { s_early_down = true; if (to > s_early_deepest) s_early_deepest = to; }
    set_target();
    char cpu[48];
    cpu_text(cpu, sizeof cpu);
    if (failed >= 0) {
        double wait = (kSteps[failed].visible ? kWaitVisible : kWaitSmall) * (double)(1 << (s_fail[failed] < 3 ? s_fail[failed] : 3));
        if (wait > kWaitMax) wait = kWaitMax;
        line("[gov] %5.0f s: back down to step %d (%s): the try back didn't hold (%.1f fps of %.0f, race clock %.2fx); "
             "next try in %.0f s unless the field spreads out%s\n", now, to, kSteps[to].what, r1 * s_aim, s_aim, c1, wait, cpu);
    } else {
        line("[gov] %5.0f s: down %d -> %d (%s): %.1f fps of %.0f, race clock %.2fx, %.1f cars drawn a frame%s\n", now, from,
             to, kSteps[to].what, r1 * s_aim, s_aim, c1, s_ref[to], cpu);
    }
}

void step_up(double now, bool lighter, float load, double wait)
{
    const int from = s_list[s_pos];
    s_pos--;
    const int to = s_list[s_pos];
    s_up_from = from;
    s_last_up = now;
    s_ups++;
    set_target();
    if (lighter)
        line("[gov] %5.0f s: up %d -> %d (%s back): steady at %.0f fps, the field spread out (%.1f cars drawn a frame, "
             "%.1f at the step down)\n", now, from, to, kSteps[from].what, s_aim, load, s_ref[from]);
    else
        line("[gov] %5.0f s: up %d -> %d (%s back): steady at %.0f fps, a try after %.0f s\n", now, from, to,
             kSteps[from].what, s_aim, wait);
}

// After kStreak steps down in a run, kStreakLook seconds on: did they win anything? If not, the processor isn't what
// holds the frames back (the graphics card, a shader being built, a disk): those steps go back, and no step down for a
// while. True = it acted.
bool check_streak(double now)
{
    if (s_streak_n < kStreak || now - s_streak_t < kStreakLook) return false;
    const float r = ratio_of(3), c = clock_of(3);
    const int n = s_streak_n;
    s_streak_n = 0;
    if (r - s_streak_r0 >= kStreakGain || c - s_streak_c0 >= kStreakClockGain) return false;   // they helped
    s_pos = pos_of(s_streak_from);
    s_undone += n;
    s_stall_until = now + s_stall_wait;
    s_last_down = now;                     // the step-up rule's hold starts again
    s_up_from = -1;
    if (now < kLearnAt) { s_early_down = false; s_early_deepest = s_start_step; }
    set_target();
    line("[gov] %5.0f s: the last %d steps down didn't help (%.1f fps before, %.1f after; race clock %.2fx, %.2fx): "
         "back to step %d, no step down for %.0f s (the processor is not what holds the frames back here)\n", now, n,
         s_streak_r0 * s_aim, r * s_aim, s_streak_c0, c, s_streak_from, s_stall_wait);
    s_stall_wait = s_stall_wait * 2.0 < kStallMax ? s_stall_wait * 2.0 : kStallMax;
    return true;
}

// The next race starts where this one's first kLearnAt seconds said: the deepest step a step down reached in them; with
// no step down, one step above where this one started.
void learn()
{
    if (s_learned_done || s_drive < kLearnAt) return;
    s_learned_done = true;
    if (heavy_floor()) return;             // [heavy] a race held down by the track list says nothing about the next one
    if (s_early_down) s_learned = s_early_deepest;
    else {
        const int p = pos_of(s_start_step);
        s_learned = s_list[p > 0 ? p - 1 : 0];
    }
}

void decide()
{
    const double now = s_drive;
    // The start step's own measure of the field together: the race's first 2 s.
    if (s_start_ref_n < 4) {
        s_start_ref_draws += s_h[s_hn - 1].draws;
        s_start_ref_frames += s_h[s_hn - 1].frames;
        if (++s_start_ref_n == 4 && s_list[s_pos] == s_start_step && s_start_ref_frames > 0.0f)
            s_ref[s_start_step] = s_start_ref_draws / s_start_ref_frames;
    }
    // A step up that held for kHeldFor: its step counts one failure less.
    if (s_up_from >= 0 && now - s_last_up >= kHeldFor) {
        if (s_fail[s_up_from] > 0) s_fail[s_up_from]--;
        s_up_from = -1;
    }
    const float r1 = ratio_of(2), c1 = clock_of(2), r0 = ratio_of(1), c0 = clock_of(1);
    const bool behind = (r1 < kBehind && r0 < kBehind) || (c1 < kClockBehind && c0 < kClockBehind);
    const bool badly = r1 < kBadly || c1 < kClockBadly;
    const bool steady = s_hn >= kHist && ratio_of(kHist) >= kSteady && clock_of(kHist) >= kClockSteady &&
                        worst_of(kHist) >= kSteadyWorst;
    if (steady) s_streak_n = 0;            // keeping up: the run of steps down that got here helped
    if (check_streak(now)) return;

    // Down: behind for a second (and in the newest half second), a second after the last step down, not while a run
    // waits for its look, not in a stall.
    if (behind && now - s_last_down >= kDownGap && s_streak_n < kStreak) {
        if (s_pos + 1 < s_n && now >= s_stall_until) {
            step_down(badly && s_pos + 2 < s_n ? 2 : 1, now, r1, c1);
            return;
        }
        if (s_pos + 1 >= s_n && !s_said_bottom) {
            s_said_bottom = true;
            char cpu[48];
            cpu_text(cpu, sizeof cpu);
            line("[gov] %5.0f s: at its lowest step (%d) and still behind: %.1f fps of %.0f, race clock %.2fx%s\n", now,
                 s_list[s_pos], r1 * s_aim, s_aim, c1, cpu);
        }
    }

    // Up: steady for 4 s, kUpAfterDown after a step down, kUpGap after a step up; and either the field has spread out
    // since this step was needed, or this step's wait is over (it doubles with each try back that failed).
    if (s_pos > heavy_min_pos() && steady && now - s_last_down >= kUpAfterDown && now - s_last_up >= kUpGap) {
        const int from = s_list[s_pos];
        const float load = load_of(4);
        const bool lighter = s_ref[from] > 0.5f && load <= kLighter * s_ref[from];
        double wait = (kSteps[from].visible ? kWaitVisible : kWaitSmall) * (double)(1 << (s_fail[from] < 3 ? s_fail[from] : 3));
        if (wait > kWaitMax) wait = kWaitMax;
        if (lighter || now - s_down_at[from] >= wait) step_up(now, lighter, load, wait);
    }
}

// [heavy] Whether the race driven now is on a listed track: the last track whose files the game opened. A line each
// time the track changes.
void heavy_update()
{
    if (!s_heavy_lvl) {
        if (s_heavy_here) { s_heavy_here = false; set_target(); }
        return;
    }
    const int code = s_course.load(std::memory_order_relaxed);
    const bool here = code >= 0 && code < kCodes && s_heavy_on_list[code];
    if (code != s_heavy_said) {
        s_heavy_said = code;
        char nm[80];
        if (code < 0)
            line("[heavy] which track this is was not seen (none of its files passed the path hook): your own detail\n");
        else if (here) {
            const HeavyLevel& L = kHeavyLevel[s_heavy_lvl];
            char tw[48] = "";
            if (s_have_world) snprintf(tw, sizeof tw, "; track detail %.0f %%", L.world * 100.0f);
            line("[heavy] %s is on the list: while you drive it, at least step %d (%s)%s\n", heavy_name(code, nm, sizeof nm),
                 L.step, kSteps[L.step].what, tw);
        } else
            line("[heavy] %s is not on the list: your own detail\n", heavy_name(code, nm, sizeof nm));
    }
    if (here == s_heavy_here) return;
    s_heavy_here = here;
    if (s_on && s_pos < heavy_min_pos()) s_pos = heavy_min_pos();
    set_target();
}

void window_done(const Win& w, bool held_most, double now_us)
{
    // GUESS (RISKS.md): the human driver's hook is not called in replays, Photo Mode, B-Spec and a pause.
    const bool driving = !held_most && gt5_car_state_fresh() != 0;
    if (!driving) { stopped(now_us); return; }
    heavy_update();                        // [heavy] before a race begins: its start step
    if (!s_in_race || s_stop_us > 0.0) went_on(now_us);
    s_drive += w.span_s;
    {
        Gt5CarState st;
        if (gt5_car_state_read(&st)) s_last_dist = st.total_distance_m;
    }
    if (!s_on) return;                     // [heavy] on its own: nothing measured, no steps of its own
    push(w);
    s_sum_frames += w.frames;
    s_sum_want += w.want;
    s_step_s[s_list[s_pos]] += w.span_s;
    learn();
    decide();
    if (s_log && ++s_log_n >= 10) {
        s_log_n = 0;
        char cpu[48];
        cpu_text(cpu, sizeof cpu);
        fprintf(stderr, "[gov-log] %5.0f s: step %d, %.1f fps of %.0f, race clock %.2fx, %.1f cars drawn a frame%s\n",
                s_drive, s_list[s_pos], ratio_of(2) * s_aim, s_aim, clock_of(2), load_of(2), cpu);
    }
}

void window_start(double now_us)
{
    s_w_t0 = now_us;
    s_w_passes = s_w_held = 0;
    s_w_frames0 = cellGcm_flip_present_count();
    s_w_draws0 = gt5_carlod_gov_draws();
    s_w_cpu0 = process_cpu_s();
}

// ---- settings and start --------------------------------------------------------------------------------------------
int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

void read_settings()
{
    s_gen = g_gt5_settings_gen;
    s_on = gt5_setting_float("GT5_AUTO_DETAIL", 0.0) > 0.5;
    double f = gt5_setting_float("GT5_AUTO_DETAIL_FLOOR", (double)(kNSteps - 1));
    if (!(f == f)) f = kNSteps - 1;
    s_floor = clampi((int)f, 1, kNSteps - 1);
    double c = gt5_setting_float("GT5_AUTO_DETAIL_CEIL", 0.0);
    if (!(c == c)) c = 0.0;
    s_ceil = clampi((int)c, 0, s_floor - 1);
    const double st = gt5_setting_float("GT5_AUTO_DETAIL_START", -1.0);
    s_start_set = st == st && st >= 0.0 ? clampi((int)st, 0, kNSteps - 1) : -1;
    s_log = gt5_setting_float("GT5_AUTO_DETAIL_LOG", 0.0) > 0.5;
    // Frame rate 30 (GT5_SPEED), or [cool] Run cooler 3 with Frame rate unset: rsx_frame_rate.c decides both.
    const bool half = rsx_frame_rate_has_switch() && rsx_frame_rate_chosen30() != 0;
    if (half != s_half) s_hn = 0;          // windows of the other frame rate say nothing now
    s_half = half;
    // The player's own values, clamped as gt5_carlod.cpp (carlod_refresh, world_refresh), gt5_carshadow.cpp
    // (gt5_carshadow_refresh) and gt5_envshadow.cpp (envshadow_refresh) clamp them.
    double pc = gt5_setting_float("PS3_CAR_DETAIL", 100.0);
    if (!(pc == pc) || pc == 0.0) pc = 100.0;
    pc = pc < 10.0 ? 10.0 : (pc > 400.0 ? 400.0 : pc);
    s_pl.car = s_have_car ? (float)(pc / 100.0) : 1.0f;
    s_pl.shadow_car = s_pl.car;
    double sp = gt5_setting_float("PS3_SHADOW_DIST", 100.0);
    if (!(sp == sp) || sp == 0.0) sp = 100.0;
    sp = sp < 10.0 ? 10.0 : (sp > 100.0 ? 100.0 : sp);
    s_pl.shadow_dist = (float)(sp / 100.0);
    const double cc = gt5_setting_float("PS3_SHADOW_CASCADES", -1.0);
    s_pl.layers = cc >= 0.0 && cc <= 8.0 ? (int)cc : -1;
    s_pl.no_car_shadow = gt5_setting_float("PS3_CAR_NO_SHADOW", 0.0) > 0.5 ? 1 : 0;
    const double nn = gt5_setting_float("PS3_CAR_SHADOW_NEAR", -1.0);
    int pn = (nn == nn && nn > -0.5) ? (int)lround(nn) : -1;
    if (pn > 62) pn = -1;                  // gt5_carshadow.cpp: more than its table holds = every car
    s_pl.shadow_near = s_have_near && !s_pl.no_car_shadow ? pn : -1;
    double r = gt5_setting_float("PS3_SHADOW_RATE", 1.0);
    if (!(r == r) || r < 1.0) r = 1.0;
    if (r > 8.0) r = 8.0;
    s_pl.rate = s_have_rate ? (int)lround(r) : 1;
    s_pl_rough = s_have_shadow && gt5_setting_float("PS3_WORLD_ROUGHEST", 0.0) > 0.5;
    s_pl_sun_off = s_pl.layers == 0 && (gt5_envshadow_found() & 2) != 0;   // gt5_envshadow.cpp [off]
    // [shadow job] PS3_CAR_SHADOW_ROUGH (gt5_carlod.cpp [rough]) and PS3_SHADOW_FAR_RATE 1..4 (gt5_envshadow.cpp [far]).
    s_pl.rough = s_have_rough && !s_pl.no_car_shadow && gt5_setting_float("PS3_CAR_SHADOW_ROUGH", 0.0) > 0.5 ? 1 : 0;
    double fr = gt5_setting_float("PS3_SHADOW_FAR_RATE", 1.0);
    if (!(fr == fr) || fr < 1.0) fr = 1.0;
    if (fr > 4.0) fr = 4.0;
    s_pl.far_n = s_have_far ? (int)lround(fr) : 1;
    // [heavy]
    const double hv = gt5_setting_float("GT5_HEAVY_TRACKS", 0.0);
    s_heavy_lvl = hv == hv && hv >= 0.5 ? clampi((int)lround(hv), 1, 3) : 0;
    if (s_heavy_lvl) s_heavy_watch.store(1, std::memory_order_relaxed);
    heavy_list();
}

// Something to do here: a step that lowers something, or (lighter detail on heavy tracks) the track's detail.
bool usable_now() { return s_can_tell_driving && (s_n > 1 || (s_heavy_lvl > 0 && s_have_world)); }

// Once, the first pass with the setting on (every finder has run by then): what this executable has, and the steps.
void attach()
{
    s_attached = true;
    s_lp = processors();
    s_can_tell_driving = gt5_telemetry_found() != 0;
    s_have_car = gt5_car_detail_found() != 0;
    s_have_car_shadow = (gt5_car_passes_found() & 1) != 0;
    s_have_near = s_have_car_shadow && gt5_carshadow_found() != 0;
    s_have_shadow = (gt5_world_shadow_found() & 1) != 0;
    s_have_rate = (gt5_envshadow_found() & 1) != 0;          // gt5_envshadow_gov_attach's own test
    s_have_rough = s_have_car_shadow && gt5_car_shadow_rough_found() != 0;   // [shadow job]
    s_have_far = (gt5_envshadow_found() & 8) != 0;           // gt5_envshadow_gov_far's own test
    s_have_world = gt5_world_detail_found() != 0;            // [heavy]
    read_settings();
    build_list();
    s_tgt = s_cur = s_pl;
    s_usable = usable_now();
    const char* who = s_on ? "[gov] automatic detail" : "[heavy] lighter detail on heavy tracks";
    if (!s_can_tell_driving) {
        fprintf(stderr, "%s: the car's data isn't found in this executable, so it can't tell when you drive: off\n", who);
        return;
    }
    if (!s_usable)
        fprintf(stderr, "%s: nothing it could lower is found here, or your settings are at its lowest already: it does "
                        "nothing\n", who);
}

// On (at start, or when switched on again): the wrappers in, the caps read, the counting from here.
void go_live(double now_us)
{
    s_live = true;
    if (s_have_car || s_have_car_shadow || s_have_shadow || s_have_world) gt5_carlod_gov_attach(1);
    if (s_have_rate && !gt5_envshadow_gov_attach()) {   // its test is gt5_envshadow_found's bit 0: not expected
        s_have_rate = false;
        read_settings();
        build_list();
    }
    s_hn = 0;
    window_start(now_us);
    s_last_pass_us = now_us;
    char steps[160];
    size_t n = 0;
    steps[0] = 0;
    for (int i = 1; i < s_n && n + 8 < sizeof steps; i++) n += (size_t)snprintf(steps + n, sizeof steps - n, "%s%d", i > 1 ? " " : "", s_list[i]);
    if (s_heavy_lvl) {                     // [heavy]
        char names[200];
        size_t k = 0;
        names[0] = 0;
        for (const HeavyTrack& t : kHeavy)
            if (t.builtin && k + 32 < sizeof names) k += (size_t)snprintf(names + k, sizeof names - k, "%s%s", k ? ", " : "", t.shown);
        const HeavyLevel& L = kHeavyLevel[s_heavy_lvl];
        fprintf(stderr, "[heavy] lighter detail on heavy tracks on: while you drive on %s, at least step %d (%s); track "
                        "detail %s\n", s_heavy_own ? "a track of GT5_HEAVY_TRACK_LIST" : names, L.step, kSteps[L.step].what,
                s_have_world ? (L.world < 0.6f ? "50 %" : "75 %") : "not changed (not found here)");
    }
    s_live_auto = s_on;
    if (!s_on) return;
    fprintf(stderr, "[gov] automatic detail on: steps %s in use (of 1-%d), from step %d; %d logical processors; car detail %s, "
                    "car shadows %s, nearest-car shadows %s, shadow distance and layers %s, shadow redraws %s, simplest "
                    "cars in shadows %s, far shadow layers %s here\n",
            steps, kNSteps - 1, s_list[0], s_lp, s_have_car ? "yes" : "no", s_have_car_shadow ? "yes" : "no",
            s_have_near ? "yes" : "no", s_have_shadow ? "yes" : "no", s_have_rate ? "yes" : "no",
            s_have_rough ? "yes" : "no", s_have_far ? "yes" : "no");
}

// The setting went off (or nothing is left to lower): the race's summary, and the picture back to the player's own at
// once; the render calls stop reading the caps.
void switch_off()
{
    race_over("automatic detail switched off");
    s_capped = false;
    set_target();
    gt5_carlod_gov_attach(0);
    s_live = false;
    s_heavy_here = false;                  // [heavy]
    line(s_live_auto ? "[gov] automatic detail off\n" : "[heavy] lighter detail on heavy tracks off\n");
}

void gov_setting_changed(const char* key, const char*, const char* new_v, void*)
{
    // Turned on (the menu, the launcher's next start): the race thread's pass must reach this file for anything to
    // happen. Everything else is read on that thread at its next pass (the settings generation moved).
    if (new_v && new_v[0] && strcmp(new_v, "0") != 0) {
        if (key && strcmp(key, "GT5_HEAVY_TRACKS") == 0) s_heavy_watch.store(1, std::memory_order_relaxed);   // [heavy]
        gt5_ticks_wrap_for_governor();
    }
}

void gt5_governor_loaded()
{
    const bool heavy = gt5_setting_float("GT5_HEAVY_TRACKS", 0.0) >= 0.5;   // [heavy] the path hook watches from the start
    if (heavy) s_heavy_watch.store(1, std::memory_order_relaxed);
    if (gt5_setting_float("GT5_AUTO_DETAIL", 0.0) > 0.5 || heavy) gt5_ticks_wrap_for_governor();   // wraps then, or when found
    gt5_settings_on_change("GT5_AUTO_DETAIL", gov_setting_changed, nullptr);
    gt5_settings_on_change("GT5_HEAVY_TRACKS", gov_setting_changed, nullptr);
}

const int s_registered = (ps3_on_loaded(gt5_governor_loaded), 0);

}  // namespace

static std::atomic<int> s_step_seen{0};   // for gt5_governor_step

// gt5_ticks.cpp's org_update, once per vblank pass on the thread that runs the race, after the game's update (and after
// tick_auto), only once GT5_AUTO_DETAIL has been on: now_us = the pass's end by the host clock, beat_us =
// cellGcm_refresh_us(), held = a tick entry holds the Organizer (menus, transitions: the pass doesn't tick the race).
// Switched off again: the thread id (a TEB read), two loads, a return.
extern "C" void gt5_governor_pass(double now_us, double beat_us, int held)
{
#ifdef _WIN32
    // One thread only: the first one seen. tick_prio_apply in gt5_ticks.cpp logs it if the update ever runs on another.
    static DWORD s_tid;
    const DWORD me = GetCurrentThreadId();
    if (!s_tid) s_tid = me;
    if (me != s_tid) return;
#else
    static pthread_t s_tid = pthread_self();
    if (!pthread_equal(s_tid, pthread_self())) return;
#endif
    // [cool] Run cooler 3's 30 fps game goes to 60 while a LAN room or an online party talks and back after it
    // (rsx_frame_rate_chosen30), with no setting changing: the frame rate this aims at is read again then too, or a
    // setting changed during a LAN room left it aiming at 60 for a game at 30 (all detail taken away). rev2.
    const bool half_moved = (s_on || s_heavy_lvl) && gt5_cool_level() >= 3 &&
                            (rsx_frame_rate_has_switch() && rsx_frame_rate_chosen30() != 0) != s_half;
    if (g_gt5_settings_gen != s_gen || half_moved) {
        read_settings();
        if (s_attached) {
            build_list();
            s_usable = usable_now();
            set_target();                  // capped: the new aim slides; not capped: the player's own at once
        }
        if (s_live && s_on != s_live_auto && (s_on || s_heavy_lvl)) {   // [heavy] the other one goes on
            s_live_auto = s_on;
            line(s_on ? "[gov] automatic detail on (lighter detail on heavy tracks is on too)\n"
                      : "[gov] automatic detail off (lighter detail on heavy tracks stays on)\n");
        }
    }
    if (!(s_on || s_heavy_lvl) || (s_attached && !s_usable)) {   // [heavy] either of the two keeps it going
        if (s_live) switch_off();
        s_step_seen.store(0, std::memory_order_relaxed);
        return;
    }
    if (!s_attached) {
        attach();
        if (!s_usable) return;
    }
    if (!s_live) {
        go_live(now_us);
        return;
    }
    if (beat_us < 1000.0) beat_us = 16683.0;
    float dt = (float)((now_us - s_last_pass_us) / 1e6);
    s_last_pass_us = now_us;
    if (dt > 0.25f) dt = 0.25f;
    if (dt > 0.0f) ramp(dt);
    s_w_passes++;
    if (held) s_w_held++;
    const double span = now_us - s_w_t0;
    if (span < kWindowUs) return;
    Win w;
    w.span_s = span / 1e6;
    w.frames = (float)(uint32_t)(cellGcm_flip_present_count() - s_w_frames0);
    w.beats = (float)(span / beat_us);
    w.want = s_half ? w.beats * 0.5f : w.beats;
    w.passes = (float)s_w_passes;
    w.draws = (float)(unsigned)(gt5_carlod_gov_draws() - s_w_draws0);
    const double c1 = process_cpu_s();
    w.cpu = c1 >= 0.0 && s_w_cpu0 >= 0.0 ? (float)(c1 - s_w_cpu0) : -1.0f;
    s_aim = (float)(1e6 / beat_us / (s_half ? 2.0 : 1.0));
    const bool held_most = s_w_held * 2 > s_w_passes;
    // [idle] The game held at 30 for a while at either end of this window (the window in the background,
    // GT5_BACKGROUND; menus and the pause screen, GT5_MENU_FPS: rsx_frame_rate.h bits 2 and 4): its frames say nothing
    // about this PC at the player's frame rate. 0 unless the player chose one of those.
    static int s_w_req0;
    const int req_now = rsx_rate_requests() & 6, req_then = s_w_req0;
    window_start(now_us);
    s_w_req0 = req_now;
    if (span > 2e6) { s_hn = 0; return; }  // the thread stood still (a load, a stall): no verdict, nothing before counts
    if (req_now || req_then) { s_hn = 0; return; }
    window_done(w, held_most, now_us);
    s_step_seen.store(s_on && s_n ? s_list[s_pos] : 0, std::memory_order_relaxed);
}

// gt5_auto.cpp, any thread: the step automatic detail was at a moment ago, 0 = nothing is held down.
extern "C" int gt5_governor_step(void) { return s_step_seen.load(std::memory_order_relaxed); }

// gt5_telemetry.cpp (its refresh): 1 = read the car's data, automatic detail needs to know when the player drives.
extern "C" int gt5_governor_wanted(void)
{
    return gt5_setting_float("GT5_AUTO_DETAIL", 0.0) > 0.5 || gt5_setting_float("GT5_HEAVY_TRACKS", 0.0) >= 0.5 ? 1 : 0;
}

// For the in-game menu: whether automatic detail can do anything in this executable (a lever it uses, and the car's
// data to tell when the player drives).
extern "C" int gt5_governor_found(void)
{
    const bool lever = gt5_car_detail_found() || (gt5_car_passes_found() & 1) || (gt5_world_shadow_found() & 1);
    return lever && gt5_telemetry_found() ? 1 : 0;
}

// [heavy] For the launcher's feature list: automatic detail's levers and the path hook that tells the track.
extern "C" int gt5_heavy_found(void)
{
    return gt5_governor_found() && gt5_ppu_hook_in_build("modfile_alias", nullptr, nullptr) ? 1 : 0;
}

// [heavy] gt5_modfiles.cpp's hook on the game's path lookup (any thread, the game's device list locked: no allocation,
// no file work): nonzero while lighter detail on heavy tracks is on.
extern "C" int gt5_heavy_path_watch(void)
{
    return s_heavy_watch.load(std::memory_order_relaxed);
}

// [heavy] A path the game looks up, as it wrote it (max: the bytes readable from p). A track's file is
// crs/<c or g><3 digits> followed by '.' or a folder: that code is the track the game loaded last.
extern "C" void gt5_heavy_path_seen(const char* p, size_t max)
{
    if (!p) return;
    size_t i = 0;
    while (i < max && i < 4 && (p[i] == '/' || p[i] == '\\')) i++;
    if (max < i + 9) return;
    auto low = [](char c) { return (char)(c >= 'A' && c <= 'Z' ? c + 32 : c); };
    if (low(p[i]) != 'c' || low(p[i + 1]) != 'r' || low(p[i + 2]) != 's' || (p[i + 3] != '/' && p[i + 3] != '\\')) return;
    i += 4;
    const char k = low(p[i]);
    if (k != 'c' && k != 'g') return;
    int n = 0;
    for (int d = 1; d <= 3; d++) {
        const char c = p[i + d];
        if (c < '0' || c > '9') return;
        n = n * 10 + (c - '0');
    }
    const char e = p[i + 4];
    if (e != '.' && e != '/' && e != '\\') return;
    const int code = (k == 'g' ? 1000 : 0) + n;
    if (s_course.load(std::memory_order_relaxed) != code) s_course.store(code, std::memory_order_relaxed);
}
