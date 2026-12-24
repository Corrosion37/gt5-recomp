// gt5_autoquality.h - what "Automatic" chooses while a track loads: the size of the shadows, of the reflections in the cars'
// paint, and the detail distance. The rules of gt5_autoquality.cpp on their own, for linux/test_autoquality.cpp.
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>

// What the races since the last choice showed, second by second.
struct gt5_race_measure {
    static constexpr int kSeconds = 45;            // of racing before anything is decided
    static constexpr int kKnown = 10;              // of them with a card time, or a thread time
    int raced = 0, lost = 0, card_n = 0, thread_n = 0;
    int card_in[21] = {}, thread_in[21] = {};      // seconds by the share the card, and the busiest thread, worked; 5 % each
    float pool = -1.0f;                            // the fullest the memory for drawing commands got, 1 = full; below 0: not known

    // shown: frames shown of those due. card: the share of the second the card worked, busy: the busiest thread, 1 = one
    // processor; below 0: not known.
    void second(float shown, float card, float busy, float full)
    {
        const auto at = [](float v) { const int k = (int)(v * 20.0f); return k < 20 ? k : 20; };
        raced++;
        if (shown < 0.965f) lost++;
        if (card >= 0.0f) { card_n++; card_in[at(card)]++; }
        if (busy >= 0.0f) { thread_n++; thread_in[at(busy)]++; }
        if (full > pool) pool = full;
    }
    static float tenth(const int (&in)[21], int n)  // the share in the busiest tenth of those seconds, below 0: not known
    {
        if (n < kKnown) return -1.0f;
        int left = n / 10;
        for (int k = 20; k > 0; k--)
            if ((left -= in[k]) < 0) return (float)(k + 1) * 0.05f;
        return 0.05f;
    }
    float card() const { return tenth(card_in, card_n); }
    float thread() const { return tenth(thread_in, thread_n); }
    bool enough() const { return raced >= kSeconds; }
    bool many_lost() const { return lost * 10 >= raced; }
    bool few_lost() const { return lost * 20 <= raced; }
};

// What was too much is tried again after 30 good races, then after 60, then after 100, never later: one bad evening (a stream beside the
// game, new shaders) must not hold a fast PC down. Five good races with it, and the count goes down by one.
struct gt5_try_again {
    int wait = 0, times = 0, good = 0, at = 0;     // at: what was too much, a step or a rate
    void failed(int what)
    {
        static const int races[3] = {30, 60, 100};
        if (times < 3) times++;
        wait = races[times - 1];
        good = 0;
        at = what;
    }
    bool good_race(int now)                        // a race went well at `now`. true: nothing has to wait any more
    {
        if (wait) return --wait == 0;
        if (times && now >= at && ++good >= 5) { times--; good = 0; }
        return true;
    }
    bool sound(int most) const { return wait >= 0 && wait <= 100 && times >= 0 && times <= 3 && good >= 0 && good < 5 && at >= 0 && at <= most; }
};

struct gt5_autoquality_rule {
    struct sizes {
        int shadows;                               // 0 Standard, 1 High, 2 Ultra
        int reflections;                           // 1, 2, 4 times the game's size
        bool operator!=(const sizes& o) const { return shadows != o.shadows || reflections != o.reflections; }
    };
    // A step up draws one of the pictures at four times its points. What that costs isn't known before: nearly half of
    // the card's time has to be free, nine seconds of ten.
    static constexpr float kUp = 0.55f, kDown = 0.75f;

    bool shadows = false, reflections = false;     // which of the two are on Automatic
    int first = 1;                                 // the reflections' size on this card before any race: 1 or 2 (first_for)
    int step = 0, top = 0;                         // top: the highest step that may be tried now
    gt5_try_again again;
    bool went_up = false;                          // the last decision was a step up
    const char* why = "";

    // Twice the size is a million and a half more points a picture, simply lit, and 26 MB: nothing to a card with 6 GB of
    // its own. A smaller or a shared one has to show that it has the time first.
    static int first_for(unsigned own_mb, bool shared) { return !shared && own_mb >= 5500u ? 2 : 1; }

    int start() const { return shadows ? (reflections && first > 1 ? 2 : 1) : (reflections && first > 1 ? 1 : 0); }
    int steps() const { return shadows && reflections ? 5 : shadows || reflections ? 3 : 0; }
    sizes now() const
    {
        static const sizes both[5] = {{0, 1}, {1, 1}, {1, 2}, {2, 2}, {2, 4}};
        if (shadows && reflections) return both[step];
        if (shadows) return {step, 1};
        if (reflections) return {1, 1 << step};
        return {1, 1};
    }
    // At every change of a setting that counts: what was measured may no longer be so, and a step that was too much may fit now.
    void settings(bool with_shadows, bool with_reflections)
    {
        if (with_shadows != shadows || with_reflections != reflections) {
            shadows = with_shadows;
            reflections = with_reflections;
            step = start();
        }
        top = steps() ? steps() - 1 : 0;
        again = gt5_try_again();
        went_up = false;
    }
    // A track loads. Returns true when the sizes change.
    bool load(const gt5_race_measure& m)
    {
        if (!steps() || !m.enough()) { why = "too little raced to tell"; return false; }
        const float b = m.card();
        const bool many = m.many_lost();
        const int was = step;
        if (m.few_lost() && again.good_race(step) && top < steps() - 1) top++;
        if (many && step > 0 && (went_up || b >= kDown)) {
            again.failed(step);
            step--;
            top = step;
            went_up = false;
            why = "frames were lost";
        } else if (m.few_lost() && step < top && b >= 0.0f && b <= kUp) {
            step++;
            went_up = true;
            why = "the card has time to spare";
        } else {
            went_up = false;
            why = many ? "frames were lost, not for the card's sake" : step >= top ? "as far as it goes" :
                  b < 0.0f ? "the card's time isn't known" : "about right";
        }
        return step != was;
    }
};

// Detail distance on Automatic: one distance for a whole race.
struct gt5_detaildist_rule {
    static constexpr int kSteps = 3;
    static float factor(int step)
    {
        static const float f[kSteps + 1] = {1.0f, 1.3f, 1.6f, 2.0f};
        return f[step < 0 ? 0 : step > kSteps ? kSteps : step];
    }
    // The distance costs the processor more than the card, and commands. Six races in players' logs (23 Dec 2026) had it
    // raised while they ran. First raised at 54 or 55 % of the busiest thread: back within 13 seconds, all three. At 51 % and
    // less: two went to the last step and stayed, the third filled the memory for commands (9 MB then, 24 now) and froze.
    static constexpr float kCard = 0.60f, kThread = 0.50f, kPool = 0.50f;
    static constexpr float kCardMost = 0.80f, kThreadMost = 0.80f, kPoolMost = 0.80f;

    bool on = false;
    int step = 0, top = kSteps;
    gt5_try_again again;
    bool went_up = false;
    const char* why = "";

    void settings(bool automatic) { on = automatic; top = kSteps; again = gt5_try_again(); went_up = false; if (!on) step = 0; }
    // may_rise: no size goes up at the same time (then nobody could tell which of the two was too much).
    bool load(const gt5_race_measure& m, bool may_rise)
    {
        if (!on || !m.enough()) { why = "too little raced to tell"; return false; }
        const float c = m.card(), t = m.thread();
        const bool many = m.many_lost(), full = m.pool > kPoolMost;
        const int was = step;
        if (m.few_lost() && !full && again.good_race(step) && top < kSteps) top++;
        if (step > 0 && (full || (many && (went_up || c >= kCardMost || t >= kThreadMost)))) {
            again.failed(step);
            step--;
            top = step;
            went_up = false;
            why = full ? "the memory for drawing commands was nearly full" : "frames were lost";
        } else if (may_rise && m.few_lost() && step < top && c >= 0.0f && c <= kCard && t >= 0.0f && t <= kThread && m.pool <= kPool) {
            step++;
            went_up = true;
            why = "time to spare";
        } else {
            went_up = false;
            why = many ? "frames were lost, not for its sake" : step >= top ? "as far as it goes" :
                  c < 0.0f || t < 0.0f ? "no load figures" : "about right";
        }
        return step != was;
    }
};

// "Exact screen pixels" on Automatic (LD_RES_FILL unset; libs/video/rsx_full_size.h): the shown part of the picture drawn at the
// window's own pixels, 23 % more of them. On until races lose frames for the card's sake; then off, and on again only when what
// the card needs without it leaves room for more than it was taken away for.
struct gt5_fullsize_rule {
    static constexpr float kFull = 0.80f;          // on: too much when frames are lost and the card worked so much of the time
    static constexpr float kRoom = 0.72f;          // off: enough room when it would work no more than this with it
    static constexpr float kPixels = 0.85f;        // how much of the card's work grows with the pixels
    bool room = true;
    const char* why = "";
    // A track loads. times: how much larger the picture is each way, below 0 while it isn't drawn so (rsx_full_size_now).
    // Returns true when the answer changes.
    bool load(const gt5_race_measure& m, float times)
    {
        const float b = m.card();
        if (!m.enough() || b < 0.0f) { why = "too little raced to tell"; return false; }
        const bool was = room;
        if (times > 0.0f) {
            room = !(m.many_lost() && b >= kFull);
            why = !room ? "frames were lost, the card has no room for it" : m.many_lost() ? "frames were lost, not for the card's sake" : "the card has room for it";
        } else {
            room = !m.many_lost() && b * (1.0f + kPixels * (times * times - 1.0f)) <= kRoom;
            why = room ? "the card has room for it again" : "the card has no room for it";
        }
        return room != was;
    }
};

// What stays from one session to the next: the steps and what was measured since the last choice, for one card and one set
// of settings (key). As text; read() takes nothing that write() can't have written.
struct gt5_autoquality_memory {
    static size_t write(char* b, size_t n, uint32_t key, const gt5_autoquality_rule& s, const gt5_detaildist_rule& d,
                        const gt5_race_measure& m)
    {
        int at = snprintf(b, n, "gt5 measured races, 1. Delete this file to start over.\nkey %08x\nsizes %d %d %d\ndistance %d %d %d\n"
                          "raced %d lost %d card %d thread %d pool %d\n", key, s.step, s.top, s.went_up, d.step, d.top, d.went_up,
                          m.raced, m.lost, m.card_n, m.thread_n, (int)(m.pool * 1000.0f));
        for (int i = 0; i < 42 && at > 0 && (size_t)at < n; i++)
            at += snprintf(b + at, n - (size_t)at, "%d%c", i < 21 ? m.card_in[i] : m.thread_in[i - 21], i % 21 == 20 ? '\n' : ' ');
        if (at > 0 && (size_t)at < n)
            at += snprintf(b + at, n - (size_t)at, "again %d %d %d %d %d %d %d %d\n", s.again.wait, s.again.times, s.again.good, s.again.at, d.again.wait, d.again.times, d.again.good, d.again.at);
        return at > 0 && (size_t)at < n ? (size_t)at : 0;
    }
    static bool read(const char* b, uint32_t key, gt5_autoquality_rule& s, gt5_detaildist_rule& d, gt5_race_measure& m)
    {
        unsigned k = 0;
        int st[3], di[3], r[5], used = 0;
        const char* const p = strchr(b, '\n');
        if (!p || strncmp(b, "gt5 measured races, 1.", 22) ||
            sscanf(p + 1, "key %x sizes %d %d %d distance %d %d %d raced %d lost %d card %d thread %d pool %d%n", &k, &st[0], &st[1],
                   &st[2], &di[0], &di[1], &di[2], &r[0], &r[1], &r[2], &r[3], &r[4], &used) != 12 || k != key) return false;
        const int most = s.steps() ? s.steps() - 1 : 0;
        const auto in = [](int v, int lo, int hi) { return v >= lo && v <= hi; };
        if (!in(st[1], 0, most) || !in(st[0], 0, st[1]) || !in(st[2], 0, 1) || !in(di[1], 0, d.kSteps) || !in(di[0], 0, di[1]) ||
            !in(di[2], 0, 1) || !in(r[0], 0, 1 << 24) || !in(r[1], 0, r[0]) || !in(r[2], 0, r[0]) || !in(r[3], 0, r[0]) ||
            !in(r[4], -1000, 1000)) return false;
        gt5_race_measure got;
        got.raced = r[0]; got.lost = r[1]; got.card_n = r[2]; got.thread_n = r[3]; got.pool = (float)r[4] * 0.001f;
        const char* q = p + 1 + used;
        long long sum[2] = {0, 0};
        for (int i = 0; i < 42; i++) {
            int v, n = 0;
            if (sscanf(q, "%d%n", &v, &n) != 1 || !in(v, 0, r[0])) return false;
            (i < 21 ? got.card_in[i] : got.thread_in[i - 21]) = v;
            sum[i / 21] += v;
            q += n;
        }
        if (sum[0] != got.card_n || sum[1] != got.thread_n) return false;
        gt5_try_again a[2];                        // not in the files of the builds before: what they held down is tried after one good race
        if (sscanf(q, " again %d %d %d %d %d %d %d %d", &a[0].wait, &a[0].times, &a[0].good, &a[0].at, &a[1].wait, &a[1].times, &a[1].good, &a[1].at) != 8 || !a[0].sound(4) || !a[1].sound(4))
            a[0] = a[1] = gt5_try_again();
        s.step = st[0]; s.top = st[1]; s.went_up = st[2] != 0; s.again = a[0];
        if (d.on) { d.step = di[0]; d.top = di[1]; d.went_up = di[2] != 0; d.again = a[1]; }
        m = got;
        return true;
    }
};

// gt5_extradetail.cpp, once a second on the refresh thread: was a race on the screen all that second, the pictures shown of 60 a second
// (2 = 120 a second), and the figures above.
void gt5_autoquality_second(bool race, float shown, float card, float busy, float pool);
// The same thread, at every beat. Returns 0 when nothing is on Automatic.
int gt5_autoquality_beat(void);
// How far out the detailed models go, times the game's distance. Changes while a track loads, or when the player changes a setting.
float gt5_autoquality_distance(void);
// Writes a text file in the game's folder on a thread of its own; false while the one before is still being written.
bool gt5_measured_keep(const char* file, const std::string& text);
// The descriptor of the function that starts a track's loading in the loaded executable, 0 if not found.
uint32_t gt5_autoquality_find(void);
