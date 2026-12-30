// gt5_courselive.h - A Course Maker road as GT5's own file has it (wip_v0102\course\FORMAT.md, "layer 3"), read and checked
// before the game gets to see it, and where on it a car is. Plain arithmetic, no game: GT5\linux\test_courselive.cpp.
//
// The game's course builder trusts its road: with some it never comes back, with others it writes past its tables. A road
// that comes while the game runs (gt5_courselive.cpp) goes through check() first; what it says no to never reaches the game.
#pragma once

#include <algorithm>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// For some seconds of a change the game has no track to draw and shows black. menu/gt5_menu_ui.cpp lays this over it: the line of the road
// that comes, seen from above as in the track editor, drawn as far as the work has got.
struct Gt5RoadSheet {
    unsigned seq = 0;                                          // which road
    bool on = false, loop = false;
    float km = 0, part = 0;                                    // its length; how far the work is, 0 to 1
    int n = 0;
    float x[256] = {}, y[256] = {};                            // -1 to 1, in the road's own proportions, y down
};
bool gt5_courselive_sheet(Gt5RoadSheet* o);                    // = o->on. Any thread, once a picture

namespace gt5live {

struct Point { float x = 0, y = 0, z = 0; };                 // metres, y up

struct Row { Point p[5]; };                                   // verge, road edge, middle, road edge, verge
struct Segment { uint32_t points = 0, start = 0; float radius = 0; };
struct Zone { uint32_t kind = 0; float from = 0, to = 0; };

struct Road {
    uint32_t version = 0, flags = 0;
    uint64_t theme = 0;                                       // the course code of the scenery
    float length = 0, start = 0, goal = 0;
    std::vector<Row> rows;
    std::vector<Segment> segments;
    std::vector<float> bounds;
    std::vector<Zone> zones;
    std::vector<float> at;                                    // metres along the road's middle at every row
    bool loop() const { return flags & 1u; }
};

// Why a road is not taken: a short code for game.txt, nullptr = fine.
typedef const char* Why;

const uint32_t kMagic = 0x35595750u;                          // '5YWP'
const size_t kMostBytes = 4u << 20;                           // the game's longest are about 500 KB
const uint32_t kMostRows = 16000, kMostSegments = 2000, kMostZones = 2000, kMostBounds = 64, kMostText = 4096;

class Reader {
public:
    Reader(const uint8_t* d, size_t n) : d_(d), n_(n) {}
    bool ok() const { return ok_; }
    size_t at() const { return at_; }
    uint32_t u32()
    {
        if (n_ - at_ < 4) { ok_ = false; at_ = n_; return 0; }
        const uint8_t* const p = d_ + at_;
        at_ += 4;
        return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    }
    uint64_t u64() { const uint64_t hi = u32(); return hi << 32 | u32(); }
    float f32() { const uint32_t v = u32(); float f; memcpy(&f, &v, 4); return f; }
    void text()
    {
        const uint32_t n = u32();
        const size_t whole = ((size_t)n + 3u) & ~(size_t)3u;
        if (n > kMostText || n_ - at_ < whole) { ok_ = false; at_ = n_; return; }
        at_ += whole;
    }
    bool room(uint32_t count, size_t each) const { return ok_ && (n_ - at_) / each >= count; }

private:
    const uint8_t* d_;
    size_t n_, at_ = 0;
    bool ok_ = true;
};

inline bool finite(float v) { return v == v && v > -1e7f && v < 1e7f; }
inline float apart(const Point& a, const Point& b)
{
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return sqrtf(x * x + y * y + z * z);
}

inline Why read(const uint8_t* d, size_t n, Road* o)
{
    if (n < 64 || n > kMostBytes) return "size";
    Reader r(d, n);
    if (r.u32() != kMagic) return "not_a_road";
    o->version = r.u32();
    if (o->version > 0x50000u) return "version";
    o->flags = r.u32();
    o->theme = r.u64();
    o->length = r.f32();
    r.text();                                                 // title, author
    r.text();
    r.u32();
    r.u32();                                                  // date and time
    o->start = r.f32();
    o->goal = r.f32();
    const uint32_t rows = r.u32();
    if (rows > kMostRows || !r.room(rows, 60)) return "rows";
    o->rows.resize(rows);
    for (Row& w : o->rows)
        for (Point& p : w.p) { p.x = r.f32(); p.y = r.f32(); p.z = r.f32(); }
    const uint32_t segments = r.u32();
    if (segments > kMostSegments || !r.room(segments, 12)) return "segments";
    o->segments.resize(segments);
    for (Segment& s : o->segments) { s.points = r.u32(); s.start = r.u32(); s.radius = r.f32(); }
    const uint32_t extra = r.u32();
    if (extra > 4096 || !r.room(extra, 16)) return "extra";
    for (uint32_t i = 0; i < extra * 4u; i++) r.u32();
    const uint32_t bounds = r.u32();
    if (bounds > kMostBounds || !r.room(bounds, 4)) return "bounds";
    o->bounds.resize(bounds);
    for (float& b : o->bounds) b = r.f32();
    const uint32_t zones = r.u32();
    if (zones > kMostZones || !r.room(zones, 12)) return "zones";
    o->zones.resize(zones);
    for (Zone& z : o->zones) { z.kind = r.u32(); z.from = r.f32(); z.to = r.f32(); }
    r.u32();                                                  // what follows is what the game's own editor was asked for: not needed here
    if (!r.ok()) return "cut_short";
    o->at.assign(rows, 0.0f);
    double sum = 0;
    for (uint32_t i = 1; i < rows; i++) {
        sum += apart(o->rows[i].p[2], o->rows[i - 1].p[2]);
        o->at[i] = (float)sum;
    }
    return nullptr;
}

// What the game's builder needs to be true (FORMAT.md, "Editing rules", each seen in the game).
inline Why check(const Road& o)
{
    const size_t n = o.rows.size();
    if (n < 32) return "rows";
    if (!finite(o.length) || !finite(o.start) || !finite(o.goal) || o.length < 300.0f || o.length > 40000.0f) return "length";
    for (const Row& w : o.rows)
        for (const Point& p : w.p)
            if (!finite(p.x) || !finite(p.y) || !finite(p.z) || fabsf(p.x) > 30000.0f || fabsf(p.z) > 30000.0f || fabsf(p.y) > 5000.0f) return "place";
    for (size_t i = 0; i < n; i++) {
        const Row& w = o.rows[i];
        const float left = apart(w.p[1], w.p[2]), right = apart(w.p[3], w.p[2]);
        if (left < 1.0f || right < 1.0f || left > 40.0f || right > 40.0f) return "width";
        if (apart(w.p[0], w.p[1]) > 80.0f || apart(w.p[4], w.p[3]) > 80.0f) return "verge";
        if (i) {
            const float step = o.at[i] - o.at[i - 1];
            if (step < 0.05f || step > 30.0f) return "steps";
        }
    }
    const float whole = o.at[n - 1];
    if (fabsf(whole - o.length) > 1.0f + 0.002f * whole) return "length";
    if (o.loop() && apart(o.rows[0].p[2], o.rows[n - 1].p[2]) > 0.5f) return "not_closed";
    // The pieces: end to end over all rows.
    if (o.segments.empty()) return "segments";
    uint64_t from = 0;
    for (const Segment& s : o.segments) {
        if (s.points < 2 || s.start != from || !finite(s.radius)) return "segments";
        from += s.points - 1u;
        if (from > n - 1u) return "segments";
    }
    if (from != n - 1u) return "segments";
    if (o.loop() ? !(o.start >= 0 && o.start <= whole) : !(o.start >= 5.0f && o.goal <= whole - 5.0f && o.goal > o.start)) return "start";   // (which zones they lie in: fits() below)
    float last = -1.0f;
    for (const float b : o.bounds) {
        if (!finite(b) || b <= last || b > whole + 1.0f) return "bounds";
        last = b;
    }
    // The zones: every metre of the road lies in one. Which kinds there are is the scenery's to say (kinds() below).
    if (o.zones.empty()) return "zones";
    std::vector<Zone> in(o.zones);
    for (const Zone& z : in) {
        if (!finite(z.from) || !finite(z.to) || z.from < -1.0f || z.to <= z.from || z.to > 2.0f * whole) return "zones";
        if (!o.loop() && z.to > whole + 1.0f) return "zones";
    }
    std::sort(in.begin(), in.end(), [](const Zone& a, const Zone& b) { return a.from < b.from; });
    float reach = 0.0f;
    for (const Zone& z : in) {
        if (z.from > reach + 1.0f) return "zones";
        if (z.to > reach) reach = z.to;
    }
    if (reach < whole - 2.0f) return "zones";
    return nullptr;
}

// What a scenery has for the zones, by kind: 1 and 2 are the start and the finish of a road from A to B, 4 the start of a loop,
// 3 the join of its ends, 0 anything. The builder looks a zone's kind up without a look at how many there are.
struct Kind { uint32_t role = 0; float length = 0, line = 0; };
inline Why fits(const Road& o, const std::vector<Kind>& kinds, size_t rails)
{
    bool start = false, finish = o.loop();
    for (const Zone& z : o.zones) {
        if (z.kind >= kinds.size() || z.kind >= rails) return "kind";
        const uint32_t role = kinds[z.kind].role;
        start |= role == (o.loop() ? 4u : 1u);
        finish |= role == 2u;
        // A road from A to B: its two lines lie in the pieces made for them, as the game's own road maker has it.
        if (!o.loop() && ((role == 1u && !(o.start >= z.from && o.start <= z.to)) || (role == 2u && !(o.goal >= z.from && o.goal <= z.to)))) return "start";
    }
    return start && finish ? nullptr : "no_start";
}

// How far along the road's middle this place is, seen from above, and how far beside it (+ to the left of the way round, as
// the rows' first points lie). near_m: where it was last, so that a road that passes itself doesn't make it jump; -1 = anywhere.
struct Along { float metres = -1.0f, beside = 0.0f, away = 1e9f, height = 0.0f; Point way; };
inline Along along(const Road& o, float x, float z, float near_m = -1.0f)
{
    Along best;
    const size_t n = o.rows.size();
    if (n < 2 || o.at.size() != n) return best;
    const float whole = o.at[n - 1];
    float best_cost = 1e18f;
    for (size_t i = 0; i + 1 < n; i++) {
        const Point &a = o.rows[i].p[2], &b = o.rows[i + 1].p[2];
        const float dx = b.x - a.x, dz = b.z - a.z, dd = dx * dx + dz * dz;
        float t = dd > 1e-6f ? ((x - a.x) * dx + (z - a.z) * dz) / dd : 0.0f;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        const float px = a.x + t * dx - x, pz = a.z + t * dz - z, away = sqrtf(px * px + pz * pz);
        const float m = o.at[i] + t * (o.at[i + 1] - o.at[i]);
        float cost = away;
        if (near_m >= 0) {
            float d = fabsf(m - near_m);
            if (o.loop() && d > whole * 0.5f) d = whole - d;
            if (d > 60.0f) cost += 0.25f * (d - 60.0f);
        }
        if (cost >= best_cost) continue;
        best_cost = cost;
        const float dl = sqrtf(dd) > 1e-3f ? sqrtf(dd) : 1.0f;
        const Point& l = o.rows[i].p[1];
        const float side = (l.x - a.x) * dz - (l.z - a.z) * dx, mine = -(px * dz - pz * dx);
        best.metres = m;
        best.away = away;
        best.beside = (mine >= 0) == (side >= 0) ? away : -away;
        best.height = a.y + t * (b.y - a.y);
        best.way = Point{dx / dl, 0.0f, dz / dl};
    }
    return best;
}

// The place that many metres along the road.
inline Point place(const Road& o, float m)
{
    const size_t n = o.rows.size();
    if (n < 2) return Point();
    const float whole = o.at[n - 1];
    if (o.loop() && whole > 0) { m = fmodf(m, whole); if (m < 0) m += whole; }
    size_t lo = 0, hi = n - 1;
    while (hi - lo > 1) { const size_t mid = (lo + hi) / 2; (o.at[mid] <= m ? lo : hi) = mid; }
    const float d = o.at[hi] - o.at[lo], t = d > 1e-6f ? (m - o.at[lo]) / d : 0.0f, u = t < 0 ? 0 : t > 1 ? 1 : t;
    const Point &a = o.rows[lo].p[2], &b = o.rows[hi].p[2];
    return Point{a.x + u * (b.x - a.x), a.y + u * (b.y - a.y), a.z + u * (b.z - a.z)};
}

// ---- the editor's wishes: want.txt, key=value lines ----
inline std::string value(const std::string& s, const char* key)
{
    const std::string k = std::string(key) + "=";
    for (size_t at = 0; at < s.size();) {
        size_t end = s.find_first_of("\r\n", at);
        if (end == std::string::npos) end = s.size();
        if (!s.compare(at, k.size(), k)) return s.substr(at + k.size(), end - at - k.size());
        at = end + 1;
    }
    return std::string();
}
// A number inside its bounds, or what it is otherwise.
inline float number(const std::string& v, float lo, float hi, float other)
{
    char* end = nullptr;
    const float f = strtof(v.c_str(), &end);
    return end != v.c_str() && finite(f) && f >= lo && f <= hi ? f : other;
}
// For the game's own road maker, as its Course Maker's page has them: the four of a section go from 0 to 1.
struct Section { float width = 0.5f, curvy = 0.5f, sharpness = 0.5f, bank = 0.5f; };
struct Wish {
    uint32_t theme = 0, seed = 0, kind = 0, length_type = 0;   // theme 0: the scenery that is there; kind 0 a loop, 1 one way; length_type 0 metres, 1 time
    float length = 3000.0f;
    std::vector<Section> sections;
};
const int kMostSections = 16;
inline Wish wish(const std::string& t)
{
    Wish o;
    o.theme = (uint32_t)strtoull(value(t, "theme").c_str(), nullptr, 16);
    o.kind = value(t, "kind") == "oneway" ? 1 : 0;
    o.seed = (uint32_t)strtoul(value(t, "seed").c_str(), nullptr, 10);
    o.length_type = value(t, "length_type") == "time" ? 1 : 0;
    o.length = number(value(t, "length"), 100.0f, 20000.0f, 3000.0f);
    for (int i = 0; i < kMostSections; i++) {
        const std::string v = value(t, ("section" + std::to_string(i)).c_str());
        if (v.empty()) { if (!i) continue; break; }            // counted from 0 or from 1
        float f[4] = {0.5f, 0.5f, 0.5f, 0.5f};
        size_t at = 0;
        for (float& x : f) {
            size_t end = v.find(',', at);
            if (end == std::string::npos) end = v.size();
            x = number(v.substr(at, end - at), 0.0f, 1.0f, 0.5f);
            if (end == v.size()) break;
            at = end + 1;
        }
        o.sections.push_back({f[0], f[1], f[2], f[3]});
    }
    if (o.sections.empty()) o.sections.resize(2);
    return o;
}

}  // namespace gt5live
