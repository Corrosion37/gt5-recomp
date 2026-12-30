// test_moments.cpp - [highlights] without the game: which moments of a made-up race become clips (gt5_moments.h), and cutting pieces out
// of a transport stream (menu/gt5_rec_ring.h).
// Build: clang++ -std=c++17 -I../src test_moments.cpp      Run: test_moments [stream.ts]. Exit 0 = all right.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <functional>
#include <vector>

#include "gt5_moments.h"
#include "menu/gt5_rec_ring.h"

using namespace moments;

static int s_bad;
static void ok(bool good, const char* what) { printf("  %s %s\n", good ? "ok   " : "WRONG", what); s_bad += !good; }

// A race of six cars and three laps of 60 s, 60 updates a second. The player is entry 2, fourth at first.
struct Sim {
    Watch w;
    std::vector<Clip> clips;
    int order[6] = {0, 1, 3, 2, 4, 5};
    float away[6] = {120, 80, 40, 0, 45, 90};
    double t = 0.0, race = 0.0;           // the recording's clock, the race's
    float speed = 50.0f, lat = 0.0f, vx = 50.0f, vz = 0.0f;
    bool vel = true, clock = true;
    uint32_t last_ms = 0, best_ms = 0;
    double lap_s = 60.0;
    Sim() { away[2] = 0; away[3] = 40; }
    Now now(bool finished = false, uint32_t total = 0)
    {
        Now n;
        n.t = t; n.n = 6; n.me = 2; n.order = order; n.away = away;
        for (int i = 0; i < 6; i++) if (order[i] == 2) n.place = i + 1;
        n.speed = speed; n.vel_ok = vel; n.vel[0] = vx; n.vel[2] = vz; n.lat_g = lat;
        n.laps = 3;
        int lap = (int)(race / lap_s) + 1;
        double in = race - (lap - 1) * lap_s;
        if (lap > 3) { lap = 3; in = lap_s; }                          // the clock stands still behind the line
        n.lap = lap; n.lap_ms = (uint32_t)(in * 1000.0);
        n.last_ms = n.best_ms = lap > 1 ? (uint32_t)(lap_s * 1000.0) : 0;
        n.finished = finished; n.total_ms = total;
        return n;
    }
    void run(double s, const std::function<void(double)>& f = nullptr)
    {
        for (double e = 0.0; e < s; e += 1.0 / 60.0) { if (f) f(e); w.feed(now(), clips); t += 1.0 / 60.0; race += 1.0 / 60.0; }
    }
    void swap(int a, int b) { const int x = order[a]; order[a] = order[b]; order[b] = x; }
};

static bool near_(double a, double b, double d) { return fabs(a - b) <= d; }

static void race()
{
    printf("a race:\n");
    Sim s;
    s.run(12.0);
    ok(s.clips.empty() && s.w.state() == Watch::RACE, "driving along: nothing");
    s.away[3] = 5.0f; s.run(1.0);
    const double at = s.t;
    s.swap(2, 3);                                                    // past car 3, for third
    s.run(1.0);
    s.away[3] = 40.0f;
    s.run(8.0);
    ok(s.clips.size() == 1 && s.clips[0].kind == OVERTAKE && s.clips[0].place == 3 && near_(s.clips[0].a, at - 6.5, 0.1) && near_(s.clips[0].b, at + 4.5, 0.1),
       "an overtake: from 6.5 s before to 4.5 s after");
    s.clips.clear();
    s.run(4.0);
    s.swap(2, 3); s.run(0.4); s.swap(2, 3); s.run(6.0);
    ok(s.clips.empty(), "places that change for a moment: nothing");

    s.away[1] = 6.0f; s.run(9.0); s.away[1] = 60.0f; s.run(5.0);
    ok(s.clips.size() == 1 && s.clips[0].kind == FIGHT && near_(s.clips[0].b - s.clips[0].a, 12.0, 0.3), "nine seconds close together: a fight");
    s.clips.clear();
    s.away[1] = 6.0f; s.run(4.0); s.away[1] = 60.0f; s.run(5.0);
    ok(s.clips.empty(), "four seconds: none");
    s.run(20.0);

    // a hit: 3 m/s in two updates, a car beside; then the same without one (kerbs, a landing): nothing; and braking hard: nothing
    s.away[4] = 4.0f; const double hit = s.t;
    s.vz = 3.0f; s.run(1.0); s.away[4] = 40.0f; s.run(8.0);
    ok(s.clips.size() == 1 && s.clips[0].kind == CONTACT && near_(s.clips[0].a, hit - 5.0, 0.15), "a car beside and 3 m/s at once: a contact");
    s.clips.clear();
    s.run(4.0); s.vz = 0.0f; s.run(9.0);
    ok(s.clips.empty(), "the same with nobody near: none");
    s.away[4] = 4.0f; s.run(2.0, [&](double) { if (s.vx > 10.0f) s.vx -= 3.0f * 9.81f / 60.0f; }); s.away[4] = 40.0f; s.run(9.0);
    ok(s.clips.empty(), "braking with 3 g beside a car: none");
    s.run(2.0, [&](double) { if (s.vx < 50.0f) s.vx += 1.0f; }); s.run(9.0);
    s.clips.clear();
    s.vx = 20.0f; s.run(9.0);
    ok(s.clips.size() == 1 && s.clips[0].kind == CONTACT, "30 m/s gone at once: a wall");
    s.clips.clear();

    // corners: the first is the fastest so far, a slower one isn't, a faster one is
    const auto bend = [&](float g, float v, double len) { s.lat = g; s.speed = v; s.run(len); s.lat = 0.0f; s.speed = 50.0f; s.run(4.0); };
    bend(1.2f, 40.0f, 3.0);
    ok(s.clips.size() == 1 && s.clips[0].kind == CORNER && near_(s.clips[0].figure, 40.0, 0.01) && near_(s.clips[0].b - s.clips[0].a, 8.0, 0.2), "a fast corner");
    bend(-1.1f, 30.0f, 3.0);
    ok(s.clips.size() == 1, "a slower one: no");
    bend(-1.1f, 55.0f, 2.0);
    ok(s.clips.size() == 2 && near_(s.clips[1].figure, 55.0, 0.01), "a faster one: yes");
    s.clips.clear();
}

static void finish()
{
    printf("the finish:\n");
    Sim s;
    s.lap_s = 20.0;
    s.run(12.0);
    s.swap(2, 3); s.swap(1, 2); s.swap(0, 1);                       // from fourth to first at once
    s.run(48.0);
    s.clips.clear();
    const double line = s.t + (60.0 - s.race);
    s.run(line - s.t + 3.5);
    ok(s.w.state() == Watch::RACE, "over the line: the game hasn't said so yet");
    s.w.feed(s.now(true, 60000), s.clips);
    ok(s.w.state() == Watch::OVER && s.w.pending(), "then it does");
    for (int i = 0; i < 500; i++) { s.t += 1.0 / 60.0; s.w.tick(s.t, s.clips); }
    ok(s.clips.size() == 1 && s.clips[0].kind == FINISH && s.clips[0].place == 1 && s.clips[0].score >= 100.0f && near_(s.clips[0].a, line - 8.0, 0.1) && near_(s.clips[0].b, line + 5.0, 0.1),
       "the clip goes by the line, not by when it was said");
    s.race = 0.0; s.last_ms = 0;
    ok(s.w.another(s.now()), "the next race is another one");

    // the data stops at the line, and comes back with the word
    Sim g;
    g.lap_s = 20.0;
    g.run(60.0);
    g.clips.clear();
    const double l2 = g.t;
    g.t += 4.0;
    g.w.feed(g.now(true, 60000), g.clips);
    g.w.tick(g.t + 10.0, g.clips);
    ok(g.clips.size() == 1 && near_(g.clips[0].a, l2 - 8.0, 0.1) && near_(g.clips[0].b, l2 + 5.0, 0.1), "no data for four seconds behind the line: the same clip");

    // the word never comes
    Sim h;
    h.lap_s = 20.0;
    h.run(59.9);
    h.clips.clear();
    h.w.gone(h.clips);
    ok(h.w.state() == Watch::OVER && h.clips.size() == 1 && h.clips[0].kind == FINISH, "gone on the last metres: finished");
    Sim k;
    k.lap_s = 20.0;
    k.run(30.0);
    k.clips.clear();
    k.w.gone(k.clips);
    ok(k.w.state() == Watch::NONE && k.clips.empty(), "gone in the middle: not finished");
}

static void joined()
{
    printf("put together:\n");
    Sim s;
    s.run(12.0);
    s.away[3] = 5.0f; s.swap(2, 3); s.run(2.0); s.away[3] = 40.0f; s.run(2.0);
    s.away[1] = 5.0f; s.swap(1, 2); s.run(2.0); s.away[1] = 40.0f; s.run(9.0);
    ok(s.clips.size() == 1 && s.clips[0].kind == OVERTAKE && s.clips[0].place == 2 && s.clips[0].b - s.clips[0].a > 13.0 && s.clips[0].b - s.clips[0].a <= kMost,
       "two overtakes in a row: one clip");
    if (s_bad) for (const Clip& c : s.clips) printf("        %s %.1f to %.1f, place %d, %.0f\n", kind_name(c.kind), c.a, c.b, c.place, c.score);
    s.clips.clear();
    // a pause of the game's: nothing reaches over it
    s.run(10.0);
    s.away[0] = 5.0f; s.swap(0, 1); s.run(2.0);
    const double stop = s.t;
    s.t += 30.0; s.run(6.0);
    ok(s.clips.size() == 1 && s.clips[0].b <= stop + 0.01, "a pause ends a clip");
    s.clips.clear();
    s.run(4.0); s.race = 0.0; s.w.feed(s.now(), s.clips);
    ok(s.w.restarted() && s.w.state() == Watch::RACE, "the race begun again");
    ok(!s.w.pending(), "... from nothing");

    Clip have[5] = {{FIGHT, 0, 10, 40, 0, 0}, {OVERTAKE, 20, 30, 60, 0, 0}, {CORNER, 40, 48, 44, 0, 50}, {CONTACT, 60, 70, 50, 0, 0}, {OVERTAKE, 80, 90, 55, 0, 0}};
    ok(place_for(have, 4, {FIGHT, 0, 1, 10, 0, 0}) == 4, "room for a fifth");
    ok(place_for(have, 5, {OVERTAKE, 0, 1, 70, 0, 0}) == 0, "a sixth: the weakest goes");
    ok(place_for(have, 5, {FIGHT, 0, 1, 30, 0, 0}) == -1, "a weaker one: it stays out");
    ok(place_for(have, 5, {CORNER, 0, 1, 44, 0, 60}) == 2 && place_for(have, 5, {CORNER, 0, 1, 44, 0, 45}) == -1, "corners: only the fastest");
    ok(twice({CORNER, 22, 30, 44, 0, 0}, have[1]) && !twice(have[2], have[1]), "the same scene twice");
}

// A stream as FFmpeg makes it, as far as the ring looks at it: tables, a key frame every half second, audio between.
static void stream()
{
    printf("the ring:\n");
    std::vector<uint8_t> all;
    const auto packet = [&](int pid, bool start, bool key, double pts, uint8_t mark) {
        uint8_t p[188];
        memset(p, mark, sizeof p);
        p[0] = 0x47; p[1] = (uint8_t)((start ? 0x40 : 0) | pid >> 8); p[2] = (uint8_t)pid; p[3] = 0x10;
        size_t at = 4;
        if (key) { p[3] = 0x30; p[4] = 7; p[5] = 0x50; at = 12; }
        if (start && pid >= 0x100) {
            const uint64_t v = (uint64_t)(pts * 90000.0 + 0.5) & 0x1FFFFFFFFull;
            const uint8_t h[14] = {0, 0, 1, (uint8_t)(pid == 0x100 ? 0xE0 : 0xC0), 0, 0, 0x80, 0x80, 5, (uint8_t)(0x21 | (v >> 29 & 14)), (uint8_t)(v >> 22),
                                   (uint8_t)(v >> 14 | 1), (uint8_t)(v >> 7), (uint8_t)(v << 1 | 1)};
            memcpy(p + at, h, 14);
        }
        all.insert(all.end(), p, p + 188);
    };
    const auto tables = [&] {
        packet(0, true, false, 0, 0);
        uint8_t* p = all.data() + all.size() - 188;
        const uint8_t pat[13] = {0, 0, 0xB0, 13, 0, 1, 0xC1, 0, 0, 0, 1, 0xF0, 0x00};    // pointer 0; program 1 at pid 0x1000
        memcpy(p + 4, pat, 13);
        packet(0x1000, true, false, 0, 0x77);
    };
    const double t0 = 95443.0;                             // close to where the stream's clock starts again (95443.7 s)
    for (int f = 0; f < 60 * 40; f++) {
        const double t = t0 + f / 60.0;
        if (f % 30 == 0) tables();
        packet(0x100, true, f % 30 == 0, t, (uint8_t)(f / 30));
        for (int i = 0; i < 3; i++) packet(0x100, false, false, 0, (uint8_t)(f / 30));
        packet(0x101, true, false, t, 0x33);
    }
    gt5rec::TsRing r(26.0);
    for (size_t at = 0; at < all.size();) { const size_t n = at % 1000 + 1 < all.size() - at ? at % 1000 + 1 : all.size() - at; r.push(all.data() + at, n); at += n; }
    ok(near_(r.newest(), t0 + 40.0, 0.05), "the last picture's time, over the clock's end");
    ok(near_(r.oldest(), t0 + 13.5, 0.6) && r.bytes() < all.size() * 7 / 10, "26 seconds stay");
    if (s_bad) printf("        %.2f %.2f, %zu of %zu\n", r.oldest() - t0, r.newest() - t0, r.bytes(), all.size());
    std::vector<uint8_t> d;
    double from = 0.0;
    ok(r.cut(t0 + 20.2, t0 + 25.0, &d, &from) && near_(from, t0 + 20.0, 0.01), "a piece begins at the key frame before");
    ok(d.size() % 188 == 0 && d[188 * 2] == 0x47 && d[1] == 0x40 && d[2] == 0 && d[188 + 1] == 0x50, "... behind the two tables");
    ok(d.size() > 188 * 2 + 188 * 5 * 299 && d.size() < 188 * 5 * 335, "... and is as long as asked for");
    ok(!r.cut(t0 + 1.0, t0 + 8.0, &d), "one that is gone: no");
    ok(r.cut(t0 + 36.0, t0 + 60.0, &d) && d.size() > 188 * 5 * 230, "one that isn't there to its end: what there is");
}

int main(int argc, char** argv)
{
    race();
    finish();
    joined();
    stream();
    if (argc == 2) {                                         // a real one
        FILE* f = fopen(argv[1], "rb");
        std::vector<uint8_t> d, b(65536);
        gt5rec::TsRing r(1e9, ~(size_t)0);
        for (size_t n; f && (n = fread(b.data(), 1, b.size(), f)) > 0;) r.push(b.data(), n);
        printf("%s: %.3f to %.3f s, %zu bytes\n", argv[1], r.oldest(), r.newest(), r.bytes());
    }
    printf(s_bad ? "%d WRONG\n" : "all right\n", s_bad);
    return s_bad != 0;
}
