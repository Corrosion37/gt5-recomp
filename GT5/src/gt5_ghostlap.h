// gt5_ghostlap.h - a ghost lap as "Race the ghosts" uses it (gt5_ghostrace.cpp): read from a lap file, asked for its place at a
// lap time, compared with where the player is. And the camera's arithmetic for drawing it. Nothing of the game and no state
// here: GT5/linux/test_ghostrace.cpp runs all of it.
//
// A lap file (GT5\ghostrace\*.lap, written by scripts/ghosts.py): the line "GT5LAP 1", lines "name=value" (course, time, name,
// car), an empty line, then the replay itself as the game writes it, opened.
#ifndef GT5_GHOSTLAP_H
#define GT5_GHOSTLAP_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "gt5_replay_read.h"

namespace gt5ghost {

struct Sample { uint32_t ms; float p[3], q[4]; };          // the race's world: metres, y up; q turns the car's axes (right, up, back)

struct Lap {
    std::string name, car;
    uint64_t course = 0;                                   // the game's code of the track, 0 = not known
    uint32_t time = 0;                                     // the lap time the game's list gave, ms
    std::vector<Sample> at;
    std::string why;                                       // not empty: it can't be used
};

const size_t kMost = 7;                                    // laps in one race
const uint32_t kLongest = 60u * 60u * 1000u;

// The lap inside a replay: the stretch in which one car's lap clock runs from the line on without a break. Of several the one that
// lasts nearest to `want`; with want 0 the longest.
inline bool lap_from_replay(const uint8_t* d, size_t n, uint32_t want, std::vector<Sample>* out, std::string* why)
{
    static const uint32_t kStart = 1500;                   // later than this after the line it isn't a whole lap
    gt5_replay::Reader r;
    if (!r.open(d, n)) { *why = r.why(); return false; }
    std::vector<Sample> run[gt5_replay::MAX_CARS];
    int lap[gt5_replay::MAX_CARS];
    out->clear();
    double best = 1e18;
    auto close = [&](int i) {
        std::vector<Sample>& s = run[i];
        if (s.size() >= 120 && s.front().ms <= kStart) {
            const double off = want ? fabs((double)s.back().ms - want) : -(double)s.back().ms;
            if (off < best) { best = off; out->swap(s); }
        }
        s.clear();
    };
    while (r.next()) {
        for (int i = 0; i < r.cars(); i++) {
            const gt5_replay::Entry& e = r.entry(i);
            const gt5_replay::Car& c = r.car(i);
            if (!e.there || !c.there) { close(i); continue; }
            std::vector<Sample>& s = run[i];
            // The clock starts over at the line. In the first lap of a race the lap's number changes while it runs on.
            if (!s.empty() && (e.time < s.back().ms || e.time > s.back().ms + 1000 || (e.lap != lap[i] && e.time < kStart))) close(i);
            lap[i] = e.lap;
            Sample x;
            x.ms = e.time;
            memcpy(x.p, c.pose.place, sizeof x.p);
            memcpy(x.q, c.pose.turn, sizeof x.q);
            bool ok = x.ms <= kLongest;
            for (float f : x.p) ok = ok && f == f && fabsf(f) < 1e5f;
            for (float f : x.q) ok = ok && f == f && fabsf(f) < 1.5f;
            if (!ok) { s.clear(); continue; }
            if (!s.empty() && s.back().ms == x.ms) s.back() = x;       // the clock stands
            else s.push_back(x);
        }
        for (int i = r.cars(); i < gt5_replay::MAX_CARS; i++) if (!run[i].empty()) close(i);
    }
    for (int i = 0; i < gt5_replay::MAX_CARS; i++) close(i);
    if (*r.why()) { *why = r.why(); out->clear(); return false; }
    if (out->empty()) { *why = "no whole lap in it"; return false; }
    if (want && fabs((double)out->back().ms - want) > 2000.0) { *why = "its lap isn't as long as its lap time"; out->clear(); return false; }
    return true;
}

inline bool lap_from_file(const uint8_t* d, size_t n, Lap* o)
{
    *o = Lap();
    static const char kFirst[] = "GT5LAP 1\n";
    if (n < sizeof kFirst || memcmp(d, kFirst, sizeof kFirst - 1)) { o->why = "not a lap file"; return false; }
    size_t at = sizeof kFirst - 1;
    for (;;) {
        const uint8_t* e = (const uint8_t*)memchr(d + at, '\n', n - at < 1024 ? n - at : 1024);
        if (!e) { o->why = "damaged"; return false; }
        const std::string line((const char*)d + at, (const char*)e);
        at = (size_t)(e - d) + 1;
        if (line.empty()) break;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "name") o->name = v;
        else if (k == "car") o->car = v;
        else if (k == "course") o->course = strtoull(v.c_str(), nullptr, 10);
        else if (k == "time") o->time = (uint32_t)strtoul(v.c_str(), nullptr, 10);
    }
    return lap_from_replay(d + at, n - at, o->time, &o->at, &o->why);
}

// Where the lap's car is at a lap time. *i: where it was found last. false: before the lap or after it.
inline bool lap_at(const Lap& l, double ms, size_t* i, Sample* o)
{
    const std::vector<Sample>& s = l.at;
    if (s.size() < 2 || ms < 0.0 || ms > (double)s.back().ms) return false;
    if (ms <= s.front().ms) { *i = 0; *o = s.front(); return true; }
    size_t k = *i < s.size() - 1 ? *i : 0;
    if (!(s[k].ms <= ms && ms <= s[k + 1].ms) && !(k + 2 < s.size() && s[k + 1].ms <= ms && ms <= s[k + 2].ms && ++k)) {
        size_t lo = 0, hi = s.size() - 1;
        while (hi - lo > 1) { const size_t mid = (lo + hi) / 2; if (s[mid].ms <= ms) lo = mid; else hi = mid; }
        k = lo;
    }
    *i = k;
    const Sample &a = s[k], &b = s[k + 1];
    const double t = b.ms > a.ms ? (ms - a.ms) / (double)(b.ms - a.ms) : 0.0;
    double dot = 0.0, len = 0.0;
    for (int j = 0; j < 4; j++) dot += (double)a.q[j] * b.q[j];
    o->ms = (uint32_t)ms;
    for (int j = 0; j < 3; j++) o->p[j] = (float)(a.p[j] + (b.p[j] - a.p[j]) * t);
    for (int j = 0; j < 4; j++) { o->q[j] = (float)(a.q[j] * (1.0 - t) + b.q[j] * (dot < 0.0 ? -t : t)); len += (double)o->q[j] * o->q[j]; }
    len = len > 0.0 ? 1.0 / sqrt(len) : 0.0;
    for (int j = 0; j < 4; j++) o->q[j] = (float)(o->q[j] * len);
    return true;
}

// The lap time at which the lap's car passed the place p, for a player who is there at `ms`. *i as above, SIZE_MAX: look
// everywhere. false: the player isn't on that lap's way (off_m: how far away that may be).
inline bool lap_passed(const Lap& l, const float p[3], double ms, size_t* i, float off_m, double* passed)
{
    const std::vector<Sample>& s = l.at;
    if (s.size() < 2) return false;
    const size_t n = s.size() - 1;
    size_t from = 0, to = n;
    const bool near_ = *i <= n;
    if (near_) { from = *i > 240 ? *i - 240 : 0; to = *i + 480 < n ? *i + 480 : n; }
    double best = 1e18, at = 0.0, off = 1e18;
    size_t where = 0;
    const size_t step = near_ ? 1 : 8;                                                    // everywhere: coarse, the next look is a close one
    for (size_t k = from; k < to; k += step) {
        const Sample &a = s[k], &b = s[k + step < n ? k + step : n];
        double d[3], e[3], dd = 0.0, de = 0.0;
        for (int j = 0; j < 3; j++) { d[j] = (double)b.p[j] - a.p[j]; e[j] = (double)p[j] - a.p[j]; dd += d[j] * d[j]; de += d[j] * e[j]; }
        double t = dd > 1e-9 ? de / dd : 0.0;
        t = t < 0.0 ? 0.0 : t > 1.0 ? 1.0 : t;
        double m = 0.0;
        for (int j = 0; j < 3; j++) { const double x = e[j] - d[j] * t; m += x * x; }
        m = sqrt(m);
        const double when = a.ms + ((double)b.ms - a.ms) * t, score = m + (near_ ? 0.0 : fabs(when - ms) * 0.002);   // a track that passes itself
        if (score < best) { best = score; off = m; at = when; where = k; }
    }
    if (off > off_m) { *i = (size_t)-1; return false; }
    *i = where;
    *passed = at;
    return true;
}

// The player's lap clock comes with each step of the race, the pictures at other moments: this runs on in between, evenly, and
// stands when the race stands.
struct Clock {
    double ms = 0.0, last_s = 0.0;
    bool runs = false;
    double read(double now_s, double lap_ms, double lap_at_s)
    {
        double since = (now_s - lap_at_s) * 1000.0;
        since = since < 0.0 ? 0.0 : since > 34.0 ? 34.0 : since;                    // two steps: then the race stands
        const double should = lap_ms + since, dt = (now_s - last_s) * 1000.0;
        if (!runs || dt < 0.0 || dt > 250.0 || fabs(should - ms) > 60.0) ms = should;
        else {
            const double next = ms + dt + (should - (ms + dt)) * 0.1, most = lap_ms + 34.0;
            ms = next < ms ? ms : next > most ? (most > ms ? most : ms) : next;
        }
        runs = true;
        last_s = now_s;
        return ms;
    }
};

// ---- the picture ----------------------------------------------------------------------------------------------------------

// The game's view and projection of one picture (gt5_freecam.cpp: a view is the inverse of the eye's matrix, row vectors, y up;
// a projection has the field of view in its first two diagonal entries).
struct Camera {
    double r[3], u[3], b[3], eye[3], sx = 0.0, sy = 0.0;
    bool ok = false;
    bool set(const float v[16], const float p[16])
    {
        ok = false;
        for (int i = 0; i < 3; i++) { r[i] = v[4 * i]; u[i] = v[4 * i + 1]; b[i] = v[4 * i + 2]; }
        double rr = 0, uu = 0, bb = 0, ru = 0;
        for (int i = 0; i < 3; i++) {
            eye[i] = -((double)v[12] * r[i] + (double)v[13] * u[i] + (double)v[14] * b[i]);
            rr += r[i] * r[i]; uu += u[i] * u[i]; bb += b[i] * b[i]; ru += r[i] * u[i];
        }
        sx = fabs((double)p[0]); sy = fabs((double)p[5]);
        ok = fabs(rr - 1) < 0.05 && fabs(uu - 1) < 0.05 && fabs(bb - 1) < 0.05 && fabs(ru) < 0.05 && sx > 0.05 && sx < 50 && sy > 0.05 && sy < 50;
        return ok;
    }
    double shape() const { return sy / sx; }               // width over height of the picture it is for
    // o: right, up, away from the eye, in metres.
    void see(const double p[3], double o[3]) const
    {
        const double d[3] = { p[0] - eye[0], p[1] - eye[1], p[2] - eye[2] };
        o[0] = d[0] * r[0] + d[1] * r[1] + d[2] * r[2];
        o[1] = d[0] * u[0] + d[1] * u[1] + d[2] * u[2];
        o[2] = -(d[0] * b[0] + d[1] * b[1] + d[2] * b[2]);
    }
    // 0..1 across and down the picture; s[2] > 0.
    void screen(const double s[3], float xy[2]) const
    {
        xy[0] = (float)(0.5 + 0.5 * sx * s[0] / s[2]);
        xy[1] = (float)(0.5 - 0.5 * sy * s[1] / s[2]);
    }
};

inline void turn(const float q[4], const double v[3], double o[3])
{
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    const double tx = 2 * (y * v[2] - z * v[1]), ty = 2 * (z * v[0] - x * v[2]), tz = 2 * (x * v[1] - y * v[0]);
    o[0] = v[0] + w * tx + y * tz - z * ty;
    o[1] = v[1] + w * ty + z * tx - x * tz;
    o[2] = v[2] + w * tz + x * ty - y * tx;
}

// A face in front of the eye: cut off what is nearer than `near_m`. in: n corners as Camera::see gives them; out: room for n + 1.
inline int cut_near(const double in[][3], int n, double near_m, double out[][3])
{
    int m = 0;
    for (int i = 0; i < n; i++) {
        const double *a = in[i], *c = in[(i + 1) % n];
        const bool ia = a[2] >= near_m, ic = c[2] >= near_m;
        if (ia) { for (int k = 0; k < 3; k++) out[m][k] = a[k]; m++; }
        if (ia != ic) {
            const double t = (near_m - a[2]) / (c[2] - a[2]);
            for (int k = 0; k < 3; k++) out[m][k] = a[k] + (c[k] - a[k]) * t;
            m++;
        }
    }
    return m;
}

// The shape drawn for a ghost: a plain closed car, not a model of any. x right, y up, -z the front; metres from the place the game
// keeps for a car, which lies about 0.2 over the road.
struct Shape {
    double v[16][3];
    int face[14][4];
};
inline const Shape& shape()
{
    // Each face's corners go round to the left as seen from outside.
    // the body's lower ring and upper ring (front left, front right, back right, back left), then the cabin's foot and roof
    static const Shape s = {
        { {-0.86, -0.08, -2.15}, {0.86, -0.08, -2.15}, {0.88, -0.05, 2.10}, {-0.88, -0.05, 2.10},
          {-0.80, 0.36, -2.00}, {0.80, 0.36, -2.00}, {0.82, 0.55, 2.05}, {-0.82, 0.55, 2.05},
          {-0.78, 0.52, -0.75}, {0.78, 0.52, -0.75}, {0.78, 0.60, 1.70}, {-0.78, 0.60, 1.70},
          {-0.58, 1.02, 0.05}, {0.58, 1.02, 0.05}, {0.56, 1.00, 1.05}, {-0.56, 1.00, 1.05} },
        { {0, 4, 5, 1}, {1, 5, 6, 2}, {2, 6, 7, 3}, {3, 7, 4, 0},          // front, right, back, left
          {4, 8, 9, 5}, {7, 6, 10, 11},                                    // bonnet, boot
          {5, 9, 10, 6}, {4, 7, 11, 8},                                    // the shoulders
          {8, 12, 13, 9}, {9, 13, 14, 10}, {10, 14, 15, 11}, {11, 15, 12, 8}, {12, 15, 14, 13},      // the cabin
          {3, 0, 1, 2} } };                                                // the floor
    return s;
}
const int kFaces = 14;

}  // namespace gt5ghost
#endif
