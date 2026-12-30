// [laps] gt5_lapline.cpp -- the line of every clean lap, for the launcher's lap comparison (app/LapCompare.cs, scripts/lap_lines.py).
//
//   GT5_LAP_LINES   1 = a lap the player drives from the line to the line is kept: time, speed, pedals, gear, steering and place,
//                   every 5 metres. Off by default; applies live, from the next line on.
//
// Not kept: a lap the autopilot had a hand in, a replay's, one that was begun anew or stopped for long. The ghost of a time trial (your own
// or the one of a friend's code) is kept too, once it has gone all the way round before you: it starts with your lap, so your lap's clock is its own.
//
// laps/lines/<track>-<car>/<time in ms>-<when>.lap (numbers in hex as the game has them), a ghost's with a g before it; the 20 fastest of
// each. Little endian: "GT5LAP1\n", ms u32, flags u32 (1 a ghost, 2 the car or its tyres were changed by a mod, 4 no places, 8 no pedals), track u64, car u64,
// when u64 (seconds since 1970), metres f32, points u32; each point 20 bytes: t u32 (ms), x f32, y f32, speed u16 (cm/s), throttle u8, brake u8
// (0..255), gear u8 (0 reverse), steering s8 (-127 left), 2 bytes 0; the last point is the line itself. Then the CRC-32 of all before it.
// Written on a thread of its own, whole or not at all.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "gt5_lapline.h"

extern "C" int gt5_setting_bool(const char* key, int if_unset);
extern "C" void gt5_settings_on_change(const char* key, void (*fn)(const char* key, const char* old_value, const char* value, void* user), void* user);
extern "C" void gt5_telemetry_refresh_wants(void);   // gt5_telemetry.cpp: whether the car is read follows

namespace {

namespace fs = std::filesystem;

const double kStep = 5.0;                 // metres between two points
const size_t kMax = 12000;                // 60 km
const size_t kKeep = 20;
const char* s_dir = "laps/lines";         // from the GT5 folder, where the game runs

std::atomic<bool> s_on{false};

struct Sample { double t = 0, d = 0; Gt5LapCar c = {}; };        // t: ms since the line, d: metres since it
struct Point { float t, x, y, v, thr, brk, steer; int gear; };
struct Lap {
    std::vector<Point> p;
    bool places = true;
    void clear() { p.clear(); places = true; }
};
struct Done { Lap lap; uint32_t ms = 0; double metres = 0; uint64_t course = 0, car = 0; bool ghost = false, changed = false, pedals = false; };

// ------------------------------------------------------------------ the file
uint32_t crc(const std::string& s)
{
    uint32_t c = 0xFFFFFFFFu;
    for (unsigned char b : s) {
        c ^= b;
        for (int i = 0; i < 8; i++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}
template <class T> void add(std::string& s, T v) { s.append((const char*)&v, sizeof v); }   // (every PC this runs on is little endian)
int in(float v, float k, int lo, int hi) { const float x = v * k; return x != x ? 0 : (int)lroundf(fminf(fmaxf(x, (float)lo), (float)hi)); }

std::string file_of(const Done& d, uint64_t when)
{
    std::string s = "GT5LAP1\n";
    s.reserve(64 + d.lap.p.size() * 20);
    add(s, d.ms);
    add(s, (uint32_t)((d.ghost ? 1 : 0) | (d.changed ? 2 : 0) | (d.lap.places ? 0 : 4) | (d.pedals ? 0 : 8)));
    add(s, d.course); add(s, d.car); add(s, when);
    add(s, (float)d.metres); add(s, (uint32_t)d.lap.p.size());
    for (const Point& p : d.lap.p) {
        add(s, (uint32_t)lroundf(fmaxf(p.t, 0.0f)));
        add(s, d.lap.places ? p.x : 0.0f); add(s, d.lap.places ? p.y : 0.0f);
        add(s, (uint16_t)in(p.v, 100.0f, 0, 65535));
        add(s, (uint8_t)in(p.thr, 255.0f, 0, 255)); add(s, (uint8_t)in(p.brk, 255.0f, 0, 255));
        add(s, (uint8_t)std::clamp(p.gear, 0, 15)); add(s, (int8_t)in(p.steer, 127.0f, -127, 127));
        add(s, (uint16_t)0);
    }
    add(s, crc(s));
    return s;
}

// "<g if a ghost><ms>-<when>.lap": 0 = not a lap's file.
uint32_t ms_of(const std::string& name, bool* ghost)
{
    *ghost = name[0] == 'g';
    const char* s = name.c_str() + *ghost;
    char* e;
    const unsigned long ms = strtoul(s, &e, 10);
    return e != s && *e == '-' && name.size() > 4 && name.compare(name.size() - 4, 4, ".lap") == 0 ? (uint32_t)ms : 0;
}

void keep(const Done& d)
{
    static std::mutex mx;
    std::lock_guard<std::mutex> lk(mx);
    static bool said_ok, said_bad;
    std::error_code ec;
    char t[96];
    snprintf(t, sizeof t, "%s/%llx-%llx", s_dir, (unsigned long long)d.course, (unsigned long long)d.car);
    const fs::path dir = t;
    fs::create_directories(dir, ec);
    std::vector<std::pair<uint32_t, fs::path>> there;             // of the same sort
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        bool g;
        const std::string name = it->path().filename().string();
        if (name.size() > 4 && name.compare(name.size() - 4, 4, ".tmp") == 0) { std::error_code e2; fs::remove(it->path(), e2); continue; }
        const uint32_t ms = ms_of(name, &g);
        if (!ms) continue;
        const uint32_t off = ms > d.ms ? ms - d.ms : d.ms - ms;
        // Shown once more by a replay, or by the game's ghost of your own lap (whose time is measured here, to a few thousandths).
        if (off == 0 || (d.ghost && off <= 30)) return;
        if (g == d.ghost) there.push_back({ms, it->path()});
    }
    std::sort(there.begin(), there.end());
    if (there.size() >= kKeep && d.ms >= there[kKeep - 1].first) return;
    const uint64_t when = (uint64_t)time(nullptr);
    snprintf(t, sizeof t, "%s%08u-%llu.lap", d.ghost ? "g" : "", d.ms, (unsigned long long)when);
    const fs::path file = dir / t, tmp = dir / (std::string(t) + ".tmp");
    const std::string all = file_of(d, when);
    FILE* f = fopen(tmp.string().c_str(), "wb");
    bool ok = f && fwrite(all.data(), 1, all.size(), f) == all.size();
    if (f && fclose(f) != 0) ok = false;
    if (ok) { fs::rename(tmp, file, ec); ok = !ec; }
    if (!ok) {
        fs::remove(tmp, ec);
        if (!said_bad) { said_bad = true; fprintf(stderr, "[laps] %s can't be written: this lap isn't kept\n", file.string().c_str()); }
        return;
    }
    for (size_t i = kKeep - 1; i < there.size(); i++) fs::remove(there[i].second, ec);
    if (!said_ok) { said_ok = true; fprintf(stderr, "[laps] the lines of clean laps go to laps\\lines (GT5_LAP_LINES)\n"); }
    fprintf(stderr, "[laps] %s %u:%06.3f kept: %.0f m, %zu points%s\n", d.ghost ? "the ghost's" : "a lap of", d.ms / 60000, (d.ms % 60000) / 1000.0, d.metres,
            d.lap.p.size(), d.lap.places ? "" : ", no places");
}

void keep_later(Done&& d)
{
    std::thread([d = std::move(d)] { keep(d); }).detach();
}

// ------------------------------------------------------------------ from one update to the next
Point between(const Sample& a, const Sample& b, double f)
{
    const float g = (float)f;
    auto mix = [&](float x, float y) { return x + (y - x) * g; };
    Point p;
    p.t = (float)(a.t + (b.t - a.t) * f);
    p.x = mix(a.c.pos[0], b.c.pos[0]); p.y = mix(a.c.pos[1], b.c.pos[1]);
    p.v = mix(a.c.speed, b.c.speed); p.thr = mix(a.c.throttle, b.c.throttle); p.brk = mix(a.c.brake, b.c.brake); p.steer = mix(a.c.steer, b.c.steer);
    p.gear = f < 0.5 ? a.c.gear : b.c.gear;
    return p;
}
// The points between two updates, up to `end` metres.
void points(Lap& l, const Sample& a, const Sample& b, double end)
{
    if (!a.c.placed || !b.c.placed) l.places = false;
    while (l.p.size() < kMax) {
        const double at = (double)l.p.size() * kStep;
        if (at > b.d || at >= end) return;
        if (b.d - a.d < 1e-6) return;
        l.p.push_back(between(a, b, std::clamp((at - a.d) / (b.d - a.d), 0.0, 1.0)));
    }
}

double flat(const float* a, const float* b) { return hypot((double)a[0] - b[0], (double)a[1] - b[1]); }

// The line, as the place and the way it was crossed.
struct Line {
    float at[3] = {}, dir[2] = {};
    bool known = false;
    void set(const float* p, const float* before, const float* after)
    {
        const double w = flat(before, after);
        known = w > 0.1 && w < 50.0;
        if (!known) return;
        memcpy(at, p, sizeof at);
        dir[0] = (float)((after[0] - before[0]) / w); dir[1] = (float)((after[1] - before[1]) / w);
    }
    double past(const float* p) const { return ((double)p[0] - at[0]) * dir[0] + ((double)p[1] - at[1]) * dir[1]; }
    // Crossed between two updates: how far between them (0..1), or -1.
    double crossed(const float* a, const float* b) const
    {
        const double x = past(a), y = past(b);
        return known && x < 0 && y >= 0 && flat(b, at) < 40.0 && fabsf(b[2] - at[2]) < 6.0f ? -x / (y - x) : -1.0;
    }
};

struct Mine {
    Lap lap;
    Sample last;
    Line line;
    bool have = false;                    // `last` is the update before this one, of the same drive
    bool on = false;                      // this lap is being collected
    bool final = false;                   // as the last update said
    uint32_t last_ms = 0;
    uint64_t last_course = 0;
    bool last_changed = false;
    bool wait = false;                    // the race's last lap is whole; the next update tells its time to the thousandth
    Done done;
} s_me;

// The last update before the line, where nothing comes after it: the bit that was left, at the speed it had (m/s). false: it wasn't at the line.
bool to_the_line(const Line& line, const Sample& last, double speed, Sample* e)
{
    if (!line.known || last.d <= 300.0 || speed < 5.0 || flat(last.c.pos, line.at) > 40.0) return false;
    const double left = -line.past(last.c.pos);
    if (left < 0 || left > 0.1 * speed + 1.0) return false;
    *e = last;
    e->d += left; e->t += left / speed * 1000.0;
    memcpy(e->c.pos, line.at, sizeof e->c.pos);
    return true;
}

struct Ghost {
    Lap lap;
    Sample last;
    Line line;
    int state = 0;                        // 0 not followed, 1 seen once this lap, 2 followed
    double speed = 0;                     // m/s, from its last step
    uint64_t course = 0, car = 0;
} s_gh[2];

// Over the line, `f` of the way from its last update to `s`.
void ghost_done(Ghost& g, const Sample& s, double f)
{
    const double t = g.last.t + (s.t - g.last.t) * f, d = g.last.d + (s.d - g.last.d) * f;
    points(g.lap, g.last, s, d - 0.5);
    g.lap.p.push_back(between(g.last, s, f));
    g.state = 0;
    // Its speed from the way and the time; its pedals only if they were ever moved.
    std::vector<Point>& p = g.lap.p;
    std::vector<float> v(p.size());
    float hi = 0, lo = 1;
    for (size_t i = 0; i < p.size(); i++) {
        const size_t a = i ? i - 1 : 0, e = std::min(i + 1, p.size() - 1);
        const double way = (e == p.size() - 1 ? d : (double)e * kStep) - (double)a * kStep, ms = (double)p[e].t - p[a].t;
        v[i] = ms > 0 ? (float)(way / ms * 1000.0) : p[i].v;
        hi = fmaxf(hi, p[i].thr); lo = fminf(lo, p[i].thr);
    }
    for (size_t i = 0; i < p.size(); i++) p[i].v = v[i];
    if (t > 5000 && t < 30 * 60000.0 && p.size() > 60 && g.course)
        keep_later(Done{std::move(g.lap), (uint32_t)lround(t), d, g.course, g.car, true, false, hi > 0.5f && lo < 0.3f});
    g.lap = Lap();
}

void ghost(Ghost& g, const Gt5LapCar& c, const Gt5LapNow& n)
{
    if (n.crossed) {
        g.state = 0;
        if (!n.whole || !c.placed || !c.car) return;
        g.lap = Lap();
        g.last.t = n.lt; g.last.d = 0; g.last.c = c;
        g.car = c.car; g.course = n.course;
        g.state = 1;
        return;
    }
    if (!g.state) return;
    Sample s, e;
    s.t = n.lt; s.c = c;
    const double dt = s.t - g.last.t, step = c.placed ? flat(c.pos, g.last.c.pos) : 0;
    if (dt <= 0) return;                                           // the game stands still
    const bool same = c.placed && c.car == g.car && dt <= 500 && step <= 0.2 * dt + 2.0;     // not gone, not put somewhere else (200 m/s and more)
    if (g.state == 1) {
        g.state = 0;
        if (!same || step / dt < 0.002) return;                   // it stands at the line, unseen: there is no lap to show yet
        // Back to where it was as the clock started.
        Sample z = g.last;
        const double k = g.last.t / dt;
        for (int i = 0; i < 3; i++) z.c.pos[i] = g.last.c.pos[i] - (float)((c.pos[i] - g.last.c.pos[i]) * k);
        z.t = 0; z.d = 0;
        g.line.set(z.c.pos, g.last.c.pos, c.pos);
        if (!g.line.known) return;
        g.last = z;
        g.state = 2;
    } else if (!same || step < 0.25 * g.speed * dt / 1000.0) {     // it stopped at once, or is gone: its lap is over, or it was no whole one
        if (to_the_line(g.line, g.last, g.speed, &e)) ghost_done(g, e, 1.0);
        g.state = 0;
        return;
    }
    s.d = g.last.d + flat(c.pos, g.last.c.pos);
    g.speed = (s.d - g.last.d) / (s.t - g.last.t) * 1000.0;
    const double f = s.d > 300.0 ? g.line.crossed(g.last.c.pos, c.pos) : -1.0;
    if (f >= 0) { ghost_done(g, s, f); return; }
    points(g.lap, g.last, s, 1e9);
    g.last = s;
}

void setting_changed(const char*, const char*, const char*, void*)
{
    s_on.store(gt5_setting_bool("GT5_LAP_LINES", 0) != 0);
    gt5_telemetry_refresh_wants();
}

}  // namespace

extern "C" int gt5_lapline_wanted(void) { return s_on.load(std::memory_order_relaxed) ? 1 : 0; }

extern "C" void gt5_lapline_start(void)
{
    gt5_settings_on_change("GT5_LAP_LINES", setting_changed, nullptr);
    setting_changed(nullptr, nullptr, nullptr, nullptr);
}

extern "C" void gt5_lapline_update(const Gt5LapNow* now)
{
    const Gt5LapNow& n = *now;
    Mine& m = s_me;
    Sample s, e;
    s.t = n.lt; s.d = n.dist; s.c = n.me;
    if (m.wait) {
        m.wait = false;
        uint32_t& ms = m.done.ms;
        auto near = [&](uint32_t t) { return t && (t > ms ? t - ms : ms - t) <= 250; };
        if (n.crossed && near(n.done_ms)) ms = n.done_ms;
        else if (n.last_ms != m.last_ms && near(n.last_ms)) ms = n.last_ms;   // (not the lap before's, which may be as fast)
        else if (!n.crossed && s.t == m.last.t && near(n.lt)) ms = n.lt;      // the clock stands
        m.done.lap.p.back().t = (float)ms;
        keep_later(std::move(m.done));
        m.done = Done();
    }
    if (n.crossed) {
        if (m.on && m.have && !n.spoiled && n.done_ms && n.done_whole && n.done_dist > 300.0) {
            // This update as the old lap would have it, for what lies between the last one and the line.
            e = s;
            e.t += n.done_ms; e.d += n.done_dist;
            points(m.lap, m.last, e, n.done_dist - 0.5);
            const double way = e.d - m.last.d;
            Point end = between(m.last, e, way > 1e-6 ? std::clamp((n.done_dist - m.last.d) / way, 0.0, 1.0) : 1.0);
            end.t = (float)n.done_ms;
            m.lap.p.push_back(end);
            keep_later(Done{std::move(m.lap), n.done_ms, n.done_dist, n.course, n.me.car, false, n.changed != 0, true});
        } else if (m.on && m.have && m.final && !n.done_ms && to_the_line(m.line, m.last, m.last.c.speed, &e)) {
            // The game took the car away at the end of the race, a moment before the line.
            points(m.lap, m.last, e, e.d - 0.5);
            m.lap.p.push_back(between(m.last, e, 1.0));
            keep_later(Done{std::move(m.lap), (uint32_t)lround(e.t), e.d, m.last_course, m.last.c.car, false, m.last_changed, true});
        }
        m.lap = Lap();
        m.line.known = false;
        m.on = n.whole && !n.spoiled;
        if (m.on) {
            Sample z = s;                                          // the update before, as this lap has it: before the line
            if (m.have && n.done_ms) { z = m.last; z.t -= n.done_ms; z.d -= n.done_dist; }
            else { z.t = 0; z.d = 0; }
            points(m.lap, z, s, 1e9);
            if (m.lap.p.empty()) m.lap.p.push_back(between(z, s, 0.0));
            m.lap.p[0].t = 0;
            if (z.c.placed && s.c.placed && s.d > z.d) {
                const Point& p = m.lap.p[0];
                const float at[3] = {p.x, p.y, s.c.pos[2]};
                m.line.set(at, z.c.pos, s.c.pos);
            }
        }
    } else if (m.on) {
        const double f = n.final && s.d > 300.0 && m.last.c.placed && s.c.placed ? m.line.crossed(m.last.c.pos, s.c.pos) : -1.0;
        if (n.spoiled || !n.whole || s.t - m.last.t > 500 || s.t < m.last.t) {
            m.on = false;
        } else if (f >= 0) {
            e = s;                                                 // (where the clock stands from the line on, the metres do too)
            e.d = fmax(s.d, m.last.d + flat(m.last.c.pos, s.c.pos));
            const double d = m.last.d + (e.d - m.last.d) * f;
            points(m.lap, m.last, e, d - 0.5);
            m.lap.p.push_back(between(m.last, e, f));
            m.done = Done{std::move(m.lap), (uint32_t)lround(m.last.t + (s.t - m.last.t) * f), d, n.course, n.me.car, false, n.changed != 0, true};
            m.wait = true;
            m.on = false;
            m.lap = Lap();
        } else {
            points(m.lap, m.last, s, 1e9);
        }
    }
    m.last = s;
    m.last_ms = n.last_ms;
    m.last_course = n.course;
    m.last_changed = n.changed != 0;
    m.final = n.final != 0;
    m.have = !(n.crossed && !n.whole);
    for (int i = 0; i < 2; i++) {
        if (i < n.ghosts && !n.spoiled) ghost(s_gh[i], n.ghost[i], n);
        else s_gh[i].state = 0;
    }
}
