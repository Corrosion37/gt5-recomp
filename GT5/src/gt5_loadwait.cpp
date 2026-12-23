// Waiting time: loads, logos and page changes that waited for a PS3's disc, not for the work.
//
// [fastload] A race load is a chain of small steps, one per vblank beat (cars, session) or per frame (models, sky,
// textures), and a script that looks every 100 ms whether the next stage may begin. The disc was the slow part on a
// PS3; here the reads take a fraction of a second and the load waits for beats: two very different PCs took the same
// number of frames for the same race. So while the load script waits behind its loading screen, the runtime's beat
// comes GT5_FAST_LOAD times as often (4; cellGcm_fast_beat, cellGcmSys.c) and the script looks every 10 ms.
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
// [logos] The start-up logos run on for about 8 s after the game's own files are read. Once the game waits for their
// end (AdvertiseSimplePS3's wait), the picture on screen fades out and that was it. GT5_LOGOS=1: all of them.
//
// [pages] A page change's fade-out and fade-in run GT5_PAGE_SPEED times as fast (2): the root transition's own two
// animations get a larger time step, everything else on the page keeps its pace.
//
// Lines in the log, one per load, start and page change:
//   [load] race: 3.4 s = entry 0.3 + cars 0.9 + ... ; what was read ; beats
//   [load] start: the game's files were ready after 1.6 s, the logos ended at 1.8 s (7.9 s left out)
//   [load] page change: fade out 0.12 s, 0.31 s until the next page
//
// Found by name in every release (Europe / Asia 1.00, Asia 2.01, 2.11, 2.17): the script functions by the code that
// registers them, the classes by their type names. Check: GT5\linux\test_loadwait.cpp, run on the five executables.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <vector>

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
extern "C" int rsx_frame_rate_net_talks(void);                       // libs/video/rsx_frame_rate.h
extern "C" volatile unsigned long long g_fs_read_bytes, g_fs_read_us;    // runtime/ppu/ppu_fs.cpp
extern "C" volatile unsigned g_fs_io_count, g_fs_open_count;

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
        const double f = gt5_setting_float("GT5_FAST_LOAD", 4.0), p = gt5_setting_float("GT5_PAGE_SPEED", 2.0);
        n.fast = f < 1.0 ? 1 : f > 8.0 ? 8 : (int)f;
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
enum { ENTRY, CARS, TRACK, ONTRACK, SESSION, FIRST, READY, kPolls, CHECKIN = kPolls, COURSE, EXIT, kNatives };
const char* const kName[kNatives] = {
    "hasEntryDone", "hasLoadingCarDone", "canEnterCourse", "inCourse", "inSession", "isFinishedFirstLoad",
    "isRenderReady", "checkIn", "requestLoadingCourse", "exitCourse",
};
const char* const kStage[kPolls] = { "entry", "cars", "track", "onto the track", "session", "first pictures", "ready" };
uint32_t s_opd[kNatives];
void (*s_fn[kNatives])(ppu_context*);

struct Load {
    double t0, last;
    double stage[kPolls];
    unsigned seen;                 // stages that have ended, a bit each
    unsigned long long bytes, read_us;
    unsigned ops, opens, beats, waits;
};
Load s_load;
std::atomic<bool> s_loading{false};    // from checkIn / requestLoadingCourse to isRenderReady's first yes
std::atomic<bool> s_behind{false};     // ... by a script that sleeps between two looks: a loading screen is up
std::atomic<bool> s_in_exit{false};
int s_lines;

thread_local int t_poll = -1;          // the "ready?" function that has just said no on this thread, else -1
thread_local bool t_checkin;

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
    s_behind = false;
    s_loading = true;
}

void load_end()
{
    s_loading = false;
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
    fprintf(stderr, "%s; read %.0f MB in %u reads and writes (%.1f s of reading), %u files opened; %u beats, %u looks, pace x%d%s\n",
            line, (double)(g_fs_read_bytes - s_load.bytes) / 1048576.0, g_fs_io_count - s_load.ops,
            (double)(g_fs_read_us - s_load.read_us) / 1e6, g_fs_open_count - s_load.opens,
            cellGcm_vblank_total() - s_load.beats, s_load.waits, s_behind.load() ? fast_now() : 1,
            switches().fast > 1 && rsx_frame_rate_net_talks() ? " (online: the game's own pace)" : "");
}

void poll_said(int k, bool ready)
{
    if (!ready) {
        t_poll = k;
        return;
    }
    t_poll = -1;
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

// A guest thread is about to sleep for usec (a millisecond or more): how long it shall be.
uint64_t sleep_len(uint64_t usec)
{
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
            beat_faster(f, 150);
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
    if (K < kPolls) {
        const uint32_t out = (uint32_t)ctx->gpr[3];      // where the answer's object goes
        s_fn[K](ctx);
        drain(ctx);
        const uint32_t obj = object(out) ? rd32(out) : 0;
        if (object(obj)) poll_said(K, vm_base[obj + 0x14] != 0);   // hBool; nil = given up: not a wait
        else t_poll = -1;
        return;
    }
    t_poll = -1;
    if (K == CHECKIN) {
        load_begin();
        t_checkin = true;
        s_fn[K](ctx);
        drain(ctx);
        t_checkin = false;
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
        s_in_exit = false;
        return;
    }
    s_fn[K](ctx);
    drain(ctx);
}
void (*const kNative[kNatives])(ppu_context*) = {
    native<0>, native<1>, native<2>, native<3>, native<4>, native<5>, native<6>, native<7>, native<8>, native<9>,
};

// ---- the script functions: names in the code that registers them -----------------------------------------------
// Europe 2.11 and 2.17: lis / addi make r4 (the name) and r5 (the descriptor), then bl. The older releases load both
// from the table of contents; there are a dozen tables, each for one stretch of code: the one that the descriptors of
// the functions around the place name.
struct Site { int name; uint32_t at, opd; };

struct Finder {
    const gt5_find_segs* s = gt5_find_segments();
    std::vector<uint32_t> str[kNatives];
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
        for (int k = 0; k < kNatives; k++)
            for (uint32_t a = 0; (a = gt5_find_string(kName[k], a)) != 0; a++) str[k].push_back(a);
        tocs.resize(64);
        tocs.resize((size_t)gt5_find_tocs(tocs.data(), 64));
        slot_at.assign(65536, 0);
        slots.resize(1);
        for (uint32_t a = s->data_lo; a + 4 <= s->data_hi; a += 4) {
            const uint32_t v = rd32(a);
            for (int k = 0; k < kNatives; k++)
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
        uint32_t val[32] = {};
        uint32_t known = 0;                    // registers lis / addi made
        int32_t d4 = 0x10000, d5 = 0x10000;    // the table displacements r4 and r5 were loaded from
        for (uint32_t a = s->code_lo; a < s->code_hi; a += 4) {
            const uint32_t w = rd32(a), op = w >> 26, rd = w >> 21 & 31, ra = w >> 16 & 31;
            if (op == 15 && !ra) { val[rd] = w << 16; known |= 1u << rd; }
            else if (op == 14 && ra && known >> ra & 1u) {
                val[rd] = val[ra] + (uint32_t)low(w);
                known |= 1u << rd;
            }
            else if (op == 32 && ra == 2 && rd == 4) { d4 = low(w); known &= ~16u; }
            else if (op == 32 && ra == 2 && rd == 5) { d5 = low(w); known &= ~32u; }
            else if (op == 18 && (w & 1)) {
                if ((known & 48u) == 48u) {
                    for (int k = 0; k < kNatives; k++)
                        for (uint32_t x : str[k])
                            if (x == val[4] && opd(val[5])) sites.push_back({k, a, val[5]});
                } else if (d4 != 0x10000 && d5 != 0x10000 && slot_at[(uint16_t)d4]) {
                    const uint32_t toc = toc_of(a);
                    for (const Slot& q : slots[slot_at[(uint16_t)d4]])
                        if (q.toc == toc && opd(rd32(toc + (uint32_t)d5))) sites.push_back({q.name, a, rd32(toc + (uint32_t)d5)});
                }
                known = 0;
                d4 = d5 = 0x10000;
            }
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
    return all;
}

// ---- [logos] ---------------------------------------------------------------------------------------------------
const int kLogoStep = 10, kLogoWait = 24;                   // slots of AdvertiseSimplePS3 (the same in every release)
const uint32_t kLogoAt = 0x340, kLogoAlpha = 0x348, kLogoTime = 0x34C;
uint32_t s_logo_opd[2];
void (*s_logo_fn[2])(ppu_context*);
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
// Every animation on a page is an "actor" that the page's window steps once a frame (a virtual function that asks the
// page's context for the time since the last frame). A page change has two of its own, held by the root transition the
// context points at: out (+0x20) and in (+0x24). Around the step of one of the two the context's time step is larger;
// what they are made of (sequences, fades) is stepped inside that call and follows.
struct PageLayout {
    int release;
    int slot[2];            // the actors' step functions (0 = only one)
    uint32_t transition;    // context: the root transition
    uint32_t dt;            // context: seconds since the last frame
};
const PageLayout kPage[] = {
    { GT5_REL_EU100, {112, 0}, 0x1DC, 0x2A0 },
    { GT5_REL_AS100, {112, 0}, 0x1DC, 0x2A0 },
    { GT5_REL_AS201, {114, 115}, 0x1D0, 0x2B8 },
    { GT5_REL_211, {114, 115}, 0x1CC, 0x2B8 },
    { GT5_REL_217, {114, 115}, 0x1CC, 0x2B8 },
};
const uint32_t kContextNative = 0x14, kActorOut = 0x20, kActorIn = 0x24;
const uint32_t kState = 0x18;            // transition: 0 the old page goes, 1 it is gone, 2 the next one comes, 3 over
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

std::atomic<bool> s_page_wait{false};    // the old page is gone, the next one hasn't begun
std::atomic<double> s_page_until{0.0};
std::atomic<uint32_t> s_page_at{0}, s_page_tr{0};   // the context's word that holds the transition, and the transition

struct Change { uint32_t out; double t0, seen, gone; bool told; };
Change s_change;                         // only the thread that draws the menus

void page_out(uint32_t actor, bool finished, uint32_t at, uint32_t transition)
{
    const double t = now_s();
    if (s_change.out != actor || t - s_change.seen > 0.5) s_change = Change{actor, t, t, 0.0, false};
    s_change.seen = t;
    if (finished && s_change.gone == 0.0) {
        s_change.gone = t;
        s_page_until = t + 5.0;
        s_page_at = at;
        s_page_tr = transition;
        s_page_wait = true;
    }
}
void page_in()
{
    s_page_wait = false;
    if (s_change.told || s_change.gone == 0.0) return;
    s_change.told = true;
    static int lines;
    if (lines >= 400) return;
    lines++;
    fprintf(stderr, "[load] page change: fade out %.2f s, then %.2f s until the next page\n",
            s_change.gone - s_change.t0, now_s() - s_change.gone);
}

void actor_step(int i, ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3], context = (uint32_t)ctx->gpr[4];
    const uint32_t n = object(context) ? rd32(context + kContextNative) : 0;
    const uint32_t tr = object(n) ? rd32(n + s_page->transition) : 0;
    const bool out = object(tr) && rd32(tr + kActorOut) == self, in = object(tr) && !out && rd32(tr + kActorIn) == self;
    if (!out && !in) {
        s_step_fn[i](ctx);
        drain(ctx);
        return;
    }
    if (in) page_in();
    const float times = switches().page, dt = rdf(n + s_page->dt);
    const bool faster = times > 1.0f && dt > 0.0f && dt < 0.25f;
    if (faster) wrf(n + s_page->dt, dt * times);
    s_step_fn[i](ctx);
    drain(ctx);
    if (faster) wrf(n + s_page->dt, dt);
    if (out) page_out(self, (ctx->gpr[3] & 0xFF) != 0, n + s_page->transition, tr);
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
        if (p.release == gt5_find_release()) s_page = &p;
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
struct Known { int release; At natives[kNatives], logos[2], steps[8]; };
const Known kKnown[] = {
    { GT5_REL_EU100,
      { {0x17FA1E8, 0x69C30}, {0x17FAB00, 0x83798}, {0x17FAAF0, 0x835C0}, {0x17FAAE8, 0x834D4},
        {0x17FAA68, 0x821E8}, {0x17FAAE0, 0x833E8}, {0x17FABC0, 0x849A4}, {0x17FA1F0, 0x69D18},
        {0x17FAB58, 0x83E18}, {0x17FAB38, 0x83C08} },
      { {0x182DC08, 0x8E7928}, {0x182DBF8, 0x8E76C8} },
      { {0x181E1E0, 0x5EB310}, {0x1820158, 0x63886C}, {0x18237D8, 0x6BB610}, {0x1820B20, 0x650F44},
        {0x18220A8, 0x688BC0} } },
    { GT5_REL_AS100,
      { {0x17FA1E8, 0x69C34}, {0x17FAB00, 0x8379C}, {0x17FAAF0, 0x835C4}, {0x17FAAE8, 0x834D8},
        {0x17FAA68, 0x821EC}, {0x17FAAE0, 0x833EC}, {0x17FABC0, 0x849A8}, {0x17FA1F0, 0x69D1C},
        {0x17FAB58, 0x83E1C}, {0x17FAB38, 0x83C0C} },
      { {0x182DC08, 0x8E7928}, {0x182DBF8, 0x8E76C8} },
      { {0x181E1E0, 0x5EB314}, {0x1820158, 0x638870}, {0x18237D8, 0x6BB614}, {0x1820B20, 0x650F48},
        {0x18220A8, 0x688BC4} } },
    { GT5_REL_AS201,
      { {0x198DE68, 0x72A3C}, {0x198E8E0, 0x90978}, {0x198E8C8, 0x90644}, {0x198E8D0, 0x907A0},
        {0x198E828, 0x8EE28}, {0x198E8B0, 0x90324}, {0x198E9B8, 0x91E40}, {0x198DE70, 0x72B24},
        {0x198E938, 0x91060}, {0x198E918, 0x90DE8} },
      { {0x19C6788, 0xA56E4C}, {0x19C6778, 0xA56BEC} },
      { {0x19B3C98, 0x683444}, {0x19B5DB8, 0x6D4E0C}, {0x19B7EF0, 0x7292C4}, {0x19B95C8, 0x75C1C4},
        {0x19B66E0, 0x6ECEC4}, {0x19B7BE0, 0x725F24} } },
    { GT5_REL_211,
      { {0x17205E8, 0x6A2D4}, {0x17210A8, 0x84670}, {0x1721088, 0x8423C}, {0x1721098, 0x844E0},
        {0x1720FE8, 0x82CCC}, {0x1721070, 0x83F90}, {0x1721178, 0x85820}, {0x17205F0, 0x6A3A0},
        {0x17210F8, 0x84C04}, {0x1721380, 0x8AA24} },
      { {0x175AA10, 0x87474C}, {0x175AA00, 0x874534} },
      { {0x1747D18, 0x540338}, {0x1749E60, 0x58C1A4}, {0x174BF80, 0x5D7EBC}, {0x174D670, 0x606600},
        {0x174A790, 0x5A178C}, {0x174BC88, 0x5D523C} } },
    { GT5_REL_217,
      { {0x17205E8, 0x6A2CC}, {0x17210A8, 0x84668}, {0x1721088, 0x84234}, {0x1721098, 0x844D8},
        {0x1720FE8, 0x82CC4}, {0x1721070, 0x83F88}, {0x1721178, 0x85818}, {0x17205F0, 0x6A398},
        {0x17210F8, 0x84BFC}, {0x1721380, 0x8AA1C} },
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
    for (int i = 0; i < kNatives; i++) s_opd[i] = k->natives[i].opd;
    for (int i = 0; i < 2; i++) s_logo_opd[i] = k->logos[i].opd;
    s_steps = 0;
    for (const At& a : k->steps)
        if (a.opd) s_step_opd[s_steps++] = a.opd;
    s_page = nullptr;
    for (const PageLayout& p : kPage)
        if (p.release == k->release) s_page = &p;
    return s_page != nullptr;
}

void loaded()
{
    const bool k = take_known();
    const bool a = (k || find_natives()) && lifted(s_opd, s_fn, kNatives);
    if (a) {
        for (int k = 0; k < kNatives; k++) wrap(s_opd[k], kNative[k]);
        g_sys_usleep_len = sleep_len;
    }
    const bool b = (k || find_logos()) && lifted(s_logo_opd, s_logo_fn, 2);
    if (b) {
        wrap(s_logo_opd[0], logo_step);
        wrap(s_logo_opd[1], logo_wait);
    }
    const bool c = (k || find_pages() > 0) && lifted(s_step_opd, s_step_fn, s_steps);
    if (c) {
        void (*w[kMaxSteps])(ppu_context*);
        fill(w, Make<kMaxSteps>::type());
        for (int i = 0; i < s_steps; i++) wrap(s_step_opd[i], w[i]);
    }
    fprintf(stderr, "[load] race loads x%d%s, logos %s%s, page fades x%.1f%s\n", switches().fast,
            a ? "" : " (not found in this game version: its own pace)", switches().logos ? "in full" : "until the game is ready",
            b ? "" : " (not found: in full)", (double)switches().page, c ? "" : " (not found: their own pace)");
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace

// One vblank pass of the Organizer (gt5_ticks.cpp); held = menus or a transition: no race is stepped in it.
extern "C" void gt5_loadwait_pass(int held)
{
    if (s_page_wait.load(std::memory_order_relaxed)) {
        // A page may come without a fade of its own, or with one of another kind: then only the transition's state says so.
        const uint32_t at = s_page_at.load(std::memory_order_relaxed), tr = s_page_tr.load(std::memory_order_relaxed);
        const bool here = rd32(at) != tr || rd32(tr + kState) >= 2;
        if (!held || here || now_s() > s_page_until.load(std::memory_order_relaxed)) s_page_wait = false;
        else {
            const int f = fast_now();
            if (f > 1) beat_faster(f, 60);
            return;
        }
    }
    // A race runs and no load waits: never faster than the display.
    if (!held && !s_loading.load(std::memory_order_relaxed) && !s_in_exit.load(std::memory_order_relaxed) &&
        cellGcm_fast_beat_on())
        cellGcm_fast_beat(0, 0);
}

// For the check in GT5\linux\test_loadwait.cpp.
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
