// test_engineer.cpp - the race engineer (src/gt5_engineer.h) through whole races without the game: a road with a hairpin and a crossing,
// cars of known pace, so every gap is known. Build and run: g++ -std=c++17 -O1 test_engineer.cpp && ./a.out     Exit 0 = all right.
#include "../src/gt5_engineer.h"
#include <stdlib.h>
#include <map>

using namespace gt5eng;
static int bad, checks;
#define CHECK(x) do { checks++; if (!(x)) { bad++; printf("WRONG line %d: %s\n", __LINE__, #x); } } while (0)

// ---- a road: a long straight, a hairpin 24 m wide, back beside it, a loop that crosses the straight's end on the level ----
struct P { float x, y; };
static std::vector<P> road;
static std::vector<float> at;      // metres from the line
static float length;
static void line(float x, float y) { P a = road.back(); const float d = hypotf(x - a.x, y - a.y); const int n = (int)(d / 2) + 1; for (int i = 1; i <= n; i++) road.push_back({a.x + (x - a.x) * i / n, a.y + (y - a.y) * i / n}); }
static void arc(float cx, float cy, float r, float a0, float a1) { const int n = (int)(fabsf(a1 - a0) * r / 2) + 2; for (int i = 1; i <= n; i++) { const float a = a0 + (a1 - a0) * i / n; road.push_back({cx + r * cosf(a), cy + r * sinf(a)}); } }
static void make_road()
{
    const float pi = 3.14159265f;
    road = {{0, 0}};
    line(1200, 0); arc(1200, 12, 12, -pi / 2, pi / 2);   // the hairpin: its two legs 24 m apart
    line(300, 24); arc(300, 324, 300, 3 * pi / 2, pi); line(0, 500);
    arc(150, 500, 150, pi, 0); line(300, -300);           // straight down through both legs: two crossings
    arc(150, -300, 150, 0, -pi); line(0, -150); arc(150, -150, 150, pi, pi / 2);
    road.push_back({0, 0});
    at.assign(1, 0.0f);
    for (size_t i = 1; i < road.size(); i++) at.push_back(at.back() + hypotf(road[i].x - road[i - 1].x, road[i].y - road[i - 1].y));
    length = at.back();
}
static P where(double m)
{
    const float s = (float)fmod(fmod(m, length) + length, length);
    size_t lo = 0, hi = at.size() - 1;
    while (hi - lo > 1) { const size_t c = (lo + hi) / 2; (at[c] <= s ? lo : hi) = c; }
    const float u = at[hi] > at[lo] ? (s - at[lo]) / (at[hi] - at[lo]) : 0;
    return {road[lo].x + (road[hi].x - road[lo].x) * u, road[lo].y + (road[hi].y - road[lo].y) * u};
}
// Slow round the hairpin: braking from 80 m before it to its middle.
static bool braking(double m) { const float s = (float)fmod(m, length); return s > 1120 && s < 1215; }
static float pace(double m) { const float s = (float)fmod(m, length); return s > 1120 && s < 1260 ? 20.0f : 60.0f; }

struct Heard { double t; Line l; bool brake; float lap_m; int lap; };
struct Racer { double m = 0, start; float k; std::vector<double> lines; std::vector<double> trail; };
struct Race {
    std::vector<Racer> car;       // 0 is the player
    int laps = 5, level = TALKATIVE;
    float fuel = 0, cap = 0, per_lap = 0, wear_lap = 0;
    double refuel_at = -1;        // the lap at whose start the car is filled up
    double pause_at = -1;
    float speak = 1.6f;
    std::vector<Heard> heard;
    double worst_gap = 0; int gaps = 0, wrong_side = 0;
    Engineer e;
    void run()
    {
        e.reset();
        double t = 100, wall_until = 0;
        const double dt = 0.05;
        const int n = (int)car.size();
        std::vector<int> lap(n, 1);
        std::vector<double> began(n, t);
        std::vector<uint32_t> last(n, 0);
        uint32_t best = 0;
        float wear = 0;
        bool done = false;
        static Look k;
        for (int step = 0; step < 60 * 20 * 30 && !done; step++, t += dt) {
            for (int i = 0; i < n; i++) {
                Racer& r = car[i];
                const double before = r.m;
                r.m += pace(r.m + r.start) * r.k * dt;
                r.trail.push_back(r.m + r.start);
                if (floor((r.m + r.start) / length) > floor((before + r.start) / length) && r.m + r.start > 1) {
                    if (r.m + r.start >= length * lap[i]) {
                        last[i] = (uint32_t)((t - began[i]) * 1000);
                        began[i] = t;
                        lap[i]++;
                        if (!i) { if (!best || last[0] < best) best = last[0]; if (refuel_at == lap[0]) { fuel = cap; } }
                    }
                }
            }
            Racer& me = car[0];
            fuel -= per_lap * (float)(pace(me.m + me.start) * me.k * dt / length);
            wear += wear_lap * (float)(pace(me.m + me.start) * me.k * dt / length);
            k.t = t; k.lap = lap[0]; k.laps_total = laps; k.lap_ms = (uint32_t)((t - began[0]) * 1000);
            k.last_ms = last[0]; k.best_ms = best; k.finished = laps && lap[0] > laps;
            if (k.finished) k.lap = laps;
            k.speed = pace(me.m + me.start) * me.k; k.brake = braking(me.m + me.start) ? 0.8f : 0.0f;
            k.lap_m = (float)fmod(me.m + me.start, length);
            k.fuel = fuel; k.fuel_cap = cap; k.wear_ok = wear_lap > 0;
            for (int i = 0; i < 4; i++) k.wear[i] = fminf(wear * (i < 2 ? 1.0f : 0.7f), 1.0f);
            k.cars = n; k.me = 0; k.position = 1; k.ahead = k.behind = -1;
            double a = 1e9, b = 1e9;
            for (int i = 0; i < n; i++) {
                const P p = where(car[i].m + car[i].start);
                k.car[i].ok = true; k.car[i].pos[0] = p.x; k.car[i].pos[1] = p.y; k.car[i].pos[2] = 0;
                k.car[i].lap = lap[i]; k.car[i].lap_ms = (uint32_t)((t - began[i]) * 1000); k.car[i].last_ms = last[i];
                if (!i) continue;
                const double d = car[i].m + car[i].start - me.m - me.start;
                if (d > 0) { k.position++; if (d < a) { a = d; k.ahead = i; } }
                else if (-d < b) { b = -d; k.behind = i; }
            }
            Line l;
            const bool quiet = t < wall_until;
            if (e.step(k, level, quiet, &l)) {
                CHECK(!quiet);
                heard.push_back({t, l, k.brake > 0.1f, k.lap_m, k.lap});
                wall_until = t + speak;
                if (l.say == S_END) done = true;
            }
            // the gaps, against when the car in front really was there
            for (int w = 0; w < 2; w++) {
                const float g = e.gap_now(w);
                const int c = w ? k.behind : k.ahead;
                if (g < 0 || c < 0) continue;
                const std::vector<double>& lead = w ? me.trail : car[c].trail;
                const double m = w ? car[c].m + car[c].start : me.m + me.start;
                size_t i = lead.size() - 1;
                while (i > 0 && lead[i - 1] > m) i--;
                const double real = (double)(lead.size() - 1 - i) * dt;
                gaps++;
                if (fabs(real - g) > worst_gap) worst_gap = fabs(real - g);
                if (fabs(real - g) > 1.0 && ++wrong_side <= 5) printf("    off: t %.2f %s real %.2f said %.2f, laps %d and %d\n", t, w ? "behind" : "ahead", real, g, k.lap, k.car[c].lap);
            }
        }
    }
    int count(int say, int n = -1) const { int c = 0; for (const Heard& h : heard) c += h.l.say == say && (n < 0 || h.l.n == n); return c; }
    void list() const { for (const Heard& h : heard) printf("    %7.2f lap %d %5.0f m  %s\n", h.t, h.lap, h.lap_m, text(h.l, 0).c_str()); }
};

int main(int argc, char**)
{
    make_road();
    printf("a road of %.0f m\n", length);
    const bool show = argc > 1;
    {   // five laps, talkative: a car ahead that gets away, one behind that comes closer and passes
        Race r;
        r.car = { {0, 200, 1.0f, {}, {}}, {0, 320, 1.02f, {}, {}}, {0, 60, 1.012f, {}, {}} };
        r.run();
        if (show) r.list();
        CHECK(r.count(S_FINAL) == 1);
        CHECK(r.count(S_END) == 1);
        CHECK(r.count(S_LAP) + r.count(S_BEST) == 4);
        CHECK(r.count(S_POSITION, 3) == 1);
        CHECK(r.count(S_GAP_AHEAD) >= 3 && r.count(S_GAP_BEHIND) >= 1);
        CHECK(r.count(S_GAP_AHEAD, 2) >= 1 && r.count(S_GAP_AHEAD, 1) == 0 && r.count(S_GAP_BEHIND, 1) >= 1);   // it gets away; it comes closer
        CHECK(r.count(S_FUEL) == 0 && r.count(S_BOX) == 0 && r.count(S_TYRES) == 0);
        printf("  gaps: %d looks, worst %.3f s off, more than a second off: %d\n", r.gaps, r.worst_gap, r.wrong_side);
        CHECK(r.gaps > 1000 && r.wrong_side == 0 && r.worst_gap < 0.15);
        int in_brakes = 0, before_brakes = 0;
        for (const Heard& h : r.heard) { in_brakes += h.brake; before_brakes += h.lap >= 2 && h.lap_m > 960 && h.lap_m < 1120; }
        CHECK(in_brakes == 0);
        CHECK(before_brakes == 0);
        CHECK(r.heard.size() && r.heard.back().l.say == S_END);
        for (const Heard& h : r.heard) if (h.l.say == S_FINAL) CHECK(h.lap == 5 && h.lap_m < 700);
    }
    {   // the same race, only what matters
        Race r;
        r.level = IMPORTANT;
        r.car = { {0, 200, 1.0f, {}, {}}, {0, 320, 1.02f, {}, {}}, {0, 60, 1.012f, {}, {}} };
        r.run();
        CHECK(r.count(S_FINAL) == 1 && r.count(S_END) == 1 && r.count(S_POSITION) == 1);
        CHECK(r.count(S_TOGO, 2) == 1);
        CHECK(r.heard.size() == 4);
    }
    {   // twelve laps on a tank that holds four and a bit: warned, filled up on lap 5, warned, filled ... tyres wear
        Race r;
        r.laps = 9; r.level = IMPORTANT;
        r.cap = 60; r.fuel = 60; r.per_lap = 60 / 5.2f; r.refuel_at = 5; r.wear_lap = 0.13f;
        r.car = { {0, 5, 1.0f, {}, {}} };
        r.run();
        if (show) r.list();
        CHECK(fabsf(r.e.per_lap() - r.per_lap) < 0.05f * r.per_lap);
        CHECK(r.count(S_FUEL, 3) == 1 && r.count(S_FUEL, 2) == 1);
        CHECK(r.count(S_BOX) == 0);                       // filled up before it was down to one
        CHECK(r.count(S_TYRES, 0) == 1 && r.count(S_TYRES, 1) == 1 && r.count(S_TYRES, 3) == 1);
        CHECK(r.count(S_POSITION) == 0);
    }
    {   // nobody fills it up: "box this lap" with fuel for one more lap, not later
        Race r;
        r.laps = 9; r.level = IMPORTANT;
        r.cap = 60; r.fuel = 60; r.per_lap = 60 / 5.2f;
        r.car = { {0, 5, 1.0f, {}, {}} };
        r.run();
        CHECK(r.count(S_BOX) >= 1);
        for (const Heard& h : r.heard) if (h.l.say == S_BOX) { CHECK(h.lap == 5); break; }
    }
    {   // enough fuel: not a word about it
        Race r;
        r.laps = 5; r.cap = 60; r.fuel = 60; r.per_lap = 8;
        r.car = { {0, 5, 1.0f, {}, {}} };
        r.run();
        CHECK(r.count(S_BOX) == 0 && r.count(S_FUEL) == 0 && r.count(S_FUEL_END) == 0);
    }
    {   // a car a whole lap ahead drives just in front: no gap to it is made up
        Race r;
        r.laps = 4;
        r.car = { {0, 100, 1.0f, {}, {}}, {0, 5, 1.6f, {}, {}} };
        r.run();
        CHECK(r.wrong_side == 0);
    }
    {   // cut off by the spotter: what matters is said again, a gap is not
        Engineer e;
        e.reset();
        static Look k;
        k = Look();
        k.t = 1; k.lap = 1; k.laps_total = 3; k.lap_ms = 5000;
        Line l;
        e.step(k, TALKATIVE, false, &l);
        Line f; f.say = S_FINAL;
        e.cut(f, 1.0);
        k.t = 1.1; k.lap_ms = 5100;
        CHECK(e.step(k, TALKATIVE, false, &l) && l.say == S_FINAL);
        f.say = S_GAP_AHEAD;
        e.cut(f, 1.2);
        k.t = 1.3; k.lap_ms = 5300;
        CHECK(!e.step(k, TALKATIVE, false, &l));
    }
    // the words: every language has every sentence, short, nothing left to fill in
    size_t longest = 0;
    for (int lang = 0; lang < LANGS; lang++)
        for (int say = 0; say < S_COUNT; say++)
            for (int n = 0; n < 6; n++) {
                Line l; l.say = say; l.n = n; l.ms = n == 0 ? 58349 : 60000u * (uint32_t)n + 23449;
                const std::string s = text(l, lang);
                size_t letters = 0;
                for (char c : s) letters += (c & 0xC0) != 0x80;
                if (letters > longest) longest = letters;
                CHECK(!s.empty() && s.find('%') == std::string::npos && letters <= 60);
            }
    CHECK(lap_time(83449, 0) == "1 minute 23.4" && lap_time(83449, 6) == "1 Minute 23,4" && lap_time(59960, 0) == "1 minute 0.0" && lap_time(58349, 4) == "58,3 secondes");
    CHECK(lap_time(301000, 7) == "5 минут 1,0" && lap_time(121000, 7) == "2 минуты 1,0");
    if (argc > 2) for (int lang = 0; lang < LANGS; lang++) for (int say = 0; say < S_COUNT; say++) { Line l; l.say = say; l.n = 3; l.ms = 83449; printf("    %s\n", text(l, lang).c_str()); }
    printf("the longest sentence has %zu letters\n%d checks, %d wrong\n", longest, checks, bad);
    return bad != 0;
}
