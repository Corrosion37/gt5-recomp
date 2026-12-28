// GT5 simulation-tick log, catch-up and tick-thread priority, applied at run time (built into gt5: CMakeLists.txt).
// With nothing set the game's update is called as always, passes are counted ([race-clock], the freeze watch), loads and
// page changes get their faster beats (gt5_loadwait.cpp), and the tick thread is raised while more than 60 pictures a second are
// drawn, or while the race runs slower than real time (GT5_TICK_PRIO=3). Linux: since test build 65 (race loads were faster there before too).
// Kind: hand-written code in GT5\src, gt5_cockpit.cpp style. No mod, no re-lift: it repoints ONE function
// descriptor (GTFramework::Organizer::Impl's vtable slot 0x28) at a host wrapper, like the cockpit hook.
//
// What the game does (perf19\ticks\notes.md has the evidence):
//   GT5 runs the race in its "vblank" PPU thread (func_008D06F0 in Europe 01.00), not in the render thread.
//   Each pass of that thread waits for the next vertical blank, then calls every listener's per-vblank
//   step; GTFramework::Organizer::Impl's step (vtable slot 0x3C) and update (slot 0x28) run one race tick
//   (func_0017D680 -> race step with ticks = 1, dt = 1/59.94). The pass never catches up: when a pass
//   starts late, or two beats arrive together, the vblanks in between are simply lost, and the race runs in
//   slow motion. There is no "2" anywhere in that path; the flip interval only paces the render thread.
//
// GT5_TICK_LOG=1         every 5 s: beats by the host clock, vblank passes, ticks run, extra ticks, how busy
//                        the pass was, and whether a tick entry (menu/transition mode) held the Organizer.
//                        On Windows also "update on a core N% of its busy time": the thread's own cycles
//                        (QueryThreadCycleTime, TSC ticks) against the TSC inside the update. ~100 % = the tick's
//                        own code is the limit; well below = it waited (for a core, or blocked) inside the tick.
// GT5_TICK_CATCHUP=1..4  most ticks one vblank pass may run (1 = the game's own behaviour, the default).
//                        2..4: when the pass is behind the 59.94 Hz beat by host clock, run the Organizer's
//                        per-vblank step + update again (up to N-1 times) inside the same pass. Fixed 1/60 s
//                        ticks, exactly what the game's own fast-forward (speed factor > 1) already does in
//                        func_0017EBAC, so replays, lap times and physics see ordinary ticks.
// GT5_TICK_CATCHUP_IDLE=1 (default) only catch up when the pass had been WAITING (the beats were lost while
//                        the thread was idle). When the thread is busy back to back, more ticks per pass
//                        cannot raise the tick rate (the tick itself is the limit) and only take CPU.
// GT5_TICK_PRIO=0..3     the host priority (Linux: as far as the user may raise a thread, nice -8 on SteamOS) of the thread that runs the race tick, found by that role
//                        (the thread that calls this wrapper), not by its name or guest priority. 0 = left alone,
//                        1 = above normal, 2 = highest, 3 = automatic (the default): above normal while the race
//                        falls behind real time with its thread waiting for a core (under 0.97x and over half of
//                        the time inside the update, for two seconds), normal again after 10 s of light work. Measured 26 Nov 2026 on E-cores of an i9-14900KF, 12-car race, on/off every
//                        10 s, while other work was running on the PC: 4 cores 0.63x -> 0.99x of real time (frames
//                        32 -> 30 a second), 3 cores 0.43x -> 0.92x. On a quiet PC: 4 cores 0.99x -> 1.00x, 3 cores
//                        0.95x -> 0.99x. 6 cores and more keep time by themselves, and a raise that is not
//                        needed costs 3-6 % of the frames: hence automatic. With more than 60 pictures a second the drawing takes all
//                        the time it can get, so there it is raised from the start (24 Dec 2026). Why: on 4 slow cores the tick thread waits
//                        for nothing inside a tick (perf19\simprio\notes.md) yet spends 30-55 % of each tick
//                        without a core, time-sliced with 7 SPU workers, the RSX walker and the main game thread,
//                        all at normal priority. GT5 creates it at guest priority 937, below its main game thread
//                        (640): on a PS3 each had a PPU hardware thread and the SPUs and the RSX were other chips.
//                        At 1 it shares the above-normal level with the sound job chain and the recording thread;
//                        2 also goes ahead of those (risk: sound on 2-3 core machines). The 5-s [ticks] line then
//                        says how many passes ran raised. PS3_AB_WHAT=tickprio alternates normal and
//                        GT5_TICK_PRIO (1 when unset) inside one run; with it (or with ppuprio / wprio, the
//                        runtime's PS3_PPU_PRIO_MAP / SPURS_WORKER_PRIO keys) a "[ticks-ab] on|off" line per
//                        segment gives the clock of each half.
//
// [gov] Once GT5_AUTO_DETAIL has been on, each pass also hands its time to gt5_governor.cpp (automatic detail);
// before that the pass pays one load for it.
//
// Releases: the class is found by its type name and the holder field by the slot-0x3C code itself
// (addis/lwz/cmpwi/bne at its start); checked statically in EU 01.00, Asia 01.00, Asia 2.01, EU 2.17
// (perf19\ticks\check_releases.py): field 0x1BF6C / 0x1BF6C / 0x2E3C4 / 0x34F94.

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <atomic>
#include <chrono>

#include "ppu_context.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>   // SetThreadPriority, GetCurrentThreadId: GT5_TICK_PRIO; QueryThreadCycleTime: the log
#include <intrin.h>    // __rdtsc
#else
#include "win32_compat.h"
#endif

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_v, const char* new_v, void* user),
                                       void* user);
extern "C" unsigned cellGcm_refresh_us(void);   // 16683 unless PS3_REFRESH_HZ (cellGcmSys.c)
extern "C" int ps3_ab_on(const char* what);      // PS3_AB_PERIOD / PS3_AB_WHAT (sys_ppu_thread.c): -1 = not listed
extern "C" void gt5_music_tick(void);                    // gt5_music.cpp: the next-song key [gameskip]
extern "C" void gt5_telemetry_org_seen(uint32_t self);   // gt5_telemetry.cpp: the race data's Organizer [radar-org]
#if defined(_WIN32) || defined(GT5_HAVE_GOVERNOR)   // GT5_HAVE_GOVERNOR: a Linux build with the Detail settings
extern "C" void gt5_governor_pass(double now_us, double beat_us, int held);   // gt5_governor.cpp: automatic detail [gov]
#else
static void gt5_governor_pass(double, double, int) {}
#endif
#ifdef _WIN32
extern "C" void gt5_rig_loaded(void);    // gt5_rigstate.cpp: the test rig's state feed (GT5_RIG=1) [rig]
extern "C" void gt5_rig_pass(int held);  // gt5_rigstate.cpp: one vblank pass of the Organizer [rig]
#else                                    // not built on Linux
static void gt5_rig_loaded(void) {}
static void gt5_rig_pass(int) {}
#endif
extern "C" void gt5_loadwait_pass(int held);          // gt5_loadwait.cpp: beats come faster while a load waits [fastload]
extern "C" int cellGcm_fast_beat_on(void);            // cellGcmSys.c
// [freeze] runtime boot_main.cpp (freeze_report.inc): a counter the freeze watch reads as "the game moved on"
extern "C" void ps3_freeze_progress(const char* name, const volatile unsigned* counter);
static volatile unsigned s_fz_passes;
extern "C" void gt5_highfps_step_begin(uint32_t org);   // gt5_highfps.cpp: around the hand-over of a state [highfps]
extern "C" void gt5_highfps_step_end(uint32_t org);
extern "C" unsigned gt5_highfps_serial(void);           // gt5_highfps.cpp: 0 = no more than 60 pictures a second now
extern "C" long long gt5_race_view_age_ms(void);        // gt5_freecam.cpp: since a race view was drawn, -1 = never
extern "C" void ps3_fs_race_thread(int drawn);          // ppu_fs.cpp: in a race this thread never waits for a held file

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

const uint32_t kImageLo = 0x00010000;
const uint32_t kImageHi = 0x02000000;

// Organizer::Impl vtable slots (byte offsets from the first virtual function).
const uint32_t kSlotVblank = 0x0C;   // GameObjectPS3 per-vblank entry (shared base code: called, never patched)
const uint32_t kSlotUpdate = 0x28;   // Organizer::Impl per-vblank update (runs the race tick): WRAPPED
const uint32_t kSlotStep = 0x3C;     // Organizer::Impl per-vblank step (meters, speed accumulator)

uint32_t s_vt;                 // first virtual function slot of Organizer::Impl
uint32_t s_upd_opd, s_upd_code, s_upd_toc;
uint32_t s_step_opd, s_step_code, s_step_toc;
uint32_t s_vbl_opd, s_vbl_code, s_vbl_toc;
uint32_t s_holder;             // Organizer field: the current tick entry (non-zero = menu/transition mode)
void (*s_update)(ppu_context*);
void (*s_step)(ppu_context*);
void (*s_vblank)(ppu_context*);
bool s_wrapped;
std::atomic<bool> s_gov{false};   // [gov] GT5_AUTO_DETAIL has been on: each pass calls gt5_governor_pass (set elsewhere)
std::atomic<bool> s_rig{false};   // [rig] GT5_RIG: each pass calls gt5_rig_pass (set by gt5_ticks_wrap_for_rig)

volatile int s_cap = 1;        // GT5_TICK_CATCHUP
volatile int s_idle_only = 1;  // GT5_TICK_CATCHUP_IDLE
volatile int s_log = 0;        // GT5_TICK_LOG
volatile int s_prio = 0;       // GT5_TICK_PRIO (0..2)
volatile int s_prio_ab = 0;    // PS3_AB_WHAT lists tickprio
volatile int s_seg_ab = 0;     // PS3_AB_WHAT lists tickprio, ppuprio or wprio: [ticks-ab] lines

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

uint32_t find_word(uint32_t value, uint32_t from)
{
    const uint32_t be = __builtin_bswap32(value);
    for (uint32_t ea = (from + 3) & ~3u; ea < kImageHi; ea += 4) {
        uint32_t w;
        memcpy(&w, vm_base + ea, 4);
        if (w == be) return ea;
    }
    return 0;
}

// The class's primary vtable (address of its first virtual function), or 0. {0, typeinfo, functions...}
uint32_t find_vtable(const char* name, size_t len_with_zero)
{
    const unsigned char* lo = vm_base + kImageLo;
    const unsigned char* hi = vm_base + kImageHi;
    uint32_t found = 0;
    for (const unsigned char* p = lo; p + len_with_zero <= hi; p++) {
        p = (const unsigned char*)memchr(p, name[0], (size_t)(hi - p));
        if (!p || p + len_with_zero > hi) break;
        if (memcmp(p, name, len_with_zero) != 0 || p[-1] != 0) continue;
        const uint32_t name_ea = (uint32_t)(p - vm_base);
        for (uint32_t h = find_word(name_ea, kImageLo); h; h = find_word(name_ea, h + 4)) {
            const uint32_t ti = h - 4;
            for (uint32_t v = find_word(ti, kImageLo); v; v = find_word(ti, v + 4)) {
                if (rd32(v - 4) != 0) continue;   // offset-to-top 0: the primary vtable
                if (found && found != v + 4) return 0;   // two of them: don't guess
                found = v + 4;
            }
        }
    }
    return found;
}

// slot 0x3C opens with: addis rA,rB,hi ; ... lwz r0,lo(rA) ; ... cmpwi cr7,r0,0 ; bne cr7 (return early when
// a tick entry holds the Organizer). Returns hi<<16 + lo, or 0 when the code doesn't look like that.
uint32_t holder_field(uint32_t code)
{
    int32_t hi_of[32];
    bool has[32] = {};
    for (int k = 0; k < 16; k++) {
        const uint32_t w = rd32(code + 4 * k);
        if ((w >> 26) == 15) {                                     // addis
            const int rt = (w >> 21) & 31;
            hi_of[rt] = (int32_t)(int16_t)(w & 0xFFFF) * 65536;
            has[rt] = true;
        } else if ((w >> 26) == 32 && ((w >> 21) & 31) == 0) {    // lwz r0,lo(rA)
            const int ra = (w >> 16) & 31;
            if (!has[ra]) continue;
            for (int j = 1; j <= 3; j++)
                if (rd32(code + 4 * (k + j)) == 0x2F800000u &&             // cmpwi cr7,r0,0
                    (rd32(code + 4 * (k + j + 1)) & 0xFFFF0000u) == 0x409E0000u)   // bne cr7
                    return (uint32_t)(hi_of[ra] + (int16_t)(w & 0xFFFF));
        }
    }
    return 0;
}

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

void drain(ppu_context* ctx)
{
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

// Call a lifted guest function as the game's vtable call would: r3 = this, f1 = dt, r2 = its TOC.
void call_guest(ppu_context* ctx, void (*fn)(ppu_context*), uint32_t toc, uint32_t self, double dt)
{
    const uint64_t r2 = ctx->gpr[2], lr = ctx->lr;
    ctx->gpr[2] = toc;
    ctx->gpr[3] = self;
    ctx->fpr[1] = dt;
    fn(ctx);
    drain(ctx);
    ctx->gpr[2] = r2;
    ctx->lr = lr;
}

using clock_t_ = std::chrono::steady_clock;
inline double now_us() { return (double)std::chrono::duration_cast<std::chrono::microseconds>(
                                     clock_t_::now().time_since_epoch()).count(); }

PPU_THREAD_LOCAL int t_inside;    // the extra passes call slot 0x0C, which calls slot 0x28 = this wrapper again

// Statistics (vblank thread only).
double s_last_start, s_last_end, s_debt, s_win_start;
unsigned s_passes, s_extra, s_held, s_busy_us;
unsigned s_raised;             // passes run with the tick thread raised (GT5_TICK_PRIO), this window

// "on a core": inside the update, this thread's own cycles (QueryThreadCycleTime) against the TSC's (both count TSC
// ticks on Windows), so the log tells running (the tick's own code) from runnable-but-waiting-for-a-core and blocked.
unsigned long long s_cyc_thr, s_cyc_wall;          // this [ticks] window
unsigned long long s_seg_cyc_thr, s_seg_cyc_wall;  // this [ticks-ab] segment
inline void cyc_now(unsigned long long* thr, unsigned long long* wall)
{
#ifdef _WIN32
    ULONG64 c = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c);
    *thr = c;
    *wall = __rdtsc();
#else
    *thr = 0;
    *wall = 0;   // not measured: the logs leave the figure out
#endif
}
void on_core_text(char* out, size_t cap, unsigned long long thr, unsigned long long wall)
{
    out[0] = 0;
    if (wall) snprintf(out, cap, ", update on a core %.0f%% of its busy time", 100.0 * (double)thr / (double)wall);
}

// GT5_TICK_PRIO: the level the tick thread has now (0 = normal, as created; 1 above normal; 2 highest).
int s_prio_level = 0;
// [ticks-ab]: the current A/B segment (-1 = none yet), its start and its counts.
int s_seg = -1, s_seg_level;
double s_seg_t0;
unsigned s_seg_passes, s_seg_ticks;
double s_seg_busy_us;

// Called at the start of every vblank pass on the thread that runs it. Raises (or restores) that thread only:
// the first thread seen here is the tick thread; another one, should the update ever run elsewhere, is left alone.
// GT5_TICK_PRIO=3 (automatic, the default): the level asked for by tick_auto below, or above normal while more than 60 pictures a
// second are drawn. At 60 the tick thread is raised only while the race falls behind real time, so a PC whose simulation keeps up
// (measured: 6 slow cores and more) never sees a priority change there.
int s_auto_level = 0;
double s_auto_t0;                  // start of the one-second window
unsigned s_auto_passes;            // vblank passes in it
double s_auto_busy_us;             // time inside the update in it
int s_auto_behind, s_auto_easy;    // consecutive windows behind / comfortably on time

// One second at a time: passes against the beat and the share of the time spent inside the update. Behind (under
// 0.97x) with the update taking over half the time, two seconds running: raise. Raised and under 15 % busy for 10 s
// (menus, a light scene): back to normal; the next two starved seconds raise it again.
void tick_auto(double t0, double t1, double beat)
{
    if (s_auto_t0 <= 0.0) { s_auto_t0 = t0; return; }
    s_auto_passes++;
    s_auto_busy_us += t1 - t0;
    const double span = t1 - s_auto_t0;
    if (span < 1e6) return;
    const double clock = s_auto_passes * beat / span;
    const double busy = s_auto_busy_us / span;
    if (span > 3e6) { s_auto_behind = s_auto_easy = 0; }                 // the thread stood still (a load, a pause): no verdict
    else if (!s_auto_level) {
        // Behind AND more than half of the time inside the update: the mark of a tick thread that waits for a
        // core (its own work is 20-35 % of the time even on a slow core). Behind with the update short is a load
        // or a stall elsewhere, which a priority does not help: in the first version of this rule a loading
        // screen raised it on 8 cores and on every core, where being raised only costs frames.
        s_auto_behind = (clock < 0.97 && busy > 0.50) ? s_auto_behind + 1 : 0;
        if (s_auto_behind >= 2) {
            s_auto_level = 1; s_auto_behind = s_auto_easy = 0;
            static int said;
            if (said < 4) { said++; fprintf(stderr, "[ticks] the race simulation ran at %.2fx of real time: its thread gets "
                                                    "above-normal priority until it has room again (GT5_TICK_PRIO=3, automatic)\n", clock); }
        }
    } else {
        // Raised: back to normal after 10 s in which the update took under 15 % of the time (menus, a light
        // scene; a race on a slow core takes 25-35 % even when it has its core).
        s_auto_easy = busy < 0.15 ? s_auto_easy + 1 : 0;
        if (s_auto_easy >= 10) { s_auto_level = 0; s_auto_behind = s_auto_easy = 0; }
    }
    s_auto_t0 = t1; s_auto_passes = 0; s_auto_busy_us = 0.0;
}

void tick_prio_apply()
{
    int want = s_prio != 3 ? s_prio : s_auto_level || gt5_highfps_serial() ? 1 : 0;
    const int ab = s_prio_ab ? ps3_ab_on("tickprio") : -1;
    if (ab == 0) want = 0;
    else if (ab == 1 && want == 0) want = 1;
    if (want == s_prio_level) return;
    static unsigned long s_tid;
    static int s_other_said, s_said;
    const unsigned long me = (unsigned long)GetCurrentThreadId();
    if (!s_tid) s_tid = me;
    if (me != s_tid) {
        if (!s_other_said) {
            s_other_said = 1;
            fprintf(stderr, "[ticks] the Organizer update also ran on host thread %lu: its priority is left alone "
                            "(GT5_TICK_PRIO raises host thread %lu only)\n", me, s_tid);
        }
        return;
    }
    // Level 0 puts back what the thread had before it was first raised (PS3_PPU_PRIO_MAP or the runtime's
    // guest-priority rule may have set it), not plain normal.
    static int s_orig = THREAD_PRIORITY_ERROR_RETURN;
    if (s_orig == THREAD_PRIORITY_ERROR_RETURN) s_orig = GetThreadPriority(GetCurrentThread());
    const int base = s_orig != THREAD_PRIORITY_ERROR_RETURN ? s_orig : THREAD_PRIORITY_NORMAL;
    const int host = want >= 2 ? THREAD_PRIORITY_HIGHEST : want == 1 ? THREAD_PRIORITY_ABOVE_NORMAL : base;
    if (!SetThreadPriority(GetCurrentThread(), host)) {
        if (s_said < 8) { s_said++; fprintf(stderr, "[ticks] GT5_TICK_PRIO: SetThreadPriority failed (%lu)\n", (unsigned long)GetLastError()); }
        s_prio_level = want;   // don't retry every pass
        return;
    }
    s_prio_level = want;
    if (s_said < 8) {   // with PS3_AB_WHAT=tickprio this changes every segment: the first few are enough
        s_said++;
        fprintf(stderr, "[ticks] the race-tick thread (host thread %lu) now runs at %s priority (GT5_TICK_PRIO=%d%s)\n",
                me, want >= 2 ? "highest" : want == 1 ? "above-normal" : "normal", (int)s_prio,
                s_prio_ab ? ", PS3_AB_WHAT=tickprio" : "");
    }
}

// [ticks-ab]: one line per A/B segment (PS3_AB_PERIOD), the halves of the race clock under the switch tested.
void tick_seg_note(double t0, double t1, unsigned ticks, unsigned long long cthr, unsigned long long cwall)
{
    int ab = ps3_ab_on("tickprio");
    if (ab < 0) ab = ps3_ab_on("ppuprio");
    if (ab < 0) ab = ps3_ab_on("wprio");
    if (ab < 0) return;
    if (ab != s_seg) {
        if (s_seg >= 0 && t0 - s_seg_t0 > 1e6) {
            const double secs = (t0 - s_seg_t0) / 1e6;
            const double beat = (double)cellGcm_refresh_us();
            char oc[48];
            on_core_text(oc, sizeof oc, s_seg_cyc_thr, s_seg_cyc_wall);
            fprintf(stderr, "[ticks-ab] %s: %.1f s, vblank passes %.1f, ticks %.1f a second, clock %.2fx, update busy %.0f%%, "
                            "tick thread priority level %d%s\n",
                    s_seg ? "on" : "off", secs, s_seg_passes / secs, s_seg_ticks / secs, s_seg_ticks / secs * beat / 1e6,
                    100.0 * s_seg_busy_us / (t0 - s_seg_t0), s_seg_level, oc);
        }
        s_seg = ab;
        s_seg_level = s_prio_level;   // tick_prio_apply ran first in this pass: the new segment's level
        s_seg_t0 = t0;
        s_seg_passes = s_seg_ticks = 0;
        s_seg_busy_us = 0.0;
        s_seg_cyc_thr = s_seg_cyc_wall = 0;
    }
    s_seg_passes++;
    s_seg_ticks += ticks;
    s_seg_busy_us += t1 - t0;
    s_seg_cyc_thr += cthr;
    s_seg_cyc_wall += cwall;
}

// [race-clock] The race's speed against real time, a minute of racing at a time: said for the first one, then only when it is
// slow (eight lines at most). A race that falls behind runs in slow motion, whatever the frame rate is.
void race_clock(double t0, double t1, unsigned ticks, double beat)
{
    static double last, span, busy;
    static unsigned n, said;
    const long long age = gt5_race_view_age_ms();
    const double step = t0 - last;
    last = t0;
    if (said >= 8 || age < 0 || age > 250 || step <= 0.0 || step > 250000.0) return;   // no race on the screen, or a stop
    span += step;
    busy += t1 - t0;
    n += ticks;
    if (span < 60e6) return;
    const double clock = n * beat / span;
    if (!said || clock < 0.985) {
        said++;
        fprintf(stderr, "[race-clock] a minute of racing at %.3fx of real time (its thread busy %.0f%%, priority level %d)\n",
                clock, 100.0 * busy / span, s_prio_level);
    }
    span = busy = 0.0;
    n = 0;
}

void org_update(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    const double dt = ctx->fpr[1];
    gt5_telemetry_org_seen(self);   // [radar-org] the race data reads this Organizer's race status
    ps3_fs_race_thread(0);
    if (t_inside) {                 // one of our own extra passes: just the game's update
        s_update(ctx);
        drain(ctx);
        return;
    }
    if (s_prio || s_prio_ab || s_prio_level) tick_prio_apply();
    unsigned long long c0 = 0, w0 = 0, c1 = 0, w1 = 0;
    const bool cyc = s_log || s_seg_ab;
    if (cyc) cyc_now(&c0, &w0);
    const double t0 = now_us();
    s_update(ctx);                  // the game's own pass, as always
    drain(ctx);
    gt5_music_tick();               // [gameskip] the next-song key, for the game's own music

    const double beat = (double)cellGcm_refresh_us();
    const bool held = s_holder && rd32(self + s_holder) != 0;   // menu/transition mode: the vblank pass
                                                               // doesn't tick the race (func_00180548)
    // Beats owed since the last pass by the host clock, minus this pass.
    if (s_last_start > 0.0) s_debt += (t0 - s_last_start) / beat;
    s_debt -= 1.0;
    const int cap = s_cap;
    if (s_debt < 0.0) s_debt = 0.0;
    if (cap <= 1 || held) s_debt = 0.0;
    if (s_debt > cap) s_debt = cap;   // never a burst after a pause or a load
    int extra = 0;
    if (cap > 1 && !held) {
        const bool was_waiting = s_last_end > 0.0 && (t0 - s_last_end) > 1000.0;   // idle > 1 ms before this pass
        if (!s_idle_only || was_waiting) {
            extra = (int)s_debt;
            if (extra > cap - 1) extra = cap - 1;
            s_debt -= extra;
        }
    }
    if (extra > 0) {
        t_inside = 1;
        for (int i = 0; i < extra; i++) {
            // One more vblank's worth for the Organizer, in the order the vblank thread does it:
            // the step (func_008BBD6C broadcast, slot 0x3C) then the per-vblank entry (func_008BBE20, slot 0x0C,
            // which calls slots 0x48, 0x44 and the update 0x28).
            gt5_highfps_step_begin(self);   // [highfps] this pass hands a state over too
            call_guest(ctx, s_step, s_step_toc, self, dt);
            gt5_highfps_step_end(self);
            call_guest(ctx, s_vblank, s_vbl_toc, self, dt);
        }
        t_inside = 0;
    }
    const double t1 = now_us();
    if (cyc) cyc_now(&c1, &w1);
    if (s_prio == 3) tick_auto(t0, t1, beat);
    gt5_loadwait_pass(held ? 1 : 0);
    if (s_gov.load(std::memory_order_relaxed) && !cellGcm_fast_beat_on())
        gt5_governor_pass(t1, beat, held ? 1 : 0);   // [gov] off: this one load; not measured while a load runs fast
    if (s_rig.load(std::memory_order_relaxed)) gt5_rig_pass(held ? 1 : 0);                  // [rig] off: this one load

    if (!held && !cellGcm_fast_beat_on()) race_clock(t0, t1, 1u + (unsigned)extra, beat);

    // Log.
    s_passes++;
    s_fz_passes = s_fz_passes + 1u;   // [freeze] never reset: the freeze report's "race ticks" counter
    s_extra += (unsigned)extra;
    s_held += held ? 1u : 0u;
    s_busy_us += (unsigned)(t1 - t0);
    s_raised += s_prio_level > 0 ? 1u : 0u;
    s_cyc_thr += c1 - c0;
    s_cyc_wall += w1 - w0;
    if (s_seg_ab) tick_seg_note(t0, t1, 1u + (unsigned)extra, c1 - c0, w1 - w0);
    if (s_win_start <= 0.0) s_win_start = t0;
    if (s_log && t1 - s_win_start >= 5e6) {
        const double secs = (t1 - s_win_start) / 1e6;
        // "clock" = Organizer ticks against the beat: the race clock's speed when no tick entry holds it.
        char pr[64] = "", oc[48];
        if (s_prio || s_prio_ab)
            snprintf(pr, sizeof pr, ", tick thread raised %.0f%% of passes", s_passes ? 100.0 * s_raised / s_passes : 0.0);
        on_core_text(oc, sizeof oc, s_cyc_thr, s_cyc_wall);
        fprintf(stderr, "[ticks] per second: vblank passes %.1f, ticks %.1f (extra %.1f), clock %.2fx, "
                        "update busy %.0f%%, tick-entry mode %.0f%% of passes, catch-up %d%s%s\n",
                s_passes / secs, (s_passes + s_extra) / secs, s_extra / secs,
                (s_passes + s_extra) / secs * beat / 1e6,
                100.0 * s_busy_us / (t1 - s_win_start), s_passes ? 100.0 * s_held / s_passes : 0.0, cap, oc, pr);
        s_passes = s_extra = s_held = s_busy_us = s_raised = 0;
        s_cyc_thr = s_cyc_wall = 0;
        s_win_start = t1;
    }
    s_last_start = t0;
    s_last_end = t1;
}

void ticks_refresh()
{
    int cap = (int)gt5_setting_float("GT5_TICK_CATCHUP", 1.0);
    s_cap = cap < 1 ? 1 : (cap > 4 ? 4 : cap);
    s_idle_only = gt5_setting_float("GT5_TICK_CATCHUP_IDLE", 1.0) != 0.0;
    s_log = gt5_setting_float("GT5_TICK_LOG", 0.0) != 0.0;
    // Unset = 3, automatic: the one place to change if the default should be "off" (0.0).
    int prio = (int)gt5_setting_float("GT5_TICK_PRIO", 3.0);
    s_prio = prio < 0 ? 0 : (prio > 3 ? 3 : prio);
    if (s_prio != 3) s_auto_level = 0;
    s_prio_ab = ps3_ab_on("tickprio") >= 0;
    s_seg_ab = s_prio_ab || ps3_ab_on("ppuprio") >= 0 || ps3_ab_on("wprio") >= 0;
    if (!s_wrapped && s_update && s_step && s_vblank) {
        wr32(s_upd_opd, s_upd_opd);   // the vtable call now lands on org_update (one aligned word)
        s_wrapped = true;
        // [freeze] each pass is the game moving on (menus, races, replays): the freeze watch counts them too
        ps3_freeze_progress("game passes (GTFramework Organizer updates)", &s_fz_passes);
        fprintf(stderr, "[ticks] Organizer update wrapped (descriptor 0x%08X, game code 0x%08X, holder +0x%X)\n",
                s_upd_opd, s_upd_code, s_holder);
    }
}

void ticks_setting_changed(const char*, const char*, const char*, void*) { ticks_refresh(); }

void gt5_ticks_apply()
{
    gt5_rig_loaded();   // [rig] first: it wraps the page functions before any guest code runs (off: returns at once)
    static const char kName[] = "N11GTFramework9Organizer4ImplE";
    s_vt = find_vtable(kName, sizeof kName);
    if (!s_vt) { fprintf(stderr, "[ticks] GTFramework::Organizer::Impl isn't in this executable: left alone\n"); return; }
    s_upd_opd = rd32(s_vt + kSlotUpdate);
    s_step_opd = rd32(s_vt + kSlotStep);
    s_vbl_opd = rd32(s_vt + kSlotVblank);
    s_upd_code = rd32(s_upd_opd);  s_upd_toc = rd32(s_upd_opd + 4);
    s_step_code = rd32(s_step_opd); s_step_toc = rd32(s_step_opd + 4);
    s_vbl_code = rd32(s_vbl_opd);  s_vbl_toc = rd32(s_vbl_opd + 4);
    s_holder = holder_field(s_step_code);
    s_update = lifted(s_upd_code);
    s_step = lifted(s_step_code);
    s_vblank = lifted(s_vbl_code);
    if (!s_holder || !s_update || !s_step || !s_vblank) {
        fprintf(stderr, "[ticks] Organizer found (vtable 0x%08X) but its per-vblank code doesn't look as expected: "
                        "left alone\n", s_vt);
        s_update = nullptr;
        return;
    }
    ppu_register_function(s_upd_opd, org_update);   // nothing calls it until ticks_refresh repoints the descriptor
    ticks_refresh();
    gt5_settings_on_change("GT5_TICK_CATCHUP", ticks_setting_changed, nullptr);
    gt5_settings_on_change("GT5_TICK_LOG", ticks_setting_changed, nullptr);
    gt5_settings_on_change("GT5_TICK_PRIO", ticks_setting_changed, nullptr);
}

const int s_registered = (ps3_on_loaded(gt5_ticks_apply), 0);

}  // namespace

// [radar-org] gt5_telemetry.cpp: keep the Organizer's update wrapped, so each pass hands it the Organizer (also before
// gt5_ticks_apply has run: it wraps then).
extern "C" void gt5_ticks_wrap_for_telemetry(void)
{
    ticks_refresh();
}

// [gov] gt5_governor.cpp, when GT5_AUTO_DETAIL is on at load or switched on: keep the update wrapped and call the
// governor from each pass from now on (it returns at once while the setting is off again).
extern "C" void gt5_ticks_wrap_for_governor(void)
{
    s_gov.store(true, std::memory_order_relaxed);
    ticks_refresh();
}

// [rig] gt5_rigstate.cpp, when GT5_RIG=1 (from gt5_rig_loaded, at load): keep the update wrapped and hand each pass
// to the rig's tick counter.
extern "C" void gt5_ticks_wrap_for_rig(void)
{
    s_rig.store(true, std::memory_order_relaxed);
    ticks_refresh();
}
