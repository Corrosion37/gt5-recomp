// The car program's wait for room in its output ring (src/gt5_ringwait.cpp) without the game: a few SPUs with a ring each,
// one drawing thread that gets through what they make, in order, more slowly than they make it. After every wait there is
// room, no wake is lost, and an interrupt or a stop ends a wait. Run by check_build.sh; builds on Windows too.
//
// As in the game (rsx_vertex_queue.c, RSX_FEW_WAKES), a label nobody sleeps for is held back until 24 have come together, there
// is nothing left to draw, or an SPU goes to sleep.
//
//   test_ringwait [seconds] [SPUs]     GT5_RING_WAIT=0: how it was before (the program's own loop)
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <random>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif
#include "spu_context.h"

extern "C" {
uint8_t* vm_base;
void (*g_rsx_release_hook)(uint32_t ea, uint32_t value);
void (*g_spu_ring_wait)(spu_context* ctx, uint32_t label, uint32_t put, uint32_t size, uint32_t base, uint32_t end);
int (*g_rsx_release_wanted)(uint32_t ea, uint32_t value);
int ps3_ab_on(const char*) { return -1; }
void rsx_vq_nudge(void);
}

using Clock = std::chrono::steady_clock;
static double us(Clock::duration d) { return std::chrono::duration<double, std::micro>(d).count(); }
static double cpu_s()
{
#ifdef _WIN32
    FILETIME c, e, k, u;
    GetThreadTimes(GetCurrentThread(), &c, &e, &k, &u);
    return ((double)(((uint64_t)k.dwHighDateTime << 32) | k.dwLowDateTime) + (double)(((uint64_t)u.dwHighDateTime << 32) | u.dwLowDateTime)) * 1e-7;
#else
    timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
#endif
}

static const uint32_t kRing = 0x40000;
static uint32_t label_of(int i) { return 0x1000u + 0x80u * (uint32_t)i; }
static uint32_t base_of(int i) { return 0x100000u + 0x80000u * (uint32_t)i; }
static uint32_t rd(uint32_t a) { return __builtin_bswap32(__atomic_load_n((uint32_t*)(vm_base + a), __ATOMIC_ACQUIRE)); }
static void wr(uint32_t a, uint32_t v) { __atomic_store_n((uint32_t*)(vm_base + a), __builtin_bswap32(v), __ATOMIC_RELEASE); }

struct Piece { int spu; uint32_t at, end, stamp; };
static std::mutex s_m;
static std::deque<Piece> s_q;
static std::atomic<bool> s_done{false};
static std::atomic<int> s_bad{0}, s_waits{0}, s_slow{0};
static std::atomic<int64_t> s_freed[16];      // when the label last moved
static std::atomic<double> s_cpu{0.0};

// labels held back; whoever lets them go writes them in their order
static std::mutex s_hm;
static std::vector<std::pair<uint32_t, uint32_t>> s_held;
static std::atomic<unsigned> s_nudges{0};
static void let_go()
{
    std::lock_guard<std::mutex> g(s_hm);
    for (auto& h : s_held) { wr(h.first, h.second); g_rsx_release_hook(h.first, h.second); }
    s_held.clear();
}
void rsx_vq_nudge(void) { s_nudges++; let_go(); }

static bool room(uint32_t get, uint32_t put, uint32_t need, uint32_t wrapped) { return (get <= put || get > need) && (!wrapped || get > wrapped); }

static void spu(int i, bool on)
{
    std::mt19937 rng(100u + (unsigned)i);
    spu_context* const ctx = (spu_context*)calloc(1, sizeof(spu_context));
    const uint32_t base = base_of(i), end = base + kRing, lab = label_of(i);
    uint32_t put = base, stamp = 1;
    while (!s_done) {
        const uint32_t size = (1u + rng() % 120u) * 128u;
        const uint32_t need = put + size, wrapped = need > end ? base + size : 0;
        if (!room(rd(lab), put, need, wrapped)) {
            s_waits++;
            if (on) {
                g_spu_ring_wait(ctx, lab, put, size, base, end);
                const double late = (double)(Clock::now().time_since_epoch().count() - s_freed[i].load()) * 1e6 * Clock::period::num / Clock::period::den;
                if (!room(rd(lab), put, need, wrapped)) s_bad++;
                if (late > 900.0) s_slow++;
            }
            while (!room(rd(lab), put, need, wrapped)) for (int k = 0; k < 2400; k++) (void)Clock::now();
        }
        const uint32_t at = wrapped ? base : put;
        memset(vm_base + at, (int)(stamp & 0xFF), size);
        put = at + size;
        { std::lock_guard<std::mutex> g(s_m); s_q.push_back({i, at, put, stamp++}); }
    }
    double c = s_cpu.load();
    while (!s_cpu.compare_exchange_weak(c, c + cpu_s())) {}
    free(ctx);
}

int main(int argc, char** argv)
{
    const double secs = argc > 1 ? atof(argv[1]) : 1.5;
    const int n = argc > 2 ? atoi(argv[2]) : 5;
    const char* const e = getenv("GT5_RING_WAIT");
    const bool on = !(e && *e == '0');
    vm_base = (uint8_t*)calloc(1, 0xA00000);
    for (int i = 0; i < n; i++) wr(label_of(i), base_of(i));
    std::vector<std::thread> t;
    for (int i = 0; i < n; i++) t.emplace_back(spu, i, on);

    // the drawing thread: a piece costs a few us, now and then it stands still for 3 ms
    const Clock::time_point t0 = Clock::now();
    unsigned pieces = 0, torn = 0, at_once = 0;
    std::mt19937 rng(7);
    while (us(Clock::now() - t0) < secs * 1e6) {
        Piece p;
        { std::lock_guard<std::mutex> g(s_m); if (s_q.empty()) { p.spu = -1; } else { p = s_q.front(); s_q.pop_front(); } }
        if (p.spu < 0) { let_go(); std::this_thread::yield(); continue; }
        const Clock::time_point w = Clock::now();
        const double work = rng() % 400 == 0 ? 3000.0 : 2.0 + rng() % 12;
        while (us(Clock::now() - w) < work) {}
        for (uint32_t a = p.at; a < p.end; a += 128) if (vm_base[a] != (p.stamp & 0xFF)) { torn++; break; }   // written over before it was drawn
        s_freed[p.spu] = Clock::now().time_since_epoch().count();
        size_t held;
        { std::lock_guard<std::mutex> g(s_hm); s_held.push_back({label_of(p.spu), p.end}); held = s_held.size(); }
        if (held >= 24 || g_rsx_release_wanted(label_of(p.spu), p.end)) { let_go(); at_once++; }
        pieces++;
    }
    let_go();
    s_done = true;
    for (int i = 0; i < n; i++) { wr(label_of(i), ~0u); g_rsx_release_hook(label_of(i), ~0u); }      // room for anything: the SPUs leave
    for (std::thread& x : t) x.join();

    // a full ring that never frees: an interrupt, then a stop, ends the wait
    int stuck = 0;
    if (on) for (int k = 0; k < 2; k++) {
        spu_context* const ctx = (spu_context*)calloc(1, sizeof(spu_context));
        ctx->int_enable = 1; ctx->event_mask = 0x400;
        wr(label_of(0), base_of(0) + 0x200);
        const Clock::time_point a = Clock::now();
        std::thread kick([&] { std::this_thread::sleep_for(std::chrono::milliseconds(20)); if (k) ctx->stop_request = 1; else __atomic_store_n(&ctx->event_status, 0x400u, __ATOMIC_SEQ_CST); });
        g_spu_ring_wait(ctx, label_of(0), base_of(0) + 0x100, 0x1000, base_of(0), base_of(0) + kRing);
        const double took = us(Clock::now() - a);
        kick.join();
        if (took < 15000.0 || took > 500000.0) stuck++;
        free(ctx);
    }
    const int waits = s_waits, slow = s_slow;
    const bool bad = s_bad || torn || stuck || waits < 20 || slow * 4 > waits;
    printf("test_ringwait: %s; %u pieces, %d waits, %d of them noticed the room later than 0.9 ms, %d ended without room, %u pieces written over, %u labels at once, %u nudges; "
           "the %d SPUs used %.2f s of processor time in %.1f s\n", bad ? "FAILED" : "ok", pieces, waits, slow, s_bad.load(), torn, at_once, s_nudges.load(), n, s_cpu.load(), secs);
    return bad;
}
