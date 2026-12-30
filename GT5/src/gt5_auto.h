// gt5_auto.h - what is on Automatic and goes by how earlier races ran: resolution, shadows, reflections in the cars' paint, exact
// screen pixels, detail distance, texture filtering, smoke, more samples than pixels. The rule of gt5_auto.cpp on its own, for
// linux/test_auto.cpp. In two sentences:
//
//   The picture starts at what suits the graphics card; it gets less only after races that didn't hold 60 pictures a second,
//   and gets that back when there is time for it at 60.
//   More than that is drawn only while the PC shows the screen's full rate with time to spare.
//
// So a rate above 60 never costs any of the picture, and no extra costs any of the rate. Decided while a track loads.
//
// All of it is one ladder (ladder()), from the least to the most. A race says how long the card needs for a picture; what it needs
// on another rung is known roughly (cost()), so it goes up or down as many rungs as that takes, at once. Three things keep it calm:
//   - pictures lost while neither the card nor a thread was at its limit (shaders being made) say nothing
//   - one bad race after two good ones says nothing (another program was busy)
//   - a rung that was too much isn't tried again for 100 races, unless the PC turns out much faster than it was then
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "rsx_auto_res.h"                          // libs/video: the steps of the resolution

// The seconds of racing since the last decision.
struct gt5_auto_measure {
    static constexpr int kSeconds = 45;            // before anything is decided
    int raced = 0, lost = 0, missed = 0;           // seconds: all; with pictures missing of 60 a second; of the screen's rate
    float pool = -1.0f;                            // the fullest the memory for drawing commands got, 1 = full; below 0: not known
    struct tenths {                                // seconds by a share of the time, 5 % each
        int in[41] = {}, n = 0;
        void add(float share) { if (share >= 0.0f) { n++; in[share <= 0.05f ? 0 : share < 2.0f ? (int)ceilf(share * 20.0f - 0.001f) - 1 : 40]++; } }
        float busiest() const                      // in the busiest tenth of them; below 0: not known
        {
            if (n < 10) return -1.0f;
            int left = n / 10;
            for (int i = 40; i > 0; i--) if ((left -= in[i]) < 0) return (float)(i + 1) * 0.05f;
            return 0.05f;
        }
    } card60, card, thread;                        // the card for 60 pictures a second; the card and the busiest thread as they were
    // of60, full: the pictures shown, 1 = 60 a second, 1 = the screen's rate. The others: shares of the second, below 0 = not known.
    void second(float of60, float full, float card_worked, float busiest, float commands)
    {
        raced++;
        if (of60 < 0.965f) lost++;
        if (full < 0.965f) missed++;
        card60.add(card_worked < 0.0f ? -1.0f : card_worked / (of60 > 0.2f ? of60 : 0.2f));
        card.add(card_worked);
        thread.add(busiest);
        if (commands > pool) pool = commands;
    }
    bool enough() const { return raced >= kSeconds; }
};

struct gt5_auto_rule {
    struct plan {
        int lines = 1080;                          // as many as there is time for; the window's height may be less
        int shadows = 1;                           // 0 Standard, 1 High, 2 Ultra
        int reflections = 0;                       // 0, 1, 2: 1, 2, 4 times the game's size; 3: that with the whole track in them
        int exact = 0;                             // 1: the picture at the window's own pixels, 23 % more of them
        int distance = 0;                          // 0 to 3: the detail distance times factor()
        int filter = 2;                            // textures at a slant: 2: 16x, 1: 8x, 0: what the game asks for
        int smoke = 0;                             // 1: large clouds of smoke and dust as fine as the 3D picture
        int finer = 0;                             // a race's 3D view with 1, 1.5, 2 times the window's lines and columns
        bool operator==(const plan& o) const { return !memcmp(this, &o, sizeof o); }
    };
    struct options {                               // what is left to this rule; the rest has the player's value in `p`
        bool lines = false, shadows = false, reflections = false, exact = false, distance = false;
        int top = 1080;                            // the most lines: the window's
        int window = 1080;                         // the picture's height in the window; exact pixels are only for as many lines
        bool filter = false, smoke = false;
        int finer = 0;                             // the most the card has the memory for; 0: not for this rule
        bool any() const { return lines || shadows || reflections || exact || distance || filter || smoke || finer; }
    };
    static float factor(int distance)
    {
        static const float f[4] = {1.0f, 1.3f, 1.6f, 2.0f};
        return f[distance < 0 ? 0 : distance > 3 ? 3 : distance];
    }

    plan p;
    options opt;
    int card_class = 0;                            // 0: graphics that share the computer's memory, cards under 3 GB. 1. 2: from 6 GB. 3: from 10 GB
    static int class_of(unsigned own_mb, bool shared) { return shared || own_mb < 3000u ? 0 : own_mb < 5500u ? 1 : own_mb < 9500u ? 2 : 3; }
    struct { float need = 0.0f; plan at; int races = 0; } failed;   // what was too much, what the card needed there, races it still counts for
    int held = 0, bad = 0;                         // races in a row that went well with this plan, or didn't
    gt5_auto_measure m;
    char why[120] = "nothing measured yet";

    // ---- the ladder ----
    enum { kRungs = 24, kRaces = 100 };
    static constexpr float kFaster = 1.6f;
    // Every plan there is for this PC, the least first. base: the last one that belongs to the start; what comes after it is extra.
    int ladder(plan (&out)[kRungs], int* base) const
    {
        plan q = p;
        int n = 0, v[RSX_AUTO_RES_STEPS];
        const auto rung = [&] { if (!n || !(out[n - 1] == q)) out[n++] = q; };
        const auto up = [&](bool mine, int& part, int to) { if (mine && part < to) { part = to; rung(); } };
        const int steps = rsx_auto_res_steps(opt.top, v), own = card_class < 3 ? 1 : 2;
        if (opt.lines) q.lines = v[steps - 1];
        if (opt.shadows) q.shadows = 0;
        if (opt.reflections) q.reflections = 0;
        if (opt.exact) q.exact = 0;
        if (opt.distance) q.distance = 0;
        if (opt.filter) q.filter = 0;
        if (opt.smoke) q.smoke = 0;
        if (opt.finer) q.finer = 0;
        rung();
        const auto lines = [&](int to) { for (int i = steps - 1; i >= 0; i--) if (v[i] <= to) up(opt.lines, q.lines, v[i]); };
        lines(1080);
        up(opt.filter, q.filter, 1);
        if (card_class >= 1) up(opt.shadows, q.shadows, 1);
        up(opt.filter, q.filter, 2);
        lines(RSX_AUTO_RES_MOST);
        if (card_class >= 2) up(opt.reflections, q.reflections, 1);
        if (card_class >= 1) up(opt.exact, q.exact, 1);
        if (card_class >= 3) up(opt.shadows, q.shadows, own);
        *base = n - 1;
        up(opt.shadows, q.shadows, 1);
        up(opt.reflections, q.reflections, 1);
        up(opt.exact, q.exact, 1);
        up(opt.distance, q.distance, 1);
        up(opt.shadows, q.shadows, 2);
        up(opt.distance, q.distance, 2);
        up(opt.distance, q.distance, 3);
        up(opt.reflections, q.reflections, 2);
        up(opt.reflections, q.reflections, 3);
        up(opt.smoke, q.smoke, 1);
        up(opt.finer >= 1, q.finer, 1);
        up(opt.finer >= 2, q.finer, 2);
        return n;
    }
    static bool within(const plan& a, const plan& b)
    {
        return a.lines <= b.lines && a.shadows <= b.shadows && a.reflections <= b.reflections && a.exact <= b.exact && a.distance <= b.distance &&
               a.filter <= b.filter && a.smoke <= b.smoke && a.finer <= b.finer;
    }
    static int rung_of(const plan (&l)[kRungs], int n, const plan& q) { while (--n > 0 && !within(l[n], q)) {} return n; }
    // The start: what belongs to this card, with as many lines as the launcher guessed for it.
    void start(int klass, int lines)
    {
        card_class = klass;
        plan l[kRungs];
        int base;
        ladder(l, &base);
        int i = base;
        while (i > 0 && opt.lines && l[i].lines * 95 > lines * 100) i--;
        p = l[i];
    }

    // What a picture costs the card, against 1080 lines with High shadows. Three quarters go by the number of pixels, the rest by the
    // points shadows and reflections are drawn with. 0.60 of them is the 3D view, which grows with its samples; the filtering is up to a
    // tenth of that. Estimates: the next race measures.
    float cost(const plan& q) const
    {
        static const float shadow[3] = {0.05f, 0.09f, 0.22f}, reflection[4] = {0.04f, 0.09f, 0.26f, 0.30f}, filter[3] = {0.90f, 0.95f, 1.0f};
        const float h = (float)lines(q) / 1080.0f, more = rsx_finer_factor(finer(q));
        return 0.09f + (0.14f + 0.60f * filter[q.filter] * more * more) * h * h * (exact(q) ? 1.23f : 1.0f) + shadow[q.shadows] + reflection[q.reflections] +
               0.02f * q.distance + 0.06f * q.smoke;
    }
    int lines(const plan& q) const { return rsx_auto_res_lines(q.lines, opt.top); }
    int finer(const plan& q) const { return lines(q) * 100 < opt.window * 99 ? 0 : q.finer; }   // only on top of the window's own lines
    bool exact(const plan& q) const { return q.exact && lines(q) * 100 >= opt.window * 99 && lines(q) * 90 <= opt.window * 101; }   // it makes a difference

    // ---- a track loads ----
    // Returns true when the plan changed.
    bool load()
    {
        if (!m.enough()) return false;
        const gt5_auto_measure r = m;
        m = gt5_auto_measure();
        plan l[kRungs];
        int base;
        const int n = ladder(l, &base), at = rung_of(l, n, p);
        const float c60 = r.card60.busiest(), c = r.card.busiest(), t = r.thread.busiest(), now = cost(p);
        const bool lost = r.lost * 10 >= r.raced, missed = r.missed * 10 >= r.raced, extra = at > base;
        const bool full = c60 >= 0.90f, slow = t >= 0.85f, crowded = r.pool > 0.80f && p.distance > 0 && opt.distance;
        // The PC is much faster than it was when this was too much: something else had been at work then, and it all comes back.
        const bool back = failed.races > 0 && c60 >= 0.0f && c60 / now * kFaster < failed.need;
        if (failed.races > 0) failed.races = back ? 0 : failed.races - 1;

        if (crowded || (lost && (full || (slow && extra))) || (missed && extra && (c >= 0.85f || slow))) {
            if (!crowded && held >= 2 && !bad) { bad = 1; return say("one race with lost pictures doesn't count yet"); }
            int to = extra ? base : at - 1;
            if (lost && full) while (to > 0 && c60 / now * cost(l[to]) > 0.85f) to--;
            if (to < 0) { held = 0; return say("too much for the graphics card, and there is nothing left to take back"); }
            failed.need = c60 / now;
            failed.at = p;
            failed.races = kRaces;
            return go(l[to], crowded ? "the memory for drawing commands was nearly full" : lost ? "60 pictures a second weren't held" : "extras cost pictures");
        }
        bad = 0;
        if (held < 1000) held++;
        int to = at;
        while (to + 1 < n && !(failed.races && within(failed.at, l[to + 1]))) {
            const float times = cost(l[to + 1]) / now;
            if (to < base ? !(c60 >= 0.0f && c60 * times <= (back && within(l[to + 1], failed.at) ? 0.95f : 0.80f))
                          : missed || !(c >= 0.0f && c * times <= 0.65f) || !(t >= 0.0f && t <= 0.60f) || r.pool > 0.50f) break;
            to++;
            if (to > base) break;                  // one extra at a time
        }
        if (to != at) return go(l[to], to > base ? "the screen's full rate, with time to spare" : "there is time for it at 60 a second");
        return say(lost && !full ? slow ? "60 weren't held, but for the processor's sake" : "pictures were lost, but nothing was at its limit"
                   : at == n - 1 ? "everything is at its most" : "about right");
    }
    // Other settings: what was too much may fit now.
    void other_setup() { failed.races = 0; held = bad = 0; m = gt5_auto_measure(); }

    // ---- from one session to the next, as text ----
    int write(char* b, size_t size, uint32_t card, uint32_t setup) const
    {
        return snprintf(b, size, "gt5 measured on this PC, 2. Delete this file to start over.\ncard %08x setup %08x\nplan %d %d %d %d %d held %d failed %d %d plan %d %d %d %d %d\nview %d %d %d failed %d %d %d\n", card, setup,
                        p.lines, p.shadows, p.reflections, p.distance, p.exact, held, (int)(failed.need * 1000.0f), failed.races, failed.at.lines, failed.at.shadows,
                        failed.at.reflections, failed.at.distance, failed.at.exact, p.filter, p.smoke, p.finer, failed.at.filter, failed.at.smoke, failed.at.finer);
    }
    // Takes what is there (a file of the builds before has the plan alone); false: another card's, or no such file.
    bool read(const char* b, uint32_t card, uint32_t setup)
    {
        unsigned c = 0, se = 0;
        plan q, f;
        int h = 0, need = 0, races = 0;
        const char* const s = strncmp(b, "gt5 measured on this PC, ", 25) ? nullptr : strchr(b, '\n');
        const int got = s ? sscanf(s + 1, "card %x setup %x plan %d %d %d %d %d held %d failed %d %d plan %d %d %d %d %d", &c, &se, &q.lines, &q.shadows, &q.reflections, &q.distance,
                                   &q.exact, &h, &need, &races, &f.lines, &f.shadows, &f.reflections, &f.distance, &f.exact) : 0;
        const char* const view = s ? strstr(s, "\nview ") : nullptr;             // files of the first days don't have it
        const bool viewed = view && sscanf(view, "\nview %d %d %d failed %d %d %d", &q.filter, &q.smoke, &q.finer, &f.filter, &f.smoke, &f.finer) == 6;
        const auto ok = [](const plan& x) {
            const auto in = [](int v, int lo, int hi) { return v >= lo && v <= hi; };
            return in(x.lines, 240, RSX_AUTO_RES_MOST) && in(x.shadows, 0, 2) && in(x.reflections, 0, 3) && in(x.distance, 0, 3) && in(x.exact, 0, 1) &&
                   in(x.filter, 0, 2) && in(x.smoke, 0, 1) && in(x.finer, 0, 2);
        };
        if (got < 7 || c != card || !ok(q)) return false;
        if (opt.lines) p.lines = q.lines;
        if (opt.shadows) p.shadows = q.shadows;
        if (opt.reflections) p.reflections = q.reflections;
        if (opt.exact) p.exact = q.exact;
        if (opt.distance) p.distance = q.distance;
        if (viewed && opt.filter) p.filter = q.filter;
        if (viewed && opt.smoke) p.smoke = q.smoke;
        if (viewed && opt.finer) p.finer = q.finer < opt.finer ? q.finer : opt.finer;
        if (got == 15 && se == setup && ok(f) && need >= 0 && races >= 0 && races <= kRaces) { held = h > 0 ? h : 0; failed.need = need * 0.001f; failed.at = f; failed.races = races; }
        say("as in the last session");
        return true;
    }

private:
    bool say(const char* s) { snprintf(why, sizeof why, "%s", s); return false; }
    bool go(const plan& q, const char* s) { say(s); held = bad = 0; if (q == p) return false; p = q; return true; }
};
