// gt5_shortcuts.h - the port's own actions on a controller: Select held, then a button (GT5_PAD_SHORTCUTS; KDBNR78, 30 Dec 2026).
//
// "" off; "1" on with the buttons below; or a list that changes them, "right:songnext,l1:none". While it is on the game gets
// Select when it is let go, if nothing else was pressed meanwhile and it wasn't held long: a short press does what it always
// did, a moment later. A button pressed while Select is down is the port's until it is let go; one that was down before stays
// the game's (the throttle). Start isn't touched: Select + Start opens the menu.
// Nothing here draws or acts: gt5_menu.cpp does, GT5/linux/test_shortcuts.cpp runs it alone.
#pragma once

#include <ctype.h>
#include <string.h>

namespace gt5m {

enum Shortcut { SC_NONE, SC_SONG_NEXT, SC_SONG_PREV, SC_LIGHTS_UP, SC_LIGHTS_DOWN, SC_FREECAM, SC_HUD, SC_RADAR, SC_SHOT, SC_REC, SC_SPOTTER, SC_AUTOPILOT, SC_KINDS };
static const char* const k_sc_word[SC_KINDS] = { "none", "songnext", "songprev", "lightsup", "lightsdown", "freecam", "hud", "radar", "screenshot", "record", "spotter", "autopilot" };
// CELL_PAD_CTRL_*, by bit
static const char* const k_sc_button[16] = { "select", "l3", "r3", "start", "up", "right", "down", "left", "l2", "r2", "l1", "r1", "triangle", "circle", "cross", "square" };
enum { SC_SELECT = 1 << 0, SC_START = 1 << 3 };
enum { SC_TAP_MS = 450, SC_PRESS_MS = 130 };      // held longer than the first it was no press; how long the game then sees one

struct ShortcutMap { bool on = false; unsigned char at[16] = {}; };

inline ShortcutMap shortcut_map(const char* text)
{
    ShortcutMap m;
    if (!text) return m;
    const auto is = [text](const char* word) { const char* p = text; while (*p && tolower((unsigned char)*p) == *word) p++, word++; return !*p && !*word; };
    if (is("") || is("0") || is("off") || is("no") || is("none")) return m;
    m.on = true;
    m.at[5] = SC_SONG_NEXT; m.at[7] = SC_SONG_PREV; m.at[4] = SC_LIGHTS_UP; m.at[6] = SC_LIGHTS_DOWN;
    m.at[12] = SC_FREECAM; m.at[13] = SC_HUD; m.at[10] = SC_RADAR; m.at[11] = SC_SHOT; m.at[2] = SC_REC;
    char w[2][24];
    for (const char* p = text; *p;) {
        int side = 0, n = 0;
        w[0][0] = w[1][0] = 0;
        for (; *p && *p != ',' && *p != ';'; p++) {
            if (*p == ':' || *p == '=') { side = 1; n = 0; continue; }
            if (*p == ' ' || n >= 23) continue;
            w[side][n++] = (char)tolower((unsigned char)*p);
            w[side][n] = 0;
        }
        if (*p) p++;
        for (int b = 0; b < 16; b++)
            if (!strcmp(w[0], k_sc_button[b]) && !((SC_SELECT | SC_START) >> b & 1))
                for (int k = 0; k < SC_KINDS; k++) if (!strcmp(w[1], k_sc_word[k])) m.at[b] = (unsigned char)k;
    }
    return m;
}

struct ShortcutHand {
    bool held = false, used = false;             // Select is down since t0; it did something meanwhile
    bool wait = false;                           // down, but not to be looked at until it is up again
    unsigned long long t0 = 0, press_until = 0;
    unsigned short was = 0, shut = 0;            // the last report; the buttons that are the port's until they are up
};
struct ShortcutStep { unsigned short hide = 0, press = 0; int act = SC_NONE; bool list = false; };

// One report of the controller. can: the game has it (no menu, no dialog in front).
inline ShortcutStep shortcut_step(ShortcutHand& h, const ShortcutMap& m, unsigned short buttons, unsigned long long now, bool can)
{
    ShortcutStep r;
    const unsigned short fresh = (unsigned short)(buttons & ~h.was);
    const bool down = (buttons & SC_SELECT) != 0;
    h.was = buttons;
    h.shut &= buttons;
    if (!m.on || !can) { h.held = false; h.press_until = 0; h.wait = down; r.hide = m.on ? h.shut : (unsigned short)0; return r; }
    if (h.wait && !down) h.wait = false;
    if (down && !h.held && !h.wait) { h.held = true; h.used = false; h.t0 = now; }
    if (h.held && down) {
        r.hide |= SC_SELECT;
        for (int b = 0; b < 16; b++) {
            if (!(fresh >> b & 1) || (1 << b) == SC_SELECT) continue;
            if ((1 << b) == SC_START) { h.used = true; continue; }
            if (!m.at[b]) continue;
            h.used = true;
            h.shut |= (unsigned short)(1 << b);
            r.act = m.at[b];
        }
        r.list = now - h.t0 >= SC_TAP_MS;
    } else if (h.held) {
        h.held = false;
        if (!h.used && now - h.t0 < SC_TAP_MS) h.press_until = now + SC_PRESS_MS;
    }
    r.hide |= h.shut;
    if (now < h.press_until) r.press = SC_SELECT;
    return r;
}

}  // namespace gt5m
