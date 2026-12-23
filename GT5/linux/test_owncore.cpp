// src/gt5_owncore.cpp: which core is given to the drawing thread, the on/off comparison against made-up frame rates,
// and on a machine with four fast cores with two logical processors each, the threads' real processors. Run by
// check_build.sh; builds on Windows too.
#include "../src/gt5_owncore.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <atomic>
#include <thread>
#ifdef _WIN32
#include <windows.h>
static unsigned long my_tid() { return GetCurrentThreadId(); }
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
static void set_env(const char* k, const char* v) { _putenv_s(k, v); }
#else
#include <sched.h>
#include <sys/syscall.h>
#include <unistd.h>
static unsigned long my_tid() { return (unsigned long)syscall(SYS_gettid); }
static uint64_t mask_of(unsigned long tid)
{
    cpu_set_t s;
    CPU_ZERO(&s);
    sched_getaffinity((pid_t)tid, sizeof s, &s);
    uint64_t m = 0;
    for (int i = 0; i < 64; i++) if (CPU_ISSET(i, &s)) m |= 1ull << i;
    return m;
}
static void set_env(const char* k, const char* v) { setenv(k, v, 1); }
#endif

extern "C" { volatile unsigned long g_gcm_drain_tid; }
static uint32_t s_flips;
extern "C" uint32_t cellGcm_flip_present_count(void) { return s_flips; }

static int s_bad;
#define CHECK(c) do { if (!(c)) { printf("  line %d: %s\n", __LINE__, #c); s_bad++; } } while (0)

static unsigned s_rnd = 1;
static double noise() { double s = 0; for (int i = 0; i < 12; i++) { s_rnd = s_rnd * 1664525u + 1013904223u; s += (s_rnd >> 8) / 16777216.0; } return s - 6.0; }

// A run of n periods; returns the pairs it took, 0 = not decided. effect: what "on" does to the frame rate.
static int run(double base, double effect, double wobble, int preset, int n, int* on, double* mean)
{
    gt5_owncore_measure m;
    gt5_owncore_begin(&m, preset);
    double error;
    for (int i = 0; i < n; i++) {
        double fps = base * (1.0 + 0.12 * sin(i * 0.35)) * (m.on ? 1.0 + effect : 1.0) * (1.0 + wobble * noise());
        if (fps > 60.0) fps = 60.0;
        gt5_owncore_step(&m, fps, 80.0);
        if (m.done) break;
    }
    *on = m.on;
    gt5_owncore_result(&m, mean, &error);
    return m.done ? m.pairs : 0;
}

int main()
{
    int fast = 0;
    gt5_owncore_cpu c[64];
    // Steam Deck: four alike cores, 0+1, 2+3, 4+5, 6+7
    for (int i = 0; i < 8; i++) c[i] = {i, i & ~1, 0, 0, 4096};
    CHECK(gt5_owncore_pick(c, 8, &fast) == 0xC0 && fast == 4);
    // Linux on a desktop often numbers the second halves behind the first: 0+6, 1+7, ...; core 2 is the preferred one
    for (int i = 0; i < 12; i++) c[i] = {i, i % 6, 0, i % 6 == 2 ? 200 : 150, 32768};
    CHECK(gt5_owncore_pick(c, 12, &fast) == ((1ull << 2) | (1ull << 8)) && fast == 6);
    // Eight fast cores with two halves, sixteen slow ones
    for (int i = 0; i < 32; i++) c[i] = {i, i < 16 ? i / 2 : i, i < 16 ? 1 : 0, i == 8 || i == 9 ? 5 : 1, 36864};
    CHECK(gt5_owncore_pick(c, 32, &fast) == 0x300 && fast == 8);
    // Two groups of cores, one with the big cache: there, though the other clocks higher
    for (int i = 0; i < 32; i++) c[i] = {i, i / 2, 0, i < 16 ? 1 : 9, i < 16 ? 98304u : 32768u};
    CHECK(gt5_owncore_pick(c, 32, &fast) == 0xC000);
    // Six cores with one half each; three with two; none
    for (int i = 0; i < 6; i++) c[i] = {i, i, 0, 0, 9216};
    CHECK(gt5_owncore_pick(c, 6, &fast) == 0 && fast == 0);
    for (int i = 0; i < 6; i++) c[i] = {i, i / 2, 0, 0, 9216};
    CHECK(gt5_owncore_pick(c, 6, &fast) == 0 && fast == 3);
    CHECK(gt5_owncore_pick(c, 0, &fast) == 0);

    // The comparison: a clear gain and a clear loss are found whatever it starts with, and a track's ups and downs aren't
    // taken for one.
    int wrong = 0, late = 0, claimed = 0, took = 0;
    for (int seed = 1; seed <= 200; seed++)
        for (int preset = 0; preset < 2; preset++) {
            int on;
            double mean;
            s_rnd = seed * 7919u;
            int p = run(45.0, 0.08, 0.04, preset, 80, &on, &mean);
            wrong += p && !on; late += !p; took += p;
            p = run(45.0, -0.08, 0.04, preset, 80, &on, &mean);
            wrong += p && on; late += !p;
            p = run(45.0, 0.0, 0.04, preset, 200, &on, &mean);
            claimed += p && p < 36;
            CHECK(p > 0);
        }
    printf("  +-8 %%: %d of 800 wrong, %d undecided after 80 periods, %.1f pairs on average; no difference: %d of 400 taken for one\n",
           wrong, late, took / 400.0, claimed);
    CHECK(wrong <= 2 && late <= 16 && claimed <= 80);
    for (int preset = 0; preset < 2; preset++)
        for (int gain = 0; gain < 2; gain++) {   // near full speed: 56.7 one way, 58.8 the other
            gt5_owncore_measure m;
            gt5_owncore_begin(&m, preset);
            s_rnd = 77u;
            int i = 0;
            for (; i < 60 && !m.done; i++) gt5_owncore_step(&m, (m.on == gain ? 58.8 : 56.7) * (1.0 + 0.004 * noise()), 80.0);
            // where it is at full speed as it starts, there is nothing to measure
            if (preset == gain) CHECK(!m.done && m.on == preset && m.pairs == 0);
            else { CHECK(m.done && m.on == gain); printf("  56.7 or 58.8: decided after %d periods\n", i); }
        }
    {   // At full speed and in menus nothing is switched; loading screens don't count
        gt5_owncore_measure m;
        for (int preset = 0; preset < 2; preset++) {
            gt5_owncore_begin(&m, preset);
            for (int i = 0; i < 40; i++) CHECK(gt5_owncore_step(&m, 59.9, 70.0) == preset);
            for (int i = 0; i < 40; i++) CHECK(gt5_owncore_step(&m, 4.0, 5.0) == preset);
            CHECK(m.pairs == 0 && !m.done);
        }
    }

    // For real
    std::atomic<bool> stop{false};
    std::atomic<unsigned long> tid[3] = {};
    std::thread t[3];
    for (int i = 0; i < 3; i++) t[i] = std::thread([&, i] { tid[i] = my_tid(); while (!stop) std::this_thread::yield(); });
    for (int i = 0; i < 3; i++) while (!tid[i]) std::this_thread::yield();
    const uint64_t all = mask_of(tid[2]);
    g_gcm_drain_tid = tid[0];
    set_env("GT5_OWN_CORE", "1");
    const gt5_owncore_thread list[3] = {{tid[0], "rsx walker", 90.0, false}, {tid[1], "spu jobs", 90.0, false}, {tid[2], "other", 90.0, false}};
    gt5_owncore_period(list, 3, 90.0, 5.0);
    s_flips += 200;
    gt5_owncore_period(list, 3, 90.0, 5.0);
    const uint64_t off = all & ~mask_of(tid[1]);
    printf("  processors %llx; the SPU thread keeps off %llx, the driver's thread off %llx, the drawing thread has %llx\n",
           (unsigned long long)all, (unsigned long long)off, (unsigned long long)(all & ~mask_of(tid[2])), (unsigned long long)mask_of(tid[0]));
    CHECK(mask_of(tid[2]) == all);
#ifdef _WIN32
    CHECK(mask_of(tid[0]) == (off ? off : all));
#else
    CHECK(mask_of(tid[0]) == all);   // moved there, not tied
#endif
    stop = true;
    for (std::thread& x : t) x.join();
    printf("test_owncore: %s\n", s_bad ? "FAILED" : "ok");
    return s_bad != 0;
}
