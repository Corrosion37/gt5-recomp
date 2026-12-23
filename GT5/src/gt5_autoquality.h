// gt5_autoquality.h - Shadows and Car reflections on Automatic: the rule of gt5_autoquality.cpp on its own, for
// linux/test_autoquality.cpp.
#pragma once

#include <stdint.h>

struct gt5_autoquality_rule {
    struct sizes {
        int shadows;                               // 0 Standard, 1 High, 2 Ultra
        int reflections;                           // 1, 2, 4 times the game's size
        bool operator!=(const sizes& o) const { return shadows != o.shadows || reflections != o.reflections; }
    };
    static constexpr int kSeconds = 45;            // of racing before anything is decided
    static constexpr int kOwn = 10;                // of them at the game's own detail distance
    // A step up draws one of the pictures at four times its points. What that costs isn't known before: nearly half of
    // the card's time has to be free, nine seconds of ten.
    static constexpr float kUp = 0.55f, kDown = 0.75f;

    bool shadows = false, reflections = false;     // which of the two are on Automatic
    int step = 0, top = 0;                         // top: the highest step still tried
    bool went_up = false;                          // the last decision was a step up
    int raced = 0, own = 0, lost = 0;              // seconds since the last decision; own: with a card time in them
    int busy_in[21] = {};                          // those by the card's share of them, 5 % each
    const char* why = "";

    int steps() const { return shadows && reflections ? 5 : shadows || reflections ? 3 : 0; }
    sizes now() const                              // both start at what they are when unset
    {
        static const sizes both[5] = {{0, 1}, {1, 1}, {1, 2}, {2, 2}, {2, 4}};
        if (shadows && reflections) return both[step];
        if (shadows) return {step, 1};
        if (reflections) return {1, 1 << step};
        return {1, 1};
    }
    void forget()
    {
        raced = own = lost = 0;
        for (int& n : busy_in) n = 0;
    }
    // At every change of a setting: what was measured may no longer be so, and a step that was too much may fit now.
    void settings(bool with_shadows, bool with_reflections)
    {
        if (with_shadows != shadows || with_reflections != reflections) {
            shadows = with_shadows;
            reflections = with_reflections;
            step = shadows ? 1 : 0;
        }
        top = steps() ? steps() - 1 : 0;
        went_up = false;
        forget();
    }
    // A second of a race. own_detail: the detail distance was the game's own (gt5_extradetail.cpp takes what is free, so
    // its seconds say nothing about it). shown: frames shown of those due. card: the share of it the card worked, below 0
    // not known.
    void second(bool own_detail, float shown, float card)
    {
        raced++;
        if (shown < 0.965f) lost++;
        if (!own_detail || card < 0.0f) return;
        own++;
        const int k = (int)(card * 20.0f);
        busy_in[k < 20 ? k : 20]++;
    }
    float busy() const                             // the card's share in the busiest tenth of those seconds, below 0: not known
    {
        if (own < kOwn) return -1.0f;
        int left = own / 10;
        for (int k = 20; k > 0; k--)
            if ((left -= busy_in[k]) < 0) return (float)(k + 1) * 0.05f;
        return 0.05f;
    }
    // A track loads. Returns true when the sizes change.
    bool load()
    {
        if (!steps() || raced < kSeconds) { why = "too little raced to tell"; return false; }
        const float b = busy();
        const bool many = lost * 10 >= raced, few = lost * 20 <= raced;
        const int was = step;
        if (many && step > 0 && (went_up || b >= kDown)) {
            step--;
            top = step;                            // not tried again until a setting changes
            went_up = false;
            why = "frames were lost";
        } else if (few && step < top && b >= 0.0f && b <= kUp) {
            step++;
            went_up = true;
            why = "the card has time to spare";
        } else {
            went_up = false;
            why = many ? "frames were lost, not for the card's sake" : step >= top ? "as far as it goes" :
                  b < 0.0f ? "the card's time isn't known" : "about right";
        }
        forget();
        return step != was;
    }
};

// gt5_extradetail.cpp, once a second on the refresh thread: was a race on the screen all that second, and the three above.
void gt5_autoquality_second(bool race, bool own_detail, float shown, float card);
// The same thread, at every beat. Returns 0 when neither setting is on Automatic.
int gt5_autoquality_beat(void);
// The descriptor of the function that starts a track's loading in the loaded executable, 0 if not found.
uint32_t gt5_autoquality_find(void);
