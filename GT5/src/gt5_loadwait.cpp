// Waiting time: loads, logos and page changes that waited for a PS3's disc, not for the work.
//
// [fastload] A race load is a chain of small steps, one per vblank beat (cars, session) or per frame (models, sky,
// textures), and a script that looks every 100 ms whether the next stage may begin. The disc was the slow part on a
// PS3; here the reads take a fraction of a second and the load waits for beats: two very different PCs took the same
// number of frames for the same race. So while the load script waits behind its loading screen, the runtime's beat
// comes 4 times as often (cellGcm_fast_beat, cellGcmSys.c) and the script looks every 10 ms. The game loses a beat when
// its work for the one before isn't done, so where it takes nearly all of them and doesn't read from the disk most of
// the time it gets 8 times as many (LoadPace, by the Organizer's passes). GT5_FAST_LOAD=<n>: always n times.
//  - The script says itself when it waits: a "ready?" function (kPoll) answered no and the thread then sleeps exactly
//    100 ms. Every other sleep, and the short pauses in which the script lets the race run a few steps, stay as they
//    are at the display's own beat. Pages that wait with a frame between two looks (the car on the home screen) don't
//    sleep, so nothing that can be seen moves faster.
//  - RaceOperator.checkIn sleeps 300 ms first: the same number of beats passes in less time. ORG.exitCourse waits
//    10 beats: they come faster too.
//  - Between two pages (the old one faded out, the next one not begun) with no race running, the same faster beat.
//  - Never while a LAN room or an online party talks: every player's game steps together there.
//  The request runs out by itself 150 ms after the last look, whatever happens to the script.
//
// [waits] A few pages wait a fixed time for the disc and then ask whether the thing is there, or ask and then wait half a
// second or longer until they ask again. context.wait(s) / context.sync(s) ends early there, as soon as the game's own
// question has the answer the page waits for, and never lasts longer than the page says:
//  - after RaceOperator.checkIn (the demo drive at the dealer's and in the garage, the demo race of the start screen: 1 s):
//    until hasEntryDone. After ORG.requestLoadingCourse (1 s): 0.1 s, what the race's own load takes.
//  - after canEnterCourse said no, or a 3D view's isUnderSetup said yes (the next race of a championship 0.5 s; a view gets a
//    tenth of a second more when it is ready).
//  - after isReadyRaceStage said no (a licence test's result, 3 s): 0.1 s, then the page asks again. On the 1.00 releases only:
//    their one loop with it is "while not ready: wait 3 s" (LicenseResultRoot.onInitialize, line 81), nothing counts the tries;
//    the updates' script hasn't been read.
//  Every other wait stays: fades, texts to read, sounds, and the 0.3 s steps around the car's picture for the garage, which
//  is kept in a file. Not online. GT5_FAST_LOAD=1 or 0: none of it.
//
// [logos] The start-up logos run on for about 8 s after the game's own files are read. Once the game waits for their
// end (AdvertiseSimplePS3's wait), the picture on screen fades out and that was it. GT5_LOGOS=1: all of them.
//
// [pages] A page change's fade-out and fade-in run GT5_PAGE_SPEED times as fast (2): the root transition's own two
// animations get a larger time step, everything else on the page keeps its pace. Not with a race on the screen and not
// online; 1 = nothing of it, the faster beat between two pages neither. A long fade-out (the one before a race: 1 s at twice
// the pace) hid the disc: what is left of it after half a second of its own time runs four times as fast again.
//
// Lines in the log, one per load, start and page change:
//   [load] race: 3.4 s = entry 0.3 + cars 0.9 + ... ; processor time ; what was read ; beats, frames the game made, pace
//   [load] start: the game's files were ready after 1.6 s, the logos ended at 1.8 s (7.9 s left out)
//   [load] page change: fade out 0.12 s, then 0.31 s until the next page    a race in between: before, during, after its load;
//                       what the scripts waited in between (their own seconds) and the longest sleep of a thread, from 0.1 s on
//   [load] page change: 5 seen and no fade ran faster (why; the class names of the animations)    only if so, once
//   [load] a page's fixed wait of 1.0 s after checkIn took 0.02 s (1.4 s saved so far, 2 waits)
//
// Found by name in every release (Europe / Asia 1.00, Asia 2.01, 2.11, 2.17): the script functions by the code that
// registers them, the classes by their type names. Check: GT5\linux\test_loadwait.cpp, run on the five executables.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <vector>

#ifndef _WIN32
#include <sys/resource.h>
#endif

#include "gt5_busy.h"
#include "gt5_find.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" uint64_t (*g_sys_usleep_len)(uint64_t usec);              // runtime/syscalls/sys_timer.h
extern "C" void cellGcm_fast_beat(unsigned beat_us, unsigned hold_ms);   // libs/video/cellGcmSys.h
extern "C" int cellGcm_fast_beat_on(void);
extern "C" unsigned cellGcm_refresh_us(void);
extern "C" unsigned cellGcm_vblank_total(void);
extern "C" uint32_t cellGcm_flip_present_count(void);
extern "C" int rsx_frame_rate_net_talks(void);                       // libs/video/rsx_frame_rate.h
extern "C" long long gt5_race_view_age_ms(void);                     // gt5_freecam.cpp: -1 = not known
extern "C" volatile unsigned long long g_fs_read_bytes, g_fs_read_us;    // runtime/ppu/ppu_fs.cpp
extern "C" volatile unsigned g_fs_io_count, g_fs_open_count;
extern "C" volatile unsigned g_vm_pages_faulted;                         // runtime/memory/vm_pages.h
#ifdef _WIN32
extern "C" __declspec(dllimport) void* __stdcall GetCurrentProcess(void);
extern "C" __declspec(dllimport) int __stdcall GetProcessTimes(void* process, unsigned long long* made, unsigned long long* gone,
                                                              unsigned long long* system, unsigned long long* own);
#endif

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

// ---- guest memory, calls ---------------------------------------------------------------------------------------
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
    const uint32_t v = rd32(ea);
    float f;
    memcpy(&f, &v, 4);
    return f;
}
void wrf(uint32_t ea, float f)
{
    uint32_t v;
    memcpy(&v, &f, 4);
    wr32(ea, v);
}
uint32_t rd16(uint32_t ea) { return (uint32_t)vm_base[ea] << 8 | vm_base[ea + 1]; }
bool object(uint32_t ea) { return ea >= 0x10000 && ea < 0xC0000000u && (ea & 3) == 0; }
int32_t low(uint32_t w) { return (int16_t)(w & 0xFFFF); }

void drain(ppu_context* ctx)
{
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

double now_s()
{
    static const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}
const double s_started = now_s();   // the program's start, near enough (before main)

// ---- the player's switches -------------------------------------------------------------------------------------
struct Switches {
    int fast = 4;         // GT5_FAST_LOAD: beats per beat while a load waits; 1 = the game's own pace
    int fast_most = 8;    // ... and once the PC has shown that it keeps up
    bool logos = false;   // GT5_LOGOS=1: the logos in full
    float page = 2.0f;    // GT5_PAGE_SPEED: a page change's fades; 1 = the game's own pace
};
const Switches& switches()
{
    static Switches s[2];
    static std::atomic<int> cur{0};
    static std::atomic<unsigned> gen{~0u};
    const unsigned g = g_gt5_settings_gen;
    if (gen.load(std::memory_order_acquire) != g) {
        Switches n;
        const double f = gt5_setting_float("GT5_FAST_LOAD", -1.0), p = gt5_setting_float("GT5_PAGE_SPEED", 2.0);
        if (f >= 0.0) n.fast = n.fast_most = f < 1.0 ? 1 : f > 8.0 ? 8 : (int)f;
        n.logos = gt5_setting_float("GT5_LOGOS", 0.0) != 0.0;
        n.page = p < 1.0 ? 1.0f : p > 4.0 ? 4.0f : (float)p;
        const int other = 1 - cur.load(std::memory_order_relaxed);
        s[other] = n;
        cur.store(other, std::memory_order_release);
        gen.store(g, std::memory_order_release);
    }
    return s[cur.load(std::memory_order_acquire)];
}
int fast_now() { return switches().fast > 1 && !rsx_frame_rate_net_talks() ? switches().fast : 1; }
void beat_faster(int times, unsigned hold_ms) { cellGcm_fast_beat(cellGcm_refresh_us() / (unsigned)times, hold_ms); }

// ---- [fastload] ------------------------------------------------------------------------------------------------
enum { ENTRY, CARS, TRACK, ONTRACK, SESSION, FIRST, READY, kPolls, CHECKIN = kPolls, COURSE, EXIT, kNatives,
       STAGE = kNatives, VIEW, WAIT, SYNC, kAll,                 // [waits]
       BY_VIEW = kAll, BY_WAIT, kNames };                        // only to find VIEW, WAIT and SYNC by
const char* const kName[kNames] = {
    "hasEntryDone", "hasLoadingCarDone", "canEnterCourse", "inCourse", "inSession", "isFinishedFirstLoad",
    "isRenderReady", "checkIn", "requestLoadingCourse", "exitCourse",
    "isReadyRaceStage", "isUnderSetup", "wait", "sync", "iconCompositeSave", "flushWidgetEvent",
};
const char* const kStage[kPolls] = { "entry", "cars", "track", "onto the track", "session", "first pictures", "ready" };
uint32_t s_opd[kAll];
void (*s_fn[kAll])(ppu_context*);

struct Load {
    double t0, last;
    double stage[kPolls];
    unsigned seen;                 // stages that have ended, a bit each
    unsigned long long bytes, read_us;
    unsigned ops, opens, beats, passes, waits, frames;
    unsigned pages;
    double cpu, sys;               // the whole game's processor seconds, and those of them in the system
};
Load s_load;

// A load that waits for the system (page faults, its locks) shows here: much of its processor time is in the system.
void cpu_times(double* all, double* sys)
{
#ifdef _WIN32
    unsigned long long made = 0, gone = 0, k = 0, u = 0;       // 100 ns
    GetProcessTimes(GetCurrentProcess(), &made, &gone, &k, &u);
    *sys = (double)k * 1e-7;
    *all = *sys + (double)u * 1e-7;
#else
    struct rusage r = {};
    getrusage(RUSAGE_SELF, &r);
    *sys = (double)r.ru_stime.tv_sec + (double)r.ru_stime.tv_usec * 1e-6;
    *all = *sys + (double)r.ru_utime.tv_sec + (double)r.ru_utime.tv_usec * 1e-6;
#endif
}
std::atomic<unsigned> s_passes{0};     // the Organizer's passes: the beats the game took (the runtime's own count of
                                       // beats only says that its clock ran, whatever the game did with them)

// How many times as often the beat comes at this look of the load script. A stretch of 150 ms or more at one pace decides:
// the game took the beats and less than half of it went into reading files: the faster one; it lost many: back, for
// the rest of the load. The looks come every 10 ms; where they stopped for a while (the script let the race run a few
// steps, at the display's beat) a new stretch begins.
struct LoadPace {
    int now = 0;                   // 0 = no look yet in this load
    bool stay = false;
    double t0 = 0, last = 0;
    unsigned beats = 0;
    unsigned long long read_us = 0;
    void from(double t, unsigned b, unsigned long long r) { t0 = last = t; beats = b; read_us = r; }
    int look(int least, int most, double t, unsigned b, unsigned long long r, unsigned refresh_us)
    {
        if (!now || now < least || now > most) { now = least; from(t, b, r); return now; }
        if (t - last > 0.08) { from(t, b, r); return now; }
        last = t;
        const double dt = t - t0;
        if (dt < 0.15) return now;
        const double kept = (double)(b - beats) * (double)refresh_us / (double)now / (dt * 1e6);   // 1 = the game took every beat
        const double reading = (double)(r - read_us) / (dt * 1e6);
        if (now < most && !stay && kept > 0.85 && reading < 0.5) now = most;
        else if (now > least && kept < 0.6) { now = least; stay = true; }
        from(t, b, r);
        return now;
    }
};
LoadPace s_pace;
std::atomic<bool> s_loading{false};    // from checkIn / requestLoadingCourse to isRenderReady's first yes
std::atomic<bool> s_behind{false};     // ... by a script that sleeps between two looks: a loading screen is up
std::atomic<bool> s_in_exit{false}, s_in_checkin{false};
std::atomic<bool> s_session{false};    // a session has begun and hasn't been left: its clock may run
int s_lines;

thread_local int t_poll = -1;          // the "ready?" function that has just said no on this thread, else -1
thread_local bool t_checkin;
// [waits] What this thread's script did last: a question whose answer was "not yet", checkIn, requestLoadingCourse; -1 =
// something else. And the object it asked (a function gets the address of a reference to it, on the script's stack).
thread_local int t_ask = -1;
thread_local uint32_t t_whom;
bool s_stage;                           // the licence result's loop is known not to count its tries
thread_local double t_ask_at;           // an answer counts for a tenth of a second: a wait much later is about something else

void load_begin()
{
    const double t = now_s();
    if (s_loading.load() && t - s_load.t0 < 120.0) return;
    s_load = Load{};
    s_load.t0 = s_load.last = t;
    s_load.bytes = g_fs_read_bytes;
    s_load.read_us = g_fs_read_us;
    s_load.ops = g_fs_io_count;
    s_load.opens = g_fs_open_count;
    s_load.beats = cellGcm_vblank_total();
    s_load.passes = s_passes.load(std::memory_order_relaxed);
    s_load.frames = cellGcm_flip_present_count();
    s_load.pages = g_vm_pages_faulted;
    cpu_times(&s_load.cpu, &s_load.sys);
    s_pace = LoadPace{};
    s_behind = false;
    s_session = false;
    s_loading = true;
    gt5_busy_load();
}

double s_load_over;                     // when the last load ended
void load_end()
{
    s_loading = false;
    s_load_over = now_s();
    if (s_lines >= 200) return;
    s_lines++;
    const double t = now_s();
    char line[512];
    int n = snprintf(line, sizeof line, "[load] %s: %.1f s =", s_behind.load() ? "race" : "scene behind a page",
                     t - s_load.t0);
    bool first = true;
    for (int k = 0; k < kPolls && n < (int)sizeof line - 40; k++)
        if (s_load.seen >> k & 1u) {
            n += snprintf(line + n, sizeof line - (size_t)n, "%s %s %.1f", first ? "" : " +", kStage[k], s_load.stage[k]);
            first = false;
        }
    double cpu, sys;
    cpu_times(&cpu, &sys);
    char mem[64] = "";                          // on Linux all of it is there from the start
    if (g_vm_pages_faulted != s_load.pages)
        snprintf(mem, sizeof mem, "; %.0f MB of memory used for the first time", (double)(g_vm_pages_faulted - s_load.pages) / 16.0);
    fprintf(stderr, "%s; processors %.1f s, %.1f of it in the system%s; "
                    "read %.0f MB in %u reads and writes (%.1f s of reading), %u files opened; %u beats, %u taken by the game, %u frames, %u looks, pace x%d%s\n",
            line, cpu - s_load.cpu, sys - s_load.sys, mem, (double)(g_fs_read_bytes - s_load.bytes) / 1048576.0, g_fs_io_count - s_load.ops,
            (double)(g_fs_read_us - s_load.read_us) / 1e6, g_fs_open_count - s_load.opens,
            cellGcm_vblank_total() - s_load.beats, s_passes.load(std::memory_order_relaxed) - s_load.passes,
            cellGcm_flip_present_count() - s_load.frames, s_load.waits,
            !s_behind.load() ? 1 : s_pace.now ? s_pace.now : fast_now(),
            switches().fast > 1 && rsx_frame_rate_net_talks() ? " (online: the game's own pace)" : "");
}

void poll_said(int k, bool ready)
{
    if (!ready) {
        t_poll = k;
        return;
    }
    t_poll = -1;
    if (k == SESSION) s_session.store(true, std::memory_order_relaxed);
    if (!s_loading.load(std::memory_order_relaxed)) return;
    if (!(s_load.seen >> k & 1u)) {
        const double t = now_s();
        s_load.stage[k] = t - s_load.last;
        s_load.last = t;
        s_load.seen |= 1u << k;
    }
    // From the session on the race's own clock counts: the display's beat is back before the script goes on.
    if (k >= SESSION) cellGcm_fast_beat(0, 0);
    if (k == READY) load_end();
}

// While no page is there (the old one gone, the next one not begun): what was waited for by a fixed time. For the log.
std::atomic<bool> s_gap{false};
std::atomic<unsigned> s_gap_beats{0}, s_gap_sleep{0};

// A guest thread is about to sleep for usec (a millisecond or more): how long it shall be.
uint64_t sleep_len(uint64_t usec)
{
    if (usec >= 100000 && s_gap.load(std::memory_order_relaxed) && usec < 10000000 && usec > s_gap_sleep.load(std::memory_order_relaxed))
        s_gap_sleep.store((unsigned)usec, std::memory_order_relaxed);
    t_ask = -1;
    if (t_poll >= 0) {
        const int k = t_poll;
        t_poll = -1;
        if (usec != 100000) return usec;
        const bool load = s_loading.load(std::memory_order_relaxed) && now_s() - s_load.t0 < 120.0;   // else one that was given up
        const int f = fast_now();
        if (load) {
            s_load.waits++;
            if (k != READY) s_behind.store(true, std::memory_order_relaxed);
        }
        if (f <= 1) return usec;
        if (load && s_behind.load(std::memory_order_relaxed)) {
            beat_faster(s_pace.look(f, switches().fast_most, now_s(), s_passes.load(std::memory_order_relaxed), g_fs_read_us,
                                    cellGcm_refresh_us()), 150);
            return 10000;
        }
        return 16000;
    }
    if (t_checkin && usec == 300000) {
        const int f = fast_now();
        if (f > 1) { beat_faster(f, 150); return usec / (unsigned)f; }
    }
    return usec;
}

template <int K> void native(ppu_context* ctx)
{
    const uint32_t to = (uint32_t)ctx->gpr[4], whom = object(to) ? rd32(to) : 0;
    if (K < kPolls || K >= kNatives) {
        const uint32_t out = (uint32_t)ctx->gpr[3];      // where the answer's object goes
        s_fn[K](ctx);
        drain(ctx);
        const uint32_t obj = object(out) ? rd32(out) : 0;
        const bool yes = object(obj) && vm_base[obj + 0x14] != 0;  // hBool; nil = given up: not a wait
        if (K < kPolls && object(obj)) poll_said(K, yes);
        else t_poll = -1;
        t_ask = object(obj) && yes == (K == VIEW) && (K == TRACK || K == VIEW || (K == STAGE && s_stage)) ? K : -1;
        t_whom = whom;
        t_ask_at = now_s();
        return;
    }
    t_poll = t_ask = -1;
    if (K == CHECKIN) {
        load_begin();
        t_checkin = true;
        s_in_checkin = true;
        s_fn[K](ctx);
        drain(ctx);
        s_in_checkin = false;
        t_checkin = false;
        t_ask = CHECKIN;
        t_whom = whom;
        t_ask_at = now_s();
        return;
    }
    if (K == COURSE) load_begin();
    if (K == EXIT) {
        const int f = fast_now();
        s_in_exit = true;
        if (f > 1) beat_faster(f, 1000);
        s_fn[K](ctx);
        drain(ctx);
        if (f > 1) cellGcm_fast_beat(0, 0);
        s_session = false;
        s_in_exit = false;
        return;
    }
    s_fn[K](ctx);
    drain(ctx);
    if (K == COURSE) { t_ask = COURSE; t_ask_at = now_s(); }
}

// ---- [waits] ---------------------------------------------------------------------------------------------------
// context.wait(s), context.sync(s): one function in the releases at hand. s seconds of beats, 60 to the second; without
// an argument one beat.
std::atomic<unsigned> s_cut{0};          // waits that ended early
double s_cut_s;                          // what they left out; written by the script that waits, read by the line
int s_cut_lines;

const char* class_name(uint32_t vptr);   // below

// The beats that wait(s) would take: 0 = no number, or none to shorten.
int wait_beats(const ppu_context* ctx)
{
    const uint32_t args = (uint32_t)ctx->gpr[6], num = (uint32_t)ctx->gpr[5] == 1 && object(args) ? rd32(args) : 0;
    if (!object(num) || strcmp(class_name(rd32(num)), "6hFloat")) return 0;
    const float s = rdf(num + 0x14);
    return s > 0.05f && s <= 5.0f ? (int)(s * 60.0f) : 0;
}

// One call of a script function in the caller's place: its own frame below the script's, `out` = where the answer goes.
void ask_game(int k, ppu_context* ctx, uint32_t sp, uint32_t out, uint32_t self)
{
    ctx->gpr[1] = sp;
    ctx->gpr[2] = rd32(s_opd[k] + 4);
    ctx->gpr[3] = out;
    ctx->gpr[4] = self;
    ctx->gpr[5] = 0;
    ctx->gpr[6] = 0;
    s_fn[k](ctx);
    drain(ctx);
}

template <int K> void wait_native(ppu_context* ctx)
{
    const int all = wait_beats(ctx), asked = t_ask >= 0 && now_s() - t_ask_at < 0.1 ? t_ask : -1, most = asked < 0 ? 0 : all;
    if (s_gap.load(std::memory_order_relaxed)) s_gap_beats.fetch_add((unsigned)all, std::memory_order_relaxed);
    const uint32_t whom = t_whom;
    t_ask = t_poll = -1;
    const int question = asked == CHECKIN ? ENTRY : asked == COURSE || asked == STAGE ? -1 : asked;
    const int until = question < 0 ? 6 : most, least = question < 0 ? 6 : question == VIEW ? 29 : 1;
    if (most <= least || fast_now() <= 1 || (question >= 0 && !object(whom))) {
        s_fn[K](ctx);
        drain(ctx);
        return;
    }
    const uint64_t r1 = ctx->gpr[1], r2 = ctx->gpr[2], r3 = ctx->gpr[3], r4 = ctx->gpr[4];
    const uint32_t sp = ((uint32_t)r1 - 0x100u) & ~15u, out = sp + 0x80, self = sp + 0x84, end = sp + 0x88;
    wr32(sp, 0);
    wr32(sp + 4, (uint32_t)r1);
    wr32(out, 0);
    wr32(self, whom);
    int n = 0;
    for (int stop = until; n < stop; ) {
        ask_game(K, ctx, sp, end, (uint32_t)r4);          // a beat
        n++;
        if (question < 0 || stop < until) continue;
        ask_game(question, ctx, sp, out, self);
        const uint32_t obj = rd32(out);
        if (object(obj) && (vm_base[obj + 0x14] != 0) == (question != VIEW)) {
            stop = question == VIEW ? n + 6 : n;
            if (stop > until) stop = until;
        }
    }
    ctx->gpr[1] = r1;
    ctx->gpr[2] = r2;
    ctx->gpr[3] = r3;
    if (n >= most) return;
    s_cut_s += (double)(most - n) / 60.0;
    const unsigned cut = s_cut.fetch_add(1, std::memory_order_relaxed) + 1;
    if ((asked == CHECKIN || asked == COURSE || cut == 1 || cut % 20 == 0) && s_cut_lines < 60) {
        s_cut_lines++;
        fprintf(stderr, "[load] a page's fixed wait of %.1f s after %s took %.2f s (%.1f s saved so far, %u wait%s)\n",
                (double)most / 60.0, kName[asked], (double)n / 60.0, s_cut_s, cut, cut == 1 ? "" : "s");
    }
}

void (*const kNative[kAll])(ppu_context*) = {
    native<0>, native<1>, native<2>, native<3>, native<4>, native<5>, native<6>, native<7>, native<8>, native<9>,
    native<STAGE>, native<VIEW>, wait_native<WAIT>, wait_native<SYNC>,
};

// ---- the script functions: names in the code that registers them -----------------------------------------------
// Europe 2.11 and 2.17: lis / addi make r4 (the name) and r5 (the descriptor), then bl. The older releases load both
// from the table of contents; there are a dozen tables, each for one stretch of code: the one that the descriptors of
// the functions around the place name.
struct Site { int name; uint32_t at, opd; };

struct Finder {
    const gt5_find_segs* s = gt5_find_segments();
    std::vector<uint32_t> str[kNames];
    std::vector<uint32_t> tocs;
    struct Slot { uint32_t toc; int name; };
    std::vector<std::vector<Slot>> slots;     // by the load's displacement, only where slot_at says so
    std::vector<uint16_t> slot_at;
    struct Fn { uint32_t code, toc; };
    std::vector<Fn> fns;
    std::vector<Site> sites;

    bool code(uint32_t a) const { return a >= s->code_lo && a < s->code_hi && !(a & 3); }
    bool opd(uint32_t a) const { return !(a & 3) && gt5_find_in_image(a) && code(rd32(a)); }

    uint32_t toc_of(uint32_t ea)              // the table the code around ea uses: both neighbours must agree
    {
        if (fns.empty()) {
            uint32_t was = 0;
            for (uint32_t a = s->data_lo; a + 8 <= s->data_hi; a += 4) {
                const uint32_t t = rd32(a + 4);
                if (t != was && (t < s->data_lo || t >= s->data_hi)) continue;
                const uint32_t c = rd32(a);
                if (!code(c)) continue;
                bool is = t == was;
                for (size_t i = 0; i < tocs.size() && !is; i++) is = tocs[i] == t;
                if (is) { was = t; fns.push_back({c, t}); }
            }
        }
        Fn lo{0, 0}, hi{~0u, 0};
        for (const Fn& f : fns) {
            if (f.code <= ea && f.code >= lo.code) lo = f;
            if (f.code > ea && f.code < hi.code) hi = f;
        }
        return lo.toc == hi.toc ? lo.toc : 0;
    }

    void run()
    {
        for (int k = 0; k < kNames; k++)
            for (uint32_t a = 0; (a = gt5_find_string(kName[k], a)) != 0; a++) str[k].push_back(a);
        tocs.resize(64);
        tocs.resize((size_t)gt5_find_tocs(tocs.data(), 64));
        slot_at.assign(65536, 0);
        slots.resize(1);
        for (uint32_t a = s->data_lo; a + 4 <= s->data_hi; a += 4) {
            const uint32_t v = rd32(a);
            for (int k = 0; k < kNames; k++)
                for (uint32_t x : str[k])
                    if (x == v)
                        for (uint32_t t : tocs) {
                            const int32_t d = (int32_t)(a - t);
                            if (d < -0x8000 || d > 0x7FFF) continue;
                            uint16_t& i = slot_at[(uint16_t)d];
                            if (!i) { i = (uint16_t)slots.size(); slots.emplace_back(); }
                            slots[i].push_back({t, k});
                        }
        }
        // What each register holds: a constant made by lis / addi, or the word at a displacement in the table of contents.
        // The ones a call keeps (r14 on) stay: a function that goes by two names has its descriptor loaded once.
        uint32_t val[32] = {};
        uint32_t known = 0, loaded = 0;
        int32_t from[32] = {};
        auto forget = [&](uint32_t r) { known &= ~(1u << r); loaded &= ~(1u << r); };
        for (uint32_t a = s->code_lo; a < s->code_hi; a += 4) {
            const uint32_t w = rd32(a), op = w >> 26, rd = w >> 21 & 31, ra = w >> 16 & 31;
            if (op == 15 && !ra) { forget(rd); val[rd] = w << 16; known |= 1u << rd; }
            else if (op == 14 && ra && known >> ra & 1u) {
                const uint32_t v = val[ra] + (uint32_t)low(w);
                forget(rd);
                val[rd] = v;
                known |= 1u << rd;
            }
            else if (op == 32 && ra == 2) { forget(rd); from[rd] = low(w); loaded |= 1u << rd; }
            else if (op == 31 && (w >> 1 & 1023) == 444 && rd == (w >> 11 & 31)) {      // mr ra, rd
                const bool k = known >> rd & 1u, l = loaded >> rd & 1u;
                forget(ra);
                if (k) { val[ra] = val[rd]; known |= 1u << ra; }
                if (l) { from[ra] = from[rd]; loaded |= 1u << ra; }
            }
            else if (op == 18 && (w & 1)) {
                if ((known & 48u) == 48u) {
                    for (int k = 0; k < kNames; k++)
                        for (uint32_t x : str[k])
                            if (x == val[4] && opd(val[5])) sites.push_back({k, a, val[5]});
                } else if ((loaded & 48u) == 48u && slot_at[(uint16_t)from[4]]) {
                    const uint32_t toc = toc_of(a);
                    for (const Slot& q : slots[slot_at[(uint16_t)from[4]]])
                        if (q.toc == toc && opd(rd32(toc + (uint32_t)from[5]))) sites.push_back({q.name, a, rd32(toc + (uint32_t)from[5])});
                }
                known &= 0xFFFFC000u;
                loaded &= 0xFFFFC000u;
            }
            else if (w == 0x4E800020) known = loaded = 0;                               // blr
            else if (op == 14 || op == 15 || (op >= 32 && op <= 35) || (op >= 40 && op <= 43) || op == 58) forget(rd);
            else if (op == 31 || (op >= 20 && op <= 30)) { forget(rd); forget(ra); }
        }
    }
    // A name can be registered on more than one class: the one next to its class's own unmistakable name.
    uint32_t pick(int k, int by) const
    {
        uint32_t best = 0, dist = 0x4000;
        for (const Site& a : sites)
            if (a.name == by)
                for (const Site& b : sites) {
                    const uint32_t d = a.at > b.at ? a.at - b.at : b.at - a.at;
                    if (b.name == k && d < dist) { dist = d; best = b.opd; }
                }
        return best;
    }
};

bool find_natives()
{
    Finder f;
    f.run();
    bool all = true;
    for (int k = 0; k < kNatives; k++) {
        s_opd[k] = f.pick(k, k == ENTRY || k == CHECKIN ? ENTRY : FIRST);
        all = all && s_opd[k];
    }
    s_opd[STAGE] = f.pick(STAGE, FIRST);
    s_opd[VIEW] = f.pick(VIEW, BY_VIEW);
    s_opd[WAIT] = f.pick(WAIT, BY_WAIT);
    s_opd[SYNC] = f.pick(SYNC, BY_WAIT);
    return all;
}
bool waits_found() { return s_opd[STAGE] && s_opd[VIEW] && s_opd[WAIT] && s_opd[SYNC]; }

// ---- [logos] ---------------------------------------------------------------------------------------------------
const int kLogoStep = 10, kLogoWait = 24;                   // slots of AdvertiseSimplePS3 (the same in every release)
const uint32_t kLogoAt = 0x340, kLogoAlpha = 0x348, kLogoTime = 0x34C;
uint32_t s_logo_opd[2];
void (*s_logo_fn[2])(ppu_context*);
bool s_logos;                                               // both found and wrapped: the switch has something to act on
std::atomic<uint32_t> s_logo_ready{0};                      // the logos' object once the game waits for their end
double s_logo_ready_s;

// The logos are a list of steps {what, hundredths of a second}: 0 end, 1 next picture, 2 fade in, 3 hold, 4 fade out,
// 5 nothing. Goes to the last fade-out from wherever the list is, at the brightness on screen. Returns the seconds
// left out, < 0 = nothing changed.
float logo_cut(uint32_t self)
{
    const uint32_t at = rd32(self + kLogoAt);
    if (!object(at) || !rd16(at)) return -1.0f;
    uint32_t last = 0;
    float left = 0.0f, last_len = 0.0f;
    for (uint32_t p = at, i = 0;; p += 4, i++) {
        const uint32_t op = rd16(p), len = rd16(p + 2);
        if (i >= 64 || op > 5) return -1.0f;                // not the list this was written for
        if (!op) break;
        left += (float)len / 100.0f;
        if (op == 4) { last = p; last_len = (float)len / 100.0f; }
    }
    if (!last || last == at) return -1.0f;                  // it ends by itself now
    float alpha = rdf(self + kLogoAlpha), time = rdf(self + kLogoTime);
    if (!(alpha >= 0.0f && alpha <= 1.0f) || !(time >= 0.0f && time < 60.0f)) return -1.0f;
    const float done = (1.0f - alpha) * last_len;
    wr32(self + kLogoAt, last);
    wrf(self + kLogoTime, done);
    left -= time + (last_len - done);
    return left > 0.0f ? left : 0.0f;
}

void logo_step(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    static uint32_t cut;
    if (self && self != cut && s_logo_ready.load(std::memory_order_acquire) == self) {
        cut = self;
        const float left = switches().logos ? -1.0f : logo_cut(self);
        fprintf(stderr, "[load] start: the game's files were ready after %.1f s, %s\n", s_logo_ready_s - s_started,
                left < 0.0f ? "the logos run on to their end" : "the logos end here");
        if (left > 0.0f) fprintf(stderr, "[load] start: %.1f s of logos left out (GT5_LOGOS=1 shows them)\n", (double)left);
    }
    s_logo_fn[0](ctx);
    drain(ctx);
}

void logo_wait(ppu_context* ctx)
{
    s_logo_ready_s = now_s();
    s_logo_ready.store((uint32_t)ctx->gpr[3], std::memory_order_release);
    s_logo_fn[1](ctx);
    drain(ctx);
}

// ---- [pages] ---------------------------------------------------------------------------------------------------
// Every animation on a page is an "actor" that the page's window steps once a frame: a virtual function that gets the
// actor (r3) and the render context that draws the page (r4). The context itself holds the root transition; the time
// since the last frame is in another object, which the context points at (+0x14: every actor asks there).
// The transition has a state word and a page change's own two animations, out and in (either may be missing). Its step
// (Europe 1.00 0x60F400, 2.11 0x560E34, once a frame) starts one, sees that it has stopped and moves the state on, then
// steps the page. Around the step of one of the two the time step is larger; what they are made of (sequences, fades)
// is stepped inside that call and follows. Nothing calls the transition's step through a descriptor: the state word is
// looked at once a beat (and by the actors' steps), and says when the page is gone.
struct PageLayout {
    int release;
    int slot[2];            // the actors' step functions (0 = only one)
    uint32_t transition;    // render context: the root transition
    uint32_t dt;            // update context: seconds since the last frame
    uint32_t vptr;          // the root transition's class
};
const PageLayout kPage[] = {
    { GT5_REL_EU100, {112, 0}, 0x1DC, 0x2A0, 0x17CC720 },
    { GT5_REL_AS100, {112, 0}, 0x1DC, 0x2A0, 0x17CC720 },
    { GT5_REL_AS201, {114, 115}, 0x1D0, 0x2B8, 0x195EA48 },
    { GT5_REL_211, {114, 115}, 0x1CC, 0x2B8, 0x16F0B60 },
    { GT5_REL_217, {114, 115}, 0x1CC, 0x2B8, 0x16F0B60 },
    { GT5_REL_JP211, {114, 115}, 0x1CC, 0x2B8, 0x16F0B60 },
};
const char* const kTransitionClass = "15mRootTransition";
const uint32_t kContextTime = 0x14;      // render context: the update context
const uint32_t kState = 0x18, kActorOut = 0x20, kActorIn = 0x24;   // transition
enum : uint32_t { kGoing = 0, kGone = 1, kComing = 2, kOver = 3 }; // the old page goes, is gone, the next one comes, is here
const char* const kActors[] = {
    "14mSequenceActor", "14mParallelActor", "14mInstanceActor", "10mFadeActor", "10mMoveActor", "17mBoolInterpolator",
    "18mColorInterpolator", "19mScalarInterpolator", "19mVectorInterpolator", "20mVector3Interpolator",
    "22mFaceColorInterpolator",
};
const int kMaxSteps = 24;
const PageLayout* s_page;
int s_steps;
uint32_t s_step_opd[kMaxSteps];
void (*s_step_fn[kMaxSteps])(ppu_context*);

std::atomic<uint32_t> s_context{0};      // the render context whose page change is followed
std::atomic<uint32_t> s_state{kOver};    // its transition's state at the last look
std::atomic<unsigned> s_fast_steps{0};   // steps of a page change's animations that were made faster
std::atomic<const char*> s_why{nullptr}; // why the last one wasn't
std::atomic<double> s_out_end{0.0};      // when a fade-out said that it is over
const float kLongFade = 0.5f, kLongBy = 4.0f, kMostBy = 8.0f;
std::atomic<float> s_out_gone{0.0f};     // how far the fade-out is, in its own seconds
std::atomic<int> s_out_step{-1};         // the step it is counted by: the newer releases take two a picture
std::atomic<const char*> s_out_why{nullptr};   // why it kept its own pace
std::atomic<bool> s_held{false};         // the last pass: menus or a transition
std::atomic<bool> s_looking{false};

struct Change {                          // only under s_looking
    uint32_t context = 0, state = kOver;
    double out = 0.0, gone = 0.0;        // when the old page began to go (0 = no change now), when it was gone
    unsigned fast = 0;                   // s_fast_steps then
    bool told = false, beat = false, loading = false, load = false;
    const char* pace = nullptr;          // the beat while no page was there, for the log
    char actor[2][32] = {"none", "none"};
};
Change s_change;
bool s_works;                            // a fade ran faster once: the hook matches
int s_unmatched, s_page_lines;

uint32_t transition_of(uint32_t context)
{
    const uint32_t tr = object(context) ? rd32(context + s_page->transition) : 0;
    return object(tr) && rd32(tr) == s_page->vptr ? tr : 0;
}
uint32_t state_of(uint32_t context)
{
    const uint32_t tr = transition_of(context), state = tr ? rd32(tr + kState) : kOver;
    return state < kOver ? state : kOver;
}
const char* class_name(uint32_t vptr)    // by the class's type information; "?" when that isn't one
{
    if (!gt5_find_in_image(vptr) || !gt5_find_in_image(vptr - 4)) return "?";
    const uint32_t ti = rd32(vptr - 4), name = gt5_find_in_image(ti) ? rd32(ti + 4) : 0;
    if (name < 0x10000 || name >= 0x02000000 - 64) return "?";
    const char* s = (const char*)vm_base + name;
    for (int i = 0; i < 64; i++) {
        if (!s[i]) return i ? s : "?";
        if (s[i] < '0' || s[i] > 'z') return "?";
    }
    return "?";
}

// Why a page change keeps the game's own pace now; nullptr: it needn't. Not with a race on the screen (a replay and the
// screen before a start count as one) and not while a LAN room or an online party talks.
const char* hands_off()
{
    if (switches().page <= 1.0f) return "GT5_PAGE_SPEED=1";
    if (rsx_frame_rate_net_talks()) return "online";
    const long long age = gt5_race_view_age_ms();           // -1: that isn't known here, then only while menus are held
    if (age >= 0 ? age < 1000 : !s_held.load(std::memory_order_relaxed)) return "a race on the screen";
    return nullptr;
}

void change_over(Change& c)
{
    c.out = 0.0;
    if (s_fast_steps.load(std::memory_order_relaxed) != c.fast) s_works = true;
    if (s_works || switches().page <= 1.0f || ++s_unmatched != 5) return;
    const char* const why = s_why.load(std::memory_order_relaxed);
    fprintf(stderr, "[load] page change: 5 seen and no fade ran faster (%s; the last one's animations: %s, %s)\n",
            why ? why : "not one of the known animations", c.actor[0], c.actor[1]);
}

void change_turns(Change& c, uint32_t tr, uint32_t state)
{
    const double t = now_s();
    const uint32_t was = c.state;
    c.state = state;
    s_state.store(state, std::memory_order_relaxed);
    s_gap.store(state == kGone, std::memory_order_relaxed);
    if (state == kGoing || (state == kGone && was != kGoing)) {     // the second: a page without a fade-out
        if (c.out > 0.0) change_over(c);
        c.out = t;
        c.gone = 0.0;
        c.fast = s_fast_steps.load(std::memory_order_relaxed);
        s_out_gone.store(0.0f, std::memory_order_relaxed);
        s_out_step.store(-1, std::memory_order_relaxed);
        s_out_why.store(nullptr, std::memory_order_relaxed);
        s_gap_beats.store(0, std::memory_order_relaxed);
        s_gap_sleep.store(0, std::memory_order_relaxed);
        c.told = false;
        c.pace = nullptr;
    }
    if (tr && !s_works)
        for (int i = 0; i < 2; i++) {
            const uint32_t a = rd32(tr + (i ? kActorIn : kActorOut));
            snprintf(c.actor[i], sizeof c.actor[i], "%s", object(a) ? class_name(rd32(a)) : "none");
        }
    if (state == kGoing || c.out <= 0.0) return;
    if (c.gone <= 0.0) {
        const double end = s_out_end.load(std::memory_order_relaxed);   // the state may have gone on since the last look
        c.gone = state != kGone && end >= c.out ? end : t;
    }
    if (state == kGone) return;
    if (!c.told && s_page_lines < 400) {
        s_page_lines++;
        char race[96] = "";                      // a race was loaded in between: before it, it, and what came after it
        if (s_load_over > s_load.t0 && s_load.t0 >= c.gone && s_load_over <= t)
            snprintf(race, sizeof race, " = %.2f before the race's load, %.2f of it, %.2f after it", s_load.t0 - c.gone,
                     s_load_over - s_load.t0, t - s_load_over);
        char more[96] = "";
        const unsigned waited = s_gap_beats.load(std::memory_order_relaxed), slept = s_gap_sleep.load(std::memory_order_relaxed);
        if (waited >= 6 || slept >= 100000)
            snprintf(more, sizeof more, "; scripts waited %.1f s of beats, the longest sleep %.2f s", waited / 60.0, slept / 1e6);
        const char* const why = s_out_why.load(std::memory_order_relaxed);
        fprintf(stderr, "[load] page change: fade out %.2f s%s%s%s, then %.2f s until the next page%s (%s%s)\n", c.gone - c.out,
                why ? " (its own pace: " : "", why ? why : "", why ? ")" : "", t - c.gone, race, c.pace ? c.pace : "at once", more);
    }
    c.told = true;
    if (state == kOver) change_over(c);
}

bool look_begin() { return !s_looking.exchange(true, std::memory_order_acquire); }   // false: the other thread is at it
void look_end() { s_looking.store(false, std::memory_order_release); }
void change_look()                       // between the two
{
    const uint32_t context = s_context.load(std::memory_order_relaxed);
    Change& c = s_change;
    if (context != c.context) {
        c = Change{};
        c.context = context;
        s_state.store(kOver, std::memory_order_relaxed);
    }
    const uint32_t state = state_of(context);
    if (state != c.state) change_turns(c, transition_of(context), state);
}

// Once a beat, on the beat's own thread. True while the faster beat runs because the old page is gone and the next one
// hasn't begun: 5 s at most. A race load behind its loading screen has its own pace ([fastload]); from there on, and
// once any scene's session has begun, the beat stays the display's until the next page. Nor while a session is there
// and nothing holds it: its clock would run faster, seen or not.
bool page_pass(int held)
{
    s_held.store(held != 0, std::memory_order_relaxed);
    if (!s_page || !look_begin()) return false;
    change_look();
    Change& c = s_change;
    const bool loading = s_loading.load(std::memory_order_relaxed), exits = s_in_exit.load(std::memory_order_relaxed);
    const bool theirs = exits || (loading && s_behind.load(std::memory_order_relaxed));
    if (c.state != kGone) c.load = false;
    else if ((theirs && !exits) || (loading && (s_load.seen >> SESSION & 1u)) || (c.loading && !loading)) c.load = true;
    c.loading = loading;
    const bool wait = c.state == kGone && c.out > 0.0 && !c.load && !exits && switches().page > 1.0f;
    const int f = wait ? fast_now() : 1;
    const char* const why = !wait ? nullptr : f <= 1 ? "online or GT5_FAST_LOAD=1" : now_s() - c.gone >= 5.0 ? "over 5 s" :
                            !held && s_session.load(std::memory_order_relaxed) ? "a session runs" : hands_off();
    const bool on = wait && !why, checkin = s_in_checkin.load(std::memory_order_relaxed);
    if (on) c.pace = "faster beat";
    else if (c.state == kGone && !c.pace) c.pace = why ? why : "a load's own beat";
    if (on) beat_faster(f, checkin ? 150 : 60);
    else if (c.beat && !theirs && !checkin) cellGcm_fast_beat(0, 0);   // the next page begins at the display's beat; in
                                                                       // checkIn its own request runs out by itself
    c.beat = on;
    look_end();
    return on;
}

// An actor of this context is stepped: is it the context to follow?
void context_seen(uint32_t context, uint32_t tr, bool own)
{
    const uint32_t now = s_context.load(std::memory_order_relaxed);
    if (context != now && (own || !transition_of(now) || (state_of(now) == kOver && state_of(context) != kOver)))
        s_context.store(context, std::memory_order_relaxed);
    if (s_context.load(std::memory_order_relaxed) == context && rd32(tr + kState) != s_state.load(std::memory_order_relaxed) &&
        look_begin()) {
        change_look();
        look_end();
    }
}
void context_unknown()                   // every context has a transition from the start: this would be another layout
{
    static std::atomic<unsigned> steps{0};
    if (!s_context.load(std::memory_order_relaxed) && steps.fetch_add(1, std::memory_order_relaxed) == 2000)
        fprintf(stderr, "[load] page change: no transition where it should be: page fades at their own pace\n");
}

void actor_step(int i, ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3], context = (uint32_t)ctx->gpr[4];
    const uint32_t tr = transition_of(context);
    const bool out = tr && rd32(tr + kActorOut) == self, own = out || (tr && rd32(tr + kActorIn) == self);
    if (tr) context_seen(context, tr, own);
    else context_unknown();
    if (!own) {
        s_step_fn[i](ctx);
        drain(ctx);
        return;
    }
    const char* const why = hands_off();
    const uint32_t time = rd32(context + kContextTime);
    const float dt = object(time) ? rdf(time + s_page->dt) : 0.0f;
    const bool faster = !why && dt > 0.0f && dt < 0.25f;
    s_why.store(why ? why : faster ? nullptr : "no time step", std::memory_order_relaxed);
    if (out && why) s_out_why.store(why, std::memory_order_relaxed);
    if (faster) {
        s_fast_steps.fetch_add(1, std::memory_order_relaxed);
        float by = switches().page;
        if (out) {
            const float gone = s_out_gone.load(std::memory_order_relaxed);
            if (gone >= kLongFade - 1e-3f) by = by * kLongBy < kMostBy ? by * kLongBy : kMostBy;
            int none = -1;
            if (s_out_step.compare_exchange_strong(none, i, std::memory_order_relaxed) || none == i)
                s_out_gone.store(gone + dt * by, std::memory_order_relaxed);
        }
        wrf(time + s_page->dt, dt * by);
    }
    s_step_fn[i](ctx);
    drain(ctx);
    if (faster) wrf(time + s_page->dt, dt);
    if (out && (ctx->gpr[3] & 0xFF)) s_out_end.store(now_s(), std::memory_order_relaxed);
}
template <int I> void step_wrap(ppu_context* ctx) { actor_step(I, ctx); }
template <int... I> struct Seq {};
template <int N, int... I> struct Make : Make<N - 1, N - 1, I...> {};
template <int... I> struct Make<0, I...> { typedef Seq<I...> type; };
template <int... I> void fill(void (**t)(ppu_context*), Seq<I...>) { void (*const a[])(ppu_context*) = { step_wrap<I>... }; memcpy(t, a, sizeof a); }

int find_pages()
{
    s_page = nullptr;
    s_steps = 0;
    for (const PageLayout& p : kPage)
        if (p.release == gt5_find_release() && !strcmp(class_name(p.vptr), kTransitionClass)) s_page = &p;
    if (!s_page) return 0;
    for (const char* name : kActors) {
        uint32_t vts[4];                                    // none: 1.00 has no mInstanceActor
        int n = gt5_find_vtables(name, vts, 4);
        n = n > 4 ? 4 : n;
        for (int j = 0; j < 2 * n; j++) {
            const int slot = s_page->slot[j & 1];
            const uint32_t opd = slot ? gt5_find_slot_opd(vts[j / 2], slot) : 0;
            const uint32_t c = opd ? gt5_find_opd_code(opd) : 0;
            if (!c || rd32(c) == 0x4E800020 || rd32(c + 4) == 0x4E800020) continue;   // "nothing to do" (li r3,0 / blr)
            bool have = false;
            for (int i = 0; i < s_steps; i++) have = have || s_step_opd[i] == opd;
            if (!have && s_steps < kMaxSteps) s_step_opd[s_steps++] = opd;
        }
    }
    return s_steps;
}

// ---- start -----------------------------------------------------------------------------------------------------
int find_logos()
{
    const uint32_t vt = gt5_find_vtable("N6PDIEXT18AdvertiseSimplePS3E");
    s_logo_opd[0] = vt ? gt5_find_slot_opd(vt, kLogoStep) : 0;
    s_logo_opd[1] = vt ? gt5_find_slot_opd(vt, kLogoWait) : 0;
    return s_logo_opd[0] && s_logo_opd[1] && gt5_find_opd_code(s_logo_opd[0]) && gt5_find_opd_code(s_logo_opd[1]);
}

// The lifted functions of n descriptors, in one pass over the table; false unless all are there.
bool lifted(const uint32_t* opd, void (**fn)(ppu_context*), int n)
{
    uint32_t code[kMaxSteps];
    int left = n;
    for (int i = 0; i < n; i++) { code[i] = rd32(opd[i]); fn[i] = nullptr; }
    for (uint64_t j = 0; j < function_table_count && left; j++)
        for (int i = 0; i < n; i++)
            if (function_table[j].addr == code[i] && !fn[i]) { fn[i] = function_table[j].func; left--; }
    return left == 0;
}
void wrap(uint32_t opd, void (*fn)(ppu_context*))
{
    ppu_register_function(opd, fn);
    wr32(opd, opd);                      // calls through the descriptor land on fn from here on
}

// What the searches above answer in the releases at hand, {descriptor, code}: they take 0.1 to 0.3 s, which every start
// would wait for. Taken only when every descriptor names that code; another release is searched. The check program
// prints these lines and compares them.
struct At { uint32_t opd, code; };
struct Known { int release; At natives[kAll], logos[2], steps[8]; };
const Known kKnown[] = {
    { GT5_REL_EU100,
      { {0x17FA1E8, 0x69C30}, {0x17FAB00, 0x83798}, {0x17FAAF0, 0x835C0}, {0x17FAAE8, 0x834D4},
        {0x17FAA68, 0x821E8}, {0x17FAAE0, 0x833E8}, {0x17FABC0, 0x849A4}, {0x17FA1F0, 0x69D18},
        {0x17FAB58, 0x83E18}, {0x17FAB38, 0x83C08},
        {0x17FA510, 0x71284}, {0x17F92C0, 0x3901C}, {0x181F858, 0x613ECC}, {0x181F858, 0x613ECC} },
      { {0x182DC08, 0x8E7928}, {0x182DBF8, 0x8E76C8} },
      { {0x181E1E0, 0x5EB310}, {0x1820158, 0x63886C}, {0x18237D8, 0x6BB610}, {0x1820B20, 0x650F44},
        {0x18220A8, 0x688BC0} } },
    { GT5_REL_AS100,
      { {0x17FA1E8, 0x69C34}, {0x17FAB00, 0x8379C}, {0x17FAAF0, 0x835C4}, {0x17FAAE8, 0x834D8},
        {0x17FAA68, 0x821EC}, {0x17FAAE0, 0x833EC}, {0x17FABC0, 0x849A8}, {0x17FA1F0, 0x69D1C},
        {0x17FAB58, 0x83E1C}, {0x17FAB38, 0x83C0C},
        {0x17FA510, 0x71288}, {0x17F92C0, 0x39020}, {0x181F858, 0x613ED0}, {0x181F858, 0x613ED0} },
      { {0x182DC08, 0x8E7928}, {0x182DBF8, 0x8E76C8} },
      { {0x181E1E0, 0x5EB314}, {0x1820158, 0x638870}, {0x18237D8, 0x6BB614}, {0x1820B20, 0x650F48},
        {0x18220A8, 0x688BC4} } },
    { GT5_REL_AS201,
      { {0x198DE68, 0x72A3C}, {0x198E8E0, 0x90978}, {0x198E8C8, 0x90644}, {0x198E8D0, 0x907A0},
        {0x198E828, 0x8EE28}, {0x198E8B0, 0x90324}, {0x198E9B8, 0x91E40}, {0x198DE70, 0x72B24},
        {0x198E938, 0x91060}, {0x198E918, 0x90DE8},
        {0x198E168, 0x7AD70}, {0x198CE28, 0x3A150}, {0x19B5398, 0x6ABAC4}, {0x19B5398, 0x6ABAC4} },
      { {0x19C6788, 0xA56E4C}, {0x19C6778, 0xA56BEC} },
      { {0x19B3C98, 0x683444}, {0x19B5DB8, 0x6D4E0C}, {0x19B7EF0, 0x7292C4}, {0x19B95C8, 0x75C1C4},
        {0x19B66E0, 0x6ECEC4}, {0x19B7BE0, 0x725F24} } },
    { GT5_REL_211,
      { {0x17205E8, 0x6A2D4}, {0x17210A8, 0x84670}, {0x1721088, 0x8423C}, {0x1721098, 0x844E0},
        {0x1720FE8, 0x82CCC}, {0x1721070, 0x83F90}, {0x1721178, 0x85820}, {0x17205F0, 0x6A3A0},
        {0x17210F8, 0x84C04}, {0x1721380, 0x8AA24},
        {0x1720928, 0x71798}, {0x171F5A0, 0x351E0}, {0x1749428, 0x565B30}, {0x1749428, 0x565B30} },
      { {0x175AA10, 0x87474C}, {0x175AA00, 0x874534} },
      { {0x1747D18, 0x540338}, {0x1749E60, 0x58C1A4}, {0x174BF80, 0x5D7EBC}, {0x174D670, 0x606600},
        {0x174A790, 0x5A178C}, {0x174BC88, 0x5D523C} } },
    { GT5_REL_217,
      { {0x17205E8, 0x6A2CC}, {0x17210A8, 0x84668}, {0x1721088, 0x84234}, {0x1721098, 0x844D8},
        {0x1720FE8, 0x82CC4}, {0x1721070, 0x83F88}, {0x1721178, 0x85818}, {0x17205F0, 0x6A398},
        {0x17210F8, 0x84BFC}, {0x1721380, 0x8AA1C},
        {0x1720928, 0x71790}, {0x171F5A0, 0x351D8}, {0x1749430, 0x567704}, {0x1749430, 0x567704} },
      { {0x175AA28, 0x876890}, {0x175AA18, 0x876678} },
      { {0x1747D20, 0x541F0C}, {0x1749E68, 0x58DD78}, {0x174BF88, 0x5D9A90}, {0x174D678, 0x6081D4},
        {0x174A798, 0x5A3360}, {0x174BC90, 0x5D6E10} } },
};
const Known* known()
{
    for (const Known& k : kKnown) {
        if (k.release != gt5_find_release()) continue;
        bool same = true;
        for (const At& a : k.natives) same = same && rd32(a.opd) == a.code;
        for (const At& a : k.logos) same = same && rd32(a.opd) == a.code;
        for (const At& a : k.steps) same = same && (!a.opd || rd32(a.opd) == a.code);
        if (same) return &k;
    }
    return nullptr;
}
bool take_known()
{
    const Known* k = known();
    if (!k) return false;
    for (int i = 0; i < kAll; i++) s_opd[i] = k->natives[i].opd;
    for (int i = 0; i < 2; i++) s_logo_opd[i] = k->logos[i].opd;
    s_steps = 0;
    for (const At& a : k->steps)
        if (a.opd) s_step_opd[s_steps++] = a.opd;
    s_page = nullptr;
    for (const PageLayout& p : kPage)
        if (p.release == k->release && !strcmp(class_name(p.vptr), kTransitionClass)) s_page = &p;
    return s_page != nullptr;
}

void loaded()
{
    s_stage = gt5_find_release() == GT5_REL_EU100 || gt5_find_release() == GT5_REL_AS100;
    const bool k = take_known();
    const bool a = (k || find_natives()) && lifted(s_opd, s_fn, kNatives);
    if (a) {
        for (int k = 0; k < kNatives; k++) wrap(s_opd[k], kNative[k]);
        g_sys_usleep_len = sleep_len;
    }
    const bool w = a && waits_found() && lifted(s_opd + kNatives, s_fn + kNatives, kAll - kNatives);
    if (w)
        for (int k = kNatives; k < kAll; k++) wrap(s_opd[k], kNative[k]);
    const bool b = (k || find_logos()) && lifted(s_logo_opd, s_logo_fn, 2);
    if (b) {
        s_logos = true;
        wrap(s_logo_opd[0], logo_step);
        wrap(s_logo_opd[1], logo_wait);
    }
    const bool c = (k || find_pages() > 0) && lifted(s_step_opd, s_step_fn, s_steps);
    if (c) {
        void (*w[kMaxSteps])(ppu_context*);
        fill(w, Make<kMaxSteps>::type());
        for (int i = 0; i < s_steps; i++) wrap(s_step_opd[i], w[i]);
    }
    char pace[24];
    snprintf(pace, sizeof pace, switches().fast_most > switches().fast ? "x%d to x%d" : "x%d", switches().fast, switches().fast_most);
    fprintf(stderr, "[load] race loads %s%s, a page's wait for a thing that is there %s, logos %s%s, page fades x%.1f%s\n", pace,
            a ? "" : " (not found in this game version: its own pace)", !w ? "not found" : switches().fast > 1 ? "cut short" : "in full",
            switches().logos ? "in full" : "until the game is ready",
            b ? "" : " (not found: in full)", (double)switches().page, c ? "" : " (not found: their own pace)");
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace

// Can the start-up logos be cut here (the F1 menu shows their row then)?
extern "C" int gt5_logos_found(void) { return s_logos ? 1 : 0; }

// One vblank pass of the Organizer (gt5_ticks.cpp); held = menus or a transition: no race is stepped in it.
extern "C" void gt5_loadwait_pass(int held)
{
    s_passes.fetch_add(1, std::memory_order_relaxed);
    if (page_pass(held)) return;
    // A race runs and no load waits: never faster than the display.
    if (!held && !s_loading.load(std::memory_order_relaxed) && !s_in_exit.load(std::memory_order_relaxed) &&
        cellGcm_fast_beat_on())
        cellGcm_fast_beat(0, 0);
}

// For the check in GT5\linux\test_loadwait.cpp.
extern "C" int gt5_loadwait_test_pace(int first, int least, int most, double t, unsigned beats, unsigned long long read_us)
{
    static LoadPace p;
    if (first) p = LoadPace{};
    return p.look(least, most, t, beats, read_us, 16683);
}
extern "C" int gt5_loadwait_test_find(uint32_t* natives, uint32_t* logos, uint32_t* steps, int* n_steps)
{
    const int a = find_natives(), b = find_logos();
    memcpy(natives, s_opd, sizeof s_opd);
    memcpy(logos, s_logo_opd, sizeof s_logo_opd);
    *n_steps = find_pages();
    memcpy(steps, s_step_opd, sizeof(uint32_t) * (size_t)*n_steps);
    return a && b && *n_steps > 0;
}
extern "C" int gt5_loadwait_test_known(uint32_t* natives, uint32_t* logos, uint32_t* steps, int* n_steps)
{
    if (!take_known()) return 0;
    memcpy(natives, s_opd, sizeof s_opd);
    memcpy(logos, s_logo_opd, sizeof s_logo_opd);
    memcpy(steps, s_step_opd, sizeof(uint32_t) * (size_t)s_steps);
    *n_steps = s_steps;
    return 1;
}
