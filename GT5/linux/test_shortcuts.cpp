// test_shortcuts.cpp - src/menu/gt5_shortcuts.h without the game: what a press of Select and a button does, and what the game
// sees of it. Build: clang++ -std=c++20 -I../src/menu test_shortcuts.cpp; prints "0 wrong".
#include <stdio.h>
#include "gt5_shortcuts.h"
using namespace gt5m;

static int wrong;
static void is(const char* what, int got, int want) { if (got != want) { wrong++; printf("WRONG %s: %d, not %d\n", what, got, want); } }
enum { SEL = 1, R3 = 4, START = 8, UP = 16, RIGHT = 32, DOWN = 64, LEFT = 128, L1 = 1 << 10, TRI = 1 << 12, CROSS = 1 << 14 };

int main()
{
    const ShortcutMap off = shortcut_map(""), on = shortcut_map("1"), own = shortcut_map("right:none, cross:SongNext,l1:autopilot,select:hud,start:hud,left:nonsense");
    is("nothing chosen", off.on, 0); is("0", shortcut_map("0").on, 0); is("off", shortcut_map("Off").on, 0); is("none", shortcut_map("none").on, 0); is("on", on.on, 1);
    is("right", on.at[5], SC_SONG_NEXT); is("the throttle is free", on.at[14], SC_NONE);
    is("own: right", own.at[5], SC_NONE); is("own: cross", own.at[14], SC_SONG_NEXT); is("own: l1", own.at[10], SC_AUTOPILOT);
    is("own: select stays", own.at[0], SC_NONE); is("own: start stays", own.at[3], SC_NONE); is("own: an unknown word", own.at[7], SC_SONG_PREV);
    is("own: the rest", own.at[12], SC_FREECAM);

    ShortcutHand h;
    unsigned long long t = 1000;
    ShortcutStep r;
    const auto at = [&](const ShortcutMap& m, unsigned b, int ms, bool can = true) { t += (unsigned)ms; r = shortcut_step(h, m, (unsigned short)b, t, can); return r; };
    const auto seen = [&](unsigned b) { return (int)(((b & ~(unsigned)r.hide) | r.press) & 0xFFFF); };

    // off: nothing is held back
    at(off, SEL, 8); is("off: Select", seen(SEL), SEL); at(off, SEL | RIGHT, 8); is("off: both", seen(SEL | RIGHT), SEL | RIGHT); is("off: does nothing", r.act, 0); at(off, 0, 8);

    // a short press of Select: the game gets it once it is up, for a moment
    at(on, SEL, 8); is("held back", seen(SEL), 0);
    at(on, SEL, 100); is("still", seen(SEL), 0); is("no list yet", r.list, 0);
    at(on, 0, 8); is("then it comes", seen(0), SEL); at(on, 0, 110); is("long enough", seen(0), SEL); at(on, 0, 30); is("and goes", seen(0), 0);

    // held long: the list, and no press
    at(on, SEL, 8); at(on, SEL, 500); is("the list", r.list, 1); at(on, 0, 8); is("no press after it", seen(0), 0); is("the list goes", r.list, 0);

    // with a button, the throttle down all the time
    at(on, CROSS, 8); at(on, CROSS | SEL, 8); is("the throttle stays", seen(CROSS | SEL), CROSS);
    at(on, CROSS | SEL | RIGHT, 50); is("next song", r.act, SC_SONG_NEXT); is("the game sees the throttle alone", seen(CROSS | SEL | RIGHT), CROSS);
    at(on, CROSS | SEL | RIGHT, 8); is("once", r.act, 0);
    at(on, CROSS | RIGHT, 8); is("Select let go first: the button is still ours", seen(CROSS | RIGHT), CROSS); is("no press of Select", r.press, 0);
    at(on, CROSS, 8); at(on, CROSS | RIGHT, 8); is("pressed again it is the game's", seen(CROSS | RIGHT), CROSS | RIGHT); at(on, 0, 8);

    // several in one go
    at(on, SEL, 8); at(on, SEL | UP, 8); is("up", r.act, SC_LIGHTS_UP); at(on, SEL, 8); at(on, SEL | UP, 8); is("up again", r.act, SC_LIGHTS_UP);
    at(on, SEL | UP | TRI, 8); is("another", r.act, SC_FREECAM); at(on, 0, 8); is("nothing left", seen(0), 0);

    // Select + Start is the menu's: Start comes through, Select makes no press
    at(on, SEL, 8); at(on, SEL | START, 8); is("Start", seen(SEL | START), START); is("no act", r.act, 0); at(on, 0, 8); is("no press", r.press, 0);
    // a button without a job goes to the game
    at(on, SEL, 8); at(on, SEL | CROSS, 8); is("the throttle with Select down", seen(SEL | CROSS), CROSS); at(on, 0, 8); is("Select was pressed all the same", r.press, SEL); at(on, 0, 200);

    // the menu opens and closes with Select down: nothing until it is up
    at(on, SEL, 8); at(on, SEL, 8, false); at(on, SEL, 8); is("not before it is up", seen(SEL), SEL); at(on, SEL | RIGHT, 8); is("no act then", r.act, 0);
    at(on, 0, 8); is("no press then", r.press, 0); at(on, SEL, 8); at(on, SEL | LEFT, 8); is("and works again", r.act, SC_SONG_PREV); at(on, 0, 8);
    printf("%d wrong\n", wrong);
    return wrong != 0;
}
