// gt5_idlerate.cpp - [idle] less work for the processor where nobody would see the difference (job "cool", 17 Dec 2026:
// players with 90-99 C processors and fans at full speed in menus and with the game behind other windows).
//   GT5_MENU_FPS   menus and the race's pause screen at 30 fps: the game's own half rate (as Frame rate 30: real
//                  speed, a third less work), after a second on such a screen; back to 60 the moment a race runs.
//                  "" follows Run cooler (GT5_COOL 1 and up = on), "30" on, "60" off.
//   GT5_BACKGROUND the game's window behind other windows (or minimized) and no pad or key for 10 s: the 30 fps
//                  game and watch mode (lower priority; nothing is drawn while minimized, as already). "" follows Run
//                  cooler, "1" on, "0" off. Never during a race on the screen (a replay aside): "no pad or key" can't
//                  see a wheel or mouse steering, so a race driven with a wheel would have looked like nobody playing.
// Both off by default: with GT5_COOL, GT5_MENU_FPS and GT5_BACKGROUND unset nothing here runs.
//
// Never while a LAN room or an online party talks (a packet received in the last 10 s: sysNet.c ps3net_rx_count), so
// nobody else's game waits on this one; never while the game loads (more than 1 MB read within a second: ppu_fs.cpp
// g_fs_read_bytes) or plays a video (cellVdec.c g_vdec_au_count), where a frame-paced loader or player could slow
// down; never while the in-game menu (F1) is open. The decisions are gt5_idlerate.h (tested alone).
//
// Telling a menu from a race (the same signals as Watching B-Spec, gt5_bspeclight.cpp):
//   pause      cellPad_race_pause_state: 1 = the race's pause screen (gt5_padmap.cpp reads the race engine's flag);
//   race view  gt5_race_view_age_ms (gt5_freecam.cpp's race camera): drawn within 2 s = a race, a replay or the screen
//              before a start; not drawn for 2 s and no race driven = a menu;
//   replay     rsx_replay_on: 1 = a race.
// A version whose race camera isn't found counts only the pause screen (one log line). A build without the 30 fps
// switch (rsx_frame_rate_has_switch) can't make menus 30 (one log line); the background still gets watch mode, which
// then draws every other frame.
//
// The runtime side is rsx_rate_request (libs\video\rsx_frame_rate.c; watch mode in rsx_live_draw.c /
// rsx_draw_engine.c).
#include <stdio.h>

#include <atomic>
#include <chrono>
#include <thread>

#if defined(_WIN32) && !defined(GT5_FOCUS_SDL)   // GT5_FOCUS_SDL: the test's way to Linux' side on Windows
#define FOCUS_WIN32 1
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>   // GetForegroundWindow, GetWindowThreadProcessId
#else
#include <SDL2/SDL.h>  // SDL_GetKeyboardFocus
#endif

#include "gt5_idlerate.h"

extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);
extern "C" int gt5_cool_level(void);                 // gt5_settings.c: [cool] Run cooler, 0 = off
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_v, const char* new_v, void* user),
                                       void* user);
extern "C" long long gt5_race_view_age_ms(void);     // gt5_freecam.cpp: -1 = no race camera found
extern "C" int cellPad_race_pause_state(void);       // cellPad.c: 1 paused, 0 running, -1 not known / no race driven
extern "C" unsigned long long cellPad_last_activity_ms(void);   // cellPad.c: the last pad or key (0 = none)
extern "C" unsigned long long cellPad_now_ms(void);  // cellPad.c: its clock
extern "C" int gt5_menu_is_open(void);               // menu/gt5_menu.cpp
extern "C" int rsx_replay_on(void);                  // rsx_frame_rate.c: 1 a replay, 0 not, -1 can't tell
extern "C" int rsx_frame_rate_has_switch(void);      // rsx_frame_rate.c: the 30 fps switch is in this build
extern "C" void rsx_rate_request(int who, int on);   // rsx_frame_rate.c: hold the game at 30 while on
extern "C" volatile unsigned long long g_fs_read_bytes;   // ppu_fs.cpp: bytes the game read
extern "C" volatile unsigned g_vdec_au_count;        // cellVdec.c: video units decoded
extern "C" volatile unsigned ps3net_rx_count;        // sysNet.c: packets received

namespace {

const int kRateBackground = 2, kRateIdle = 4;   // rsx_frame_rate.h RSX_RATE_BACKGROUND, RSX_RATE_IDLE

std::atomic<bool> s_thread{false};
bool s_idle = false, s_bg = false;

long long now_ms()
{
    return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool setting_is(const char* key, char* buf, size_t cap)
{
    buf[0] = 0;
    gt5_setting_str(key, buf, cap);
    return buf[0] != 0;
}

void wants(bool* menu, bool* bg)
{
    char v[16];
    setting_is("GT5_MENU_FPS", v, sizeof v);
    const int cool = gt5_cool_level();
    *menu = idlerate::menu_cap_wanted(v, cool);
    setting_is("GT5_BACKGROUND", v, sizeof v);
    *bg = idlerate::background_wanted(v, cool);
}

bool anything_wanted()
{
    bool m, b;
    wants(&m, &b);
    return m || b;
}

// 1 a window of this process is in front, 0 another one is, -1 can't tell (between two windows taking the focus).
int window_in_front()
{
#ifndef FOCUS_WIN32
    // One read of what the window's own thread keeps up to date from the system's events.
    return !SDL_WasInit(SDL_INIT_VIDEO) ? -1 : SDL_GetKeyboardFocus() ? 1 : 0;
#else
    HWND fg = GetForegroundWindow();
    if (!fg) return -1;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId() ? 1 : 0;
#endif
}

void set_idle(bool on, long long t, const char* why)
{
    if (s_idle == on) return;
    s_idle = on;
    rsx_rate_request(kRateIdle, on ? 1 : 0);
    if (on) fprintf(stderr, "[idle] t=%lld %s: 30 fps until a race runs\n", t, why);
    else fprintf(stderr, "[idle] t=%lld back to your own frame rate: %s\n", t, why);
}

void set_bg(bool on, long long t, const char* why)
{
    if (s_bg == on) return;
    s_bg = on;
    rsx_rate_request(kRateBackground, on ? 1 : 0);
    if (on) fprintf(stderr, "[background] t=%lld the window is behind others and nobody has played for %lld s: 30 fps,"
                            " watch mode, lower priority\n", t, idlerate::kQuietMs / 1000);
    else fprintf(stderr, "[background] t=%lld back to normal: %s\n", t, why);
}

void watcher()
{
    idlerate::Busy busy;
    idlerate::Decider dec;
    bool said_menu = false, said_bg = false, was_menu = false, was_bg = false;
    // Started from the game's load: every other file's finder (race camera, pause flag, replay class) has run by then.
    std::this_thread::sleep_for(std::chrono::seconds(3));
    const long long start = now_ms();
    for (;;) {
        std::this_thread::sleep_for(std::chrono::milliseconds(s_idle || s_bg ? idlerate::kPollOnMs : idlerate::kPollMs));
        const long long t = now_ms();
        bool want_menu, want_bg;
        wants(&want_menu, &want_bg);
        if (!want_menu) set_idle(false, t, "turned off");
        if (!want_bg) set_bg(false, t, "turned off");
        if (want_menu != was_menu || want_bg != was_bg) {
            was_menu = want_menu;
            was_bg = want_bg;
            said_menu = said_bg = false;
        }
        if (!want_menu && !want_bg) {
            busy.primed = false;   // counts start again from the next look
            std::this_thread::sleep_for(std::chrono::milliseconds(750));
            continue;
        }
        if (want_menu && !said_menu) {
            said_menu = true;
            const bool sw = rsx_frame_rate_has_switch() != 0, view = gt5_race_view_age_ms() >= 0;
            fprintf(stderr, "[idle] menus and the race's pause screen at 30 fps (GT5_MENU_FPS, Run cooler)%s%s\n",
                    !sw ? ": this build has no 30 fps switch, so nothing changes" : "",
                    sw && !view ? ": this game version's race camera isn't found, so only the pause screen counts" : "");
        }
        if (want_bg && !said_bg) {
            said_bg = true;
            fprintf(stderr, "[background] the game at 30 fps with watch mode while its window is behind others and nobody"
                            " plays for %lld s (GT5_BACKGROUND, Run cooler)%s\n", idlerate::kQuietMs / 1000,
                    rsx_frame_rate_has_switch() ? "" : ": this build has no 30 fps switch, so watch mode draws every other"
                                                       " frame instead");
        }
        idlerate::Inputs in;
        in.now = t;
        in.want_menu = want_menu && rsx_frame_rate_has_switch() != 0;
        in.want_bg = want_bg;
        in.f1_open = gt5_menu_is_open() != 0;
        in.pause_state = cellPad_race_pause_state();
        in.view_age_ms = gt5_race_view_age_ms();
        in.replay = rsx_replay_on();
        in.busy = busy.update(t, g_fs_read_bytes, g_vdec_au_count, ps3net_rx_count);
        in.front = window_in_front();
        const unsigned long long pad_now = cellPad_now_ms(), last = cellPad_last_activity_ms();
        in.quiet_ms = last ? (pad_now > last ? (long long)(pad_now - last) : 0) : t - start;
        const idlerate::Look o = dec.step(in);
        set_idle(o.idle, t, o.idle ? (in.pause_state == 1 ? "the race's pause screen" : "a menu") : o.idle_why);
        set_bg(o.background, t, o.bg_why);
    }
}

void start_if_wanted()
{
    if (anything_wanted() && !s_thread.exchange(true)) std::thread(watcher).detach();
}

void setting_changed(const char*, const char*, const char*, void*) { start_if_wanted(); }

void loaded()
{
    gt5_settings_on_change("GT5_MENU_FPS", setting_changed, nullptr);
    gt5_settings_on_change("GT5_BACKGROUND", setting_changed, nullptr);
    gt5_settings_on_change("GT5_COOL", setting_changed, nullptr);
    start_if_wanted();
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace

// For the in-game menu and features.txt: menus at 30 need the 30 fps switch; telling a menu needs the race camera
// (without it only the pause screen counts, still "works"). 1 works, 0 not on this build.
extern "C" int gt5_idlerate_menu_found(void) { return rsx_frame_rate_has_switch() ? 1 : 0; }
