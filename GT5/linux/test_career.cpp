// test_career.cpp - the career races (src/gt5_career.h): the mark a race carries, what is written down of a drive, which race is next.
//   clang++ -std=c++17 -O2 -I../src test_career.cpp -o test_career
#include <stdio.h>

#include "gt5_career.h"

namespace {

int s_bad, s_all;
void check(const char* what, bool ok) { s_all++; if (!ok) { s_bad++; printf("FAIL %s\n", what); } }

// A time as the game keeps it: eight bits, and how often they are doubled.
uint32_t kept(int v) { uint32_t e = 0; while (v >> e > 255) e++; return e << 8 | (uint32_t)(v >> e); }
void words(int total, int sec1, int sec2, uint32_t* a, uint32_t* b)
{
    const uint32_t s2 = kept(sec2);
    *a = 4u << 28 | kept(total) << 16 | kept(sec1) << 4 | s2 >> 8;
    *b = (s2 & 0xFF) << 24;
}

struct Drive {
    career::Drive d;
    int began = 0, ended = 0;
    void look(uint32_t key, int lap, uint32_t ms, bool hands, bool finished = false, int pos = 2)
    {
        career::Look l;
        l.lap = lap; l.lap_ms = ms; l.hands = hands; l.finished = finished; l.pos = pos;
        const career::Drive::Said s = d.look(key, l);
        began += s == career::Drive::BEGAN; ended += s == career::Drive::ENDED;
    }
    void lap(uint32_t key, int n, uint32_t from, uint32_t to, bool hands) { for (uint32_t t = from; t < to; t += 16) look(key, n, t, hands); }
};

}  // namespace

int main()
{
    const std::string said = "1\tstart\tNora Vance\tI know this road.\n1\twon\tNora Vance\tTake it.\r\n12\tstart\t\tRace 12 of 12\n2\tlost\tMilo\t\n3\tstart\tbroken";
    check("a rival's line", career::say(said, 1, "start") == "Nora Vance\nI know this road." && career::say(said, 1, "won") == "Nora Vance\nTake it.");
    check("a line without a name", career::say(said, 12, "start") == "Race 12 of 12");
    check("nothing to say", career::say(said, 1, "lost").empty() && career::say(said, 2, "lost").empty() && career::say(said, 2, "start").empty() &&
                                career::say(said, 3, "start").empty() && career::say("", 1, "start").empty());
    uint32_t a, b;
    career::Mark m;
    words(180, 60, 120, &a, &b);
    check("GT5's own times are kept as they are", a == 0x40B403C0u && b == 0x78000000u);
    check("... and are no mark", !career::unpack(a, b, &m));
    const career::Times t = career::pack({career::RIVALS, 5, 1});
    check("the same three as in scripts/tests/test_career_race.py", t.total == 1280 && t.sec1 == 129 && t.sec2 == 532);
    bool all = true;
    for (int kind = 1; kind < career::KINDS; kind++) for (int gen = 1; gen < 4096; gen += 13) for (int step = 1; step < 100; step++) {
        const career::Mark o = {kind, gen, step};
        const career::Times x = career::pack(o);
        words(x.total, x.sec1, x.sec2, &a, &b);
        all = all && x.sec1 < x.sec2 && x.sec2 < x.total && career::unpack(a, b | 0x00861861u, &m) && career::key(m) == career::key(o);
    }
    check("every mark comes back, with rain made too", all);
    bool none = true;
    for (int s = 60; s <= 4000; s += 60) { words(s * 3, s, s * 2, &a, &b); none = none && !career::unpack(a, b, &m); }
    check("times three alike apart are no mark", none);

    const uint32_t k = career::key({career::RUN, 2, 3});
    {
        Drive d;                                       // two laps, from the page before the race to the end
        d.lap(k, 1, 0, 20000, false);
        check("behind the page before a race nothing begins", !d.began);
        d.look(k, 0, 0, false);
        d.lap(k, 1, 0, 90000, true);
        check("the race begins once", d.began == 1);
        for (int i = 0; i < 3; i++) d.look(k, 1, (uint32_t)i * 16, true);      // the clock starts again, the lap doesn't count yet
        d.lap(k, 2, 48, 90000, true);
        check("a new lap is no new race", d.began == 1);
        for (int i = 0; i < 3; i++) d.look(k, 3, 90000, true);                 // the other way round, as on 1.00
        d.lap(k, 3, 0, 90000, true);
        check("... nor when the lap counts first", d.began == 1);
        d.look(k, 3, 0, true);
        for (int i = 0; i < 200; i++) d.look(k, 4, (uint32_t)i * 16, i < 3, true);
        check("it ends once", d.ended == 1 && d.d.pos == 2);
        d.look(k, 0, 0, false);
        d.lap(k, 1, 0, 9000, true);
        check("the same race again", d.began == 2 && d.ended == 1);
        d.lap(k, 1, 0, 9000, true);
        check("started again in its first lap", d.began == 3);
        d.lap(career::key({career::RUN, 2, 4}), 1, 9000, 13000, true);
        check("another race", d.began == 4);
    }
    {
        Drive d;                                       // the last race's end is still there when the next one starts
        d.look(k, 0, 0, false, true);
        d.lap(k, 1, 0, 9000, true);
        check("begins after an end that wasn't its own", d.began == 1);
    }
    {
        const career::Series run = {career::RUN, 2, 10}, ladder = {career::RIVALS, 5, 12};
        const auto line = [](const char* kind, int gen, int step, const char* what) { return std::string("2026-12-30T02:23:16Z\t") + kind + "\t" + std::to_string(gen) + "\t" + std::to_string(step) + "\t" + what + "\r\n"; };
        std::string r = line("run", 2, 1, "start\ts=7") + line("run", 2, 1, "end\ts=7\tpos=1\tcars=12\tms=1");
        check("a run goes on after a win", career::next(run, r, 7) == 2);
        r += line("run", 2, 2, "start\ts=7");
        check("a race that was left ends it", career::next(run, r, 7) == 1);
        check("... unless the game was closed in it", career::next(run, r, 8) == 2);
        check("a rival waits until beaten", career::next(ladder, line("rivals", 5, 1, "end\ts=7\tpos=2\tcars=2\tms=1"), 7) == 1);
        check("... then the next one", career::next(ladder, line("rivals", 5, 1, "end\ts=7\tpos=1\tcars=2\tms=1"), 7) == 2);
    }
    printf("%d of %d ok\n", s_all - s_bad, s_all);
    return s_bad ? 1 : 0;
}
