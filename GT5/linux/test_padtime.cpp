// test_padtime.cpp - gt5_padtime.cpp without the game: the search on real executables given as arguments, and the rule
// on made-up PCs. Build: clang++ -std=c++17 -I../src test_padtime.cpp ../src/gt5_padtime.cpp ../src/gt5_find.cpp;
// run: test_padtime [EBOOT.elf...]. Exit 0 = all found and all steps right.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

#include "gt5_padtime.h"

extern "C" {
unsigned char* vm_base;
static void (*s_on)(void);
static int s_off;
volatile unsigned g_gt5_settings_gen = 1;
static uint64_t s_now = 1000000, s_read = 0;
static unsigned s_to_beat;
uint64_t (*g_sys_usleep_time)(uint32_t lr, uint64_t usec);
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
int gt5_setting_is(const char*, const char*) { return s_off; }
unsigned long long ps3_qpc_us(void) { return s_now; }
unsigned rsx_us_to_next_beat(void) { return s_to_beat; }
unsigned long long cellPad_us_since_read(void) { return s_read ? s_now - s_read : ~0ull; }
}

static int s_bad;
static void check(const char* what, bool ok, double got)
{
    if (!ok) s_bad++;
    printf("  %s %s (%.2f)\n", ok ? "ok   " : "WRONG", what, got);
}

// A PC whose thread wakes `wake` us late (now and then `spike`) and whose read takes `poll`: runs the rule over `n`
// refreshes; returns the average age of a read at its refresh in ms, and counts the reads that came too late.
static double run(int n, unsigned wake, unsigned poll, unsigned spike, int every, int* missed, unsigned own = 12000, bool rule = true)
{
    gt5_padtime_rule r;
    const uint64_t period = 16683;
    uint64_t now = 100000, read_at = 0;
    double age = 0;
    int counted = 0;
    *missed = 0;
    for (int i = 0; i < n; i++) {
        uint64_t beat = (now / period + 1) * period;
        now += 60;   // the thread wakes from the refresh and comes to its sleep
        const uint64_t us = rule ? r.ask(now, (uint32_t)(beat - now), own, read_at) : own;
        now += us + (every && i % every == every - 1 ? spike : wake);
        read_at = now + poll;
        const bool in_time = read_at + 200 < beat;
        if (i > n / 2) { counted++; if (in_time) age += (double)(beat - read_at) / 1000.0; else ++*missed, age += (double)(beat + period - read_at) / 1000.0; }
        now = read_at + 50 > beat ? read_at + 50 : beat;
    }
    return age / counted;
}

static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static int elf(const char* path)
{
    std::vector<unsigned char> d;
    FILE* f = fopen(path, "rb");
    if (!f) { printf("%s: can't open\n", path); return 1; }
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 1;
    fclose(f);
    const uint32_t ph = be(&d[0x24]);
    for (int i = 0; i < d[0x39]; i++) {
        const unsigned char* p = &d[ph + 0x38 * i];
        const uint32_t off = be(p + 12), va = be(p + 20), fs = be(p + 36);
        if (be(p) == 1 && fs && va + fs <= 0x02000000) memcpy(vm_base + va, &d[off], fs);
    }
    s_on();
    const uint32_t ret = gt5_padtime_find().ret;
    printf("%s: the sleep returns to %08X\n", path, ret);
    if (!ret || !g_sys_usleep_time) return 1;
    // the hook itself: only this address, only with a known refresh, not when switched off
    s_to_beat = 16600; s_read = 0; s_off = 0; g_gt5_settings_gen = g_gt5_settings_gen + 1;
    if (g_sys_usleep_time(ret + 4, 12000) != 12000) { printf("  WRONG: another sleep was changed\n"); return 1; }
    uint64_t us = 0;
    for (int i = 0; i < 6000; i++) { us = g_sys_usleep_time(ret, 12000); s_now += us + 500; s_read = s_now; s_now += 100; }
    if (us < 14000 || us > 15200) { printf("  WRONG: %u us\n", (unsigned)us); return 1; }
    s_to_beat = 0;
    if (g_sys_usleep_time(ret, 12000) != 12000) { printf("  WRONG: refresh not known\n"); return 1; }
    s_to_beat = 16600; s_off = 1; g_gt5_settings_gen = g_gt5_settings_gen + 1;
    if (g_sys_usleep_time(ret, 12000) != 12000) { printf("  WRONG: switched off\n"); return 1; }
    printf("  ok: 12.0 ms becomes %.1f ms\n", (double)us / 1000.0);
    return 0;
}

int main(int argc, char** argv)
{
    int m = 0, m0 = 0;
    double a0 = run(20000, 500, 200, 0, 0, &m0, 12000, false), a = run(20000, 500, 200, 0, 0, &m);
    printf("a usual PC: the game's own %.2f ms old, now %.2f ms\n", a0, a);
    check("fresher by 1.5 ms or more", a0 - a > 1.5, a0 - a);
    check("none too late", m == 0, m);
    a0 = run(20000, 100, 100, 0, 0, &m0, 12000, false), a = run(20000, 100, 100, 0, 0, &m);
    printf("a quick PC: %.2f, now %.2f\n", a0, a);
    check("about 1.3 ms old", a < 1.6 && a > 0.9, a);
    a0 = run(40000, 500, 200, 2500, 300, &m0, 12000, false), a = run(40000, 500, 200, 2500, 300, &m);
    printf("2.5 ms late every 5 seconds: %.2f, now %.2f\n", a0, a);
    check("none too late", m == 0 && m0 == 0, m);
    check("not older than the game's own", a <= a0 + 0.01, a - a0);
    a0 = run(40000, 3500, 300, 0, 0, &m0, 12000, false), a = run(40000, 3500, 300, 0, 0, &m);
    printf("always 3.5 ms late: %.2f, now %.2f\n", a0, a);
    check("the game's own time", m == m0 && a - a0 < 0.01 && a0 - a < 0.01, a);
    gt5_padtime_rule r;
    check("refresh not known: as asked", r.ask(5000, 0, 12000, 0) == 12000, 0);
    check("late in the refresh: as asked", r.ask(5000, 9000, 12000, 0) == 12000, 0);
    check("a slower refresh (30 Hz): as asked", r.ask(5000, 33000, 12000, 0) == 12000, 0);
    vm_base = (unsigned char*)calloc(1, 0x02100000);
    for (int i = 1; i < argc; i++) {
        memset(vm_base, 0, 0x02100000);
        s_bad += elf(argv[i]);
    }
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad ? 1 : 0;
}
