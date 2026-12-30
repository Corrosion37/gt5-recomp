// test_ghostrace.cpp - "Race the ghosts" (src/gt5_ghostlap.h, src/gt5_ghostrace.cpp) without the game: a lap cut out of a made-up
// replay of each kind, the car's place at a moment, the gap at the player's place, the clock between two steps, the camera, the
// shape; then the whole of it with lap files in a folder of its own, made-up steps of a race and made-up pictures.
// Build: clang++ -std=c++20 -ffp-contract=off -I../src test_ghostrace.cpp ../src/gt5_ghostrace.cpp -lpthread
// Run: test_ghostrace [an empty folder it may write to]; without one only the first half. Exit 0 = all right.
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>
#define private public
#include "../src/gt5_replay_read.h"
#undef private
#include "../src/gt5_ghostrace.h"
using namespace gt5ghost;

static int s_bad, s_ran;
static void check(bool good, const char* f, ...)
{
    va_list v; va_start(v, f);
    s_ran++;
    if (!good || getenv("LOUD")) { printf("  "); vprintf(f, v); printf("  %s\n", good ? "ok" : "WRONG"); }
    s_bad += !good;
    va_end(v);
}

// ---- a made-up replay: every frame a whole one, everything in it nought but what is asked for ------------------------------------
struct At { bool there; int lap; uint32_t ms; float p[3], q[4]; };
struct Made {
    std::vector<uint8_t> bits;
    uint64_t n = 0;
    int race, entry, car;
    uint64_t race_n, entry_n, car_n;
    Made(int r, int e, int c) : race(r), entry(e), car(c)
    {
        static gt5_replay::Reader x;                       // how long each part is: asked of the reader itself (test_replay_read.cpp checks that)
        std::vector<uint8_t> none(1 << 14, 0);
        x.race_ = r; x.entry_ = e; x.car_ = c;
        gt5_replay::Entry en; gt5_replay::Car ca;
        x.bits_.set(none.data(), none.size()); x.raceKey(); race_n = x.bits_.at();
        x.bits_.set(none.data(), none.size()); x.entryAll(en); entry_n = x.bits_.at();
        x.bits_.set(none.data(), none.size()); x.carKey(ca); car_n = x.bits_.at();
    }
    void put(uint64_t v, int k) { while (k--) { if (!(n & 7)) bits.push_back(0); if (v >> k & 1) bits.back() |= (uint8_t)(0x80 >> (n & 7)); n++; } }
    void nought(uint64_t k) { while (k--) put(0, 1); }
    void real(float f) { uint32_t u; memcpy(&u, &f, 4); put(u, 32); }
    void frame(const std::vector<At>& cars)
    {
        if (race < 8 || !(n & 7)) put(1, 1);
        else { put(1, 1); while (n & 7) put(0, 1); put(1, 1); }                     // the new kinds: it begins again at the next byte
        nought(64); put(cars.size(), 8); nought(race_n - 72);
        if (race > 5) put(0, 1);
        for (const At& a : cars) {
            if (race > 3) put(0, 1);
            put(a.there, 1);
            if (a.there) { nought(37); put((uint64_t)a.lap, 16); nought(16); put(a.ms, 32); nought(entry_n - 101); }
            put(0, 1);
            put(a.there, 1);
            if (a.there) {
                for (int i = 0; i < 3; i++) real(0);
                for (float f : a.p) real(f);
                for (int i = 0; i < 3; i++) real(0);
                for (float f : a.q) real(f);
                nought(car_n - 13 * 32);
            }
        }
    }
    std::vector<uint8_t> file() const
    {
        std::vector<uint8_t> d(0x280, 0);
        memcpy(d.data(), "RPLY", 4);
        d[0x0B] = race < 8 ? 0x6D : 0x6F; d[0x13] = (uint8_t)race; d[0x17] = (uint8_t)entry; d[0x1B] = (uint8_t)car; d[0x266] = 2; d[0x267] = 0x80;
        d.insert(d.end(), bits.begin(), bits.end());
        d.resize(d.size() + 16, 0);
        return d;
    }
};

// A round track of 300 m, driven at `speed` m/s; the car's front along its way.
static const double kRound = 300.0 / (2.0 * 3.14159265358979);
static At on_track(double way, int lap, uint32_t ms, double aside = 0.0)
{
    const double a = way / kRound, r = kRound + aside;
    At o = { true, lap, ms, { (float)(1000.0 + r * sin(a)), 12.5f, (float)(-500.0 - r * cos(a)) }, { 0, 0, 0, 1 } };
    const double turned = -a - 3.14159265358979 / 2;                                 // the front (-z) towards +x at a = 0
    o.q[1] = (float)sin(turned / 2); o.q[3] = (float)cos(turned / 2);
    return o;
}
static uint32_t ms_of(int f) { return (uint32_t)(f * 1000.0 / 59.94); }

// Car 0: the end of a lap, a lap of 6 s, one of 5 s, the beginning of a third. Car 1: a lap of 7.5 s, gone for some frames in the middle.
static std::vector<uint8_t> made_up(int race, int entry, int car)
{
    Made m(race, entry, car);
    int lap = 0, k = 0;
    for (int f = 0; f < 60 + 361 + 301 + 80; f++) {
        if (f == 60 || f == 421 || f == 722) { lap++; k = 0; }
        const double speed = lap == 1 ? 50.0 : 60.0;
        const At a = lap == 0 ? on_track(-10.0 + f * 0.1, 0, 40000 + ms_of(k)) : on_track(speed * ms_of(k) / 1000.0, lap, ms_of(k));
        At b = on_track(40.0 * ms_of(f) / 1000.0, 1, ms_of(f));
        if (f >= 200 && f < 210) b.there = false;
        m.frame({a, b});
        k++;
    }
    return m.file();
}

static void laps()
{
    static const int kinds[][3] = {{5, 7, 15}, {8, 12, 24}, {3, 6, 12}, {7, 10, 20}};
    for (const auto& k : kinds) {
        const std::vector<uint8_t> d = made_up(k[0], k[1], k[2]);
        std::vector<Sample> s;
        std::string why;
        check(lap_from_replay(d.data(), d.size(), 5010, &s, &why) && s.size() == 301 && s.back().ms == ms_of(300), "kind %d: the lap of 5 s (%d places, %s)", k[0], (int)s.size(), why.c_str());
        check(lap_from_replay(d.data(), d.size(), 6000, &s, &why) && s.size() == 361 && s.front().ms == 0, "kind %d: the lap of 6 s (%d places)", k[0], (int)s.size());
        check(!lap_from_replay(d.data(), d.size(), 95000, &s, &why) && !why.empty() && s.empty(), "kind %d: a lap time that isn't in it is turned down", k[0]);
        check(lap_from_replay(d.data(), d.size(), 0, &s, &why) && s.size() == 361, "kind %d: without a lap time the longest whole one (%d places)", k[0], (int)s.size());
        std::string f = "GT5LAP 1\nname=An \xC3\x89=1\ncourse=176093659300\ntime=6005\ncar=A car\nmore=what a later version writes\n\n";
        f.append((const char*)d.data(), d.size());
        Lap l;
        check(lap_from_file((const uint8_t*)f.data(), f.size(), &l) && l.name == "An \xC3\x89=1" && l.car == "A car" && l.course == 176093659300ull && l.time == 6005 && l.at.size() == 361, "a lap file: %s", l.why.c_str());
        for (size_t cut : {size_t(0), size_t(5), size_t(40), f.size() - d.size() - 1, f.size() - d.size() + 100, f.size() - d.size() + 0x300, f.size() / 4}) {
            std::string part = f.substr(0, cut);
            check(!lap_from_file((const uint8_t*)part.data(), part.size(), &l) && !l.why.empty(), "cut off at %d: turned down", (int)cut);
        }
        // where the car is, against where it was made to be
        lap_from_file((const uint8_t*)f.data(), f.size(), &l);
        size_t i = 0; double worst = 0, worst_q = 0;
        for (double ms = 0; ms < 5990; ms += 3.7) {
            Sample x;
            if (!lap_at(l, ms, &i, &x)) { check(false, "a place at %.1f ms", ms); break; }
            const At a = on_track(50.0 * ms / 1000.0, 1, 0);
            worst = fmax(worst, hypot(x.p[0] - a.p[0], x.p[2] - a.p[2]));
            double dot = 0; for (int j = 0; j < 4; j++) dot += (double)x.q[j] * a.q[j];
            worst_q = fmax(worst_q, 1 - fabs(dot));
        }
        check(worst < 0.06 && worst_q < 1e-5, "between two places at most %.3f m off", worst);
        Sample x;
        size_t back = 300;
        check(lap_at(l, 1000, &back, &x) && back < 62 && lap_at(l, 5900, &back, &x) && back > 350, "a jump of the clock finds its place");
        check(!lap_at(l, 6100, &i, &x) && !lap_at(l, -20, &i, &x), "not there before the lap and after it");
        // the gap: the player drives 60 m/s, the ghost 50; 2 m aside
        size_t p = 0; double far_ = 0;
        for (double ms = 100; ms < 4900; ms += 100) {
            const At a = on_track(60.0 * ms / 1000.0, 1, 0, 2.0);
            double passed;
            if (!lap_passed(l, a.p, ms, &p, 40.0f, &passed)) { check(false, "the place at %.0f ms is found", ms); break; }
            far_ = fmax(far_, fabs(passed - ms * 1.2));
        }
        check(far_ < 5, "the gap at most %.1f ms off", far_);
        p = (size_t)-1; double passed;
        const At a = on_track(150.0, 1, 0);
        check(lap_passed(l, a.p, 2500, &p, 40.0f, &passed) && fabs(passed - 3000) < 40 && p != (size_t)-1, "found anywhere (%.0f ms)", passed);
        const float off[3] = { 0, 0, 0 };
        check(!lap_passed(l, off, 2500, &p, 40.0f, &passed) && p == (size_t)-1, "far away: not on its way");
    }
}

static void clock_()
{
    // steps of 1/59.94 s that arrive up to 6 ms late, pictures at 144 a second: never back, never more than a step away
    Clock c;
    double lap = 0, came = 0, next = 0, was = -1, worst = 0, jump = 0;
    int k = 0;
    unsigned r = 7;
    for (double t = 0; t < 20; t += 1.0 / 144) {
        while (next <= t) { lap = k * 1000.0 / 59.94; came = next; k++; r = r * 1103515245u + 12345u; next = k / 59.94 + (r >> 16 & 7) * 0.0008; }
        const double m = c.read(t, lap, came);
        if (was >= 0) { check(m >= was, "the clock goes on"); if (t > 1) jump = fmax(jump, fabs(m - was - 1000.0 / 144)); }
        if (t > 1) worst = fmax(worst, fabs(m - t * 1000));
        was = m;
    }
    check(worst < 12 && jump < 2.5, "at most %.1f ms beside the true time, a picture's step at most %.1f ms uneven", worst, jump);
    const double stood = c.read(20.5, lap, came);
    check(fabs(c.read(21.2, lap, came) - stood) < 0.01, "it stands when the race stands");
    check(fabs(c.read(21.21, 50.0, 21.2) - 60.0) < 0.01, "a new lap starts at once");
}

static void camera()
{
    // the eye at (10, 3, 20), looking 30 degrees to the left of -z and 10 down
    const double yaw = 0.5236, pitch = -0.1745, e[3] = { 10, 3, 20 };
    const double f[3] = { -sin(yaw) * cos(pitch), sin(pitch), -cos(yaw) * cos(pitch) }, r[3] = { cos(yaw), 0, -sin(yaw) };
    const double u[3] = { r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0] };
    float v[16] = {}, p[16] = {};
    for (int i = 0; i < 3; i++) { v[4 * i] = (float)r[i]; v[4 * i + 1] = (float)u[i]; v[4 * i + 2] = (float)-f[i]; }
    for (int i = 0; i < 3; i++) { v[12] -= (float)(e[i] * r[i]); v[13] -= (float)(e[i] * u[i]); v[14] += (float)(e[i] * f[i]); }
    v[15] = 1; p[0] = 1.0f; p[5] = -16.0f / 9.0f;
    Camera c;
    check(c.set(v, p) && fabs(c.eye[0] - 10) + fabs(c.eye[1] - 3) + fabs(c.eye[2] - 20) < 1e-4 && fabs(c.shape() - 16.0 / 9) < 1e-4, "the camera's place and shape");
    double s[3]; float xy[2];
    auto at = [&](double ahead, double right, double up) { double w[3]; for (int i = 0; i < 3; i++) w[i] = e[i] + f[i] * ahead + r[i] * right + u[i] * up; c.see(w, s); c.screen(s, xy); };
    at(50, 0, 0); check(fabs(s[2] - 50) < 1e-3 && fabsf(xy[0] - 0.5f) < 1e-4f && fabsf(xy[1] - 0.5f) < 1e-4f, "straight ahead is the middle");
    at(50, 25, 0); check(fabsf(xy[0] - 0.75f) < 1e-4f && fabsf(xy[1] - 0.5f) < 1e-4f, "right is right (%.3f)", xy[0]);
    at(50, 0, 50 * 9.0 / 16 / 2); check(fabsf(xy[1] - 0.25f) < 1e-4f, "up is up (%.3f)", xy[1]);
    v[0] = 3; check(!c.set(v, p), "a matrix that isn't a camera's is turned down");

    // the shape: closed, every face flat enough to draw and turned outwards; the front is -z
    const Shape& sh = shape();
    int edge[16][16] = {};
    for (int k = 0; k < kFaces; k++) {
        const double *a = sh.v[sh.face[k][0]], *b = sh.v[sh.face[k][1]], *d = sh.v[sh.face[k][2]], *g = sh.v[sh.face[k][3]];
        const double x[3] = { d[0] - a[0], d[1] - a[1], d[2] - a[2] }, y[3] = { g[0] - b[0], g[1] - b[1], g[2] - b[2] };
        const double n[3] = { x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0] }, l = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        double mid[3];
        for (int j = 0; j < 3; j++) mid[j] = (a[j] + b[j] + d[j] + g[j]) / 4 - (j == 0 ? 0.0 : j == 1 ? 0.35 : 0.0);
        const double out = (n[0] * mid[0] + n[1] * mid[1] + n[2] * mid[2]) / l, skew = fabs(n[0] * (b[0] - a[0]) + n[1] * (b[1] - a[1]) + n[2] * (b[2] - a[2])) / l;
        check(out > 0.02 && skew < 0.12, "face %d: outwards (%.2f), flat (%.2f)", k, out, skew);
        for (int j = 0; j < 4; j++) edge[sh.face[k][j]][sh.face[k][(j + 1) % 4]]++;
    }
    for (int a = 0; a < 16; a++) for (int b = 0; b < 16; b++) check(edge[a][b] <= 1 && edge[a][b] == edge[b][a], "edge %d-%d has two faces", a, b);
    const float q[4] = { 0, 0.70710678f, 0, 0.70710678f };
    const double front[3] = { 0, 0, -1 }; double o[3];
    turn(q, front, o);
    check(fabs(o[0] + 1) < 1e-6 && fabs(o[1]) < 1e-6 && fabs(o[2]) < 1e-6, "a quarter turn to the left");
    const double in[4][3] = { { -1, 0, -1 }, { 1, 0, -1 }, { 1, 0, 3 }, { -1, 0, 3 } }; double cut[6][3];
    const int m = cut_near(in, 4, 0.5, cut);
    bool good = m == 4;
    for (int i = 0; i < m; i++) good = good && cut[i][2] >= 0.5 - 1e-9;
    check(good && cut_near(in, 4, 5, cut) == 0, "what is behind the eye is cut off");
}

// ---- gt5_ghostrace.cpp ------------------------------------------------------------------------------------------------------
static int s_switch, s_asked;
static unsigned s_prepared, s_flipped;
static void (*s_changed)(const char*, const char*, const char*, void*);
extern "C" {
int gt5_setting_bool(const char* key, int) { return !strcmp(key, "GT5_GHOST_RACE") ? s_switch : 0; }
void gt5_settings_on_change(const char*, void (*fn)(const char*, const char*, const char*, void*), void*) { s_changed = fn; }
void gt5_telemetry_refresh_wants(void) { s_asked++; }
int gt5_radar_found(void) { return 1; }
unsigned cellGcm_pictures_prepared(void) { return s_prepared; }
unsigned cellGcm_pictures_flipped(void) { return s_flipped; }
}
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static void lap_file(const std::filesystem::path& p, uint64_t course, unsigned time, const char* name, const std::vector<uint8_t>& d)
{
    FILE* f = fopen(p.string().c_str(), "wb");
    if (!f) { check(false, "a lap file is written"); return; }
    fprintf(f, "GT5LAP 1\ncourse=%llu\ntime=%u\nname=%s\ncar=A car\n\n", (unsigned long long)course, time, name);
    fwrite(d.data(), 1, d.size(), f);
    fclose(f);
}

static void whole(const char* folder)
{
    namespace fs = std::filesystem;
    fs::current_path(folder);
    fs::create_directories("ghostrace");
    const uint64_t here = (41ull << 32) | 700, there = (41ull << 32) | 701;
    const std::vector<uint8_t> d = made_up(8, 12, 24), old = made_up(5, 7, 15);
    lap_file("ghostrace/a.lap", here, 6005, "Slow", d);
    lap_file("ghostrace/b.lap", here, 5005, "Fast", old);
    lap_file("ghostrace/c.lap", there, 5005, "Elsewhere", d);
    lap_file("ghostrace/d.lap", here, 90000, "Not its time", d);
    lap_file("ghostrace/e.txt", here, 5005, "Not a lap file", d);
    { FILE* f = fopen("ghostrace/f.lap", "wb"); if (f) { fputs("rubbish", f); fclose(f); } }

    static Gt5GhostPicture g;
    float w[3] = { 0, 0, 0 }, v[16] = {}, p[16] = {};
    v[0] = v[5] = v[10] = v[15] = 1; p[0] = 1; p[5] = 1.7777f;
    gt5_ghostrace_start();
    check(!gt5_ghostrace_wanted() && s_asked == 0, "off: nobody wants anything");
    gt5_ghostrace_car(now(), 100, 1, here, w); gt5_ghostrace_camera(1, 1, v);
    check(!gt5_ghostrace_read(&g), "off: nothing is drawn");
    s_switch = 1; s_changed("GT5_GHOST_RACE", "", "1", nullptr);
    check(gt5_ghostrace_wanted() && s_asked == 1, "switched on while the game runs");
    check(!gt5_ghostrace_read(&g), "no drive yet: nothing is drawn");

    // a drive at 55 m/s: steps and pictures, the screen two pictures behind the drawing
    const double t0 = now();
    int seen = 0, pictures = 0; double worst = 0, gap_fast = 0, gap_slow = 0; bool order = true, cam = true, gone = false;
    unsigned made = 0; std::vector<double> when(4096, 0.0);
    for (int step = 0; now() - t0 < 5.6; step++) {
        const double t = now() - t0, ms = floor(t * 59.94) * 1000 / 59.94;
        const At me = on_track(55.0 * ms / 1000, 1, 0, 1.0);
        gt5_ghostrace_car(t0 + ms / 1000, ms + 1, 1, here, me.p);
        made++;
        v[12] = -(float)made;                                                       // the eye's x is the picture's number
        gt5_ghostrace_camera(0x100, 0, p); gt5_ghostrace_camera(0x100, 1, v); gt5_ghostrace_camera(0x100, 1, v);
        float mirror[16]; memcpy(mirror, v, 64); mirror[12] = 5000; gt5_ghostrace_camera(0x200, 0, p); gt5_ghostrace_camera(0x200, 1, mirror);
        when[made & 4095] = (now() - t0) * 1000;
        s_prepared = made;
        if (made > 2) s_flipped = made - 2;
        if (gt5_ghostrace_read(&g)) {
            seen++;
            order = order && g.cars == 2 && !strcmp(g.car[0].name, "Fast") && !strcmp(g.car[1].name, "Slow") && g.car[0].time_ms == 5005;
            if (made > 6 && g.camera.ok) {
                pictures++;
                cam = cam && (unsigned)(g.camera.eye[0] + 0.5) == s_flipped;
                const double at = when[s_flipped & 4095] - 1000 / 59.94;
                for (int i = 0; i < 2; i++) if (g.car[i].there && at > 200) {
                    const At a = on_track((i ? 50.0 : 60.0) * at / 1000, 1, 0);
                    worst = fmax(worst, hypot(g.car[i].p[0] - a.p[0], g.car[i].p[2] - a.p[2]));
                }
                if (t > 4 && t < 4.5) { gap_fast = g.car[0].gap_s; gap_slow = g.car[1].gap_s; }
                if (t > 5.3 && !g.car[0].there && g.car[1].there) gone = true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(6));
    }
    check(seen > 100 && order, "the two laps of this track, the faster first (%d pictures)", seen);
    check(pictures > 100 && cam, "each picture with the camera it was made with, not the mirror's");
    check(worst < 1.7, "the cars at most %.2f m from where they were made to be", worst);        // 60 m/s: 1 m is 17 ms
    // 55 m/s for 4.0-4.5 s: the 60 m/s car passed there 0.33-0.38 s earlier, the 50 m/s car 0.4-0.45 s later
    check(gap_fast > 0.3 && gap_fast < 0.42 && gap_slow < -0.36 && gap_slow > -0.5, "the gaps: %+.2f and %+.2f s", gap_fast, gap_slow);
    check(gone, "a ghost whose lap is over is gone");
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    check(!gt5_ghostrace_read(&g), "the drive is over: nothing is drawn");
    float m[3] = { 0, 0, 0 };
    s_flipped += 100; s_prepared += 100;
    for (int i = 0; i < 40; i++) { gt5_ghostrace_car(now(), 100 + i, 1, there, m); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
    check(gt5_ghostrace_read(&g) && g.cars == 1 && !strcmp(g.car[0].name, "Elsewhere") && !g.car[0].gap_known && !g.camera.ok, "another track has its own; no camera, no gap");
    fs::remove("ghostrace/c.lap");
    s_switch = 0; s_changed("GT5_GHOST_RACE", "1", "", nullptr);
    gt5_ghostrace_car(now(), 200, 1, there, m);
    check(!gt5_ghostrace_wanted() && !gt5_ghostrace_read(&g), "switched off while the game runs");
    s_switch = 1; s_changed("GT5_GHOST_RACE", "", "1", nullptr);
    for (int i = 0; i < 40; i++) { gt5_ghostrace_car(now(), 100 + i, 1, there, m); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
    check(!gt5_ghostrace_read(&g), "switched on again the folder is read anew");
    fs::current_path("..");
}

int main(int argc, char** argv)
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    laps();
    clock_();
    camera();
    if (argc > 1) whole(argv[1]);
    printf("%d checks, %d wrong\n", s_ran, s_bad);
    return s_bad ? 1 : 0;
}
