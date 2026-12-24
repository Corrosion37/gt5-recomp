// src/gt5_squeeze.cpp: when is the game squeezed onto a few processors (numbers of players' logs), how long are the job
// threads spread out, where to; on Windows also real threads' processors. Run by check_build.sh; builds on Windows too.
#include "../src/gt5_squeeze.h"

#include <stdio.h>
#include <stdlib.h>
#include <atomic>
#include <chrono>
#include <thread>

extern "C" { volatile unsigned long g_gcm_drain_tid; }
static uint32_t s_flips;
extern "C" uint32_t cellGcm_flip_present_count(void) { return s_flips; }

static int s_bad;
#define CHECK(c) do { if (!(c)) { printf("  line %d: %s\n", __LINE__, #c); s_bad++; } } while (0)

static int rule(int n, int full, double full_busy, int half, double half_busy, double idle_busy, double game, double top, double fps)
{
    double b[64];
    for (int i = 0; i < n; i++) b[i] = i < full ? full_busy : i < full + half ? half_busy : idle_busy;
    return gt5_squeeze_rule(b, n, game, top, fps);
}

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm")
extern int (*gt5_squeeze_test_look)(double* busy, int* parked);
extern double (*gt5_squeeze_test_used)(unsigned long tid, double real);
static double s_real[2];                                     // what the busy and the sleeping threads really used, on average
static int s_nreal[2];
static double used(unsigned long tid, double real)           // a busy PC must not decide this test
{
    const int i = tid == g_gcm_drain_tid;
    s_real[i] += (real - s_real[i]) / ++s_nreal[i];
    return tid == g_gcm_drain_tid ? 10.0 : 65.0;
}
static double s_look[64];
static int s_parked;
static int look(double* busy, int* parked) { for (int i = 0; i < 64; i++) busy[i] = s_look[i]; *parked = s_parked; return 64; }
static uint64_t mask_of(unsigned long tid)
{
    HANDLE h = OpenThread(THREAD_SET_INFORMATION | THREAD_QUERY_INFORMATION, FALSE, tid);
    DWORD_PTR p = 0, s = 0;
    GetProcessAffinityMask(GetCurrentProcess(), &p, &s);
    const DWORD_PTR m = SetThreadAffinityMask(h, p);
    SetThreadAffinityMask(h, m);
    CloseHandle(h);
    return m;
}
#endif

int main()
{
    // The player's PC: 12 processors, 2 of them the drawing thread's own; all other threads together 200 %.
    CHECK(rule(10, 2, 99, 0, 0, 1, 200, 54, 8.4) == 2);
    CHECK(rule(12, 2, 98, 2, 12, 2, 210, 41, 17) == 2);      // in the periods without a core of its own
    CHECK(rule(10, 4, 98, 0, 0, 2, 391, 58, 25.4) == 4);     // the start of a race there
    CHECK(rule(16, 4, 97, 1, 30, 3, 390, 60, 22) == 4);
    CHECK(rule(6, 4, 97, 0, 0, 3, 385, 60, 30) == 4);
    // Not these: full speed; menus; a load; one thread at its limit; the card is the limit; a full PC; another program's work
    CHECK(rule(10, 2, 99, 0, 0, 1, 200, 54, 59.9) == 0);
    CHECK(rule(12, 0, 0, 0, 0, 5, 40, 20, 30) == 0);
    CHECK(rule(12, 1, 95, 1, 40, 4, 130, 96, 30) == 0);
    CHECK(rule(12, 0, 0, 12, 45, 0, 540, 60, 35) == 0);
    CHECK(rule(6, 6, 92, 0, 0, 0, 465, 61, 27) == 0);
    CHECK(rule(8, 4, 95, 4, 40, 0, 500, 60, 30) == 0);
    CHECK(rule(6, 0, 0, 6, 70, 0, 400, 52, 42) == 0);        // a six-core PC of the same player: other reasons
    CHECK(rule(12, 4, 100, 0, 0, 2, 60, 30, 40) == 0);
    CHECK(rule(10, 2, 99, 0, 0, 1, 200, 54, 0.0) == 0);
    CHECK(rule(32, 1, 99, 0, 0, 8, 250, 60, 45) == 0);       // another program fills one, the game runs on the others
    CHECK(rule(32, 2, 99, 0, 0, 8, 320, 60, 45) == 0);
    CHECK(rule(12, 1, 99, 0, 0, 2, 90, 40, 45) == 0);        // little to do beside a slow graphics card

    // What Windows says: the first 12 s of a race on that PC, the awake ones not quite full
    CHECK(gt5_squeeze_asleep(6, 10, 360, 55, 27.6) == 4 && gt5_squeeze_asleep(8, 10, 150, 55, 25) == 2 && gt5_squeeze_asleep(10, 10, 130, 40, 25) == 1);
    CHECK(gt5_squeeze_asleep(4, 12, 460, 60, 45) == 8 && gt5_squeeze_asleep(2, 6, 230, 60, 45) == 4);
    // Not these: full speed; none or few asleep; little to do for those awake; one thread at its limit; a load without pictures
    CHECK(!gt5_squeeze_asleep(6, 10, 360, 55, 59) && !gt5_squeeze_asleep(0, 10, 360, 55, 27) && !gt5_squeeze_asleep(3, 12, 500, 55, 27));
    CHECK(!gt5_squeeze_asleep(6, 10, 100, 55, 27) && !gt5_squeeze_asleep(16, 32, 300, 60, 40) && !gt5_squeeze_asleep(1, 4, 200, 60, 40));
    CHECK(!gt5_squeeze_asleep(6, 10, 360, 95, 27) && !gt5_squeeze_asleep(6, 10, 360, 55, 0));
    CHECK(gt5_squeeze_helped(27.6, 47.5) && gt5_squeeze_helped(47.5, 59.9) && !gt5_squeeze_helped(29.0, 29.8) && !gt5_squeeze_helped(40, 38));

    gt5_squeeze_state s = {0, 0, 0, 0, 0};
    int on = 0, first = 0, second = 0, i = 0;
    CHECK(!gt5_squeeze_step(&s, 0) && !gt5_squeeze_step(&s, 1) && !gt5_squeeze_step(&s, 0) && !gt5_squeeze_step(&s, 1));   // one second alone is none
    gt5_squeeze_step(&s, 0);
    for (; i < 2000; i++) {
        const int now = gt5_squeeze_step(&s, !on);           // squeezed again as soon as the threads are free
        if (now && s.times == 1) first++;
        if (now && s.times == 2) second++;
        on = now;
    }
    CHECK(first == 30 && second == 300 && s.times == 3 && s.on);
    gt5_squeeze_state u = {0, 0, 0, 0, 0};                   // squeezed all the time: the same, two seconds between
    int held[4] = {0};
    for (i = 0; i < 1000; i++) held[gt5_squeeze_step(&u, 1) ? u.times : 0]++;
    CHECK(held[1] == 30 && held[2] == 300 && held[0] == 5 && u.on && u.left < 0);
    int again = 0;                                           // for good, and squeezed all the same: picked anew every 3 s
    for (i = 0; i < 30; i++) { gt5_squeeze_step(&s, 1); again += s.again; }
    CHECK(again == 10 && s.times == 3);
    for (i = 0; i < 30; i++) { gt5_squeeze_step(&s, i % 3 != 0); CHECK(!s.again && s.on); }

    // Six cores with two halves, the first awake, the last taken (busy = 100): one thread for each core, then the halves
    gt5_owncore_cpu c[12];
    double busy[12];
    for (i = 0; i < 12; i++) { c[i] = {i, i / 2, 0, 0, 96000}; busy[i] = i < 2 || i >= 10 ? 100.0 : 1.0; }
    uint64_t seen = 0;
    int count[6] = {0};
    for (int k = 0; k < 8; k++) {
        const uint64_t m = gt5_squeeze_place(c, busy, 12, k);
        CHECK(m == (3ull << 2) || m == (3ull << 4) || m == (3ull << 6) || m == (3ull << 8));
        if (k == 3) CHECK((seen | m) == 0x3FC);              // the first four on four cores
        seen |= m;
        for (int j = 0; j < 6; j++) count[j] += m == 3ull << 2 * j;
    }
    for (int j = 1; j < 5; j++) CHECK(count[j] == 2);
    CHECK(gt5_squeeze_place(c, busy, 12, 8) == 0);
    for (i = 0; i < 12; i++) c[i] = {i, i % 6, 0, 0, 96000};  // second halves behind the first: 0+6, 1+7, ...
    for (i = 0; i < 12; i++) busy[i] = i % 6 == 0 ? 100.0 : 1.0;
    CHECK(gt5_squeeze_place(c, busy, 12, 0) == ((1ull << 1) | (1ull << 7)) && gt5_squeeze_place(c, busy, 12, 9) && !gt5_squeeze_place(c, busy, 12, 10));

    // 2 fast cores with two halves (one of them busy), 4 slow ones: the fast one first
    for (i = 0; i < 8; i++) { c[i] = {i, i < 4 ? i / 2 : i - 2, i < 4, 0, 96000}; busy[i] = i == 1 ? 99.0 : 1.0; }
    CHECK(gt5_squeeze_place(c, busy, 8, 0) == 0xC && gt5_squeeze_place(c, busy, 8, 1) == 0xC);
    CHECK(gt5_squeeze_place(c, busy, 8, 2) == 0x10 && gt5_squeeze_place(c, busy, 8, 5) == 0x80 && !gt5_squeeze_place(c, busy, 8, 6));

#ifdef _WIN32
    timeBeginPeriod(1);
    std::atomic<bool> stop{false};
    std::atomic<unsigned long> tid[4] = {};
    std::thread t[4];
    for (i = 0; i < 4; i++) t[i] = std::thread([&, i] { tid[i] = GetCurrentThreadId();
        while (!stop) {                                      // the drawing thread sleeps, the others use about two thirds of a core
            const auto t0 = std::chrono::steady_clock::now();
            while (i && std::chrono::steady_clock::now() - t0 < std::chrono::microseconds(4500)) {}
            Sleep(2);
        }
    });
    for (i = 0; i < 4; i++) while (!tid[i]) std::this_thread::yield();
    g_gcm_drain_tid = tid[0];
    DWORD_PTR all = 0, sys = 0;
    GetProcessAffinityMask(GetCurrentProcess(), &all, &sys);
    int full = 0;
    for (i = 0; i < 64; i++) s_look[i] = (all >> i & 1) && full < 2 ? full++, 99.0 : 1.0;
    gt5_squeeze_test_look = look;
    s_parked = 8;
    gt5_squeeze_test_used = used;
    gt5_owncore_thread list[4] = {{tid[0], "rsx walker", 10.0, false}, {tid[1], "spu jobs", 60.0, false}, {tid[2], "spu jobs", 65.0, true}, {tid[3], "ppu other", 60.0, false}};
    gt5_squeeze_threads(list, 4);
    auto pass = [&](int fps, int ms) { Sleep(ms); s_flips += fps * ms / 1000; gt5_squeeze_second(); };
    pass(20, 200);                                         // sets the clocks
    pass(20, 200);
    CHECK(!gt5_squeeze_active());
    pass(20, 200);
    CHECK(gt5_squeeze_active() && gt5_squeeze_holds(tid[1]) && !gt5_squeeze_holds(tid[2]) && mask_of(tid[2]) == all);   // the sound's stays
    list[2].sound = false;                                   // and now another job thread: still squeezed, so picked anew
    gt5_squeeze_threads(list, 4);
    pass(20, 200); pass(20, 200);
    CHECK(!gt5_squeeze_holds(tid[2]));
    pass(20, 200);
    const uint64_t a = mask_of(tid[1]), b = mask_of(tid[2]);
    printf("  processors %llx; the job threads have %llx and %llx, the drawing thread %llx, a game thread %llx\n", (unsigned long long)all,
           (unsigned long long)a, (unsigned long long)b, (unsigned long long)mask_of(tid[0]), (unsigned long long)mask_of(tid[3]));
    CHECK(gt5_squeeze_active() && gt5_squeeze_holds(tid[1]) && gt5_squeeze_holds(tid[2]) && !gt5_squeeze_holds(tid[3]));
    CHECK(a != all && b != all && !(a & b) && mask_of(tid[0]) == all && mask_of(tid[3]) == all);
    CHECK(gt5_squeeze_uses(a) && gt5_squeeze_uses(b) && !gt5_squeeze_uses(all & ~(a | b)));      // the core trial keeps away from these
    for (i = 0; i < 26; i++) pass(60, 50);
    CHECK(gt5_squeeze_active());
    pass(60, 50);
    CHECK(!gt5_squeeze_active() && mask_of(tid[1]) == all && mask_of(tid[2]) == all && !gt5_squeeze_uses(all));
    // The second reason: none is full, but all except two are asleep. It helps, so it stays, 5 minutes as it is the second time.
    int np = 0, two = 0;
    for (i = 0; i < 64; i++) { np += (int)(all >> i & 1); s_look[i] = (all >> i & 1) && two < 2 ? two++, 40.0 : 1.0; }
    s_parked = np - 2;
    pass(20, 200);
    CHECK(!gt5_squeeze_active());
    pass(20, 200);
    CHECK(gt5_squeeze_active() && gt5_squeeze_holds(tid[1]) && mask_of(tid[1]) != all && mask_of(tid[3]) == all);
    s_parked = 0;
    for (i = 0; i < 4; i++) pass(60, 50);
    for (i = 0; i < 295; i++) pass(100, 20);
    CHECK(gt5_squeeze_active());
    pass(60, 50);
    CHECK(!gt5_squeeze_active() && mask_of(tid[1]) == all);
    // The third time it doesn't help: let go after 3 s, and it rests for a minute.
    s_parked = np - 2;
    pass(20, 200); pass(20, 200);
    CHECK(gt5_squeeze_holds(tid[1]) && mask_of(tid[1]) != all);
    pass(20, 200); pass(20, 200);
    CHECK(gt5_squeeze_holds(tid[1]));
    pass(20, 200);
    CHECK(!gt5_squeeze_holds(tid[1]) && mask_of(tid[1]) == all);
    for (i = 0; i < 10; i++) pass(20, 100);
    CHECK(!gt5_squeeze_holds(tid[1]) && mask_of(tid[1]) == all);
    for (i = 0; i < 52; i++) pass(20, 50);
    CHECK(gt5_squeeze_holds(tid[1]));
    printf("  really used: %.0f %% of a core by a busy thread, %.0f %% by the sleeping one\n", s_real[0], s_real[1]);
    CHECK(s_real[0] > 20.0 && s_real[0] < 110.0 && s_real[1] < 15.0);
    stop = true;
    for (std::thread& x : t) x.join();
#endif
    printf("test_squeeze: %s\n", s_bad ? "FAILED" : "ok");
    return s_bad != 0;
}
