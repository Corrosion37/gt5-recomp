// gt5_moments.h - [highlights] which moments of a race are worth a clip (GT5_HIGHLIGHTS). Only the rules: no game, no video
// (linux/test_moments.cpp builds it alone). The game's side is gt5_highlights.cpp.
//
//   overtake  a car that was ahead for a while stays behind (gt5_passcard.h's rule)
//   fight     a car within nine metres for six seconds
//   contact   the car's speed changes faster than tyres can do it: another car close by, or a wall
//   corner    the race's fastest: the highest lowest speed in a bend taken with 0.8 g and more
//   finish    the line, and the eight seconds before it
//
// Every time here is the recording's own (seconds): what the in-game menu holds up isn't in it. Moments that touch become one
// clip, named after the best of them.
#pragma once

#include <math.h>
#include <stdint.h>
#include <string.h>

#include <vector>

#include "gt5_passcard.h"

namespace moments {

enum Kind { OVERTAKE, FIGHT, CONTACT, CORNER, FINISH, KINDS };
inline const char* kind_name(int k)
{
    static const char* const n[KINDS] = {"overtake", "fight", "contact", "corner", "finish"};
    return k >= 0 && k < KINDS ? n[k] : "";
}

const double kMost = 20.0;         // seconds of one clip at most
const double kLeast = 4.0;         // and at least
const double kWait = 3.0;          // a clip is held this long after its end: the next moment may belong to it
const double kGap = 1.0;           // no news from the car for longer: the game's own pause, a loading screen
const float kNear = 9.0f;          // metres between two cars' middles in a fight
const float kTouch = 6.0f;         // ... and when they can have touched
const double kFight = 6.0;         // seconds until it is one
const float kBend = 0.8f;          // g

struct Clip {
    Kind kind;
    double a, b;                   // from, to
    float score;                   // higher = better
    int place;                     // the player's place then, 0 = not known
    float figure;                  // corner: m/s; contact: how much the speed changed, m/s; fight: seconds
};

struct Now {
    double t;
    int n = 0, me = -1;            // the race's cars, the player's entry
    const int* order = nullptr;    // the race order
    const float* away = nullptr;   // each car's distance in metres, < 0 not known
    int place = 0;
    float speed = 0.0f;            // m/s
    bool vel_ok = false;
    float vel[3] = {0, 0, 0};      // m/s over the ground
    float lat_g = 0.0f;
    int lap = 0, laps = 0;         // laps: 0 = not known
    uint32_t lap_ms = 0, last_ms = 0, best_ms = 0, total_ms = 0;
    bool finished = false;
};

class Watch {
public:
    enum State { NONE, RACE, OVER };

    State state() const { return state_; }
    bool restarted() const { return restarted_; }     // the race before this one was begun again (true for one feed)
    bool pending() const { return has_; }             // a clip whose end hasn't come yet
    double length() const { return first_ < 0.0 ? 0.0 : last_ - first_; }
    // Over, and the car's laps are those of a race that has begun since.
    bool another(const Now& n) const { return state_ == OVER && (n.lap < lap_ || (n.lap == lap_ && n.lap_ms + 1000 < lap_ms_) || n.n != cars_); }

    // One update of the player's car in a race against others. Clips that are complete go into out.
    void feed(const Now& n, std::vector<Clip>& out)
    {
        restarted_ = false;
        if (n.n < 2) return;
        const bool back = state_ != NONE && (n.lap < lap_ || (n.lap == lap_ && n.lap_ms + 1000 < lap_ms_) || n.n != cars_);
        if (state_ == NONE || back) {
            const bool again = back && state_ == RACE;
            *this = Watch();
            restarted_ = again;
            state_ = RACE;
            cars_ = n.n;
            first_ = n.t;
        }
        if (state_ == OVER) { last_ = n.t; return; }
        const bool gap = last_ >= 0.0 && n.t - last_ > kGap;
        if (gap) broken(last_, n.t, out);
        // the laps' clock: when this lap began, and what the laps before it took
        if (n.lap != lap_ && lap_ >= 0) {
            if (n.lap == lap_ + 1 && n.last_ms) before_ms_ += n.last_ms; else before_ok_ = lap_ < 1 && before_ok_;
        }
        if (lap_ < 0 && n.lap > 1) before_ok_ = false;
        if (n.lap != lap_ || (n.lap_ms != lap_ms_ && !gap)) lap_at_ = n.t - n.lap_ms / 1000.0;
        lap_ = n.lap; lap_ms_ = n.lap_ms; laps_ = n.laps; best_ms_ = n.best_ms;
        if (n.place) place_ = n.place;

        if (n.finished) {
            finish(n.total_ms, n.t, out);
            last_ = n.t;
            return;
        }
        const bool end = n.laps > 1 && n.lap >= n.laps;
        overtake(n, end, out);
        fight(n, end, out);
        contact(n, out);
        corner(n, out);
        last_ = n.t;
        tick(n.t, out);
    }

    // Also without news from the car: clips whose time has come.
    void tick(double t, std::vector<Clip>& out)
    {
        if (has_ && t >= cur_.b + kWait) { out.push_back(cur_); has_ = false; }
    }

    // No more pictures from here on (another recording begins): what is being put together ends now.
    void stop_here(std::vector<Clip>& out)
    {
        if (has_ && last_ >= 0.0) broken(last_, last_, out);
    }

    // The race is gone (a menu, the replay). On its last lap near the end, it was finished: the game's word for it never came.
    void gone(std::vector<Clip>& out)
    {
        if (state_ == RACE && laps_ > 0 && lap_ >= laps_ && last_ >= 0.0 && (lap_ > laps_ || (best_ms_ && lap_ms_ > best_ms_ * 0.85)))
            finish(0, last_, out);
        else state_ = NONE;
        if (has_) { if (cur_.b > last_ + 6.0) cur_.b = last_ + 6.0; out.push_back(cur_); has_ = false; }
    }

private:
    State state_ = NONE;
    bool restarted_ = false;
    int cars_ = 0;
    double first_ = -1.0, last_ = -1.0;
    double from_ = -1.0;                 // no clip begins before this: the end of the last pause
    // laps
    int lap_ = -1, laps_ = 0, place_ = 0;
    uint32_t lap_ms_ = 0, best_ms_ = 0, before_ms_ = 0;
    bool before_ok_ = true;
    double lap_at_ = -1.0;
    // the clip being put together
    Clip cur_ = {};
    bool has_ = false;
    // the moments
    passcard::Rule rule_;
    double near_at_ = -1.0, near_last_ = -1.0, fight_rest_ = -1.0;
    float near_most_ = 0.0f;
    struct V { double t; float v[3]; } hist_[16] = {};
    int nh_ = 0;
    double hit_at_ = -100.0;
    double bend_at_ = -1.0, bend_last_ = -1.0;
    float bend_low_ = 0.0f, bend_best_ = 0.0f;
    int bend_side_ = 0;

    void broken(double a, double b, std::vector<Clip>& out)
    {
        if (has_) { if (cur_.b > a) cur_.b = a; if (cur_.b - cur_.a >= kLeast * 0.75) out.push_back(cur_); has_ = false; }
        from_ = b;
        near_at_ = bend_at_ = -1.0;
        nh_ = 0;
    }

    void add(Clip c, std::vector<Clip>& out)
    {
        if (from_ >= 0.0 && c.a < from_) c.a = from_;
        if (c.a < 0.0) c.a = 0.0;
        if (has_) {
            const double a = c.a < cur_.a ? c.a : cur_.a, b = c.b > cur_.b ? c.b : cur_.b;
            if (c.a <= cur_.b + 0.5 && b - a <= kMost) {
                cur_.a = a; cur_.b = b;
                const float more = (c.score < cur_.score ? c.score : cur_.score) * 0.1f;
                if (c.score > cur_.score) { cur_.kind = c.kind; cur_.score = c.score; cur_.place = c.place; cur_.figure = c.figure; }
                cur_.score += more;
                if (c.place && (!cur_.place || c.place < cur_.place)) cur_.place = c.place;
                return;
            }
            // Too long for one: the better one keeps its time.
            if (c.a < cur_.b) {
                if (c.score > cur_.score) cur_.b = c.a; else c.a = cur_.b;
            }
            if (cur_.b - cur_.a >= kLeast) out.push_back(cur_);
            has_ = false;
        }
        if (c.b - c.a < kLeast * 0.75) return;
        cur_ = c;
        has_ = true;
    }

    void overtake(const Now& n, bool end, std::vector<Clip>& out)
    {
        if (!n.order || n.me < 0 || n.speed < 5.0f) return;
        if (rule_.feed(n.t, n.order, n.n, n.me, n.away) < 0) return;
        const double at = n.t - passcard::kBehind;
        add(Clip{OVERTAKE, at - 6.5, at + 4.5, 50.0f + (n.place == 1 ? 30.0f : n.place <= 3 ? 10.0f : 0.0f) + (end ? 10.0f : 0.0f), n.place, 0.0f}, out);
    }

    void fight(const Now& n, bool end, std::vector<Clip>& out)
    {
        float d = -1.0f;
        for (int i = 0; n.away && i < n.n; i++)
            if (i != n.me && n.away[i] >= 0.0f && (d < 0.0f || n.away[i] < d)) d = n.away[i];
        const bool on = d >= 0.0f && d <= kNear && n.speed > 15.0f;
        if (on) {
            if (near_at_ < 0.0) { near_at_ = n.t; near_most_ = d; }
            near_last_ = n.t;
            if (d < near_most_) near_most_ = d;
        }
        if (near_at_ < 0.0) return;
        const bool ended = !on && n.t - near_last_ > 1.0;
        const double len = near_last_ - near_at_;
        if (!ended && len < 13.0) return;
        near_at_ = -1.0;
        if (len < kFight || n.t < fight_rest_) return;
        fight_rest_ = n.t + 25.0;             // a fight that goes on for laps: not one clip after the other
        add(Clip{FIGHT, near_last_ - (len < 13.0 ? len : 13.0) - 1.0, near_last_ + 2.0,
                 30.0f + (float)(len < 13.0 ? len : 13.0) + (near_most_ < 4.0f ? 8.0f : 0.0f) + (n.place && n.place <= 3 ? 6.0f : 0.0f) + (end ? 8.0f : 0.0f),
                 n.place, (float)len}, out);
    }

    void contact(const Now& n, std::vector<Clip>& out)
    {
        if (!n.vel_ok) { nh_ = 0; return; }
        if (nh_ == 16) { memmove(hist_, hist_ + 1, sizeof hist_[0] * 15); nh_ = 15; }
        V v = {n.t, {n.vel[0], n.vel[1], n.vel[2]}};
        hist_[nh_++] = v;
        const V* o = nullptr;                 // the speed about a twentieth of a second ago
        for (int i = nh_ - 2; i >= 0 && !o; i--) if (n.t - hist_[i].t >= 0.045) o = &hist_[i];
        if (!o || n.t - o->t > 0.2 || n.t - hit_at_ < 5.0) return;
        const float x = n.vel[0] - o->v[0], z = n.vel[2] - o->v[2];      // level: a landing isn't a contact
        const float dv = sqrtf(x * x + z * z), g = dv / (float)(n.t - o->t) / 9.80665f;
        bool car = false;
        for (int i = 0; n.away && i < n.n; i++) car = car || (i != n.me && n.away[i] >= 0.0f && n.away[i] <= kTouch);
        // From racing speed; and what the best racing cars do with their tyres and wings stays below it.
        const float was = sqrtf(o->v[0] * o->v[0] + o->v[2] * o->v[2]);
        if (was < 6.0f || dv > 60.0f || !(car ? g > 5.0f && dv > 2.0f : g > 9.0f && dv > 4.5f)) return;
        hit_at_ = n.t;
        const float hard = dv > 20.0f ? 20.0f : dv;
        add(Clip{CONTACT, n.t - 5.0, n.t + 4.5, 36.0f + 1.6f * hard, n.place, dv}, out);
    }

    void corner(const Now& n, std::vector<Clip>& out)
    {
        const int side = n.lat_g > 0.0f ? 1 : -1;
        const float g = fabsf(n.lat_g);
        if (bend_at_ >= 0.0 && g >= kBend * 0.7f && side == bend_side_) {
            bend_last_ = n.t;
            if (n.speed < bend_low_) bend_low_ = n.speed;
            if (n.t - bend_at_ < 12.0) return;
        } else if (bend_at_ < 0.0) {
            if (g >= kBend && n.speed > 15.0f) { bend_at_ = bend_last_ = n.t; bend_low_ = n.speed; bend_side_ = side; }
            return;
        } else if (n.t - bend_last_ < 0.3) return;
        const double a = bend_at_, b = bend_last_;
        bend_at_ = -1.0;
        if (b - a < 1.2 || bend_low_ < bend_best_ * 1.01f) return;
        bend_best_ = bend_low_;
        Clip c = {CORNER, a - 2.5, b + 2.5, 44.0f, n.place, bend_low_};
        if (from_ >= 0.0 && c.a < from_) c.a = from_;
        if (c.a < 0.0) c.a = 0.0;
        if (c.b - c.a >= kLeast * 0.75) out.push_back(c);         // on its own: a faster one takes its place
    }

    // The game says "finished" with the results, some seconds after the line. The line: where the last lap began and what it took.
    void finish(uint32_t total_ms, double t, std::vector<Clip>& out)
    {
        double at = -1.0;
        if (total_ms > before_ms_ && before_ok_ && lap_at_ >= 0.0) at = lap_at_ + (total_ms - before_ms_) / 1000.0;
        if (at < 0.0 || at > t + 0.5 || at < t - 15.0) at = total_ms ? t - 2.5 : t;
        if (from_ > at) from_ = -1.0;            // the car's data stood still behind the line: no pause
        const int p = place_;
        add(Clip{FINISH, at - 8.0, at + 5.0, p == 1 ? 100.0f : p >= 2 && p <= 3 ? 85.0f : 70.0f, p, 0.0f}, out);
        state_ = OVER;
    }
};

// The race's best, never more than kept at a time. A corner counts once: the fastest.
const int kKeep = 5;
// Where c would go among n kept clips: an index to replace, n = one more, -1 = nowhere.
inline int place_for(const Clip* kept, int n, const Clip& c)
{
    if (c.kind == CORNER)
        for (int i = 0; i < n; i++) if (kept[i].kind == CORNER) return c.figure > kept[i].figure ? i : -1;
    if (n < kKeep) return n;
    int low = 0;
    for (int i = 1; i < n; i++) if (kept[i].score < kept[low].score) low = i;
    return c.score > kept[low].score ? low : -1;
}
// The same scene twice: the corner clip goes when more than half of it is in another.
inline bool twice(const Clip& corner, const Clip& other)
{
    const double a = corner.a > other.a ? corner.a : other.a, b = corner.b < other.b ? corner.b : other.b;
    return b - a > (corner.b - corner.a) * 0.5;
}

}  // namespace moments
