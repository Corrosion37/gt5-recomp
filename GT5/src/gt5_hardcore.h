// gt5_hardcore.h -- the changes of the hardcore career (gt5_hardcore.cpp), made in the bytes of a file as it was loaded and
// always at the same length. No game and nothing of a game in here, so the test runs it as it is.
//
// An event's file: each <constraint> says what the driver may use, -1 = the player's own choice. Set here: no TCS, no ASM, no
// active steering, no driving line, no skid recovery (simulation 1). ABS and the tyre rules stay.
//
// The game's compiled scripts (ADCH): a table of names, then instructions: the line in the source (4 bytes), what to do (1 byte),
// what with. A name is its number in the table: the first byte's leading ones are the bytes that follow, the rest is the number,
// so a small number may take more bytes than it needs (the game's own reader, 1.00 0x00B98910, the same code on every release).
//   race_event.adc, onLoad: enable_restart = !gp.championship, becomes !!is_buffer_replay_mode: false in every race. The pause
//   menu then has no Restart, as in a championship.
//   gtmode.adc, sell: "dont_sell || price <= 0" gets 0x7FFFFFFF for the 0: the garage treats every car as one without a price:
//   "This car cannot be sold. Remove it from your garage?".
#pragma once

#include <stdint.h>
#include <string.h>

#include <initializer_list>
#include <string>
#include <vector>

namespace hardcore {

// The numbers changed.
inline int event(char* p, size_t n)
{
    static const struct { const char* tag; char v; } kRules[] = {{"active_steering", '0'}, {"asm", '0'}, {"driving_line", '0'}, {"simulation", '1'}, {"tcs", '0'}};
    const std::string s(p, n);
    int done = 0;
    for (size_t a = s.find("<constraint>"); a != std::string::npos; a = s.find("<constraint>", a + 1)) {
        const size_t e = s.find("</constraint>", a);
        if (e == std::string::npos) break;
        for (const auto& r : kRules) {
            const std::string open = std::string("<") + r.tag + " value=\"";
            const size_t t = s.find(open, a);
            if (t == std::string::npos || t > e) continue;
            const size_t v = t + open.size(), q = s.find('"', v);
            if (q == std::string::npos || q == v || q - v > 4 || (q == v + 1 && s[v] == r.v)) continue;
            p[v] = r.v;
            p[v + 1] = '"';                                     // the places it no longer needs go behind the quote
            memset(p + v + 2, ' ', q - v - 1);
            done++;
        }
    }
    return done;
}

enum Op : uint8_t { BINOP = 0x05, INT = 0x0C, JFALSE = 0x0F, STR = 0x1D, UNOP = 0x22, ATTRREF = 0x03, ATTR = 0x25, VAR = 0x26, ORELSE = 0x40 };

class Script {
public:
    Script(uint8_t* p, size_t n) : p_(p), n_(n)
    {
        size_t o = 8;
        uint32_t count = 0;
        if (n < 16 || memcmp(p, "ADCH", 4) || !number(&o, &count) || count > 0x10000) return;
        for (uint32_t i = 0; i < count; i++) {
            uint32_t len = 0;
            if (!number(&o, &len) || o + len > n) { names_.clear(); return; }
            names_.emplace_back((const char*)p + o, len);
            o += len;
        }
        at_ = o;
    }
    bool ok() const { return !names_.empty(); }
    size_t code() const { return at_; }
    size_t size() const { return n_; }
    int name(const char* s) const
    {
        for (size_t i = 0; i < names_.size(); i++) if (same(names_[i], s)) return (int)i;
        return -1;
    }
    bool op(size_t o, uint8_t op) const { return o + 5 < n_ && p_[o + 4] == op; }
    // The instruction at o, with this name: where the next one starts, 0 = it is another one.
    size_t is(size_t o, uint8_t what, int name) const
    {
        if (name < 0 || !op(o, what)) return 0;
        size_t e = o + 5;
        if (path(what)) {
            if (e + 4 >= n_ || word(e) != 1) return 0;          // one name, not a path of several
            e += 4;
        }
        uint32_t v = 0;
        return number(&e, &v) && v == (uint32_t)name ? e : 0;
    }
    uint32_t word(size_t o) const { return (uint32_t)p_[o] | (uint32_t)p_[o + 1] << 8 | (uint32_t)p_[o + 2] << 16 | (uint32_t)p_[o + 3] << 24; }
    void word(size_t o, uint32_t v) { for (int i = 0; i < 4; i++) p_[o + i] = (uint8_t)(v >> 8 * i); }
    // Writes an instruction with the source line of the one that was there and its name's number in `room` bytes.
    size_t put(size_t o, uint32_t line, uint8_t what, int name, size_t room)
    {
        word(o, line);
        p_[o + 4] = what;
        o += 5;
        if (path(what)) { word(o, 1); o += 4; }
        for (size_t i = 0; i < room; i++) p_[o + i] = (uint8_t)(name >> 8 * (room - 1 - i));
        p_[o] |= (uint8_t)(0xFF00 >> (room - 1));
        return o + room;
    }
    static size_t least(int name) { return name < 0x80 ? 1 : name < 0x4000 ? 2 : 3; }

private:
    static bool same(const std::string& a, const char* b)       // letters of either size
    {
        size_t i = 0;
        for (; i < a.size() && b[i]; i++) if ((a[i] >= 'A' && a[i] <= 'Z' ? a[i] + 32 : a[i]) != b[i]) return false;
        return i == a.size() && !b[i];
    }
    static bool path(uint8_t what) { return what == ATTR || what == ATTRREF; }
    bool number(size_t* o, uint32_t* v) const
    {
        if (*o >= n_) return false;
        const uint8_t b = p_[(*o)++];
        int more = 0;
        while (more < 4 && b & 0x80 >> more) more++;
        if (more > 3 || *o + more > n_) return false;
        *v = b & 0x7Fu >> more;
        for (; more; more--) *v = *v << 8 | p_[(*o)++];
        return true;
    }
    uint8_t* p_;
    size_t n_, at_ = 0;
    std::vector<std::string> names_;
};

// race_event.adc. How many places were changed (1, or 0: not the code this knows).
inline int no_restart(uint8_t* p, size_t n)
{
    Script s(p, n);
    const int gp = s.name("gp"), series = s.name("championship"), no = s.name("__not__"), can = s.name("enable_restart"), never = s.name("is_buffer_replay_mode");
    if (!s.ok() || never < 0) return 0;
    int done = 0;
    for (size_t o = s.code(); o + 40 < n; o++) {
        size_t a = s.is(o, ATTR, gp), b = a ? s.is(a, ATTR, series) : 0, e = b ? s.is(b, UNOP, no) : 0;
        if (!e || !s.op(e, VAR)) continue;
        bool there = false;                                     // ... = gSequenceCondition.enable_restart, right behind
        for (size_t k = e + 9; k < e + 24 && !there; k++) there = s.is(k, ATTRREF, can) != 0;
        size_t room[3] = {Script::least(never), Script::least(no), Script::least(no)}, spare = e - o - 19 - room[0] - room[1] - room[2];
        if (!there || e - o < 19 + room[0] + room[1] + room[2]) continue;
        for (size_t& r : room) while (spare && r < 3) { r++; spare--; }
        if (spare) continue;
        const uint32_t line = s.word(o);
        size_t w = s.put(o, line, ATTR, never, room[0]);
        w = s.put(w, line, UNOP, no, room[1]);
        s.put(w, line, UNOP, no, room[2]);
        done++;
    }
    return done;
}

// gtmode.adc. How many places were changed (the garage's list and the car's own page: 2).
inline int no_sale(uint8_t* p, size_t n)
{
    Script s(p, n);
    const int below = s.name("__le__"), ask = s.name("query_car_leave");   // small letters: settings_check.py takes capitals for a setting
    if (!s.ok() || below < 0 || ask < 0) return 0;
    int done = 0;
    for (size_t o = s.code(); o + 120 < n; o++) {
        if (!s.op(o, INT) || s.word(o + 5) != 0) continue;
        const size_t b = s.is(o + 9, BINOP, below);
        if (!b || !s.op(b, JFALSE)) continue;
        bool there = false;
        for (size_t k = b + 9; k < b + 70 && !there; k++) there = s.is(k, STR, ask) != 0;
        if (!there) continue;
        s.word(o + 5, 0x7FFFFFFF);
        done++;
    }
    return done;
}

// A file of the game as it was loaded: what was changed in it, -1 = a file this has nothing to do with.
inline int file(const std::string& key, uint8_t* p, size_t n)
{
    if (key == "projects/gt5/race_event/race_event.adc") return no_restart(p, n);
    if (key == "projects/gt5/gtmode/gtmode.adc") return no_sale(p, n);
    if (key.compare(0, 25, "textdata/gt5/aspec_race/r") == 0) return event((char*)p, n);
    return -1;
}

}  // namespace hardcore
