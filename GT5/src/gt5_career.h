// gt5_career.h -- the career races (gt5_career.cpp): which race is next, what a race's mark says, when a race began and how it
// ended. No game and no files in here, so the test runs it as it is; scripts\career_race.py reads the same log by the same rules.
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

namespace career {

enum Kind { NONE = 0, RIVALS, RUN, TRAFFIC, KINDS };
inline const char* name_of(int kind)
{
    static const char* const n[KINDS] = {"", "rivals", "run", "traffic"};
    return kind > 0 && kind < KINDS ? n[kind] : "";
}
inline int kind_of(const std::string& s)
{
    for (int k = 1; k < KINDS; k++) if (s == name_of(k)) return k;
    return NONE;
}

// A race made here carries its mark in the times of its weather: how long the four points of it take (weather_total_sec) and when the
// two in the middle are due (weather_rate_sec1, _sec2). All four say "dry", so the times change nothing. (The number for random weather
// would be simpler, but the scripts of 2.11 draw a new one before a race.)
// The game keeps a time as eight bits and four for how often they are doubled, so only numbers made that way stay as they are:
//   sec1   128 + step
//   sec2  (128 + the lower seven bits of the ladder's number) * 4
//   total (128 + 32 * kind + its upper five) * 8
struct Mark { int kind = NONE, gen = 0, step = 0; };
struct Times { int total = 0, sec1 = 0, sec2 = 0; };
inline Times pack(const Mark& m) { return {(128 + 32 * m.kind + (m.gen >> 7 & 31)) * 8, 128 + (m.step & 127), (128 + (m.gen & 127)) * 4}; }
inline uint32_t key(const Mark& m) { return (uint32_t)m.kind << 20 | (uint32_t)(m.gen & 0xFFF) << 8 | (uint32_t)m.step; }

// The eight bytes the game makes of a race's weather (+0xA8 of its parameters): how many points, the three times, then six bits a point.
const uint32_t kTimesMask[2] = {0xFFFFFFFFu, 0xFF000000u};
inline bool unpack(uint32_t a, uint32_t b, Mark* m)
{
    const int total = (int)(a >> 16 & 0xFF), sec1 = (int)(a >> 4 & 0xFF), sec2 = (int)(b >> 24);
    m->kind = (total - 128) / 32; m->gen = (total & 31) << 7 | (sec2 & 127); m->step = sec1 - 128;
    return a >> 24 == 0x43 && (a >> 12 & 15) == 0 && (a & 15) == 2 && total >= 160 && sec1 > 128 && sec2 >= 128 && m->kind < KINDS;
}

// career\<kind>\say.txt (career_race.py: write_say): "race <tab> start|won|lost <tab> name <tab> line", in the player's language. What is
// said then, a name in a line of its own over it; "": nothing.
inline std::string say(const std::string& text, int step, const char* when)
{
    const std::string head = std::to_string(step) + "\t" + when + "\t";
    for (size_t i = 0; i < text.size();) {
        size_t e = text.find('\n', i);
        if (e == std::string::npos) e = text.size();
        if (text.compare(i, head.size(), head) == 0) {
            std::string line = text.substr(i + head.size(), e - i - head.size());
            while (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t t = line.find('\t');
            if (t == std::string::npos) return "";
            const std::string name = line.substr(0, t), what = line.substr(t + 1);
            return what.empty() ? "" : name.empty() ? what : name + "\n" + what;
        }
        i = e + 1;
    }
    return "";
}

// career\events.txt: a line for each kind that is on: its name, the number of this ladder or run, how many races it has.
struct Series { int kind = NONE, gen = 0, steps = 0; };

inline std::vector<std::string> split(const std::string& s, const char* at)
{
    std::vector<std::string> out;
    size_t i = 0;
    while (i <= s.size()) {
        const size_t e = s.find_first_of(at, i);
        const std::string p = s.substr(i, e == std::string::npos ? e : e - i);
        if (!p.empty()) out.push_back(p);
        if (e == std::string::npos) break;
        i = e + 1;
    }
    return out;
}

inline std::vector<Series> series(const std::string& text)
{
    std::vector<Series> out;
    for (const std::string& l : split(text, "\r\n")) {
        const auto p = split(l, " \t");
        if (p.size() < 3 || p[0][0] == '#') continue;
        Series s;
        s.kind = kind_of(p[0]); s.gen = atoi(p[1].c_str()); s.steps = atoi(p[2].c_str());
        if (s.kind && s.gen > 0 && s.gen < 0x1000 && s.steps > 0 && s.steps < 100) out.push_back(s);
    }
    return out;
}

// career\results.txt, a line a race begun and a race finished:
//   <UTC time> <kind> <gen> <step> start s=<session>
//   <UTC time> <kind> <gen> <step> end s=<session> pos=<place> cars=<cars> ms=<race time> [ai=1]
// with tabs between. The session is when the game was started.
struct Entry { Mark m; bool end = false, ai = false; int pos = 0; long long session = 0; };
inline bool entry(const std::string& line, Entry* e)
{
    const auto p = split(line, "\t");
    if (p.size() < 5) return false;
    *e = Entry();
    e->m.kind = kind_of(p[1]); e->m.gen = atoi(p[2].c_str()); e->m.step = atoi(p[3].c_str());
    e->end = p[4] == "end";
    if (!e->m.kind || (!e->end && p[4] != "start")) return false;
    for (size_t i = 5; i < p.size(); i++) {
        if (!p[i].compare(0, 2, "s=")) e->session = atoll(p[i].c_str() + 2);
        else if (!p[i].compare(0, 4, "pos=")) e->pos = atoi(p[i].c_str() + 4);
        else if (p[i] == "ai=1") e->ai = true;
    }
    return true;
}

// The race that is next, 0 = none is left.
//   rivals   the first one not beaten yet
//   run      one after the other: a win goes on, anything else starts at the first again. A race left half-way or started again is
//            lost; one the game was closed in the middle of (session: this one) can be driven again
//   traffic  always the same one
inline int next(const Series& s, const std::string& results, long long session)
{
    if (s.kind == TRAFFIC) return 1;
    std::vector<char> won((size_t)s.steps + 1, 0);
    int step = 1;
    bool open = false;
    long long open_in = 0;
    for (const std::string& l : split(results, "\r\n")) {
        Entry e;
        if (!entry(l, &e) || e.m.kind != s.kind || e.m.gen != s.gen || e.m.step < 1 || e.m.step > s.steps) continue;
        const bool win = e.end && e.pos == 1 && !e.ai;
        if (s.kind == RIVALS) { if (win) won[(size_t)e.m.step] = 1; continue; }
        if (open && open_in == e.session && (!e.end || e.m.step != step)) { step = 1; open = false; }     // that one was left
        if (e.m.step != step) continue;
        if (!e.end) {
            open = true; open_in = e.session;
        } else {
            open = false;
            step = win ? (step == s.steps ? 1 : step + 1) : 1;
        }
    }
    if (s.kind == RIVALS) {
        for (int i = 1; i <= s.steps; i++) if (!won[(size_t)i]) return i;
        return 0;
    }
    return open && open_in == session ? 1 : step;
}

// A drive followed from one look at it to the next.
// hands: the player has the car (or the autopilot they switched on). Behind the page before a race the game's own driver has it, and the
// race's clock runs there too.
struct Look { int lap = 0, pos = 0; uint32_t lap_ms = 0; bool finished = false, ai = false, hands = true; };
struct Drive {
    uint32_t mark = 0, ms = 0;
    int lap = 0, seen = 0, pos = 0;
    bool begun = false, over = false, ai = false;
    enum Said { NOTHING, BEGAN, ENDED };
    Said look(uint32_t m, const Look& l)
    {
        // The clock starts again at every line, just before the lap counts or just after (1.00). So a clock that went back is a race started
        // again only in the first lap, and only once it has run for a while.
        const bool back = l.lap == lap && l.lap < 2 && l.lap_ms + 1000 < ms && !l.finished;
        if (m == mark && back && l.lap_ms < 500) return NOTHING;
        if (m != mark || l.lap < lap || back || (over && !l.finished && l.hands)) { *this = Drive(); mark = m; }     // another race, or this one again
        lap = l.lap; ms = l.lap_ms;
        if (over) return NOTHING;
        if (!begun) {
            if (l.finished) { over = true; return NOTHING; }          // the end of a race that wasn't seen being driven
            if (!l.hands || (l.lap < 2 && l.lap_ms < 3000)) return NOTHING;
            begun = true; ai = l.ai;
            return BEGAN;
        }
        ai = ai || (l.ai && !l.finished);
        if (!l.finished || l.pos < 1) { seen = 0; return NOTHING; }
        if (l.pos != pos) seen = 0;
        pos = l.pos;
        if (++seen < 3) return NOTHING;                               // the order stands still
        over = true;
        return ENDED;
    }
};

// The game's own list of races with ours behind its own; "" = it isn't one.
inline std::string with(const char* own, size_t n, const std::string& more)
{
    static const char tail[] = "</events>";
    std::string s(own, n);
    const size_t at = s.rfind(tail);
    if (at == std::string::npos || more.empty()) return "";
    return s.insert(at, more);
}

}  // namespace career
