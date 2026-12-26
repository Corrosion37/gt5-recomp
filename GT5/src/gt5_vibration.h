// gt5_vibration.h - what the log says about the game's vibration: see gt5_vibration.cpp. No game memory in here.
#pragma once

#include <cstdio>

namespace gt5_vib {

// Told once a physics step (60 a second) about one player's car; true when there is a line to write.
struct Tracker {
    enum { NONE, FULL, FADING, LOW } state = FULL;
    unsigned low_steps = 0, lost_steps = 0, minute = 0;
    unsigned in_full = 0, in_fading = 0, in_low = 0, in_none = 0;
    unsigned long long asked = 0, given = 0;
    bool lost = false, drove = false;

    // reached: the feedback came to the controller's port. level: what is sent, count and strength: the limiter's.
    bool step(bool reached, unsigned level, unsigned count, unsigned strength, char* out, size_t cap)
    {
        const bool gone = !reached || strength == 0;
        if (gone) {
            in_none++;
            if (++lost_steps == 60 && drove && !lost) {
                lost = true;
                snprintf(out, cap, "the game sends this car's vibration nowhere now (%s)",
                         !reached ? "not to the controller: after a race, in a menu, or driven by the computer"
                                  : "it counts as not driven by the player");
                state = NONE;
                return true;
            }
            return false;
        }
        lost_steps = 0;
        const unsigned want = level * 128 / strength;                 // before the limiter, a little low from rounding
        drove = drove || level;
        asked += want > 255 ? 255 : want;
        given += level;
        // a hard bump's full strength doesn't end anything, so the count decides
        const auto now = count > 420 ? LOW : count > 300 ? FADING : FULL;
        (now == LOW ? in_low : now == FADING ? in_fading : in_full)++;
        bool line = false;
        if (lost) {
            lost = false;
            snprintf(out, cap, "the game sends this car's vibration to the controller again");
            line = true;
        } else if (now == LOW && state != LOW) {
            low_steps = 0;
            snprintf(out, cap, "long vibration (over 48 of 255, no pause of half a second): the game itself has turned it "
                               "down to an eighth (%u instead of %u)", level, want > 255 ? 255 : want);
            line = true;
        } else if (state == LOW && now != LOW) {
            snprintf(out, cap, "the game gives the full strength again after %u.%u s at an eighth (%s)", low_steps / 60,
                     low_steps % 60 / 6, count ? "a kerb" : "a pause");
            line = true;
        }
        if (now == LOW) low_steps++;
        state = now;
        if (++minute >= 3600 && !line) {
            const unsigned n = in_full + in_fading + in_low;
            snprintf(out, cap, "in the last minute of driving: %llu of 255 worked out, %llu sent on average; full strength %u%%, "
                               "fading %u%%, an eighth %u%% of the time", asked / n, given / n, in_full * 100 / n,
                     in_fading * 100 / n, in_low * 100 / n);
            minute = in_full = in_fading = in_low = in_none = 0;
            asked = given = 0;
            line = true;
        }
        return line;
    }
};

}  // namespace gt5_vib
