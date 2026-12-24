// The [busy] lines (src/gt5_busy.cpp), on their own: a thread that never leaves one "converted" function, called through
// two frames on a made-up game stack, has to be found there; of three threads for SPU jobs, one in a function of the port's
// own, one in a converted SPU program and one asleep, the lines have to have both names, the program's and "waiting"; the
// last two run a job, whose own line has to say how much of it was its own code and which function it waited in; the
// drawing thread works, copies with a library's function and sleeps, and each has to be found with its caller.
// Linux: check_build.sh. Windows:
//   clang-cl /std:c++20 /O2 -I <runtime>/include -I <runtime>/runtime/ppu -I <runtime>/runtime/syscalls -I <runtime>/runtime/spu test_busy.cpp
//            ../src/gt5_busy.cpp ../src/gt5_names.cpp ../src/gt5_timeline.cpp /link /MAP
#include <atomic>
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>
#ifdef _WIN32
#include <io.h>
#define dup _dup
#define dup2 _dup2
#define fileno _fileno
#else
#include <unistd.h>
#endif

#include "../src/gt5_busy.h"
#include "spu_waits.h"
#include "sys_ppu_thread.h"
#include "ps3emu/thread_name.h"

extern "C" { volatile uint64_t g_gcm_pass_since; volatile unsigned long g_gcm_drain_tid; }   // cellGcmSys.c, for gt5_timeline.cpp

static std::atomic<unsigned long> tid[5];
static std::atomic<int> s_window{0};
extern "C" {
uint8_t* vm_base;
void spurs_run_totals(unsigned long long out[6]) { static unsigned long long n; for (int i = 0; i < 6; i++) out[i] = n += 1000; }
unsigned long long spurs_run_nojob(void) { static unsigned long long n; return n += 100; }
void spu_wwsprof_window(int on) { s_window += on ? 1 : -1; }
uint32_t spu_wwsprof_job_of(unsigned long t) { return s_window == 1 && (t == tid[2] || t == tid[4]) ? 0x0123ABCDu : 0; }
}   // gt5_timeline.cpp: test_timeline.cpp is its test
ppu_thread_info g_ppu_threads[PPU_THREAD_MAX];
static std::atomic<bool> s_stop{false};
static volatile unsigned s_x;

__attribute__((noinline)) static void before(void) { s_x = s_x * 3 + 1; }
__attribute__((noinline)) static void spin(void) { while (!s_stop) for (int i = 0; i < 1000; i++) s_x = s_x + 1; }
extern "C" __attribute__((noinline)) void port_function_with_a_name(void) { while (!s_stop) for (int i = 0; i < 1000; i++) s_x = s_x + 7; }
extern "C" __attribute__((noinline)) void gt5_w0123ABCD_spu_func_00001000(void) { while (!s_stop) for (int i = 0; i < 1000; i++) s_x = s_x + 11; }
extern "C" __attribute__((noinline)) void port_waits(void)
{
#ifdef _WIN32
    Sleep(50);
#else
    usleep(50000);
#endif
    s_x = s_x + 1;
}
extern "C" __attribute__((noinline)) void gt5_w0123ABCD_spu_func_00002000(void) { while (!s_stop) { port_waits(); s_x = s_x + 3; } }
namespace port { __attribute__((noinline)) static void inner(void) { for (int i = 0; i < 3000000; i++) s_x = s_x + 9; } }
static char s_big[2][1 << 20];
extern "C" __attribute__((noinline)) void draws_and_copies(void)   // the drawing thread: its own code, a library's, asleep
{
    void* (*volatile copy)(void*, const void*, size_t) = memcpy;
#ifdef _WIN32
    copy = (void* (*)(void*, const void*, size_t))GetProcAddress(GetModuleHandleA("ntdll.dll"), "memcpy");
#endif
    while (!s_stop) {
        port::inner();
        for (int i = 0; i < 1000; i++) copy(s_big[0], s_big[1], sizeof s_big[0]);
#ifdef _WIN32
        Sleep(5);
#else
        usleep(5000);
#endif
    }
}
__attribute__((noinline)) static void after(void) { s_x = s_x * 5 + 2; }

extern "C" uint32_t ppu_prof_resolve_host(void* p)   // as ppu_loader.cpp's: the last function at or before it
{
    struct { void* host; uint32_t guest; } const f[] = {{(void*)before, 0x00100000u}, {(void*)spin, 0x00123450u}, {(void*)after, 0x00200000u}};
    void* best = NULL;
    uint32_t g = 0;
    // as in the game, where the converted functions lie together: nothing for the port's own
    if (p >= (void*)port_function_with_a_name && (char*)p < (char*)port_function_with_a_name + 256) return 0;
    if (p >= (void*)port::inner && (char*)p < (char*)port::inner + 256) return 0;
    if (p >= (void*)gt5_w0123ABCD_spu_func_00001000 && (char*)p < (char*)gt5_w0123ABCD_spu_func_00001000 + 256) return 0;
    for (auto& x : f) if (x.host <= p && x.host >= best) { best = x.host; g = x.guest; }
    return g;
}
static uint32_t s_flips;
extern "C" uint32_t cellGcm_flip_present_count(void) { return s_flips += 48; }

static void put64(uint32_t a, uint64_t v) { v = __builtin_bswap64(v); memcpy(vm_base + a, &v, 8); }

int main()
{
    before(); after();
    vm_base = (uint8_t*)calloc(1, 4u << 20);
    g_ppu_threads[3].state = PPU_THREAD_STATE_FREE + 1;
    strcpy(g_ppu_threads[3].name, "gTest");
    g_ppu_threads[3].ctx.gpr[1] = 0x20000;
    put64(0x20000, 0x20070); put64(0x20080, 0x00400010);
    put64(0x20070, 0x20100); put64(0x20110, 0x00400020);
    put64(0x20100, 0);
    auto me = [] {
#ifdef _WIN32
        return (unsigned long)GetCurrentThreadId();
#else
        return (unsigned long)syscall(SYS_gettid);
#endif
    };
    std::thread t0([&] { ps3_thread_name("ppu %s", "gTest"); tid[0] = me(); spin(); });
    std::thread t1([&] { tid[1] = me(); port_function_with_a_name(); });
    std::thread t2([&] { tid[2] = me(); gt5_w0123ABCD_spu_func_00002000(); });
    std::thread t3([&] { tid[3] = me(); draws_and_copies(); });
    std::thread t5([&] { while (!s_stop) { spu_wait_count(SPU_WAITS_CHANNEL); std::this_thread::sleep_for(std::chrono::milliseconds(5)); } });
    std::thread t4([&] { tid[4] = me(); gt5_w0123ABCD_spu_func_00001000(); });
    while (!tid[0] || !tid[1] || !tid[2] || !tid[3] || !tid[4]) std::this_thread::yield();
    const char* path = "test_busy.log";
    fflush(stderr);
    const int old = dup(fileno(stderr));
    FILE* out = fopen(path, "w");
    dup2(fileno(out), fileno(stderr));
    gt5_busy_thread th[5] = {{"ppu gTest", "ppu other", tid[0], 40.0}, {"spurs jc 0", "spu jobs", tid[1], 99.0},
                             {"spurs jc 1", "spu jobs", tid[2], 3.0}, {"", "rsx walker", tid[3], 70.0},
                             {"spurs jc 2", "spu jobs", tid[4], 98.0}};
    s_flips = 0;
    gt5_busy_period(th, 5, 100.0, 4, 60.0);    // 60 pictures a second and nothing at its limit: nothing
    th[0].used = 99.0;
    gt5_busy_period(th, 5, 100.0, 4, 61.0);
    gt5_busy_period(th, 5, 100.0, 4, 70.0);    // the game's thread
    gt5_busy_period(th, 5, 100.0, 4, 80.0);    // too soon after
    gt5_busy_period(th, 5, 100.0, 4, 96.0);    // the SPU jobs
    gt5_busy_period(th, 5, 100.0, 4, 122.0);   // the walker
#ifdef _WIN32
    g_ppu_threads[3].host_tid = tid[0];        // a race loads: found among the game's threads by itself
    gt5_busy_load();
    gt5_busy_load();                           // one at a time
    Sleep(3500);
#endif
    fflush(stderr);
    dup2(old, fileno(stderr));
    fclose(out);
    s_stop = true;
    t0.join(); t1.join(); t2.join(); t3.join(); t4.join(); t5.join();
    std::string log;
    if (FILE* f = fopen(path, "r")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) log.append(b, n); fclose(f); }
    remove(path);
    auto share = [&](const char* line, const char* name) {   // what the line gives for that name
        const char* l = strstr(log.c_str(), line);
        const char* end = l ? strchr(l, '\n') : NULL;
        const char* a = l ? strstr(l, name) : NULL;
        return a && a < end ? atof(a + strlen(name)) : -1.0;
    };
    int lines = 0;
    for (const char* p = log.c_str(); (p = strstr(p, "[busy]")) != NULL; p++) lines++;
    const char* const spu = "[busy] spu jobs (3 threads): 200 % of a core";
    const char* const by = "[busy] spu jobs by program:";
    const bool game = share("[busy] ppu gTest: 99 % of a core", "In: 00123450 ") > 80.0 && strstr(log.c_str(), "00400010 100.0") && strstr(log.c_str(), "00400020 100.0");
    const bool jobs = share(spu, "port_function_with_a_name ") > 22.0 && share(spu, "waiting ") > 22.0 &&
                      share(spu, "gt5_w0123ABCD_spu_func_00001000 ") > 22.0 && share(by, " w0123ABCD ") > 22.0 && share(by, "the port ") > 22.0 && share(by, "waiting ") > 22.0;
    const char* const places = "[busy] rsx walker, places:";
#ifdef _WIN32
    const bool waits = share(places, "waits in: draws_and_copies ") > 5.0;
#else
    // the C library's memcpy has its name, whichever version it is
    const bool waits = share("[busy] rsx walker: 70 % of a core", "waiting ") > 0.5 && share(places, "waits in: draws_and_copies ") > 0.3 && share("[busy] rsx walker: 70 % of a core", "libc!memcpy ") > 5.0 &&
                       strstr(log.c_str(), "[busy] libc's build ID: ");
#endif
    const bool asleep = strstr(log.c_str(), "[busy] rsx walker asleep in: draws_and_copies") != NULL;
    const bool walker = asleep && share("[busy] rsx walker: 70 % of a core", " inner ") > 15.0 && share(places, " inner+") >= 0.0 &&
                        waits && share(places, "libraries called by: draws_and_copies ") > 5.0;
    const char* const own = "[busy] w0123ABCD ran in ";
    const bool where = share(own, "Waiting: port_waits from w0123ABCD:00002000 ") > 15.0;
    const bool job = share(own, "its own code ") > 22.0 && share(own, ", waiting ") > 22.0 && where && s_window == 0;
    const double runs = share("[busy] spu jobs, a second: ", "a second: ");   // the counters: 1000 between the two looks
    const bool counted = runs > 200.0 && runs < 5000.0 && share("[busy] spu jobs, a second: ", "empty channel ") > 0.0;
#ifdef _WIN32
    const int want = 9 + 3;
    const char* const load = strstr(log.c_str(), "[busy] a race loads; the thread that works most:");
    const bool loads = load && strstr(load, "[busy] ppu gTest: ") && strstr(load, "00400010 100.0");
    if (!loads) printf("the thread of a load isn't named\n");
#else
    const int want = 10;        // the C library's build
#endif
    const bool ok = lines == want && game && jobs && walker && job && counted
#ifdef _WIN32
                    && loads
#endif
                    ;
    if (!ok) printf("lines %d, game thread %d, SPU jobs %d, walker %d, the job's line %d, counters %d\n", lines, game, jobs, walker, job, counted);
    printf("test_busy: %s\n%s", ok ? "ok" : "FAILED", log.c_str());
    return ok ? 0 : 1;
}
