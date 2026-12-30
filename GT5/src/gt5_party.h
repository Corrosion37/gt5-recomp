// gt5_party.h - the rules of the party games in LAN rooms and online parties (GT5_PARTY), with nothing of the game in them
// (linux/test_party.cpp). One copy, the judge, runs them for everybody: the room's owner when he plays along, else the one with the
// lowest address (gt5_party.cpp). The others send it where their car is, and show what it says.
//
// Tag: one is it; touching another car passes it on. 5 minutes; who was free for longest wins.
// Hide and seek: a minute to hide, 5 minutes to be found; who comes within 10 metres of a hidden car has found it, and the found one
//   seeks too. Who hid for longest wins. No radar and no course map while it goes on.
// Cat and mouse: two cars, 90 seconds; the car behind scores while it is close, the one in front while it is away. Then the places
//   change. More than two in the room: those who drove least are next.
#pragma once

#include "gt5_room.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include <algorithm>
#include <deque>
#include <vector>

namespace party {

enum Game : uint8_t { G_OFF, G_TAG, G_HIDE, G_CAT, G_COUNT };
enum Phase : uint8_t { WAIT, READY, HIDING, RUN, OVER };                      // WAIT: too few cars; READY: the countdown
enum Role : uint8_t { NONE, FREE, IT, HIDER, SEEKER, LEAD, CHASE, WATCH };
enum What : uint8_t { NOTHING, TAGGED, FOUND, PASSED, ESCAPED, WON, DRAWN };

const int kMax = 16;
const float kLong = 4.9f, kWide = 2.1f, kSlack = 0.25f;                       // a car, and what a touch may miss by
const float kFound = 10.0f;
const uint16_t kNoGap = 0xFFFF;

struct Car { float p[3] = {}, v[3] = {}, f[2] = {1.0f, 0.0f}; };              // world place (z up), velocity, where its front points (level)

struct Row {
    char name[room::kNameMax + 1] = {};
    uint8_t role = NONE;
    bool here = false;                                                         // drives now
    int32_t score = 0;                                                         // Tag, Hide: milliseconds. Cat and mouse: points
    uint16_t gap = kNoGap;                                                     // decimetres. Tag: to who is it. Cat and mouse: along the road
};

struct State {
    uint8_t game = G_OFF, phase = WAIT, n = 0;
    uint16_t round = 0;
    int32_t left = 0;                                                          // milliseconds of this phase
    uint16_t news_no = 0;                                                      // changes with each piece of news
    uint8_t news = NOTHING, who = 255, whom = 255;                             // rows
    Row row[kMax];
};

struct View { State s; int me = -1; double at = 0.0, news_at = 0.0; };          // what a copy shows, when it came, when its last news did

struct Place { uint32_t ms = 0, echo = 0; uint16_t held = 0, course = 0; bool drives = false; Car car; };   // course: 0 not known

// ---- packets -------------------------------------------------------------------------------------------------------------

inline void put_place(room::Out& o, const Place& p)
{
    o.head(room::PLACE);
    o.u32(p.ms); o.u32(p.echo); o.u16(p.held); o.u16(p.course); o.u8(p.drives);
    for (float v : p.car.p) o.f32(v);
    for (float v : p.car.v) o.f32(v);
    for (float v : p.car.f) o.f32(v);
}
inline bool get_place(room::In& in, Place& p)
{
    p.ms = in.u32(); p.echo = in.u32(); p.held = (uint16_t)in.u16(); p.course = (uint16_t)in.u16(); p.drives = in.u8() != 0;
    for (float& v : p.car.p) v = in.f32();
    for (float& v : p.car.v) v = in.f32();
    for (float& v : p.car.f) v = in.f32();
    for (float v : p.car.p) if (fabsf(v) > 1e6f) return false;
    for (float v : p.car.v) if (fabsf(v) > 400.0f) return false;
    const float l = p.car.f[0] * p.car.f[0] + p.car.f[1] * p.car.f[1];
    return in.ok && l > 0.8f && l < 1.2f;
}

inline void put_state(room::Out& o, const State& s, uint32_t ms)
{
    o.head(room::STATE);
    o.u32(ms); o.u8(s.game); o.u8(s.phase); o.u16(s.round); o.u32((uint32_t)s.left);
    o.u16(s.news_no); o.u8(s.news); o.u8(s.who); o.u8(s.whom); o.u8(s.n);
    for (int i = 0; i < s.n && i < kMax; i++) {
        const Row& r = s.row[i];
        o.str(r.name, room::kNameMax); o.u8((uint8_t)(r.role | (r.here ? 0x80 : 0))); o.u32((uint32_t)r.score); o.u16(r.gap);
    }
}
inline bool get_state(room::In& in, State& s, uint32_t* ms)
{
    *ms = in.u32(); s.game = (uint8_t)in.u8(); s.phase = (uint8_t)in.u8(); s.round = (uint16_t)in.u16(); s.left = (int32_t)in.u32();
    s.news_no = (uint16_t)in.u16(); s.news = (uint8_t)in.u8(); s.who = (uint8_t)in.u8(); s.whom = (uint8_t)in.u8(); s.n = (uint8_t)in.u8();
    if (!in.ok || s.game >= G_COUNT || s.phase > OVER || s.news > DRAWN || s.n > kMax) return false;
    for (int i = 0; i < s.n; i++) {
        Row& r = s.row[i];
        in.str(r.name, room::kNameMax);
        const uint32_t k = in.u8();
        r.here = (k & 0x80u) != 0; r.role = (uint8_t)(k & 0x7Fu); r.score = (int32_t)in.u32(); r.gap = (uint16_t)in.u16();
        if (!in.ok || r.role > WATCH || !room::good_name(r.name)) return false;
    }
    if (s.who >= s.n) s.who = 255;
    if (s.whom >= s.n) s.whom = 255;
    return true;
}

// ---- when was that ---------------------------------------------------------------------------------------------------------

// Another PC's clock against ours: the quickest packets of the last while tell how far apart they are, and the quickest answer how
// long the way is. Seconds.
struct Clock {
    double off = 1e18, trip = 1e18, last = 0.0;
    double mine(double now, uint32_t their_ms, double round_trip)               // when, by our clock, the other wrote it
    {
        const double theirs = their_ms / 1000.0, age = last > 0.0 ? std::min(now - last, 5.0) : 0.0;
        last = now;
        off = off > 1e17 ? now - theirs : std::min(off + age * 0.0005, now - theirs);
        if (fabs(now - theirs - off) > 5.0) off = now - theirs;                 // his copy was started again
        if (round_trip >= 0.0) trip = std::min(trip + age * 0.002, round_trip);
        const double way = trip < 2.0 ? trip / 2.0 : 0.0;
        return std::min(now, theirs + off - way);
    }
};

inline Car at_time(const Car& c, double dt)
{
    Car r = c;
    const float t = (float)std::max(0.0, std::min(dt, 0.5));
    for (int i = 0; i < 3; i++) r.p[i] += c.v[i] * t;
    return r;
}

inline float dist2(const Car& a, const Car& b) { const float x = a.p[0] - b.p[0], y = a.p[1] - b.p[1]; return sqrtf(x * x + y * y); }

// Two cars' outlines, seen from above, touch.
inline bool touch(const Car& a, const Car& b)
{
    if (fabsf(a.p[2] - b.p[2]) > 2.5f) return false;
    const float d[2] = {b.p[0] - a.p[0], b.p[1] - a.p[1]}, l = kLong / 2 + kSlack / 2, w = kWide / 2 + kSlack / 2;
    if (d[0] * d[0] + d[1] * d[1] > 36.0f) return false;
    const float ax[4][2] = {{a.f[0], a.f[1]}, {-a.f[1], a.f[0]}, {b.f[0], b.f[1]}, {-b.f[1], b.f[0]}};
    for (const float* x : {ax[0], ax[1], ax[2], ax[3]}) {
        const auto reach = [&](const Car& c) { return l * fabsf(c.f[0] * x[0] + c.f[1] * x[1]) + w * fabsf(-c.f[1] * x[0] + c.f[0] * x[1]); };
        if (fabsf(d[0] * x[0] + d[1] * x[1]) > reach(a) + reach(b)) return false;
    }
    return true;
}

// ---- the judge -----------------------------------------------------------------------------------------------------------------

class Judge {
public:
    State s;

    void start(uint8_t game, uint32_t seed)
    {
        s = State();
        s.game = game;
        p_.clear();
        dice_ = seed | 1u;
        last_ = 0.0;
        first_found_[0] = 0;
    }

    void join(uint32_t id, const char* name)
    {
        for (Player& q : p_) if (q.id == id) { snprintf(q.row.name, sizeof q.row.name, "%s", name); q.known = true; return; }
        if (p_.size() >= (size_t)kMax) return;
        Player q;
        q.id = id;
        snprintf(q.row.name, sizeof q.row.name, "%s", name);
        q.row.role = s.phase == RUN || s.phase == HIDING ? late() : (uint8_t)NONE;
        q.known = true;
        p_.push_back(q);
    }
    void leave(uint32_t id) { for (Player& q : p_) if (q.id == id) q.known = false; }
    void only(const std::vector<uint32_t>& ids) { for (Player& q : p_) if (std::find(ids.begin(), ids.end(), q.id) == ids.end()) q.known = false; }

    void place(uint32_t id, const Place& p, double when)
    {
        for (Player& q : p_) if (q.id == id) { q.car = p.car; q.drives = p.drives; q.course = p.course; q.at = when; }
    }

    void step(double now)
    {
        const double dt = last_ > 0.0 ? std::max(0.0, std::min(now - last_, 0.25)) : 0.0;
        last_ = now;
        int here = 0, most = 0;
        uint16_t course = 0;                                                     // where most of them are: one who races alone meanwhile isn't in it
        for (const Player& q : p_) {
            int k = 0;
            for (const Player& o : p_) k += o.known && o.drives && o.course == q.course;
            if (q.course && k > most) { most = k; course = q.course; }
        }
        for (Player& q : p_) {
            q.row.here = q.known && q.drives && now - q.at < 2.5 && (!q.course || q.course == course);
            q.now = at_time(q.car, now - q.at);
            q.row.gap = kNoGap;
            here += q.row.here;
        }
        if (s.phase == WAIT || s.phase == READY || s.phase == OVER) tidy(now);
        if (here < 2) {
            alone_ += dt;
            if (s.phase != WAIT && s.phase != OVER && alone_ > 6.0) { s.phase = WAIT; s.left = 0; for (Player& q : p_) q.row.role = NONE; }
            if (s.phase != OVER) { fill(); return; }                              // the clock stands meanwhile
        } else {
            alone_ = 0.0;
            if (s.phase == WAIT) ready();
        }
        s.left -= (int32_t)lround(dt * 1000.0);
        switch (s.phase) {
        case READY: roles(); if (s.left <= 0) go(); break;
        case HIDING: if (s.left <= 0) phase(RUN, 300); break;
        case RUN: if (s.game == G_TAG) tag(now, dt); else if (s.game == G_HIDE) seek(now, dt); else cat(now, dt); break;
        case OVER: if (s.left <= 0) { s.phase = WAIT; s.left = 0; } break;
        default: break;
        }
        fill();
    }

private:
    struct Player {
        uint32_t id = 0;
        Row row;
        Car car, now;
        bool drives = false, known = false;
        uint16_t course = 0;
        double at = 0.0, score = 0.0, near_for = 0.0;
        int runs = 0;
    };
    std::vector<Player> p_;
    uint32_t dice_ = 1;
    double last_ = 0.0, alone_ = 0.0, safe_until_ = 0.0, wait_until_ = 0.0, gone_ = 0.0, passed_ = 0.0, away_ = 0.0;
    uint32_t safe_id_ = 0;
    uint32_t it_ = 0, lead_ = 0, chase_ = 0;                                    // ids
    int leg_ = 0;
    char first_found_[room::kNameMax + 1] = {};
    struct Crumb { float x, y, z; double d; };
    std::deque<Crumb> trail_;

    Player* by(uint32_t id) { for (Player& q : p_) if (q.id == id && id) return &q; return nullptr; }
    uint8_t row_of(const Player* q) const { return q ? (uint8_t)(q - p_.data()) : (uint8_t)255; }
    uint32_t roll(uint32_t n) { dice_ ^= dice_ << 13; dice_ ^= dice_ >> 17; dice_ ^= dice_ << 5; return n ? dice_ % n : 0; }
    Player* any_here() { std::vector<Player*> l; for (Player& q : p_) if (q.row.here) l.push_back(&q); return l.empty() ? nullptr : l[roll((uint32_t)l.size())]; }
    uint8_t late() const { return s.game == G_TAG ? FREE : s.game == G_HIDE ? SEEKER : WATCH; }
    void phase(Phase ph, int seconds) { s.phase = ph; s.left = seconds * 1000; }
    void news(What w, const Player* a, const Player* b) { s.news = w; s.who = row_of(a); s.whom = row_of(b); s.news_no++; }

    void tidy(double now)                                                        // who is gone leaves the list, between the rounds
    {
        for (size_t i = p_.size(); i-- > 0;)
            if (!p_[i].known || (s.phase == WAIT && now - p_[i].at > 60.0 && p_[i].at > 0.0)) {
                p_.erase(p_.begin() + (ptrdiff_t)i);
                if (s.phase != OVER || s.who == i || s.whom == i) s.who = s.whom = 255;
                else { if (s.who != 255 && s.who > i) s.who--; if (s.whom != 255 && s.whom > i) s.whom--; }
            }
    }

    void ready()
    {
        s.round++;
        leg_ = 0;
        for (Player& q : p_) { q.score = 0.0; q.near_for = 0.0; }
        it_ = lead_ = chase_ = 0;
        phase(READY, 10);
        roles();
    }
    // The roles stand during the countdown already; one who leaves then is replaced.
    void roles()
    {
        if (s.game == G_CAT) {
            Player *a = by(lead_), *b = by(chase_);
            if (!a || !b || !a->row.here || !b->row.here) {
                if (leg_) { leg_ = 0; for (Player& q : p_) q.score = 0.0; }
                a = b = nullptr;
                for (Player& q : p_) {
                    if (!q.row.here) continue;
                    if (!a || q.runs < a->runs) { b = a; a = &q; } else if (!b || q.runs < b->runs) b = &q;
                }
                if (!a || !b) return;
                lead_ = a->id; chase_ = b->id;
            }
            for (Player& q : p_) q.row.role = q.id == lead_ ? LEAD : q.id == chase_ ? CHASE : WATCH;
            return;
        }
        Player* it = by(it_);
        if (!it || !it->row.here) {
            it = nullptr;
            if (s.game == G_HIDE && first_found_[0]) for (Player& q : p_) if (q.row.here && !strcmp(q.row.name, first_found_)) it = &q;
            if (!it) it = any_here();
            it_ = it ? it->id : 0;
        }
        for (Player& q : p_) q.row.role = q.id == it_ ? (s.game == G_TAG ? IT : SEEKER) : s.game == G_TAG ? FREE : HIDER;
    }
    void go()
    {
        safe_id_ = 0; safe_until_ = wait_until_ = 0.0; gone_ = 0.0; passed_ = 0.0; away_ = 0.0;
        trail_.clear();
        if (s.game == G_HIDE) { first_found_[0] = 0; phase(HIDING, 60); }
        else phase(RUN, s.game == G_TAG ? 300 : 90);
    }
    void over()
    {
        std::vector<const Player*> l;
        for (const Player& q : p_) if (q.row.role != NONE && q.row.role != WATCH) l.push_back(&q);
        std::stable_sort(l.begin(), l.end(), [](const Player* a, const Player* b) { return a->score > b->score; });
        const bool even = l.size() > 1 && fabs(l[0]->score - l[1]->score) < (s.game == G_CAT ? 1.0 : 0.05);
        if (l.empty()) news(DRAWN, nullptr, nullptr);
        else if (even) news(DRAWN, l[0], l[1]);
        else news(WON, l[0], nullptr);
        phase(OVER, 12);
    }

    void tag(double now, double dt)
    {
        Player* it = by(it_);
        if (!it || !it->row.here) {                                              // it went away: who was free for longest takes it over
            gone_ += dt;
            if (gone_ > 4.0) {
                Player* best = nullptr;
                for (Player& q : p_) if (q.row.here && (!best || q.score > best->score)) best = &q;
                if (it) it->row.role = FREE;
                if (best) { best->row.role = IT; it_ = best->id; gone_ = 0.0; news(TAGGED, nullptr, best); }
            }
        } else {
            gone_ = 0.0;
            for (Player& q : p_) {
                if (&q == it || !q.row.here) continue;
                q.score += dt * 1000.0;
                q.row.gap = gap_of(dist2(q.now, it->now));
            }
            if (now >= wait_until_) for (Player& q : p_) {
                if (&q == it || !q.row.here || (q.id == safe_id_ && now < safe_until_) || !touch(q.now, it->now)) continue;
                it->row.role = FREE; q.row.role = IT;
                safe_id_ = it->id; safe_until_ = now + 4.0; wait_until_ = now + 1.5;   // not back at once, and not through a whole heap of cars
                it_ = q.id;
                news(TAGGED, it, &q);
                break;
            }
        }
        if (s.left <= 0) over();
    }

    void seek(double now, double dt)
    {
        (void)now;
        int hidden = 0;
        for (Player& q : p_) {
            if (q.row.role != HIDER) continue;
            if (!q.row.here) {                                                   // left the track: that is no hiding
                q.near_for += dt;
                if (q.near_for > 10.0) q.row.role = SEEKER;
                hidden += q.row.role == HIDER;
                continue;
            }
            q.score += dt * 1000.0;
            const Player* by_whom = nullptr;
            for (const Player& o : p_)
                if (o.row.role == SEEKER && o.row.here && dist2(o.now, q.now) < kFound && fabsf(o.now.p[2] - q.now.p[2]) < 4.0f) by_whom = &o;
            q.near_for = by_whom ? q.near_for + dt : 0.0;
            if (by_whom && q.near_for > 0.3) {
                q.row.role = SEEKER;
                if (!first_found_[0]) snprintf(first_found_, sizeof first_found_, "%s", q.row.name);
                news(FOUND, by_whom, &q);
            } else hidden++;
        }
        if (s.left <= 0 || !hidden) over();
    }

    void cat(double now, double dt)
    {
        (void)now;
        Player *a = by(lead_), *b = by(chase_);
        if (!a || !b || !a->row.here || !b->row.here) {
            gone_ += dt;
            if (gone_ > 6.0) { s.phase = WAIT; s.left = 0; }
            return;
        }
        gone_ = 0.0;
        const Car &l = a->now, &c = b->now;
        if (trail_.empty()) trail_.push_back({l.p[0], l.p[1], l.p[2], 0.0});
        {
            const Crumb& e = trail_.back();
            const double d = hypot(l.p[0] - e.x, l.p[1] - e.y);
            if (d > 60.0) trail_.clear();                                        // put back on the road elsewhere
            else if (d >= 2.0) trail_.push_back({l.p[0], l.p[1], l.p[2], e.d + d});
            if (trail_.empty()) trail_.push_back({l.p[0], l.p[1], l.p[2], 0.0});
            if (trail_.size() > 1500) trail_.pop_front();
        }
        const float gap = behind(l, c);
        a->row.gap = b->row.gap = gap_of(gap);
        const float speed = hypotf(l.v[0], l.v[1]), dx = c.p[0] - l.p[0], dy = c.p[1] - l.p[1];
        const float ahead = dx * l.f[0] + dy * l.f[1], aside = fabsf(-dx * l.f[1] + dy * l.f[0]);
        if (speed > 10.0f) {                                                     // standing about scores nothing
            if (gap < 20.0f) b->score += dt * 10.0 * std::min(1.0f, (20.0f - gap) / 15.0f);
            else if (gap > 30.0f) a->score += dt * 10.0 * std::min(1.0f, (gap - 30.0f) / 50.0f);
        }
        passed_ = speed > 8.0f && ahead > 4.0f && ahead < 40.0f && aside < 15.0f ? passed_ + dt : 0.0;
        away_ = gap > 250.0f ? away_ + dt : 0.0;
        const bool passed = passed_ > 0.7, escaped = away_ > 2.0;
        if (passed) { b->score += 50.0; news(PASSED, b, a); }
        if (escaped) { a->score += 50.0; news(ESCAPED, a, b); }
        if (!passed && !escaped && s.left > 0) return;
        a->runs++; b->runs++;
        if (leg_++) { over(); return; }
        std::swap(lead_, chase_);                                                 // the same two the other way round
        phase(READY, 10);
        roles();
    }

    // How far the car behind is, along the way the one in front came.
    float behind(const Car& l, const Car& c) const
    {
        const float line = dist2(l, c);
        float best = 25.0f * 25.0f;
        double at = -1.0;
        for (size_t i = trail_.size(); i-- > 0;) {
            const Crumb& t = trail_[i];
            const float x = t.x - c.p[0], y = t.y - c.p[1], z = t.z - c.p[2], d = x * x + y * y + z * z * 4.0f;
            if (d < best) { best = d; at = t.d; }
            else if (at >= 0.0 && at - t.d > 80.0) break;                          // an earlier lap or the road below
        }
        if (at < 0.0) return line;
        const Crumb& e = trail_.back();
        return std::max(line, (float)(e.d - at) + hypotf(l.p[0] - e.x, l.p[1] - e.y));
    }
    static uint16_t gap_of(float m) { return m < 6500.0f ? (uint16_t)lroundf(m * 10.0f) : kNoGap; }

    void fill()
    {
        s.n = (uint8_t)std::min(p_.size(), (size_t)kMax);
        for (int i = 0; i < s.n; i++) { s.row[i] = p_[(size_t)i].row; s.row[i].score = (int32_t)lround(p_[(size_t)i].score); }
    }
};

}  // namespace party

int gt5_party_view(party::View* out);                                          // gt5_party.cpp; 0: no game goes on
