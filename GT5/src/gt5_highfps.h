// gt5_highfps.h - Frame rate above 60 (gt5_highfps.cpp): the arithmetic by itself, for GT5\linux\test_highfps.cpp.
//
// Times are microseconds of the performance counter (cellGcm_clock_us). GT5's race makes a state every beat (59.94 a
// second) and hands it over at the start of the next pass; a picture shows a place between two of them:
//     places = older * (1 - a) + newer * a
//   Slots     when the next picture starts: the chosen distance after the one before, whatever drawing it took
//   Even      which moment it shows, when the PC doesn't reach the chosen distance
//   Behind    whether the race still keeps real time beside all that drawing
//   Track     when each state was handed over, on the beat's own time
//   fraction  a, for a picture's start time
//   Jumps     two states that don't belong to one movement (a car put back on the track, a camera that looks back):
//             nothing in between is shown
#pragma once

#include <math.h>
#include <stdint.h>
#include <string.h>

namespace gt5hf {

// A picture shows where things were this long before it starts. The race's thread needs a moment after the beat to
// hand the new state over; a picture that starts in that moment would find it missing.
const double kBehindUs = 1000.0;

struct Slots {
    double grid = 0.0;             // the evenly spaced places
    double last = 0.0;             // when the latest picture started; 0 = none yet
    void reset() { grid = last = 0.0; }
    // The next one: later than `now` = wait until then; else it starts now. interval <= 1: no waiting at all.
    double next(double now, double interval)
    {
        grid += interval;
        // Late by a little: the places stay where they are, so one slow picture doesn't move all later ones (they would
        // drift against the screen's own refreshes). Late by more (the PC doesn't reach the rate, a load): from now.
        if (last <= 0.0 || interval <= 1.0 || now - grid > interval * 0.5 || grid - now > interval * 1.5) grid = now;
        // A late picture shows where things are now, not where they were when it should have started: with every
        // picture a little late (110 a second reached, 120 chosen) the movement is as even as the pictures are.
        double at = now > grid ? now : grid;
        if (at < last) at = last;  // time doesn't go back
        last = at;
        return at;
    }
};

// Pictures that begin as soon as the PC can come 7, 10, 8, 11 ms apart, and each is on the screen only once it is drawn: one that
// shows the moment it began is off by the difference between its own drawing time and the last one's, now this way, now that.
// So the moment shown follows the beginnings slowly: never ahead of one, about 1 ms behind them, 8 at most after a long picture.
// Beginnings that are evenly spaced are shown as they are.
struct Even {
    double at = 0.0, shows = 0.0, step = 0.0;
    void reset() { at = 0.0; }
    double next(double start)
    {
        const double d = start - at;
        const bool first = at <= 0.0;
        at = start;
        if (first || d > 100000.0) { step = 0.0; return shows = start; }
        step = step > 0.0 ? step + (d - step) * 0.1 : d;
        const double to = shows + step;
        shows = to < start ? to + (start - to) * 0.2 : start;
        if (shows < start - 8000.0) shows = start - 8000.0;
        return shows;
    }
};

// The race makes one step a beat and never catches up: steps that come late are a race in slow motion, which is worse than 60
// pictures a second. Half a second at a time: 30 steps that took 6 % longer than they should, twice in a row. A single long gap
// (a hitch, a load, a pause) isn't slowness, and the first seconds of a race are the start's own.
struct Behind {
    double last = 0.0, since = 0.0, from = 0.0;
    int n = 0, slow = 0;
    double speed = 1.0;            // of the half second before, 1 = real time
    // A step at `now`. high: more than 60 pictures a second are drawn. true: the race has fallen behind.
    bool step(double now, double period, bool high)
    {
        const double gap = now - last;
        last = now;
        if (!high) from = 0.0;
        else if (from <= 0.0) from = now;
        if (!high || now - from < 3000000.0 || gap > 100000.0 || gap < 0.0) { since = now; n = slow = 0; return false; }
        if (++n < 30) return false;
        speed = 30.0 * period / (now - since);
        since = now;
        n = 0;
        slow = speed < 1.0 / 1.06 ? slow + 1 : 0;
        if (slow < 2) return false;
        slow = 0;
        return true;
    }
};

struct Track {
    struct Pass {
        uint32_t state = ~0u;      // the state's number in the game's ring of five
        double t = 0.0;            // when it was handed over
        double before = 0.0;       // when the one before it was; 0 = not known
    } h[4];
    unsigned n = 0;
    void add(uint32_t state, double t)
    {
        const double before = n ? h[(n - 1) & 3].t : 0.0;
        h[n & 3].state = state;
        h[n & 3].t = t;
        h[n & 3].before = before;
        n++;
    }
    bool find(uint32_t state, Pass* out) const
    {
        for (unsigned i = 0; i < 4 && i < n; i++) {
            const Pass& p = h[(n - 1 - i) & 3];
            if (p.state == state) { *out = p; return true; }
        }
        return false;
    }
};

// How far a picture that starts at `at` is from the older state (0) to the newer one (1), which was handed over at p.t.
//   above 1: the next state is late or there is none (the race stands still): the newer one, no guess ahead.
//   below 0: the state came after the picture's start, while it waited for the graphics card; a little before the older
//            state on the same line, which is where the thing was (the two states are 1/60 s apart). Not when the race stood
//            still before p.t: then nothing moved there.
inline double fraction(const Track::Pass& p, double at, double period)
{
    double a = (at - kBehindUs - p.t) / period;
    const double low = p.before > 0.0 && p.t - p.before < period * 1.5 ? -1.0 : 0.0;
    if (!(a > low)) a = low;       // also a number that isn't one
    if (a > 1.0) a = 1.0;
    return a;
}

struct Pose { float q[4], p[3]; };

// Where a thing is between two states: a line, and the shorter way round. t: 0 = a, 1 = b, a little below 0 = before a.
inline Pose between(const Pose& a, const Pose& b, double t)
{
    Pose r;
    double dot = 0.0, n = 0.0;
    for (int i = 0; i < 4; i++) dot += (double)a.q[i] * b.q[i];
    const double sign = dot < 0.0 ? -1.0 : 1.0;
    dot = fabs(dot);
    double x = 1.0 - t, y = t;
    if (dot < 0.9999) {
        const double th = acos(dot), s = sin(th);
        x = sin((1.0 - t) * th) / s;
        y = sin(t * th) / s;
    }
    double q[4];
    for (int i = 0; i < 4; i++) { q[i] = x * a.q[i] + sign * y * b.q[i]; n += q[i] * q[i]; }
    n = n > 0.0 ? 1.0 / sqrt(n) : 0.0;
    for (int i = 0; i < 4; i++) r.q[i] = (float)(q[i] * n);
    for (int i = 0; i < 3; i++) r.p[i] = (float)((1.0 - t) * a.p[i] + t * b.p[i]);
    return r;
}

class Jumps {
public:
    // The two states a moving thing is about to be drawn between. true: they are not one movement, draw the newer.
    // The same pair again (several pictures between two states) gets the same answer.
    bool jump(uint32_t obj, const Pose& a, const Pose& b)
    {
        E* e = nullptr;
        E* old = &e_[0];
        for (E& x : e_) {
            if (x.obj == obj) { e = &x; break; }
            if (x.used < old->used) old = &x;
        }
        const bool fresh = !e;
        if (fresh) { e = old; *e = E(); e->obj = obj; }
        e->used = ++clock_;
        if (!fresh && same(e->a, a) && same(e->b, b)) return e->cut;
        float d[3];
        double dist2 = 0.0, off2 = 0.0, was2 = 0.0;
        const bool goes_on = !fresh && same(e->b, a);    // the older state is the last pair's newer one
        for (int i = 0; i < 3; i++) {
            d[i] = b.p[i] - a.p[i];
            const double o = (double)d[i] - (double)e->d[i];
            dist2 += (double)d[i] * d[i];
            off2 += o * o;
            was2 += (double)e->d[i] * e->d[i];
        }
        const double dist = sqrt(dist2);
        // A movement goes on: 1/60 s later its step is nearly the same (a crash at 100 g changes it by 0.3 m). Without
        // a step to compare with: more than any car goes in 1/60 s (4 m = 860 km/h).
        const bool alike = goes_on && sqrt(off2) <= 0.5 + 0.25 * sqrt(was2);
        // (The first step after a jump isn't like the jump: judged by its length. A fast-forwarded replay's steps are long
        // but alike.)
        bool cut = alike ? false : goes_on && !e->cut ? dist > 0.5 : dist > 4.0;
        const double dot = (double)a.q[0] * b.q[0] + (double)a.q[1] * b.q[1] + (double)a.q[2] * b.q[2] + (double)a.q[3] * b.q[3];
        if (fabs(dot) < 0.985) cut = true;                           // turned by more than 20 degrees in 1/60 s
        e->a = a;
        e->b = b;
        memcpy(e->d, d, sizeof d);
        e->cut = cut;
        return cut;
    }

private:
    static bool same(const Pose& x, const Pose& y) { return memcmp(&x, &y, sizeof x) == 0; }
    struct E {
        uint32_t obj = 0;
        Pose a = {}, b = {};
        float d[3] = {};
        bool cut = false;
        uint64_t used = 0;
    };
    E e_[80];                      // 16 cars and their drivers, ghosts, the cameras of two players
    uint64_t clock_ = 0;
};

// On only when it has been possible for a while, off at once.
struct Gate {
    double since = 0.0;
    bool step(double now, bool can)
    {
        if (!can) { since = 0.0; return false; }
        if (since <= 0.0) since = now;
        return now - since >= 250000.0;
    }
};

}  // namespace gt5hf
