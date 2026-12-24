// gt5_extradetail.h - when a race may have more than a PS3 drew while it runs (trees in the mirrors, smoke): the rule of
// gt5_extradetail.cpp on its own, for linux/test_extradetail.cpp.
#pragma once

struct gt5_extradetail_rule {
    static constexpr int kSteps = 3;
    struct limits {
        // Room to go one step up: how much of the time the card may work, and how much of a processor the busiest
        // thread. What a step costs isn't known before, so a part of each stays free.
        float card_up, busy_up;
        // Above these a step is taken back before frames are lost.
        float card_most, busy_most;
        int settle;                                // seconds at a step before the next
        int wait;                                  // seconds without a step up after lost frames; doubles each time
        int floor;                                 // the least the race's highest step can fall to by that
    };
    // The trees cost all the time, and the thread times come every 5 seconds.
    static constexpr limits kTrees = {0.65f, 60.0f, 0.85f, 80.0f, 12, 45, 0};
    // Smoke costs only while there is some, and nearly only the card; most cards also run at a lower clock while they
    // have time to spare, so 70 % is less than it looks (#199: 68 % on an RTX 2080 Super, a third of a processor).
    static constexpr limits kSmoke = {0.80f, 80.0f, 0.92f, 92.0f, 4, 15, 1};

    limits lim = kTrees;
    int step = 0;
    int top = kSteps;                              // the highest step this race may reach
    int good = 0;                                  // seconds with every frame shown and room for more
    int wait = 0;                                  // seconds left without a step up
    int fails = 0;                                 // times frames were lost with extra detail on
    bool in_race = false;
    const char* why = "";                          // of the last change, for the log

    struct second {                                // what the last second looked like
        bool race;                                 // a race view was drawn all the time
        bool allowed;                              // the settings leave it to the rule, and the game runs at 60
        float shown;                               // frames shown for each refresh of 60 Hz: 1 = all
        float card;                                // the share of the second the card worked, below 0: not known
        float busy;                                // the busiest thread, 100 = one processor, below 0: not known
        float pool = -1.0f;                        // how full the memory for drawing commands got, 1 = full, below 0: not known
    };

    // Once a second. Returns true when the step changed.
    bool tick(const second& s)
    {
        const int was = step;
        if (!s.race || !s.allowed) {
            // Every race starts at the game's own. What lost frames taught stays: the wait, not the top.
            if (in_race) { in_race = false; top = kSteps; }
            step = 0; good = 0;
            why = s.race ? "a setting says so, or the game runs at 30" : "no race on the screen";
            return step != was;
        }
        in_race = true;
        if (wait > 0) wait--;
        const bool lost = s.shown < 0.965f;        // more than two frames of the second
        if (lost) {
            good = 0;
            if (step > 0) {
                top = step - 1 > lim.floor ? step - 1 : lim.floor;
                step = 0;                          // back at once: the race comes first
                wait = lim.wait << (fails < 5 ? fails : 5);
                fails++;
                why = "frames were lost";
            }
            return step != was;
        }
        const bool known = s.card >= 0.0f && s.busy >= 0.0f;
        if (step > 0 && s.pool > 0.8f) {           // more trees need more drawing commands: at once, full means a missing car
            step--;
            top = step > lim.floor ? step : lim.floor;
            good = over = 0;
            why = "the memory for drawing commands is nearly full";
            return true;
        }
        if (step > 0 && (!known || s.card > lim.card_most || s.busy > lim.busy_most)) {
            if (++over >= 3) {                     // three seconds in a row, not one moment
                over = 0;
                step--;
                top = step;
                good = 0;
                why = !known ? "no load figures" : s.card > lim.card_most ? "the graphics card is nearly full" : "the processor is nearly full";
            }
            return step != was;
        }
        over = 0;
        if (!known || s.card > lim.card_up || s.busy > lim.busy_up || s.pool > 0.55f) { good = 0; return false; }
        if (++good < lim.settle || wait > 0 || step >= top) return false;
        good = 0;
        step++;
        why = "time to spare";
        return true;
    }

private:
    int over = 0;
};
