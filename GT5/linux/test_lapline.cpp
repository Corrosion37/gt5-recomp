// The lap lines (src/gt5_lapline.cpp) on a made-up track: laps driven 60 updates a second, as gt5_telemetry.cpp hands them over,
// and the files read back by a reader of this test's own. No game, no window.
#include "../src/gt5_lapline.cpp"

#include <array>
#include <chrono>
#include <fstream>
#include <functional>
#include <map>

static bool s_setting = true;
extern "C" int gt5_setting_bool(const char*, int) { return s_setting ? 1 : 0; }
extern "C" void gt5_settings_on_change(const char*, void (*)(const char*, const char*, const char*, void*), void*) {}
extern "C" void gt5_telemetry_refresh_wants(void) {}

static int s_n, s_bad;
static void ok(bool yes, const char* what)
{
    s_n++;
    if (!yes) { s_bad++; printf("WRONG: %s\n", what); }
}

// ---- the track: a bent oval of about 4 km, over a hill
struct Track3 {
    std::vector<std::array<double, 4>> p;     // x, y, z, metres so far
    double len = 0;
    Track3()
    {
        for (int i = 0; i <= 20000; i++) {
            const double a = 6.283185307179586 * i / 20000;
            const double x = 700 * cos(a) + 90 * cos(3 * a), y = 420 * sin(a) + 70 * sin(2 * a), z = 15 * sin(a);
            if (i) len += hypot(x - p.back()[0], y - p.back()[1]);
            p.push_back({x, y, z, len});
        }
    }
    void at(double d, float* o) const
    {
        d = fmod(d, len);
        if (d < 0) d += len;
        size_t lo = 0, hi = p.size() - 1;
        while (hi - lo > 1) { const size_t m = (lo + hi) / 2; (p[m][3] <= d ? lo : hi) = m; }
        const double f = (d - p[lo][3]) / (p[hi][3] - p[lo][3]);
        for (int k = 0; k < 3; k++) o[k] = (float)(p[lo][k] + (p[hi][k] - p[lo][k]) * f);
    }
} s_track;

// A drive: where it is after so many seconds since the line. pace 1 = 50 m/s on average.
struct Drive {
    double pace = 1;
    double lap() const { return s_track.len / (50 * pace); }
    double way(double t) const { return s_track.len * (t / lap()) + 40 * sin(6.283185307 * 4 * t / lap()); }   // (0 at the line, the lap's length at the end)
    double speed(double t) const { return (way(t + 1e-4) - way(t - 1e-4)) / 2e-4; }
};

static Gt5LapCar car_at(const Drive& v, double t, uint64_t number)
{
    Gt5LapCar c = {};
    s_track.at(v.way(t), c.pos);
    c.placed = 1; c.car = number;
    c.speed = (float)v.speed(t);
    c.throttle = c.speed > 50 ? 1.0f : 0.0f; c.brake = c.speed > 50 ? 0.0f : 0.5f; c.gear = 3; c.steer = -0.25f;
    return c;
}

// The player's laps one after another, with what derive() works out of them.
struct Player {
    uint64_t course = (41ull << 32) | 7, car = 1234;
    double t = 0.5;                // since the line, seconds
    Drive v;
    bool whole = false, clock_stops = false;
    int final = 0, changed = 0, spoiled = 0, ghosts = 0;
    uint32_t last = 0, prev_lt = 0;
    double dist = 0, prev_t = 0;
    double hz = 60;
    std::function<Gt5LapCar(int, double)> ghost;       // the ghost, t seconds after the player's line
    std::function<bool(Gt5LapNow&)> also;              // a change to one update; false: it never comes

    void send(uint32_t lt, int crossed, uint32_t done, double done_dist, bool done_whole = false)
    {
        Gt5LapNow n = {};
        n.lt = lt; n.dist = dist; n.whole = whole; n.crossed = crossed; n.done_ms = done; n.done_dist = done_dist; n.done_whole = done_whole;
        n.final = final; n.last_ms = last; n.spoiled = spoiled; n.changed = changed; n.course = course;
        n.me = car_at(v, t, car);
        n.ghosts = ghosts;
        for (int i = 0; i < ghosts; i++) n.ghost[i] = ghost(i, t);
        if (!also || also(n)) gt5_lapline_update(&n);
    }
    // Updates until the line, and over it. next: the drive after it.
    uint32_t lap(Drive next)
    {
        const double end = v.lap();
        const uint32_t ms = (uint32_t)lround(end * 1000);
        while (t + 1 / hz < end) { step(1 / hz); }
        t += 1 / hz - end;
        const double rest = v.speed(end) * (ms - (double)prev_lt) / 1000.0;
        const double done_dist = dist + rest;
        const bool was = whole;
        v = next;
        whole = true;
        dist = v.speed(t) * t;
        last = ms;
        prev_lt = (uint32_t)(t * 1000);
        send(prev_lt, 1, ms, done_dist, was);
        return ms;
    }
    void step(double dt)
    {
        t += dt;
        const uint32_t lt = (uint32_t)(t * 1000);
        dist += v.speed(t) * (lt - prev_lt) / 1000.0;
        prev_lt = lt;
        send(lt, 0, 0, 0);
    }
    void anew() { whole = false; t = 2; prev_lt = 2000; dist = 0; send(2000, 1, 0, 0); }
};

// ---- the files, read by hand
struct File3 { std::string name; uint32_t ms = 0, flags = 0, n = 0; uint64_t course = 0, car = 0, when = 0; float metres = 0; std::vector<std::array<float, 8>> p; bool good = false; };
static File3 read_file(const fs::path& f)
{
    File3 r;
    r.name = f.filename().string();
    std::ifstream in(f, std::ios::binary);
    const std::string s((std::istreambuf_iterator<char>(in)), {});
    auto u = [&](size_t at, int n) { uint64_t v = 0; for (int i = n; i-- > 0;) v = v << 8 | (unsigned char)s[at + i]; return v; };
    auto fl = [&](size_t at) { const uint32_t v = (uint32_t)u(at, 4); float x; memcpy(&x, &v, 4); return x; };
    if (s.size() < 56 || s.compare(0, 8, "GT5LAP1\n")) return r;
    r.ms = (uint32_t)u(8, 4); r.flags = (uint32_t)u(12, 4); r.course = u(16, 8); r.car = u(24, 8); r.when = u(32, 8); r.metres = fl(40); r.n = (uint32_t)u(44, 4);
    if (s.size() != 48 + 20 * (size_t)r.n + 4) return r;
    for (uint32_t i = 0; i < r.n; i++) {
        const size_t a = 48 + 20 * i;
        r.p.push_back({(float)u(a, 4), fl(a + 4), fl(a + 8), u(a + 12, 2) / 100.0f, u(a + 14, 1) / 255.0f, u(a + 15, 1) / 255.0f, (float)u(a + 16, 1), (float)(int8_t)u(a + 17, 1) / 127.0f});
    }
    uint32_t c = ~0u;                                 // the sum by its table, not as the writer does it
    static uint32_t tab[256];
    if (!tab[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t k = i; for (int j = 0; j < 8; j++) k = k & 1 ? 0xEDB88320u ^ k >> 1 : k >> 1; tab[i] = k; }
    for (size_t i = 0; i + 4 < s.size(); i++) c = tab[(c ^ (unsigned char)s[i]) & 255] ^ c >> 8;
    r.good = ~c == (uint32_t)u(s.size() - 4, 4);
    return r;
}
static std::vector<File3> files()
{
    std::this_thread::sleep_for(std::chrono::milliseconds(250));          // the writer's thread
    std::vector<File3> v;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(s_dir, ec), end; !ec && it != end; it.increment(ec)) if (it->is_regular_file()) v.push_back(read_file(it->path()));
    std::sort(v.begin(), v.end(), [](const File3& a, const File3& b) { return a.name < b.name; });
    return v;
}
static void clean() { std::error_code ec; std::this_thread::sleep_for(std::chrono::milliseconds(100)); fs::remove_all(s_dir, ec); }

// How far a file is from the drive it was made of: the worst time and place of all its points.
static void against(const File3& f, const Drive& v, double* worst_ms, double* worst_m, double* worst_v)
{
    *worst_ms = *worst_m = *worst_v = 0;
    for (const auto& p : f.p) {
        // when the drive was at this place
        double lo = 0, hi = v.lap();
        double best = 1e9, at = 0;
        for (int i = 0; i <= 200; i++) { const double t = p[0] / 1000.0 + (i - 100) * 0.0005; float o[3]; s_track.at(v.way(t), o); const double d = hypot(o[0] - p[1], o[1] - p[2]); if (d < best) { best = d; at = t; } }
        (void)lo; (void)hi;
        *worst_ms = fmax(*worst_ms, fabs(at * 1000 - p[0]));
        *worst_m = fmax(*worst_m, best);
        if (&p != &f.p.front() && &p != &f.p.back()) *worst_v = fmax(*worst_v, fabs(p[3] - v.speed(p[0] / 1000.0)));   // (at the line itself another lap, driven otherwise, joins)
    }
}

int main()
{
    const std::string base = (fs::temp_directory_path() / ("gt5lapline" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))).string();
    s_dir = base.c_str();
    gt5_lapline_start();
    ok(gt5_lapline_wanted() == 1, "on");
    double a, b, c;
    {   // The first line only begins it; then every lap is there.
        Player p;
        p.anew();
        p.lap({1.0});
        ok(files().empty(), "a lap not seen from its start isn't kept");
        const uint32_t m1 = p.lap({1.03}), m2 = p.lap({0.97});
        p.changed = 1;
        const uint32_t m3 = p.lap({1.0});
        const std::vector<File3> f = files();
        ok(f.size() == 3, "three laps, three files");
        if (f.size() == 3) {
            ok(f[0].ms == m2 && f[1].ms == m1 && f[2].ms == m3, "their times");
            for (const File3& x : f) ok(x.good && x.n == x.p.size() && x.course == ((41ull << 32) | 7) && x.car == 1234 && x.when > 1700000000, "whole, the sum, track and car");
            ok(f[0].flags == 0 && f[2].flags == 2, "a changed car is marked");
            against(f[1], {1.0}, &a, &b, &c);
            printf("a lap: off by %.1f ms, %.2f m, %.2f m/s at worst; %u points, %.0f m of %.0f\n", a, b, c, f[1].n, f[1].metres, s_track.len);
            ok(a < 8 && b < 0.6 && c < 0.5, "time, place and speed are those driven");
            ok(fabs(f[1].metres - s_track.len) < 0.01 * s_track.len && f[1].n == (uint32_t)(f[1].metres / 5) + 2 - ((fmod(f[1].metres, 5) <= 0.5) ? 1 : 0), "a point every five metres and one at the line");
            ok(f[1].p[0][0] == 0 && f[1].p.back()[0] == (float)f[1].ms, "from 0 to the lap's time");
            float o[3]; s_track.at(0, o);
            ok(hypot(f[1].p[0][1] - o[0], f[1].p[0][2] - o[1]) < 0.5 && hypot(f[1].p.back()[1] - o[0], f[1].p.back()[2] - o[1]) < 1.0, "from the line to the line");
            const auto& q = f[1].p[200];
            ok(fabs(q[7] + 0.25) < 0.01 && q[6] == 3 && (q[4] == 1 ? q[5] == 0 : q[4] == 0 ? fabs(q[5] - 0.5) < 0.01 : true), "pedals, gear, steering");
        }
        clean();
    }
    {   // 30, 60 and 240 updates a second, a hitch, a pause.
        for (double hz : {30.0, 240.0}) {
            Player p; p.hz = hz; p.anew(); p.lap({1.0}); p.lap({1.0});
            const auto f = files();
            ok(f.size() == 1, "at another rate");
            if (f.size() == 1) { against(f[0], {1.0}, &a, &b, &c); printf("%.0f a second: off by %.1f ms, %.2f m\n", hz, a, b); ok(a < 8 && b < 1.2, "right at another rate"); }
            clean();
        }
        Player p; p.anew(); p.lap({1.0});
        for (int i = 0; i < 600; i++) p.step(1 / 60.0);
        p.step(0.4);                                                   // 0.4 s without an update
        for (int i = 0; i < 50; i++) p.step(0);                        // paused
        p.lap({1.0});
        ok(files().size() == 1, "a hitch and a pause: the lap is kept");
        clean();
        for (int i = 0; i < 600; i++) p.step(1 / 60.0);
        p.step(2.0);
        p.lap({1.0});
        ok(files().empty(), "two seconds nobody saw: it isn't");
    }
    {   // Not the player's own: the autopilot, a replay; begun anew.
        Player p; p.anew(); p.lap({1.0});
        for (int i = 0; i < 300; i++) p.step(1 / 60.0);
        p.spoiled = 1; p.step(1 / 60.0); p.spoiled = 0;
        p.lap({1.0});
        ok(files().empty(), "the autopilot for a moment");
        p.lap({1.0});
        ok(files().size() == 1, "and the next lap again");
        clean();
        for (int i = 0; i < 300; i++) p.step(1 / 60.0);
        p.anew(); p.lap({1.0});
        ok(files().empty(), "begun anew");
    }
    {   // The race's last lap: (a) another lap number comes, (b) the clock stops at the line, (c) the car is taken away just before it.
        const Drive v{1.01};
        const uint32_t want = (uint32_t)lround(v.lap() * 1000);
        for (int how = 0; how < 4; how++) {
            Player p; p.anew(); p.lap(v); p.final = 1;
            if (how == 0) { p.lap({1.0}); }
            else {
                const double end = v.lap();
                while (p.t + 1 / p.hz < end) p.step(1 / p.hz);
                if (how == 1 || how == 3) {
                    const double real = p.t + 1 / p.hz;                // over the line; the clock and the metres stand there
                    p.dist += v.speed(end) * (want - (double)p.prev_lt) / 1000.0;
                    for (int i = 0; i < 40; i++) {
                        p.t = real + i / 60.0;
                        if (how == 3) p.last = want;                   // or the game writes the time as the lap before's
                        p.send(want, 0, 0, 0);
                    }
                }
                p.final = 0; p.anew();
            }
            const auto f = files();
            char t[100]; snprintf(t, sizeof t, "the last lap (%d): %zu files, %u ms of %u", how, f.size(), f.empty() ? 0 : f[0].ms, want);
            printf("%s\n", t);
            ok(f.size() == 1 && (how == 2 ? abs((int)f[0].ms - (int)want) <= 8 : f[0].ms == want) && f[0].good, t);
            if (f.size() == 1) { against(f[0], v, &a, &b, &c); ok(a < 20 && b < 1.2, "its line"); }
            clean();
        }
        Player p; p.anew(); p.lap(v); p.final = 1;                     // given up in the middle of it
        for (int i = 0; i < 1000; i++) p.step(1 / 60.0);
        p.final = 0; p.anew();
        ok(files().empty(), "given up on the last lap");
    }
    {   // Ghosts of a time trial.
        const Drive quick{1.05}, slow{0.9}, mine{1.0};
        Player p; p.anew(); p.ghosts = 2;
        p.ghost = [&](int i, double t) {
            Gt5LapCar g = car_at(i ? slow : quick, t, 99 + i);
            if (i == 0 && t > quick.lap()) g = car_at(quick, quick.lap(), 99);     // it stops behind the line
            g.speed = 0; g.throttle = g.brake = 0;                                 // nothing but its place is known
            return g;
        };
        p.lap(mine); p.lap(mine); p.lap(mine);
        const auto f = files();
        std::vector<File3> g;
        for (const auto& x : f) if (x.name[0] == 'g') g.push_back(x);
        ok(g.size() == 1 && f.size() == 2, "the quicker ghost once, the slower one never, and the own lap");
        if (g.size() == 1) {
            against(g[0], quick, &a, &b, &c);
            printf("the ghost: %u ms of %.0f; off by %.1f ms, %.2f m, %.2f m/s at worst\n", g[0].ms, quick.lap() * 1000, a, b, c);
            ok(abs((int)g[0].ms - (int)lround(quick.lap() * 1000)) <= 3 && g[0].flags == (1 | 8) && g[0].car == 99 && g[0].good, "its time, its car, no pedals");
            ok(a < 8 && b < 0.6 && c < 1.5, "its line");
        }
        clean();
        // It stands unseen at the line while there is no lap to show.
        p.ghosts = 1; p.ghost = [&](int, double) { Gt5LapCar g = car_at(mine, 0, 99); g.pos[2] -= 3; return g; };
        p.anew(); p.lap(mine); p.lap(mine);
        ok(files().size() == 1, "a ghost that stands isn't one");
        clean();
        // The game's ghost of the own best lap: known already.
        p.anew(); p.ghosts = 0; p.lap(quick); p.lap(mine);
        ok(files().size() == 1, "an own quick lap");
        p.ghosts = 1; p.ghost = [&](int, double t) { return car_at(quick, t, 1234); };
        p.lap(mine); p.lap(mine);
        const auto h = files();
        ok(h.size() == 2 && h[0].name[0] != 'g' && h[1].name[0] != 'g', "its ghost isn't kept again");
        clean();
        // Put somewhere else in the middle.
        p.ghost = [&](int, double t) { return car_at(quick, t > 20 ? t + 5 : t, 99); };
        p.anew(); p.lap(mine); p.lap(mine);
        ok(files().size() == 1, "one that jumps isn't kept");
        clean();
    }
    {   // The 20 fastest.
        Player p; p.anew();
        for (int i = 0; i < 26; i++) p.lap({1.0 + 0.002 * ((i * 7) % 26)});
        p.lap({1.0});
        const auto f = files();
        ok(f.size() == 20 && f.front().ms == (uint32_t)lround(Drive{1.05}.lap() * 1000), "the 20 fastest are kept");
        p.lap({1.3}); p.lap({1.0});
        ok(files().size() == 20 && files().front().ms == (uint32_t)lround(Drive{1.3}.lap() * 1000), "a faster one takes the slowest one's place");
        clean();
    }
    {   // Nowhere to write: said once, nothing falls over.
        std::ofstream(base, std::ios::binary) << "a file where the folder should be";
        Player p; p.anew(); p.lap({1.0}); p.lap({1.0}); p.lap({1.01});
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        ok(fs::is_regular_file(base), "nowhere to write");
        std::error_code ec; fs::remove(base, ec);
    }
    printf("%d checks, %d wrong\n", s_n, s_bad);
    return s_bad != 0;
}
