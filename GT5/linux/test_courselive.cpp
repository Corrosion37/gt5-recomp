// test_courselive.cpp - The check a Course Maker road goes through before the running game takes it (gt5_courselive.h), and
// where on it a car is, without the game:
//   - a small circuit made here is read back as it was made and taken;
//   - every rule by itself: the same circuit with one thing wrong is refused, with the right reason;
//   - cut short at every length, and with bytes changed at random: never read past its end (build with -fsanitize=address
//     to see that), and what is still taken obeys the rules;
//   - along the road: at every row, beside it on both sides, and where a road passes close by itself.
// With files given (the editor's track.pwy layout), each is read and checked: "taken" or the reason.
// Build (from GT5/linux): clang++ -std=c++20 -O2 -I../src test_courselive.cpp -o test_courselive
// Run: test_courselive [<road.pwy> ...]. Exit 0 = everything right.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <functional>
#include <string>
#include <vector>

#include "gt5_courselive.h"

using namespace gt5live;

static int s_bad;
static void want(bool ok, const char* what)
{
    if (!ok) { s_bad++; printf("WRONG: %s\n", what); }
}

struct Writer {
    std::vector<uint8_t> d;
    void u(uint32_t v) { for (int i = 24; i >= 0; i -= 8) d.push_back((uint8_t)(v >> i)); }
    void f(float v) { uint32_t w; memcpy(&w, &v, 4); u(w); }
    void t(const char* s) { const size_t n = strlen(s); u((uint32_t)n); for (size_t i = 0; i < ((n + 3) & ~(size_t)3); i++) d.push_back(i < n ? (uint8_t)s[i] : 0); }
};

// Two straights and two half circles, 12 m wide, a row every 4 m or so.
static Road ring(bool loop = true)
{
    Road o;
    o.version = 0x50000;
    o.flags = loop ? 1 : 0;
    o.theme = 0x0000002900000101ull;
    std::vector<Point> c;
    std::vector<int> part;
    const float L = 900, R = 120;
    auto add = [&](float x, float z, int p) { c.push_back(Point{x, 5.0f + 0.01f * x, z}); part.push_back(p); };
    for (int i = 0; i <= 225; i++) add(L * i / 225, 0, 0);
    for (int i = 1; i <= 90; i++) { const float a = 3.14159265f * i / 90; add(L + R * sinf(a), R - R * cosf(a), 1); }
    for (int i = 1; i <= 225; i++) add(L - L * i / 225, 2 * R, 2);
    if (loop) for (int i = 1; i <= 90; i++) { const float a = 3.14159265f * i / 90; add(-R * sinf(a), R + R * cosf(a), 3); }
    if (loop) c.back() = c.front();
    const size_t n = c.size();
    for (size_t i = 0; i < n; i++) {
        const Point &a = c[i ? i - 1 : (loop ? n - 2 : 0)], &b = c[i + 1 < n ? i + 1 : (loop ? 1 : n - 1)];
        float x = b.x - a.x, z = b.z - a.z;
        const float d = sqrtf(x * x + z * z);
        x /= d; z /= d;
        Row w;
        const float out[5] = {-9, -6, 0, 6, 9};
        for (int k = 0; k < 5; k++) w.p[k] = Point{c[i].x - z * out[k], c[i].y, c[i].z + x * out[k]};
        o.rows.push_back(w);
    }
    if (loop) o.rows.back() = o.rows.front();
    double s = 0;
    o.at.push_back(0);
    for (size_t i = 1; i < n; i++) { s += apart(o.rows[i].p[2], o.rows[i - 1].p[2]); o.at.push_back((float)s); }
    o.length = (float)s;
    o.start = loop ? 299 : 299;
    o.goal = loop ? 299 : o.length - 200;
    uint32_t at = 0;
    const uint32_t rows[4] = {226, 91, 226, 91};
    const float rad[4] = {0, 120, 0, 120};
    for (int i = 0; i < (loop ? 4 : 3); i++) { o.segments.push_back(Segment{rows[i], at, rad[i]}); at += rows[i] - 1; }
    o.bounds = {1200};
    o.zones = {{9, 0, 800}, {4, 800, 1150}, {10, 1150, 1250}, {5, 1250, o.length}, {11, 900, 1100}};
    return o;
}
static std::vector<uint8_t> bytes(const Road& o)
{
    Writer w;
    w.u(kMagic); w.u(o.version); w.u(o.flags); w.u((uint32_t)(o.theme >> 32)); w.u((uint32_t)o.theme);
    w.f(o.length); w.t("A road"); w.t(""); w.u(1); w.u(0); w.f(o.start); w.f(o.goal);
    w.u((uint32_t)o.rows.size());
    for (const Row& r : o.rows) for (const Point& p : r.p) { w.f(p.x); w.f(p.y); w.f(p.z); }
    w.u((uint32_t)o.segments.size());
    for (const Segment& s : o.segments) { w.u(s.points); w.u(s.start); w.f(s.radius); }
    w.u(0);
    w.u((uint32_t)o.bounds.size());
    for (float b : o.bounds) w.f(b);
    w.u((uint32_t)o.zones.size());
    for (const Zone& z : o.zones) { w.u(z.kind); w.f(z.from); w.f(z.to); }
    w.u(0);
    return w.d;
}
static Why says(const std::vector<uint8_t>& d, Road* keep = nullptr)
{
    Road o;
    // exactly as long as it is, so that a reader that goes on is caught
    uint8_t* const p = (uint8_t*)malloc(d.size() ? d.size() : 1);
    memcpy(p, d.data(), d.size());
    Why y = read(p, d.size(), &o);
    free(p);
    if (!y) y = check(o);
    if (keep) *keep = o;
    return y;
}

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; i++) {
        FILE* const f = fopen(argv[i], "rb");
        if (!f) { printf("%s: not opened\n", argv[i]); s_bad++; continue; }
        std::vector<uint8_t> d(8u << 20);
        d.resize(fread(d.data(), 1, d.size(), f));
        fclose(f);
        Road o;
        const Why y = says(d, &o);
        printf("%-60s %s  %zu rows, %.0f m, theme %llX, %s\n", argv[i], y ? y : "taken", o.rows.size(), o.length, (unsigned long long)o.theme, o.loop() ? "a loop" : "one way");
    }
    Road back;
    want(!says(bytes(ring()), &back), "the circuit is taken");
    want(!says(bytes(ring(false))), "the open road is taken");
    want(back.rows.size() == ring().rows.size() && back.zones.size() == 5 && back.zones[2].to == 1250 && back.segments[1].radius == 120, "it reads back as it was made");

    struct Case { const char* why; const char* what; std::function<void(Road&)> bend; };
    const Case cases[] = {
        {"place", "a point that is no number", [](Road& o) { o.rows[50].p[1].y = NAN; }},
        {"place", "a point far away", [](Road& o) { o.rows[50].p[4].x = 9e5f; }},
        {"width", "no road between the edges", [](Road& o) { o.rows[50].p[1] = o.rows[50].p[2]; }},
        {"verge", "a verge of 200 m", [](Road& o) { o.rows[50].p[0].z += 200; }},
        {"steps", "two rows in one place", [](Road& o) { o.rows[51] = o.rows[50]; }},
        {"length", "a length that isn't the road's", [](Road& o) { o.length += 90; }},
        {"length", "no length", [](Road& o) { o.length = 0; }},
        {"segments", "a gap between two pieces", [](Road& o) { o.segments[1].start++; }},
        {"segments", "pieces that end before the road does", [](Road& o) { o.segments.pop_back(); }},
        {"segments", "a piece that goes past the end", [](Road& o) { o.segments.back().points += 40; }},
        {"segments", "a piece of one row", [](Road& o) { o.segments[0].points = 1; }},
        {"start", "the line after the end", [](Road& o) { o.start = o.goal = o.length + 50; }},
        {"bounds", "sections the wrong way round", [](Road& o) { o.bounds = {1200, 900}; }},
        {"zones", "a hole between two units", [](Road& o) { o.zones[1].from += 30; }},
        {"zones", "units that end too early", [](Road& o) { o.zones[3].to -= 200; }},
        {"zones", "none at all", [](Road& o) { o.zones.clear(); }},
        {"rows", "a handful of rows", [](Road& o) { o.rows.resize(12); }},
    };
    for (const Case& c : cases) {
        Road o = ring();
        c.bend(o);
        const Why y = says(bytes(o));
        if (!y || strcmp(y, c.why)) { s_bad++; printf("WRONG: %s: %s, not %s\n", c.what, y ? y : "taken", c.why); }
    }
    { Road o = ring(); for (Point& p : o.rows.back().p) p.z += 3; o.length += 0.5f; const Why y = says(bytes(o)); want(y && !strcmp(y, "not_closed"), "a loop that doesn't meet"); }
    { Road o = ring(false); o.start = 0; const Why y = says(bytes(o)); want(y && !strcmp(y, "start"), "one way, from its very first metre"); }
    { Road o = ring(false); o.goal = o.length; const Why y = says(bytes(o)); want(y && !strcmp(y, "start"), "one way, to its very last metre"); }

    {   // the zones against what a scenery has: this one like the first scenery's, with 12 kinds
        std::vector<Kind> have(12);
        have[0].role = 1; have[1].role = 2; have[9].role = 4;
        const auto is = [&](const Road& o, size_t kinds, size_t rails, const char* why, const char* what) {
            const Why y = fits(o, std::vector<Kind>(have.begin(), have.begin() + (long)kinds), rails);
            if (why ? !y || strcmp(y, why) : y != nullptr) { s_bad++; printf("WRONG: %s: %s\n", what, y ? y : "taken"); }
        };
        Road o = ring();
        is(o, 12, 12, nullptr, "all its kinds are there");
        is(o, 11, 12, "kind", "a kind the scenery doesn't have");
        is(o, 12, 11, "kind", "a kind without rails");
        o.zones[0].kind = 4;
        is(o, 12, 12, "no_start", "a loop without a start");
        o = ring(false);
        is(o, 12, 12, "no_start", "one way with a loop's start");
        o.zones[0].kind = 0; o.zones[3].kind = 1;
        is(o, 12, 12, nullptr, "one way with a start and a finish");
        o.zones[3].kind = 5;
        is(o, 12, 12, "no_start", "one way without a finish");
    }

    const std::vector<uint8_t> whole = bytes(ring());
    for (size_t n = 0; n + 1 < whole.size(); n += n < 400 || n > whole.size() - 400 ? 1 : 97)
        if (!says(std::vector<uint8_t>(whole.begin(), whole.begin() + (long)n))) { s_bad++; printf("WRONG: taken when cut at %zu of %zu\n", n, whole.size()); }
    srand(5);
    int taken = 0;
    for (int k = 0; k < 20000; k++) {
        std::vector<uint8_t> d = whole;
        for (int i = 0, m = 1 + rand() % 4; i < m; i++) {
            const size_t at = (rand() % 3) ? (size_t)(rand() % 120) : (size_t)(((unsigned)rand() << 15 | (unsigned)rand()) % d.size());
            d[at] = (uint8_t)rand();
        }
        Road o;
        if (!says(d, &o)) { taken++; want(!check(o), "taken twice"); }
    }
    printf("20000 with bytes changed: %d still taken\n", taken);

    const Road o = ring();
    for (size_t i = 0; i + 1 < o.rows.size(); i++) {
        const Along a = along(o, o.rows[i].p[2].x, o.rows[i].p[2].z);
        if (fabsf(a.metres - o.at[i]) > 0.1f || a.away > 0.01f) { s_bad++; printf("WRONG: row %zu is at %.2f m, found %.2f (%.2f away)\n", i, o.at[i], a.metres, a.away); }
        for (int k = 1; k <= 3; k += 2) {
            const Along b = along(o, o.rows[i].p[k].x, o.rows[i].p[k].z, o.at[i]);
            if (fabsf(fabsf(b.beside) - 6) > 0.1f || (b.beside > 0) != (k == 1)) { s_bad++; printf("WRONG: row %zu side %d: %.2f beside\n", i, k, b.beside); break; }
        }
        const Point p = place(o, o.at[i]);
        want(apart(p, o.rows[i].p[2]) < 0.05f, "place() gives the row back");
    }
    Road two = ring();                                        // the way back only 14 m beside the way there
    for (size_t i = 0; i < two.rows.size(); i++) for (Point& p : two.rows[i].p) p.z *= 14.0f / 240.0f;
    want(along(two, 450, 8, 450).metres < 500, "two roads side by side: it stays on the one it was on");
    want(along(two, 450, 13, 450 + 900 + 377).metres > 1000, "and on the other");

    // want.txt for the game's own road maker
    {
        const Wish a = wish("seq=4\r\ndo=make\r\ntheme=101\r\nkind=oneway\r\nseed=77\r\nlength=4500\r\nsection1=0.2,0.9,1,0\r\nsection2=0.5\r\nsection4=1,1,1,1\r\n");
        want(a.theme == 0x101 && a.kind == 1 && a.seed == 77 && a.length == 4500 && !a.length_type, "a wish is read");
        want(a.sections.size() == 2 && a.sections[0].width == 0.2f && a.sections[0].curvy == 0.9f && a.sections[0].sharpness == 1 && a.sections[0].bank == 0, "its sections too, counted from 1");
        want(a.sections.size() == 2 && a.sections[1].width == 0.5f && a.sections[1].bank == 0.5f, "what a section leaves out is the middle; a gap ends the list");
        const Wish b = wish("section0=2,nan,-1,x\nlength=9e9\nlength_type=time\nkind=circuit");
        want(b.sections.size() == 1 && b.sections[0].width == 0.5f && b.sections[0].curvy == 0.5f && b.sections[0].sharpness == 0.5f && b.sections[0].bank == 0.5f, "numbers that can't be are the middle");
        want(b.length == 3000 && b.length_type == 1 && !b.kind && !b.theme, "and the length its usual one");
        want(wish("").sections.size() == 2, "nothing said: two sections");
        want(value("xseq=1\nseq=2", "seq") == "2" && value("seq=", "seq").empty() && value("seq", "seq").empty(), "a key is a whole word");
    }

    printf(s_bad ? "%d WRONG\n" : "all right\n", s_bad);
    return s_bad ? 1 : 0;
}
