// gt5_idlerate.h - [idle] the decisions of gt5_idlerate.cpp as plain functions with nothing of the game behind them, so
// a small test program can check them alone. Header-only C++, no Windows.
#pragma once

#include <string.h>

namespace idlerate {

const long long kPollMs = 100;              // how often the watcher looks; kPollOnMs while it holds the game at 30
const long long kPollOnMs = 50;             // so a race that resumes is back at 60 within a few frames
const long long kIdleOnAfterMs = 1000;      // a menu or the pause screen this long, all in a row, before 30
const long long kViewGoneMs = 2000;         // no race view this long: not a race (a camera change is no reason)
const long long kQuietMs = 10000;           // background: no pad or key this long
const long long kNetHoldMs = 10000;         // a packet received: nothing changes for this long after it
const long long kLoadHoldMs = 1500;         // reading more than kLoadBytes within a second is a load: this long after
const unsigned long long kLoadBytes = 1ull << 20;
const long long kVideoHoldMs = 1000;        // a video unit handed to the decoder: this long after

// What is on the screen, from the game's own signals:
//   pause_state  cellPad_race_pause_state: 1 the race's pause screen, 0 a race being driven, -1 no race driven (or
//                not known)
//   view_age_ms  gt5_race_view_age_ms: since the race camera last drew (a race, a replay, the pre-start screen);
//                -1 when this version's race camera isn't found
//   replay       rsx_replay_on: 1 a replay, 0 not, -1 can't tell
enum Screen { SCREEN_RACE = 0, SCREEN_PAUSE = 1, SCREEN_MENU = 2, SCREEN_UNKNOWN = 3 };

inline Screen screen_of(int pause_state, long long view_age_ms, int replay)
{
    if (pause_state == 1) return SCREEN_PAUSE;
    if (pause_state == 0) return SCREEN_RACE;
    if (view_age_ms < 0) return SCREEN_UNKNOWN;   // can't tell a menu from a race nobody drives
    if (replay == 1) return SCREEN_RACE;
    if (view_age_ms < kViewGoneMs) return SCREEN_RACE;
    return SCREEN_MENU;
}

// GT5_MENU_FPS: "" follows Run cooler (on from level 1), "30" on, "60" off; anything else is taken as "".
inline bool menu_cap_wanted(const char* menu_fps, int cool)
{
    if (menu_fps && !strcmp(menu_fps, "30")) return true;
    if (menu_fps && !strcmp(menu_fps, "60")) return false;
    return cool >= 1;
}

// GT5_BACKGROUND: "" follows Run cooler (on from level 1), "1" on, "0" off; anything else is taken as "".
inline bool background_wanted(const char* bg, int cool)
{
    if (bg && !strcmp(bg, "1")) return true;
    if (bg && !strcmp(bg, "0")) return false;
    return cool >= 1;
}

// What keeps everything as it is for a while: a load, a video, a LAN room or online party. Fed the runtime's counters
// at every look (they only ever grow; a wrap is a change like any other).
enum { BUSY_LOAD = 1, BUSY_VIDEO = 2, BUSY_NET = 4 };
struct Busy {
    bool primed = false;
    unsigned long long fs0 = 0;
    unsigned vdec0 = 0, net0 = 0;
    struct Sample { long long t; unsigned long long bytes; };
    Sample ring[64] = {};
    int ri = 0;
    long long load_until = -1, video_until = -1, net_until = -1;

    // The bytes read within the last second, this look's included.
    unsigned long long last_second(long long now) const
    {
        unsigned long long sum = 0;
        for (const Sample& s : ring)
            if (s.bytes && now - s.t < 1000 && now >= s.t) sum += s.bytes;
        return sum;
    }

    int update(long long now, unsigned long long fs, unsigned vdec, unsigned net)
    {
        if (!primed) {
            primed = true;
            fs0 = fs; vdec0 = vdec; net0 = net;
            return 0;
        }
        ring[ri] = Sample{now, fs - fs0};
        ri = (ri + 1) % (int)(sizeof ring / sizeof ring[0]);
        if (last_second(now) > kLoadBytes) load_until = now + kLoadHoldMs;
        if (vdec != vdec0) video_until = now + kVideoHoldMs;
        if (net != net0) net_until = now + kNetHoldMs;
        fs0 = fs; vdec0 = vdec; net0 = net;
        return (now < load_until ? BUSY_LOAD : 0) | (now < video_until ? BUSY_VIDEO : 0) | (now < net_until ? BUSY_NET : 0);
    }
};

// On once the condition has held for `need` ms in a row; off the moment it doesn't.
struct Hold {
    long long since = -1;
    bool on = false;
    bool step(bool cond, long long now, long long need)
    {
        if (!cond) { since = -1; on = false; return false; }
        if (since < 0) since = now;
        if (now - since >= need) on = true;
        return on;
    }
};

// One look: the two requests (menus/pause, background) and why the first is off ("" when on or never wanted).
struct Look {
    bool idle = false, background = false;
    const char* idle_why = "";
    const char* bg_why = "";
};

struct Inputs {
    long long now = 0;
    bool want_menu = false, want_bg = false;
    bool f1_open = false;
    int pause_state = -1;
    long long view_age_ms = -1;
    int replay = -1;
    int busy = 0;                 // Busy::update
    int front = 1;                // 1 this game's window is in front, 0 another one, -1 can't tell (as before)
    long long quiet_ms = 0;       // since the last pad or key (a wheel never moves it)
};

struct Decider {
    Hold idle_hold, bg_hold;
    int front = 1;

    Look step(const Inputs& in)
    {
        Look o;
        if (in.front >= 0) front = in.front;
        const char* busy_why = in.busy & BUSY_NET ? "network: a LAN room or an online party"
                             : in.busy & BUSY_LOAD ? "loading" : in.busy & BUSY_VIDEO ? "a video" : "";
        // menus and the pause screen
        const Screen sc = screen_of(in.pause_state, in.view_age_ms, in.replay);
        bool idle_cond = in.want_menu && !in.f1_open && !in.busy && (sc == SCREEN_PAUSE || sc == SCREEN_MENU);
        o.idle = idle_hold.step(idle_cond, in.now, kIdleOnAfterMs);
        o.idle_why = !in.want_menu ? "" : in.f1_open ? "the in-game menu is open" : in.busy ? busy_why
                   : sc == SCREEN_RACE ? "a race" : sc == SCREEN_UNKNOWN ? "can't tell" : "";
        // the window in the background with nobody at the controls. Never in a race on the screen (a replay aside) or
        // where the screen can't be told: quiet_ms counts pads and keys only, a wheel or mouse steering never moves
        // it, so a race driven with a wheel while another window has the focus looked like nobody playing (rev2).
        const bool race_on = (sc == SCREEN_RACE && in.replay != 1) || sc == SCREEN_UNKNOWN;
        bool bg_cond = in.want_bg && !in.f1_open && !in.busy && !race_on && !front && in.quiet_ms >= kQuietMs;
        o.background = bg_hold.step(bg_cond, in.now, 0);
        o.bg_why = !in.want_bg ? "" : in.f1_open ? "the in-game menu is open" : in.busy ? busy_why
                 : race_on ? (sc == SCREEN_UNKNOWN ? "can't tell a race from a menu" : "a race")
                 : front ? "the window is in front" : in.quiet_ms < kQuietMs ? "someone plays" : "";
        return o;
    }
};

}  // namespace idlerate
