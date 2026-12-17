// gt5_bspeclight.cpp - [bspec-light] "Watching B-Spec" (want 61, 17 Dec 2026). GT5_BSPEC_LIGHT=1 (off by default;
// launcher: Detail page; F1: Performance page) makes a race that nobody drives lighter while it is on the screen:
//   - the 30 fps game (its own half rate, as Frame rate 30: real speed, a third less work for the processor),
//   - watch mode (libs\video, LD_WATCH / F9): lower priority, nothing drawn while minimized; with the 30 fps game it
//     draws every one of its frames, without the 30 fps switch one frame in LD_WATCH_DRAW, so about 30 a second,
//   - simpler cars and track, shorter shadows, at most two shadow layers (caps in gt5_carlod.cpp, apart from
//     automatic detail's: the lowest of the player's, automatic detail's and these is drawn).
// Everything goes back to the player's own settings the moment someone drives, the race is paused, a replay starts or
// the race leaves the screen. Nothing here writes a setting: settings.bat stays the player's.
//
// Telling B-Spec from the game state. Nothing read here names "a B-Spec race" (the game's BSpecRoot / bspecmonitor
// pages are script pages not followed here). What is read is what a race nobody drives looks like:
//   race view   gt5_race_view_age_ms (gt5_freecam.cpp's race camera): a race view drawn within the last 1.5 s;
//   driver      gt5_car_state_fresh (gt5_telemetry.cpp's hook on the player's human driver): no update. In B-Spec the
//               player's car is the AI's, so it never has one;
//   pause       cellPad_race_pause_state: not 1 (the race's own pause screen);
//   replay      rsx_replay_on (gt5_padmap.cpp: the game asks GTEngine::ReplayRaceStatus only in a replay): not 1.
// All of it for kOnAfterMs in a row before it turns on, so a race's start or a short look away doesn't switch it.
// The same holds in any race nobody drives: B-Spec, the lap the AI drives your car after an A-Spec finish line, demo
// laps, and the screen before a race start once it is left alone for that long. Those count too; a race you drive
// never does. A version where the car data or the race camera isn't found can't tell: one log line, and nothing
// changes (gt5_bspeclight_found, the F1 row and features.txt say the same).
//
// Windows only, like automatic detail (gt5_governor.cpp): ship.ps1's $notOnLinux and GT5/linux/CMakeLists.txt's
// GT5_WINDOWS_ONLY. The runtime side is rsx_watch_request (libs\video\rsx_frame_rate.c, rsx_live_draw.c,
// rsx_draw_engine.c).
#include <stdio.h>

#include <atomic>
#include <chrono>
#include <thread>

#include "gt5_telemetry.h"   // gt5_telemetry_found, gt5_car_state_fresh

extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_v, const char* new_v, void* user),
                                       void* user);
extern "C" long long gt5_race_view_age_ms(void);   // gt5_freecam.cpp: -1 = no race camera found
extern "C" int cellPad_race_pause_state(void);     // cellPad.c: 1 paused, 0 running, -1 not known / no race driven
extern "C" int gt5_menu_is_open(void);             // menu/gt5_menu.cpp
extern "C" int rsx_replay_on(void);                // rsx_frame_rate.c: 1 a replay, 0 not, -1 can't tell
extern "C" int rsx_frame_rate_has_switch(void);    // rsx_frame_rate.c: the 30 fps switch is in this build
extern "C" void rsx_watch_request(int on);         // rsx_frame_rate.c: 30 fps + watch mode while on
extern "C" void gt5_carlod_light(int on, float car, float world, float shadow_dist, int layers);   // gt5_carlod.cpp
extern "C" int gt5_car_detail_found(void);         // gt5_carlod.cpp
extern "C" int gt5_world_detail_found(void);
extern "C" int gt5_world_shadow_found(void);

namespace {

const int kPollMs = 250;
const long long kViewFreshMs = 1500;   // a race view drawn this recently is "on the screen"
const long long kOnAfterMs = 8000;     // nobody driving that long, all in a row
const long long kViewGoneMs = 2000;    // the race view gone this long: off (a camera change is no reason)
// The lighter detail while watching: about the launcher's Detail step "Light" for the cars and the track, shorter
// shadows and two shadow layers. A player's own lower setting stays lower.
const float kCar = 0.5f, kWorld = 0.5f, kShadowDist = 0.5f;
const int kLayers = 2;

std::atomic<bool> s_thread{false};
std::atomic<int> s_on{0};

long long now_ms()
{
    return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool wanted() { return gt5_setting_is("GT5_BSPEC_LIGHT", "1") != 0; }

bool can_tell() { return gt5_telemetry_found() && gt5_race_view_age_ms() >= 0; }

void set_on(bool on, long long t, const char* why)
{
    if ((s_on.load() != 0) == on) return;
    s_on.store(on ? 1 : 0);
    rsx_watch_request(on ? 1 : 0);
    gt5_carlod_light(on ? 1 : 0, kCar, kWorld, kShadowDist, kLayers);
    if (on)
        fprintf(stderr, "[bspec-light] t=%lld a race nobody drives: 30 fps, watch mode and lighter detail until someone"
                        " drives\n", t);
    else
        fprintf(stderr, "[bspec-light] t=%lld %s: back to your own settings\n", t, why);
}

void watcher()
{
    long long quiet_since = -1;   // since when a race view is on with nobody driving it (-1 = not now)
    long long view_seen = -1;     // the last poll a race view was drawn
    bool said_start = false, said_replay = false;
    // Started from the game's load: every other file's finder (car data, race camera, replay class) has run by then.
    std::this_thread::sleep_for(std::chrono::seconds(3));
    for (;;) {
        std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
        const long long t = now_ms();
        if (!wanted()) {
            set_on(false, t, "Watching B-Spec was turned off");
            quiet_since = -1;
            said_start = false;
            std::this_thread::sleep_for(std::chrono::milliseconds(750));
            continue;
        }
        if (!said_start) {
            said_start = true;
            if (!can_tell())
                fprintf(stderr, "[bspec-light] GT5_BSPEC_LIGHT is set, but this game version can't tell when nobody"
                                " drives (%s): nothing changes\n",
                        !gt5_telemetry_found() ? "the car's data isn't found" : "the race camera isn't found");
            else
                fprintf(stderr, "[bspec-light] on: a race nobody drives (B-Spec, the lap after a finish, demo laps) runs at"
                                " 30 fps with watch mode and lighter detail%s%s\n",
                        rsx_frame_rate_has_switch() ? "" : "; this build has no 30 fps switch, so watch mode draws every"
                                                           " other frame instead",
                        gt5_car_detail_found() || gt5_world_detail_found() || (gt5_world_shadow_found() & 1)
                            ? "" : "; the detail parts aren't found in this version: only the frame rate changes");
        }
        if (!can_tell()) continue;
        if (gt5_menu_is_open()) continue;   // the F1 menu: as it was until it closes
        const long long age = gt5_race_view_age_ms();
        const bool view = age >= 0 && age < kViewFreshMs;
        if (view) view_seen = t;
        const int replay = rsx_replay_on();
        if (replay < 0 && !said_replay) {
            said_replay = true;
            fprintf(stderr, "[bspec-light] this game version doesn't say when a replay is on: a replay counts as a race"
                            " nobody drives\n");
        }
        const bool driving = gt5_car_state_fresh() != 0;
        const bool paused = cellPad_race_pause_state() == 1;
        if (driving || paused || replay == 1) {
            quiet_since = -1;
            set_on(false, t, driving ? "someone drives" : paused ? "the race is paused" : "a replay");
            continue;
        }
        if (!view) {
            quiet_since = -1;
            if (view_seen < 0 || t - view_seen >= kViewGoneMs) set_on(false, t, "no race on the screen");
            continue;
        }
        if (quiet_since < 0) quiet_since = t;
        if (t - quiet_since >= kOnAfterMs) set_on(true, t, "");
    }
}

void start_if_wanted()
{
    if (wanted() && !s_thread.exchange(true)) std::thread(watcher).detach();
}

void setting_changed(const char*, const char*, const char*, void*) { start_if_wanted(); }

void loaded()
{
    gt5_settings_on_change("GT5_BSPEC_LIGHT", setting_changed, nullptr);
    start_if_wanted();
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace

// gt5_telemetry.cpp (its refresh): 1 = read the car's data, Watching B-Spec needs to know when the player drives.
extern "C" int gt5_bspeclight_wanted(void) { return wanted() ? 1 : 0; }

// For the in-game menu and features.txt: whether this version can tell a race nobody drives.
extern "C" int gt5_bspeclight_found(void) { return can_tell() ? 1 : 0; }
