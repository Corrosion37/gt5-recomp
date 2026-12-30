// test_party.cpp - the party games' rules on made-up drives (src/gt5_party.h): Tag, Hide and seek and Cat and mouse from the countdown to
// the result, players who leave, two PCs' clocks, and the packets whole and broken.
// Build: clang++ -std=c++20 -I../src test_party.cpp   Exit 0 = all right.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gt5_party.h"

using namespace party;

static int s_bad;
static void ok(bool good, const char* what) { printf("  %s %s\n", good ? "ok   " : "WRONG", what); s_bad += !good; }

static Car car(float x, float y, float vx = 0, float vy = 0, float fx = 1, float fy = 0) { Car c; c.p[0] = x; c.p[1] = y; c.v[0] = vx; c.v[1] = vy; c.f[0] = fx; c.f[1] = fy; return c; }
struct Room {
    Judge j;
    double t = 100.0;
    Car c[5];
    bool on[5] = {true, true, true, true, true};
    int course[5] = {7, 7, 7, 7, 7};
    int n;
    Room(uint8_t game, int players, uint32_t seed = 7) : n(players)
    {
        j.start(game, seed);
        for (int i = 0; i < n; i++) { char name[16]; snprintf(name, sizeof name, "Player_%d", i); j.join((uint32_t)(10 + i), name); c[i] = car(100.0f * (float)i, 0); }
    }
    void run(double s, void (*f)(Room&) = nullptr)
    {
        for (double e = t + s; t < e - 1e-6;) {
            t += 0.05;
            if (f) f(*this);
            for (int i = 0; i < n; i++) { for (int k = 0; k < 2; k++) c[i].p[k] += c[i].v[k] * 0.05f; if (on[i]) { Place p; p.car = c[i]; p.drives = true; p.course = (uint16_t)course[i]; j.place((uint32_t)(10 + i), p, t); } }
            j.step(t);
        }
    }
    int who(uint8_t role) const { for (int i = 0; i < j.s.n; i++) if (j.s.row[i].role == role) return i; return -1; }
    int many(uint8_t role) const { int k = 0; for (int i = 0; i < j.s.n; i++) k += j.s.row[i].role == role; return k; }
};

int main()
{
    printf("touching\n");
    ok(touch(car(0, 0), car(4.9f, 0)) && !touch(car(0, 0), car(5.4f, 0)), "one behind the other");
    ok(touch(car(0, 0), car(0, 2.2f)) && !touch(car(0, 0), car(0, 2.6f)), "side by side");
    ok(touch(car(0, 0), car(3.4f, 0, 0, 0, 0, 1)) && !touch(car(0, 0), car(4.0f, 0, 0, 0, 0, 1)), "across");
    { Car b = car(1, 0); b.p[2] = 5; ok(!touch(car(0, 0), b), "not on the bridge above"); }

    printf("Tag\n");
    {
        Room r(G_TAG, 1);
        r.run(20);
        ok(r.j.s.phase == WAIT, "alone: it waits");
    }
    {
        Room r(G_TAG, 3);
        r.run(5);
        ok(r.j.s.phase == READY && r.many(IT) == 1 && r.many(FREE) == 2, "a countdown, and one is it");
        r.run(6);
        ok(r.j.s.phase == RUN, "then it goes");
        const int it = r.who(IT), a = (it + 1) % 3, b = (it + 2) % 3;
        r.run(10);
        ok(r.j.s.row[it].score == 0 && abs(r.j.s.row[a].score - r.j.s.row[b].score) < 60 && r.j.s.row[a].score > 9900, "time free counts for the others");
        ok(r.j.s.row[a].gap == (uint16_t)(100 * abs(a - it) * 10), "with how far they are away");
        const uint16_t no = r.j.s.news_no;
        r.c[it] = car(r.c[a].p[0] - 3.0f, 0.5f);
        r.run(0.1);
        ok(r.who(IT) == a && r.j.s.news == TAGGED && r.j.s.who == it && r.j.s.whom == a && r.j.s.news_no == (uint16_t)(no + 1), "a touch passes it on");
        r.run(3.5);
        ok(r.who(IT) == a, "not back for four seconds");
        r.run(1.0);
        ok(r.who(IT) == it, "then back");
        r.c[it] = car(-500, 0);
        const int left = r.j.s.left;
        r.on[it] = false;
        r.run(4.0);
        ok(r.who(IT) == it, "it is gone for a moment: nothing changes");
        r.run(4.0);
        ok(r.who(IT) != it && r.many(IT) == 1, "for longer: another takes it over");
        ok(r.j.s.left < left - 7000, "and the clock runs");
        r.on[it] = true;
        r.c[r.who(IT)] = car(2000, 2000);
        r.run(300);
        ok(r.j.s.phase == OVER || r.j.s.round == 2, "it ends");
    }
    {
        Room r(G_TAG, 3);
        r.run(11);
        const int it = r.who(IT);
        r.run(299);
        while (r.j.s.phase == RUN) r.run(0.05);
        ok(r.j.s.phase == OVER && r.j.s.news == DRAWN, "two always free: nobody wins alone");
        r.run(12.2);
        ok(r.j.s.phase == READY && r.j.s.round == 2, "and the next round begins");
        (void)it;
        r.on[0] = r.on[1] = false;
        r.run(12);
        ok(r.j.s.phase == WAIT, "one left: it waits");
        r.j.leave(10);
        r.run(1);
        ok(r.j.s.n == 2, "who left the room is off the list");
    }

    {
        Room r(G_TAG, 4);
        for (int i = 0; i < 4; i++) r.c[i] = car(1.5f * (float)i, 0);
        r.run(20);
        ok(r.j.s.news_no >= 4 && r.j.s.news_no <= 7, "four in a heap: it goes round slowly");
    }
    {
        Room r(G_TAG, 4);
        r.course[3] = 9;
        r.c[3] = car(100, 0);
        r.course[0] = 0;
        r.run(30);
        ok(r.j.s.phase == RUN && !r.j.s.row[3].here && r.j.s.row[3].score == 0 && r.j.s.row[0].here && r.who(IT) != 3, "who drives on another track isn't in it");
    }

    printf("Hide and seek\n");
    {
        Room r(G_HIDE, 4);
        r.run(11);
        ok(r.j.s.phase == HIDING && r.many(SEEKER) == 1 && r.many(HIDER) == 3, "a minute to hide");
        const int s = r.who(SEEKER), a = (s + 1) % 4, b = (s + 2) % 4, c = (s + 3) % 4;
        r.c[s] = car(r.c[a].p[0] + 5, 0);
        r.run(55);
        ok(r.many(HIDER) == 3, "the seeker finds nobody meanwhile");
        r.c[s] = car(-300, 0);
        r.run(5.5);
        ok(r.j.s.phase == RUN, "then five to seek");
        bool told = false;
        for (int i = 0; i < r.j.s.n; i++) told |= r.j.s.row[i].gap != kNoGap;
        ok(!told, "and nobody is told how far");
        r.run(20);
        r.c[s] = car(r.c[a].p[0] + 8, 3);
        r.run(0.5);
        ok(r.j.s.row[a].role == SEEKER && r.j.s.news == FOUND && r.j.s.who == s && r.j.s.whom == a, "within ten metres: found");
        r.c[a] = car(r.c[b].p[0], 6);
        r.run(0.5);
        ok(r.j.s.row[b].role == SEEKER && r.j.s.who == a, "the found one seeks too");
        r.run(10);
        r.c[a] = car(r.c[c].p[0], 6);
        r.run(0.5);
        ok(r.j.s.phase == OVER && r.j.s.news == WON && r.j.s.who == c, "all found: the last one wins");
        r.run(12.5);
        ok(r.j.s.phase == READY && r.j.s.row[a].role == SEEKER, "the first one found seeks next");
    }
    {
        Room r(G_HIDE, 3);
        r.run(72);
        const int s = r.who(SEEKER), a = (s + 1) % 3;
        r.on[a] = false;
        r.run(15);
        ok(r.j.s.row[a].role == SEEKER && r.many(HIDER) == 1, "who leaves the track isn't hidden");
        r.run(300);
        ok(r.j.s.news == WON && r.j.s.whom == 255, "time is up: the hidden one wins");
    }

    printf("Cat and mouse\n");
    {
        Room r(G_CAT, 3);
        r.run(9);
        ok(r.many(LEAD) == 1 && r.many(CHASE) == 1 && r.many(WATCH) == 1, "two drive, one watches");
        const int l = r.who(LEAD), c = r.who(CHASE);
        r.c[l] = car(1000, 0, 0, 30, 0, 1);
        r.c[c] = car(1000, -10, 0, 30, 0, 1);
        r.run(1.2);
        ok(r.j.s.phase == RUN, "off");
        r.run(10);
        ok(r.j.s.row[c].score > 60 && r.j.s.row[l].score == 0 && abs((int)r.j.s.row[c].gap - 100) < 8, "close behind: the chaser scores");
        // round a corner: 40 m by road, 28 straight across
        r.c[l].p[0] = 1000; r.c[c] = car(r.c[l].p[0], r.c[l].p[1] - 25, 0, 30, 0, 1);
        r.run(0.05);
        static int L, C; L = l; C = c;
        r.c[l] = car(r.c[l].p[0], r.c[l].p[1], 30, 0, 1, 0);
        r.c[c].v[1] = 0;
        r.run(1.0);
        const float line = dist2(r.c[l], r.c[c]);
        ok(r.j.s.row[l].gap / 10.0f > line + 8.0f, "the gap goes along the road, not across");
        const int was = r.j.s.row[l].score;
        r.run(3.0);
        ok(r.j.s.row[l].score > was + 10 && r.j.s.row[l].gap > 1000, "far in front: the leader scores");
        r.run(6.0);
        ok(r.j.s.news == ESCAPED && r.j.s.phase == READY && r.j.s.row[l].role == CHASE && r.j.s.row[c].role == LEAD, "away for good: the places change");
        r.c[c] = car(0, 0, 25, 0); r.c[l] = car(-12, 0, 25, 0);
        r.run(11);
        ok(r.j.s.phase == RUN, "the second run");
        r.c[l] = car(r.c[c].p[0] + 8, 2, 25, 0);
        const int before = r.j.s.row[l].score;
        r.run(1.0);
        ok(r.j.s.news == WON && r.j.s.phase == OVER && r.j.s.row[l].score >= before + 50, "past the one in front: it ends, and the points decide");
        const int w = 3 - l - c;
        r.run(13);
        ok(r.j.s.phase == READY && (r.j.s.row[w].role == LEAD || r.j.s.row[w].role == CHASE), "who watched is next");
        ok(r.j.s.row[l].score == 0 && r.j.s.row[c].score == 0, "with no points on the board");
        (void)L; (void)C;
    }
    {
        Room r(G_CAT, 2);
        r.c[1] = car(-10, 0);
        r.c[0] = car(0, 0);
        r.run(40);
        ok(r.j.s.row[0].score == 0 && r.j.s.row[1].score == 0, "standing about scores nothing");
        // three laps of a circle of 60 m, 15 m behind: laps don't mix
        for (auto& c : r.c) c.v[0] = c.v[1] = 0;
        static int L; L = r.who(LEAD);
        r.run(45, [](Room& q) {
            for (int i = 0; i < 2; i++) { const float a = (float)q.t * 0.5f - (i == L ? 0.0f : 0.25f); q.c[i] = car(60 * cosf(a), 60 * sinf(a), -30 * sinf(a), 30 * cosf(a), -sinf(a), cosf(a)); }
        });
        ok(r.j.s.row[0].gap > 130 && r.j.s.row[0].gap < 170, "round and round: still 15 metres");
    }

    printf("two clocks\n");
    {
        Clock k;
        srand(3);
        double worst = 0;
        for (int i = 0; i < 2000; i++) {
            const double sent = 50.0 + i * 0.1, way = 0.040 + (rand() % 100) / 100.0 * 0.030 + (rand() % 20 == 0 ? 0.3 : 0.0);
            const double at = k.mine(sent + way, (uint32_t)((sent + 1234.5) * 1000.0), 0.080 + (rand() % 100) / 1000.0);
            if (i > 100 && fabs(at - sent) > worst) worst = fabs(at - sent);
        }
        printf("        worst: %.1f ms\n", worst * 1000);
        ok(worst < 0.012, "40 to 70 ms on the way, some 300 late: when it was written, within 12 ms");
        const double after = k.mine(1000.0, 5000, 0.08);
        ok(fabs(after - 999.96) < 0.02, "the other copy starts again: found again");
    }

    printf("packets\n");
    {
        Room r(G_TAG, 5);
        r.run(30);
        room::Out o;
        put_state(o, r.j.s, 12345);
        State s;
        uint32_t ms = 0;
        { room::In in(o.b, o.n); in.type(); ok(get_state(in, s, &ms) && ms == 12345 && s.n == 5 && s.left == r.j.s.left && !strcmp(s.row[4].name, "Player_4") && s.row[1].score == r.j.s.row[1].score && s.row[2].role == r.j.s.row[2].role, "the state goes and comes"); }
        int bad = 0;
        for (int n = 0; n < o.n; n++) { room::In in(o.b, n); in.type(); bad += get_state(in, s, &ms); }
        for (int i = 0; i < 100000; i++) {
            room::Out x = o;
            for (int k = 0; k < 3; k++) x.b[5 + rand() % (x.n - 5)] = (uint8_t)rand();
            room::In in(x.b, x.n);
            in.type();
            if (get_state(in, s, &ms) && (s.n > kMax || s.game >= G_COUNT || (s.who != 255 && s.who >= s.n))) bad++;
        }
        ok(!bad, "cut short or broken: not taken, or harmless");
        Place p, q;
        p.ms = 7; p.drives = true; p.car = car(1, 2, 3, 4);
        room::Out w;
        put_place(w, p);
        { room::In in(w.b, w.n); in.type(); ok(get_place(in, q) && !memcmp(&p.car, &q.car, sizeof p.car) && w.n == 50, "a car's place: 50 bytes"); }
        const float nan = nanf("");
        memcpy(w.b + 18, &nan, 4);
        { room::In in(w.b, w.n); in.type(); ok(!get_place(in, q), "one without a number: not taken"); }
        State full = r.j.s;
        full.n = kMax;
        for (Row& f : full.row) snprintf(f.name, sizeof f.name, "0123456789012345");
        room::Out big;
        put_state(big, full, 0);
        ok(big.ok && big.n < room::kMaxPacket, "sixteen players fit");
    }
    printf(s_bad ? "%d WRONG\n" : "all right\n", s_bad);
    return s_bad != 0;
}
