// gt5_driven.h - does the player drive? The rule of the F1 menu's pause and of the port's own displays (pedals, radar, sector times,
// cards, spotter), on its own for linux/test_driven.cpp. gt5_autopilot.cpp feeds it with every update of a player's driver object.
//
//   The race display comes up with the cameras before a race already, and the car moves behind the page before that one. What tells the
//   three apart is the driver object: until the go the game holds the car or its AI has it, in the pits and after the finish too.
//
//   hands     the controller has the car now, or the autopilot the player switched on: the menu may pause the race
//   show      hands, once in this race: the displays are there, and stay through a pit stop
//
// Two players on one screen have a driver each: one of them is enough.
#pragma once

#include <stdint.h>

struct gt5_driven {
    static constexpr double kSettle = 0.4;         // a car changes hands now and then for a moment while a race loads
    static constexpr double kFresh = 0.3;          // no update for so long: paused, or gone
    static constexpr double kGap = 1.0;            // ... and after so long it is another race, or the same one after a pause

    struct car {
        uint32_t self = 0;
        double seen = -100.0;                      // its last update
        double since = -1.0;                       // since when the player has it; below 0: it is held, or the game's AI has it
        bool had = false;                          // the player had it in this race
    } cars[16];                                    // (as many as a race has cars: in a room each player may have one)

    // An update of the driver `self`. mine: neither held nor driven by the game's AI. display: the race display is on the screen.
    void update(uint32_t self, double now, bool mine, bool display)
    {
        car* c = &cars[0];
        for (car& i : cars) {
            if (i.self == self) { c = &i; break; }
            if (i.seen < c->seen) c = &i;
        }
        if (c->self != self || now - c->seen > kGap) *c = car();
        c->self = self;
        c->seen = now;
        if (!display) c->had = false;
        if (!mine || !display) c->since = -1.0;
        else if (c->since < 0.0) c->since = now;
        if (c->since >= 0.0 && now - c->since >= kSettle) c->had = true;
    }
    bool hands(double now) const
    {
        for (const car& c : cars) if (now - c.seen < kFresh && c.since >= 0.0 && c.seen - c.since >= kSettle) return true;
        return false;
    }
    bool show(double now) const
    {
        for (const car& c : cars) if (now - c.seen < kGap && c.had) return true;
        return false;
    }
};
