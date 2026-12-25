// gt5_autorate.cpp - Frame rate on Automatic (GT5_SPEED not set, or "auto"), which everybody has who never chose a rate: the
// screen's own rate, from the first picture on, in races, replays and menus. A PC that doesn't reach it draws as many as it
// can, and gt5_highfps.cpp keeps the movement even. Nothing is measured and nothing is kept.
//
// Less than that, only on Automatic:
//   60                  Run cooler is on; the computer runs on its battery; a LAN room or an online party, where every player's
//                       game waits for the slowest
//   a whole multiple    of the video's rate while the recorder runs, so that the video is even
// What holds every rate down (30 fps, watch mode), and frame generation's share of the screen's rate, is in the runtime's rsx_frame_rate.c.
// Nothing here touches the race's 60 steps a second. But they need a processor beside the drawing: a race that falls behind real time
// is drawn at 60 until its end, whatever rate is set (gt5hf::Behind finds it, keep_time() below remembers it).
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <atomic>
#include <mutex>
#include <chrono>
#include <string>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <direct.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

#include "gt5_autorate.h"

extern "C" int gt5_cool_level(void);                        // gt5_cool.cpp: 0 = off
extern "C" long long gt5_race_view_age_ms(void);            // gt5_freecam.cpp: since a race view was drawn, below 0 = never
extern "C" unsigned gt5_highfps_serial(void);               // gt5_highfps.cpp, these three: 0 = no more than 60 now
extern "C" int gt5_highfps_late(void);
extern "C" void gt5_highfps_hold(int at60);
extern "C" int rsx_high_rate_auto(void);                    // rsx_frame_rate.h, all of these
extern "C" void rsx_high_rate_auto_set(int mhz);
extern "C" void rsx_high_rate_screen_read(int* mhz, int* sync);
extern "C" int rsx_frame_rate_net_talks(void);
extern "C" int (*g_gt5_rec_fps)(void);
int (*g_gt5_rec_fps)(void) = nullptr;                        // gt5_menu.cpp, where there is a recorder: its rate while it runs, else 0

// 1 when a laptop runs on its battery, 0 when not or when there is none. For the test: a folder in place of Linux's own.
int gt5_autorate_battery(const char* folder = "/sys/class/power_supply")
{
#ifdef _WIN32
    (void)folder;
    SYSTEM_POWER_STATUS p;
    return GetSystemPowerStatus(&p) && p.ACLineStatus == 0 ? 1 : 0;
#else
    // One of the computer's own batteries is being emptied. (A mouse's or a pad's says scope Device.)
    DIR* const d = opendir(folder);
    int on = 0;
    for (struct dirent* e; d && !on && (e = readdir(d)) != nullptr;) {
        const auto word = [&](const char* file) {
            char b[64] = "";
            if (FILE* f = fopen((std::string(folder) + "/" + e->d_name + "/" + file).c_str(), "rb")) {
                b[fread(b, 1, sizeof b - 1, f)] = 0;
                fclose(f);
                b[strcspn(b, "\r\n")] = 0;
            }
            return std::string(b);
        };
        if (e->d_name[0] != '.' && word("type") == "Battery" && word("scope") != "Device" && word("status") == "Discharging") on = 1;
    }
    if (d) closedir(d);
    return on;
#endif
}

namespace {

// The battery, asked on a thread of its own: on Linux the question can go to the laptop's own controller and take milliseconds,
// and this is the thread that gives the game its beat. The answer is the last one, at most some seconds old.
bool on_battery()
{
    static std::atomic<int> known{0};
    static std::atomic<bool> busy{false};
    static std::chrono::steady_clock::time_point next;
    const auto now = std::chrono::steady_clock::now();
    if (now >= next && !busy.exchange(true)) {
        next = now + std::chrono::seconds(5);
        std::thread([] { known.store(gt5_autorate_battery()); busy.store(false); }).detach();
    }
    return known.load() != 0;
}

// A race in slow motion is worse than one at 60. The first two that fall behind are drawn at 60 from there on, and the next one begins
// at the screen's rate again. After the third, races on Automatic begin at 60, and one in ten tries again; when that one keeps time
// for a minute, all do. Kept in scratch/race_clock.txt. At every beat.
constexpr char kClock[] = "scratch/race_clock.txt";
void keep_time(bool automatic)
{
    static bool begun, on, tries, counted;
    static int late, races;                                  // races that fell behind, 3 at most; races since the third
    static unsigned high;                                    // beats of this race with more than 60 pictures a second
    if (!begun) {
        begun = true;
        if (FILE* f = fopen(kClock, "rb")) {
            int a = 0, b = 0;
            if (fscanf(f, "late %d races %d", &a, &b) == 2 && a >= 0 && a <= 3 && b >= 0 && b < 10) late = a, races = b;
            fclose(f);
        }
    }
    const auto keep = [] {                                   // on a thread of its own: this one gives the game its beat
        static std::mutex one;                               // one writes at a time, and always the newest values: whichever
        static std::atomic<int> newest;                      // thread comes last, the file ends with them
        newest.store(late * 100 + races);
        std::thread([] {
            const std::lock_guard<std::mutex> lock(one);
            const int v = newest.load(), a = v / 100, b = v % 100;
#ifdef _WIN32
            _mkdir("scratch");
#else
            mkdir("scratch", 0777);
#endif
            if (FILE* f = fopen(kClock, "wb")) { fprintf(f, "late %d races %d\n", a, b); fclose(f); }
        }).detach();
    };
    const long long age = gt5_race_view_age_ms();
    const bool now = age >= 0 && age < 3000;
    if (now != on) {
        on = now;
        bool at60 = false;
        if (on && late >= 3 && automatic) {
            races = (races + 1) % 10;
            at60 = races != 0;
            keep();
            if (at60) fprintf(stderr, "[frame-rate] this race is drawn at 60: three fell behind real time with more. One race in ten tries again (%d)\n", races);
        }
        tries = on && !at60;
        counted = false;
        high = 0;
        gt5_highfps_hold(at60);
        return;
    }
    if (!on || !tries || counted) return;
    if (const int speed = gt5_highfps_late()) {
        counted = true;
        if (late < 3) late++;
        races = 0;
        keep();
        fprintf(stderr, "[frame-rate] the race fell behind real time (%d %% of it) while more than 60 pictures a second were drawn: 60 until its end\n", speed);
    } else if (gt5_highfps_serial() && ++high == 3600 && late >= 3) {
        late = 2;
        keep();
        fprintf(stderr, "[frame-rate] a minute of racing kept real time with more than 60 pictures a second: the next races begin with it again\n");
    }
}

}  // namespace

// At every vblank beat.
void gt5_autorate_beat(void)
{
    static unsigned beats;
    static int was = -1;
    keep_time(rsx_high_rate_auto() != 0);
    if (!rsx_high_rate_auto()) { was = -1; return; }
    if (was >= 0 && ++beats % 15) return;                    // four looks a second
    int mhz, sync;
    rsx_high_rate_screen_read(&mhz, &sync);
    if (mhz <= 0) return;                                    // no picture was shown yet
    int rate = sync > 1 ? mhz / sync : mhz;                  // thousandths of a picture a second
    const char* why = rate < 63000 ? "the screen shows no more" : "the screen's own rate";
    const char* const stop = gt5_cool_level() >= 1 ? "Run cooler is on" : on_battery() ? "the computer runs on its battery"
                           : rsx_frame_rate_net_talks() ? "a LAN room or an online party" : nullptr;
    const int video = g_gt5_rec_fps ? g_gt5_rec_fps() * 1000 : 0;
    if (stop && rate >= 63000) { rate = 0; why = stop; }
    else if (video > 0) { rate -= rate % video; why = "a whole multiple of the video that is being recorded"; }
    if (rate < 63000) rate = 0;                              // the game's own 60
    if (rate == was) return;
    was = rate;
    rsx_high_rate_auto_set(rate);
    static int said;
    if (++said <= 40)
        fprintf(stderr, "[frame-rate] Automatic: up to %.4g pictures a second (screen %.2f Hz%s): %s\n", rate ? rate / 1000.0 : 60.0, mhz / 1000.0,
                sync <= 0 ? ", vertical sync off" : "", why);
}
