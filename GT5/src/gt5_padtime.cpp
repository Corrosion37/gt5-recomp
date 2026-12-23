// gt5_padtime.cpp - the controller is read closer to the moment the race uses it: less delay between hand and car.
//
// GT5 reads the controllers and the wheel in a thread of their own: it waits for the screen's refresh, sleeps 12 ms and
// reads. The next refresh, 16.7 ms after the last one, moves the race on by one step with what was read, by then 4.7 ms
// old. The 12 ms left a PS3 time enough: its six ports and a wheel took a while, and its thread woke up late. Here a
// read takes a fraction of a millisecond, so the sleep ends that much later: as close to the refresh as this PC's own
// lateness allows (measured at every read, 1.5 ms at best), and never earlier than the game does it. A read that comes
// too late for its refresh would be used one refresh later, so the worst of the last seconds decides, not the average.
//
// Where: the sleep is told by the address it returns to (runtime: g_sys_usleep_time), found by the code around it:
//   1.00 (all)              a plain 12,000 us
//   2.01, 2.11, 2.17        12,500 us, less when the last read took more than 4.2 ms
// Exactly one match or nothing changes (one [pad-time] line says so).
//
// GT5_PAD_LATE=0: the game's own time. Also with the old refresh timer (PS3_VBLANK_THREAD=0), which can't say when the
// next refresh comes.
#include <stdint.h>
#include <stdio.h>

#include "gt5_find.h"
#include "gt5_padtime.h"

extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" unsigned long long ps3_qpc_us(void);
extern "C" unsigned rsx_us_to_next_beat(void);              // runtime/ppu/tests/boot_main.cpp
extern "C" unsigned long long cellPad_us_since_read(void);  // libs/input/cellPad.c
extern "C" uint64_t (*g_sys_usleep_time)(uint32_t lr, uint64_t usec);   // runtime/syscalls/sys_timer.h

namespace {

uint32_t s_ret;
gt5_padtime_rule s_rule;   // the controller thread's alone

uint64_t sleep_time(uint32_t lr, uint64_t usec)
{
    if (lr != s_ret) return usec;
    static unsigned gen = ~0u, reads, said;
    static bool off;
    if (gen != g_gt5_settings_gen) {
        gen = g_gt5_settings_gen;
        off = gt5_setting_is("GT5_PAD_LATE", "0") != 0;
        s_rule = gt5_padtime_rule();
    }
    if (off) return usec;
    const uint64_t now = ps3_qpc_us(), ago = cellPad_us_since_read();
    const uint64_t us = s_rule.ask(now, rsx_us_to_next_beat(), usec, ago < now ? now - ago : 0);
    if (++reads == 3600 || (reads % 36000 == 0 && said < 20)) {   // a minute in, then every ten
        said++;
        if (s_rule.before > 0.0f)
            fprintf(stderr, "[pad-time] the controller is read %.1f ms before the refresh that uses it (the game's own: %.1f)\n",
                    s_rule.before / 1000.0f, (s_rule.before + (float)us - (float)usec) / 1000.0f);
    }
    return us;
}

void loaded()
{
    s_ret = gt5_padtime_find().ret;
    if (s_ret) g_sys_usleep_time = sleep_time;
    else fprintf(stderr, "[pad-time] this game version's controller thread wasn't found: read at the game's own time\n");
}

const int s_loaded = (ps3_on_loaded(loaded), 0);

}  // namespace

gt5_padtime_site gt5_padtime_find(void)
{
    uint32_t at[2];
    // mr r3,r27 / bl (wait for refresh r27) / nop / addi r27,r3,1 / li r3,12000 / bl (sleep) / nop
    static const uint32_t k100[7] = {0x7F63DB78, 0x48000001, 0x60000000, 0x3B630001, 0x38602EE0, 0x48000001, 0x60000000};
    static const uint32_t k100m[7] = {~0u, 0xFC000003, ~0u, ~0u, ~0u, 0xFC000003, ~0u};
    if (gt5_find_pattern_all(k100, k100m, 7, at, 2) == 1) return {at[0] + 6 * 4};
    // addi rN,r3,1 / cmpdi cr6,r0,12499 / li r3,12500 / ble cr7 / bgt cr6 / subfic r3,r0,12500 / extsw r3,r3 / bl (sleep)
    static const uint32_t k2xx[8] = {0x38030001, 0x2F2030D3, 0x386030D4, 0x409D0000, 0x41990000, 0x206030D4, 0x7C6307B4, 0x48000001};
    static const uint32_t k2xxm[8] = {0xFC1FFFFF, ~0u, ~0u, 0xFFFF0000, 0xFFFF0000, ~0u, ~0u, 0xFC000003};
    if (gt5_find_pattern_all(k2xx, k2xxm, 8, at, 2) == 1) return {at[0] + 8 * 4};
    return {0};
}
