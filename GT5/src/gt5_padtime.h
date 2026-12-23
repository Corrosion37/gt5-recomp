// gt5_padtime.h - when the controller is read: the rule of gt5_padtime.cpp on its own, for linux/test_padtime.cpp.
#pragma once
#include <stdint.h>

// All times in microseconds. `ask` is called once a refresh, when the game's controller thread is about to sleep before
// it reads the controllers: how long to sleep instead.
struct gt5_padtime_rule {
    static constexpr float kBase = 1000.0f;    // for what follows the read and the thread that waits for it
    static constexpr float kLeast = 1500.0f;   // never closer to the refresh than this
    static constexpr float kStart = 3000.0f;   // lateness taken for granted at first: the change comes in over seconds
    static constexpr float kFade = 0.9990f;    // a late read counts for less with every refresh: half after 12 seconds

    uint64_t planned = 0;      // when the last read should have started, 0: the game's own sleep was kept or none yet
    float late = kStart;       // the most a read finished after it was planned, fading
    float before = 0.0f;       // how long before the refresh the next read is planned (for the log)

    // now: any clock; to_beat: until the next refresh, 0 = not known; own: the sleep the game asks for;
    // read_at: when the last read of the controllers ended (the clock of `now`), 0 = never.
    uint64_t ask(uint64_t now, uint32_t to_beat, uint64_t own, uint64_t read_at)
    {
        late *= kFade;
        if (planned && read_at > planned && read_at - planned < 100000 && (float)(read_at - planned) > late)
            late = (float)(read_at - planned);
        planned = 0;
        // Not known, the refresh is nearly here, or this is no 60 Hz refresh: the game's own sleep.
        if (!to_beat || to_beat > 25000 || to_beat <= own) { before = 0.0f; return own; }
        float gap = kBase + late * 1.5f;
        if (gap < kLeast) gap = kLeast;
        uint64_t us = (float)to_beat > gap ? to_beat - (uint64_t)gap : 0;
        if (us < own) us = own;                // never earlier than the game does it
        planned = now + us;
        before = (float)(to_beat - us);
        return us;
    }
};

struct gt5_padtime_site { uint32_t ret; };     // the address the controller thread's sleep returns to, 0: not found
gt5_padtime_site gt5_padtime_find(void);
