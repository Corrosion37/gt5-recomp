// The game's wait for its SPU job list (src/gt5_listwait.cpp) without the game: one thread asks "finished?" and sleeps
// 100 us until it is, as the game's main thread does, seven threads work through the list and write how far they are, as
// the SPUs do (under the line's lock, then spu_coh_notify_write), and leave the list's workload some time after that. The real sys_timer.c and spu_coherency.c. Checked: the
// wait never ends before the list is finished, no wake is lost, and how long the thread was still asleep afterwards.
//   test_listwait [frames] [work in us]     GT5_LIST_WAIT=0: how it was before
// Built and run by check_build.sh; on Windows with clang-cl, synchronization.lib and winmm.lib.
#include <algorithm>
#include <atomic>
#include <chrono>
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
#include <unistd.h>
#endif
#include "ppu_context.h"
#include "spu_coherency.h"
extern "C" {
#include "sys_timer.h"
uint8_t* vm_base;
void spu_ch_wake(spu_context*) {}
void ppu_resv_break_line(uint32_t) {}
int ps3_ab_on(const char*) { return -1; }
void ppu_thread_note_block(uint64_t) {}
void gt5_hook_list_finished(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t r6);
// what the rest of sys_timer.c and spu_coherency.c asks for
long long g_sys_event_queues[4096];
int gt5_cool_level(void) { return 0; }
void ppu_log_host_chain(const char*) {}
unsigned long long ps3_guest_system_time_us(void) { return 0; }
unsigned long long ps3_qpc_us(void) { return 0; }
}

static void put16(uint32_t a, uint32_t v) { *(volatile uint16_t*)(vm_base + a) = __builtin_bswap16((uint16_t)v); }
static void put32(uint32_t a, uint32_t v) { *(volatile uint32_t*)(vm_base + a) = __builtin_bswap32(v); }
static uint32_t get16(uint32_t a) { return __builtin_bswap16(*(volatile uint16_t*)(vm_base + a)); }
static uint32_t get32(uint32_t a) { return __builtin_bswap32(*(volatile uint32_t*)(vm_base + a)); }

static const uint32_t kSpurs = 0x40000, kWid = 3;

// The game's own function (Europe 2.11 0x00B99444).
static int list_finished(uint32_t obj, uint32_t n)
{
    const uint32_t h = get32(obj), at = h + 0x40 + 16 * n, entries = get32(h + 0x30 + 4 * n);
    uint32_t end = get16(at);
    while (get16(entries + 8 * end + 2)) end++;
    uint32_t least = 0xFFFF;
    for (uint32_t i = 1; i < 8; i++) if (get16(at + 2 * i) < least) least = get16(at + 2 * i);
    if (least < end) return 0;
    if (get32(h + 8) != n || !get32(obj + 4)) return 1;
    return vm_base[kSpurs + kWid] == 0 && vm_base[kSpurs + 0x20 + kWid] == 0;     // cellSpursGetWorkloadInfo
}

static double now_us()
{
    return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
static double cpu_us()   // of this thread
{
#ifdef _WIN32
    FILETIME a, b, k, u;
    GetThreadTimes(GetCurrentThread(), &a, &b, &k, &u);
    return ((double)k.dwLowDateTime + (double)u.dwLowDateTime + 4294967296.0 * ((double)k.dwHighDateTime + (double)u.dwHighDateTime)) / 10.0;
#else
    timespec t;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
    return (double)t.tv_sec * 1e6 + (double)t.tv_nsec / 1e3;
#endif
}

int main(int argc, char** argv)
{
    const int frames = argc > 1 ? atoi(argv[1]) : 3000;
    const double work = argc > 2 ? atof(argv[2]) : 300.0;
#ifdef _WIN32
    timeBeginPeriod(1);
#endif
    vm_base = (uint8_t*)calloc(1, 1u << 20);
    const uint32_t obj = 0x10080, head = 0x20000, entries[2] = {0x30000, 0x38000};
    put32(obj, head);
    put32(obj + 4, kSpurs);
    put32(obj + 8, kWid);
    for (uint32_t k = 0; k < 2; k++) put32(head + 0x30 + 4 * k, entries[k]);
    std::atomic<int> frame{-1}, left{0};
    std::atomic<double> last{0.0};
    std::atomic<bool> stop{false};
    std::vector<std::thread> spu;
    for (int s = 0; s < 7; s++)
        spu.emplace_back([&, s] {
            uint32_t rnd = 12345u + 77u * (uint32_t)s;
            for (int f = 0;; f++) {
                while (frame.load(std::memory_order_acquire) < f) { if (stop) return; std::this_thread::yield(); }
                const uint32_t n = (uint32_t)f & 1, at = head + 0x40 + 16 * n;
                const uint32_t first = get16(at);
                for (uint32_t job = first; job < first + 5; job++) {
                    rnd = rnd * 1664525u + 1013904223u;
                    const double t = now_us() + work * (double)(rnd >> 16) / 65536.0 / 2.5;
                    while (now_us() < t) { }
                    spu_lockline_lock_line(at);
                    put16(at + 2 + 2 * (uint32_t)s, job + 1);
                    spu_coh_notify_write(at);
                    spu_lockline_unlock_line(at);
                }
                if (f % 4 != 3) {                 // every fourth list isn't the one the SPUs are on
                    const double t = now_us() + (s == 2 && f % 16 == 0 ? 900.0 : (double)((rnd >> 8) % 60));
                    while (now_us() < t) { }
                }
                spu_lockline_lock_line(kSpurs);
                double have = last.load();
                const double me = now_us();       // the last SPU to leave says when: before it does, the thread may be awake at once
                if (s < 2) vm_base[kSpurs + kWid]--;
                vm_base[kSpurs + 0x20 + kWid]--;
                while (me > have && !last.compare_exchange_weak(have, me)) { }
                spu_coh_notify_write(kSpurs);
                spu_lockline_unlock_line(kSpurs);
                left.fetch_sub(1, std::memory_order_release);
            }
        });
    ppu_context ctx;
    memset(&ctx, 0, sizeof ctx);
    double worst = 0.0, sum = 0.0, waited = 0.0;
    int early = 0, over = 0;
    std::vector<double> took, late;
    const double c0 = cpu_us();
    for (int f = 0; f < frames; f++) {
        const uint32_t n = (uint32_t)f & 1, at = head + 0x40 + 16 * n, first = (uint32_t)(f % 700) * 7u;
        memset(vm_base + entries[n], 0, 0x7000);
        for (uint32_t i = 0; i < 5; i++) put16(entries[n] + 8 * (first + i) + 2, 1);
        put16(at, first);
        for (uint32_t s = 1; s < 8; s++) put16(at + 2 * s, first);
        put32(head + 8, f % 4 == 3 ? n ^ 1 : n);
        vm_base[kSpurs + kWid] = 2;
        vm_base[kSpurs + 0x20 + kWid] = 7;
        left = 7;
        last = 0.0;
        const double t0 = now_us();
        frame.store(f, std::memory_order_release);
        for (;;) {
            const int yes = list_finished(obj, n);
            ctx.gpr[3] = (uint64_t)yes;
            gt5_hook_list_finished(&ctx, obj, n, 0, 0);
            if (yes) break;
            ctx.gpr[3] = 100;
            sys_timer_usleep(&ctx);
        }
        const double t = now_us();
        waited += t - t0;
        took.push_back(t - t0);
        while (left.load(std::memory_order_acquire) > 0) std::this_thread::yield();
        const double after = f % 4 == 3 ? std::max(0.0, t - last.load()) : t - last.load();   // the other list: no need for them to leave
        if (after < 0.0) early++;
        if (after > 1500.0) over++;
        if (after > worst) worst = after;
        sum += after;
        late.push_back(after);
    }
    const double cpu = cpu_us() - c0;
    stop = true;
    for (auto& t : spu) t.join();
    // A machine with fewer cores than threads keeps everybody waiting now and then: a few late ones are allowed.
    const bool ok = early == 0 && over <= frames / 50 + 1;
    std::sort(took.begin(), took.end());
    std::sort(late.begin(), late.end());
    printf("test_listwait: %s; %d frames of %.0f us (half of them under %.0f): awake %.0f us after the last SPU (half of them within %.1f, 95 %% within %.1f), %.0f at most, %d over 1.5 ms, %d too early; "
           "the thread used %.0f %% of a core\n", ok ? "ok" : "FAILED", frames, waited / frames, took[took.size() / 2], sum / frames, late[late.size() / 2], late[late.size() * 95 / 100], worst, over, early, 100.0 * cpu / waited);
    return ok ? 0 : 1;
}
