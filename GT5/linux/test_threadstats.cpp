// The [threads] line on Linux (src/gt5_threadstats.cpp): one busy SPU thread, one sleeping game thread, one without a
// name of its own. The busy one must be counted, under its kind, and be the busiest. Run by check_build.sh.
#include <atomic>
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>
#include <unistd.h>

#include "ps3emu/thread_name.h"

extern "C" { unsigned char* vm_base; }   // the runtime's: gt5_threadstats.cpp looks at that memory

#include "../src/gt5_busy.h"
#include "../src/gt5_owncore.h"
static bool s_listed;   // the drawing thread's own core: it gets every thread, the sleeping ones too
void gt5_owncore_period(const gt5_owncore_thread* t, int n, double, double s)
{
    bool spu = false, ppu = false;
    for (int i = 0; i < n; i++) spu |= !strcmp(t[i].kind, "spu jobs"), ppu |= !strcmp(t[i].kind, "ppu other");
    s_listed |= spu && ppu && s > 0.5;
}
void gt5_squeeze_threads(const gt5_owncore_thread*, int) {}
void gt5_squeeze_second(void) {}
static bool s_noted;   // the busy thread is handed on with its kind, the sleeping one isn't (the lines have a test of their own: test_busy.cpp)
void gt5_busy_period(const gt5_busy_thread* t, int n, double, unsigned long, double)
{
    bool spu = false, sleeper = false;
    for (int i = 0; i < n; i++) {
        spu |= strcmp(t[i].name, "spurs jc 3") == 0 && strcmp(t[i].kind, "spu jobs") == 0 && t[i].used > 50.0 && t[i].tid;
        sleeper |= strncmp(t[i].name, "ppu ", 4) == 0;
    }
    s_noted |= spu && !sleeper;
}
static void (*s_start)(void);
extern "C" void ps3_on_loaded(void (*fn)(void)) { s_start = fn; }
extern "C" volatile unsigned long g_gcm_drain_tid = 0;

int main()
{
    char path[] = "/tmp/gt5_threads_XXXXXX";
    const int fd = mkstemp(path);
    if (fd < 0) return 2;
    fflush(stderr);
    const int old = dup(2);
    dup2(fd, 2);
    setenv("PS3_THREAD_STATS", "1", 1);
    std::atomic<bool> stop{false};
    std::thread busy([&] { ps3_thread_name("spurs jc %d", 3); while (!stop) {} });
    std::thread idle([&] { ps3_thread_name("ppu %s", "a long name of a game thread"); while (!stop) usleep(20000); });
    s_start();
    usleep(3400000);
    stop = true;
    busy.join();
    idle.join();
    fflush(stderr);
    dup2(old, 2);
    std::string log(1 << 16, 0);
    lseek(fd, 0, SEEK_SET);
    const ssize_t n = read(fd, &log[0], log.size() - 1);
    unlink(path);
    log.resize(n > 0 ? (size_t)n : 0);
    const char* l = strstr(log.c_str(), "spu jobs ");
    const int v = l ? atoi(l + 9) : -1;
    // A shared build machine may give the thread less than a whole core.
    const bool ok = v >= 40 && v <= 110 && strstr(log.c_str(), "busiest thread: spu jobs") != NULL &&
                    strstr(log.c_str(), "ppu other") == NULL && s_noted && s_listed;   // asleep: under half a percent, left out
    printf("test_threadstats: %s\n%s", ok ? "ok" : "FAILED", ok ? "" : log.c_str());
    return ok ? 0 : 1;
}
