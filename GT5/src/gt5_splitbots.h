// gt5_splitbots.h - the change to the game's own script behind "Split screen opponents" (gt5_splitbots.cpp).
//
// 2P Split Screen makes its race in one function of scripts/gt5/util/GameParameterUtilImpl.adc: two entries, one per player, and
// nobody else. The rest of the game is ready for more: every entry without a player gets a driver of the game's, as in the events
// whose opponents are fixed. Two things are changed here, in a copy of the player's own script:
//
//   createSplitBattle     after the two players: ask gt5_onemake.cpp how many opponents (see kMark), let the game choose cars that suit
//                         player 1's, as Arcade Mode does, and add an entry for each. The players start behind them.
//   setupRaceOperator     the number of pictures was the number of entries. In a split race it is two.
//
// A script is a list of names and functions made of steps; a jump names the step it goes to. The new steps stand right before the last
// two of the function, behind every jump, so no other step has to change. A script that isn't as expected is left alone.
// Nothing here knows the game's memory: test_splitbots.cpp runs it on a small script of its own.
#pragma once
#include <stdint.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

namespace splitbots {

constexpr uint32_t kMark = 1000;   // entry_num = kMark + n on the way through: n opponents
constexpr int kMost = 14;          // 16 cars, two of them the players'
constexpr uint32_t kSkill = 90;    // the opponents' strength: Arcade Mode has 80 to 100

enum : uint8_t {
    ATTR_TO = 0x03, BINARY = 0x05, CALL = 0x06, CLASS_DEF = 0x07, FUNC_DEF = 0x0A, INT = 0x0C, JUMP = 0x0D, JUMP_IF = 0x0E, JUMP_IFNOT = 0x0F,
    METHOD_DEF = 0x14, NIL = 0x16, LIST = 0x32, UNARY_SET = 0x21, VAR_TO = 0x24, ATTR = 0x25, VAR = 0x26, FUNC = 0x28, METHOD = 0x29, LEAVE = 0x31, POP = 0x36, STATE = 0x37,
    SET = 0x39, AT = 0x3E, AND = 0x3F, OR = 0x40
};

// What the script finds in entry_num after it wrote generate_type (above): `now` opponents where it had put its own number in.
inline bool answer(uint32_t entry_num, int now, uint32_t* out)
{
    if (entry_num < kMark || entry_num > kMark + (uint32_t)kMost) return false;
    *out = kMark + (uint32_t)(now < 0 ? 0 : now > kMost ? kMost : now);
    return true;
}

struct Step {
    size_t at = 0, end = 0;          // its bytes, the line number in front included
    uint32_t line = 0;
    uint8_t op = 0;
    std::vector<std::string> names;  // of a variable, an attribute, an operator
    uint32_t n = 0;                  // a variable's place, a jump's step, a number
};

struct Func {
    std::string name;
    std::vector<std::string> params;
    size_t counts = 0;               // where its four counts lie: 0, the deepest stack, locals, others; the number of steps behind them
    std::vector<Step> steps;
};

class Script {
public:
    bool read(const uint8_t* d, size_t size)
    {
        d_ = d; size_ = size; p_ = 8; bad_ = false;
        if (size < 16 || memcmp(d, "ADCH012", 8) != 0) return false;
        const uint32_t n = var();
        if (n > size) return false;
        for (uint32_t i = 0; i < n && !bad_; i++) {
            const uint32_t len = var();
            if (bad_ || len > size_ - p_) return false;
            names.emplace_back((const char*)d_ + p_, len);
            at_.emplace(names.back(), i);
            p_ += len;
        }
        code_ = p_;
        frame("", 0);
        return !bad_ && p_ == size_;
    }

    const Func* only(const char* name) const   // nullptr: none, or more than one
    {
        const Func* f = nullptr;
        for (const Func& x : funcs)
            if (x.name == name) { if (f) return nullptr; f = &x; }
        return f;
    }

    uint32_t name(const std::string& s)        // a name's number; a new one goes to the end of the list
    {
        const auto it = at_.find(s);
        if (it != at_.end()) return it->second;
        const uint32_t k = (uint32_t)names.size();
        names.push_back(s);
        at_.emplace(s, k);
        return k;
    }

    static void put_var(std::vector<uint8_t>& o, uint32_t v)
    {
        if (v < 0x80) { o.push_back((uint8_t)v); return; }
        if (v < 0x4000) { o.push_back((uint8_t)(0x80 | v >> 8)); o.push_back((uint8_t)v); return; }
        if (v < 0x200000) { o.push_back((uint8_t)(0xC0 | v >> 16)); o.push_back((uint8_t)(v >> 8)); o.push_back((uint8_t)v); return; }
        o.push_back((uint8_t)(0xE0 | v >> 24)); o.push_back((uint8_t)(v >> 16)); o.push_back((uint8_t)(v >> 8)); o.push_back((uint8_t)v);
    }
    static void put32(std::vector<uint8_t>& o, uint32_t v) { for (int i = 0; i < 4; i++) o.push_back((uint8_t)(v >> 8 * i)); }

    // Bytes [at, end) of the script become these. In any order; they may not lap over each other.
    void change(size_t at, size_t end, std::vector<uint8_t> with) { edits_[at] = {end, std::move(with)}; }

    std::vector<uint8_t> bytes() const
    {
        std::vector<uint8_t> o(d_, d_ + 8);
        put_var(o, (uint32_t)names.size());
        for (const std::string& s : names) { put_var(o, (uint32_t)s.size()); o.insert(o.end(), s.begin(), s.end()); }
        size_t p = code_;
        for (const auto& e : edits_) {
            o.insert(o.end(), d_ + p, d_ + e.first);
            o.insert(o.end(), e.second.second.begin(), e.second.second.end());
            p = e.second.first;
        }
        o.insert(o.end(), d_ + p, d_ + size_);
        return o;
    }

    uint32_t u32_at(size_t p) const { return d_[p] | (uint32_t)d_[p + 1] << 8 | (uint32_t)d_[p + 2] << 16 | (uint32_t)d_[p + 3] << 24; }

    std::vector<std::string> names;
    std::vector<Func> funcs;

private:
    uint8_t u8() { if (p_ >= size_) { bad_ = true; return 0; } return d_[p_++]; }
    uint32_t u32() { if (size_ - p_ < 4) { bad_ = true; p_ = size_; return 0; } p_ += 4; return u32_at(p_ - 4); }
    uint32_t var()
    {
        const uint32_t b = u8();
        if (b < 0x80) return b;
        if (b < 0xC0) return (b & 0x3F) << 8 | u8();
        if (b < 0xE0) { const uint32_t m = u8(); return (b & 0x1F) << 16 | m << 8 | u8(); }
        if (b < 0xF0) { const uint32_t h = u8(), m = u8(); return (b & 0x0F) << 24 | h << 16 | m << 8 | u8(); }
        return u32();
    }
    std::string sym() { const uint32_t i = var(); if (i >= names.size()) { bad_ = true; return ""; } return names[i]; }
    std::vector<std::string> syms()
    {
        std::vector<std::string> v;
        const uint32_t n = u32();
        if (n > 64) { bad_ = true; return v; }
        for (uint32_t i = 0; i < n && !bad_; i++) v.push_back(sym());
        return v;
    }

    void frame(const std::string& label, int depth)
    {
        if (depth > 32) { bad_ = true; return; }
        Func f;
        f.name = label;
        const bool lines = u8() != 0;
        u8();
        if (lines) sym();
        u8();
        for (uint32_t i = 0, n = u32(); i < n && !bad_; i++) { f.params.push_back(sym()); u32(); }
        for (uint32_t i = 0, n = u32(); i < n && !bad_; i++) { sym(); u32(); }
        f.counts = p_;
        for (int i = 0; i < 4; i++) u32();
        const uint32_t n = u32();
        if (n > size_) { bad_ = true; return; }
        for (uint32_t i = 0; i < n && !bad_; i++) {
            Step s;
            s.at = p_;
            s.line = lines ? u32() : 0;
            s.op = u8();
            switch (s.op) {
            case 0x15: case ATTR: case ATTR_TO: case 0x23: s.names = syms(); break;
            case 0x0B: s.names = syms(); sym(); sym(); break;
            case VAR: case VAR_TO: s.names = syms(); s.n = u32(); break;
            case 0x27: case 0x1C: case 0x1D: case BINARY: case 0x22: case 0x04: case 0x21: case 0x30: case 0x02: case 0x11: s.names.push_back(sym()); break;
            case 0x1E: case CALL: case INT: case JUMP: case JUMP_IF: case JUMP_IFNOT: case AND: case OR: case 0x20: case LIST: case 0x3A: case 0x09: s.n = u32(); break;
            case 0x2B: case 0x3B: case 0x3C: u32(); u32(); break;
            case STATE: case 0x41: case 0x1F: s.n = u8(); break;
            case LEAVE: u32(); s.n = u32(); break;
            case 0x2D: u32(); u8(); break;
            case FUNC_DEF: case METHOD_DEF: { const std::string l = sym(); frame(l, depth + 1); break; }
            case FUNC: case METHOD: frame("", depth + 1); break;
            case CLASS_DEF: sym(); syms(); break;
            case 0x01: case 0x08: case NIL: case 0x17: case 0x19: case 0x1A: case 0x2C: case 0x2F: case 0x33: case 0x34: case 0x35: case POP: case 0x38: case SET: case 0x3D: case AT: case 0x42: break;
            default: bad_ = true;
            }
            s.end = p_;
            f.steps.push_back(std::move(s));
        }
        if (!label.empty()) funcs.push_back(std::move(f));
    }

    const uint8_t* d_ = nullptr;
    size_t size_ = 0, p_ = 0, code_ = 0;
    bool bad_ = false;
    std::map<std::string, uint32_t> at_;
    std::map<size_t, std::pair<size_t, std::vector<uint8_t>>> edits_;
};

// New steps for one function.
class Steps {
public:
    Steps(Script& s, const Func& f) : s_(s), line_(f.steps.back().line)
    {
        for (const Step& x : f.steps) {
            if (x.line > line_) line_ = x.line;
            if ((x.op == VAR || x.op == VAR_TO) && x.names.size() > 1) others_.emplace(x.names.back(), x.n);
        }
        next_ = s.u32_at(f.counts + 12);
        for (const auto& o : others_) if (o.second >= next_) next_ = o.second + 1;
    }

    void local(uint32_t slot, const char* n) { op(VAR); list({n}); u(slot); }
    void to(uint32_t slot, const char* n) { op(VAR_TO); list({n}); u(slot); op(SET); }          // what is on the stack goes there
    void other(std::vector<std::string> path)                                                    // something named outside the function
    {
        std::string full;
        for (const std::string& p : path) full += (full.empty() ? "" : "::") + p;
        const auto it = others_.find(full);
        const uint32_t slot = it != others_.end() ? it->second : (others_[full] = next_++);
        path.push_back(full);
        op(VAR); list(path); u(slot);
    }
    void attr(const char* n) { op(ATTR); list({n}); }
    void attr_to(const char* n) { op(ATTR_TO); list({n}); op(SET); }
    void number(uint32_t v) { op(INT); u(v); }
    void call(uint32_t n) { op(CALL); u(n); }
    void does(const char* what) { op(BINARY); Script::put_var(b_, s_.name(what)); }
    void plain(uint8_t o) { op(o); }
    void empty_list() { op(LIST); u(0); }
    void one_more(uint32_t slot, const char* n) { op(VAR_TO); list({n}); u(slot); op(UNARY_SET); Script::put_var(b_, s_.name("__post_incr__")); op(POP); }
    void leave(uint32_t locals) { op(LEAVE); u(0); u(locals); }
    size_t jump(uint8_t how) { op(how); holes_.push_back(b_.size()); u(0); return holes_.size() - 1; }
    void lands(size_t j, uint32_t first) { goes(j, first + count_); }                            // the jump goes to the step after this one
    void goes(size_t j, uint32_t step) { for (int i = 0; i < 4; i++) b_[holes_[j] + i] = (uint8_t)(step >> 8 * i); }

    uint32_t count() const { return count_; }
    uint32_t outside() const { return next_; }
    const std::vector<uint8_t>& bytes() const { return b_; }

private:
    void op(uint8_t o) { Script::put32(b_, line_); b_.push_back(o); count_++; }
    void u(uint32_t v) { Script::put32(b_, v); }
    void list(const std::vector<std::string>& v) { u((uint32_t)v.size()); for (const std::string& s : v) Script::put_var(b_, s_.name(s)); }

    Script& s_;
    std::vector<uint8_t> b_;
    std::vector<size_t> holes_;
    std::map<std::string, uint32_t> others_;
    uint32_t line_ = 0, count_ = 0, next_ = 0;
};

inline bool is(const Step& s, uint8_t op, const char* last = nullptr) { return s.op == op && (!last || (!s.names.empty() && s.names.back() == last)); }

// The race: two players, then the opponents. nullptr when done, else why not.
inline const char* add_opponents(Script& s, int bots)
{
    const Func* const f = s.only("createSplitBattle");
    if (!f) return "the function that makes a split race isn't there";
    if (f->params != std::vector<std::string>{"course", "cp_list", "dp_list"}) return "it takes other things";
    const Func* const pick = s.only("generateEntry_SPEC_DB");
    if (!pick || pick->params != std::vector<std::string>{"event", "player_cp_list", "entry_generate", "entry_num", "player_num"}) return "the function that chooses cars is another";
    const size_t n = f->steps.size();
    if (n < 8 || !is(f->steps[n - 1], STATE) || f->steps[n - 1].n != 1 || !is(f->steps[n - 2], VAR, "gp") || !is(f->steps[n - 3], LEAVE)) return "it ends in another way";
    std::map<std::string, uint32_t> at;          // its own variables
    uint32_t top = 3;
    bool cars = false, limits = false;
    for (const Step& x : f->steps) {
        if (x.op == VAR_TO && x.names.size() == 1) {
            const auto r = at.emplace(x.names[0], x.n);
            if (!r.second && r.first->second != x.n) return "one of its variables has two places";
        }
        if ((x.op == VAR || x.op == VAR_TO) && x.names.size() == 1 && x.n > top) top = x.n;
        if ((x.op == JUMP || x.op == JUMP_IF || x.op == JUMP_IFNOT || x.op == AND || x.op == OR) && x.n > n - 2) return "a jump goes to its end";
        cars |= is(x, ATTR_TO, "car_parameter");
        limits |= is(x, ATTR_TO, "racers_max");
    }
    for (const char* v : {"num", "gp", "event", "rp", "entry_set"}) if (!at.count(v)) return "one of its variables is missing";
    if (!cars || !limits || at["gp"] != f->steps[n - 2].n) return "it does something else";
    if (s.u32_at(f->counts) != 0 || s.u32_at(f->counts + 16) != n) return "its counts are others";

    const uint32_t course = 1, cp_list = 2, num = at["num"], event = at["event"], rp = at["rp"], set = at["entry_set"], keep = f->steps[n - 3].n;
    const uint32_t gen = top + 1, was = top + 2, more = top + 3, most = top + 4, list = top + 5, grid = top + 6, i = top + 7, entry = top + 8;
    const uint32_t first = (uint32_t)n - 2;      // the first new step
    Steps o(s, *f);
    std::vector<size_t> out;                     // jumps to the end of the new steps

    // Only with two players (the car selection makes an empty race with it).
    o.local(num, "num"); o.number(2); o.does("__eq__"); out.push_back(o.jump(JUMP_IFNOT));
    o.local(set, "entry_set"); o.attr("entry_generate"); o.to(gen, "entry_generate");

    // How many: the number as it was at the start goes in, the one of now comes out (gt5_onemake.cpp). Without that, the first one stays.
    o.local(gen, "entry_generate"); o.attr("entry_num"); o.to(was, "was");
    o.number(kMark + (uint32_t)bots); o.local(gen, "entry_generate"); o.attr_to("entry_num");
    o.other({"gtengine", "GenerateType", "NONE"}); o.local(gen, "entry_generate"); o.attr_to("generate_type");
    o.local(gen, "entry_generate"); o.attr("entry_num"); o.number(kMark); o.does("__sub__"); o.to(more, "more");
    o.local(was, "was"); o.local(gen, "entry_generate"); o.attr_to("entry_num");

    // No more than the track holds.
    o.other({"gtengine", "MSpecDB", "getCourseMaxEntry"}); o.local(course, "course"); o.call(1); o.local(num, "num"); o.does("__sub__"); o.to(most, "most");
    o.local(more, "more"); o.local(most, "most"); o.does("__gt__");
    { const size_t j = o.jump(JUMP_IFNOT); o.local(most, "most"); o.to(more, "more"); o.lands(j, first); }
    o.local(more, "more"); o.number(0); o.does("__gt__"); out.push_back(o.jump(JUMP_IFNOT));

    // Their cars.
    o.number(kSkill); o.local(gen, "entry_generate"); o.attr_to("ai_skill");
    o.other({"generateEntry_SPEC_DB"}); o.local(event, "event"); o.local(cp_list, "cp_list"); o.local(gen, "entry_generate");
    o.local(num, "num"); o.local(more, "more"); o.does("__add__"); o.local(num, "num"); o.call(5); o.to(list, "car_list");
    o.local(list, "car_list"); o.plain(NIL); o.does("__ne__"); out.push_back(o.jump(JUMP_IFNOT));
    o.local(list, "car_list"); o.attr("size"); o.to(more, "more");

    // Their places in the race, and the order at the start: they, then the players.
    o.local(set, "entry_set"); o.attr("entries"); o.attr("resize"); o.local(num, "num"); o.local(more, "more"); o.does("__add__"); o.call(1); o.plain(POP);
    o.empty_list(); o.to(grid, "grid");
    o.number(0); o.to(i, "i");
    const uint32_t again = first + o.count();
    o.local(i, "i"); o.local(more, "more"); o.does("__lt__");
    const size_t done = o.jump(JUMP_IFNOT);
    o.local(set, "entry_set"); o.attr("entries"); o.local(i, "i"); o.local(num, "num"); o.does("__add__"); o.plain(AT); o.to(entry, "entry");
    o.local(list, "car_list"); o.local(i, "i"); o.plain(AT); o.attr("isInstanceOf"); o.other({"gtengine", "MCarParameter"}); o.call(1);
    const size_t thin = o.jump(JUMP_IFNOT);
    o.local(list, "car_list"); o.local(i, "i"); o.plain(AT); o.local(entry, "entry"); o.attr_to("car_parameter");
    const size_t next = o.jump(JUMP);
    o.lands(thin, first);
    o.local(list, "car_list"); o.local(i, "i"); o.plain(AT); o.local(entry, "entry"); o.attr_to("car");
    o.lands(next, first);
    o.local(grid, "grid"); o.attr("push"); o.local(i, "i"); o.local(num, "num"); o.does("__add__"); o.call(1); o.plain(POP);
    o.one_more(i, "i");
    o.goes(o.jump(JUMP), again);
    o.lands(done, first);
    for (uint32_t k = 0; k < 2; k++) { o.local(grid, "grid"); o.attr("push"); o.number(k); o.call(1); o.plain(POP); }
    o.local(grid, "grid"); o.local(rp, "rp"); o.attr_to("grid_list");
    o.local(num, "num"); o.local(more, "more"); o.does("__add__"); o.local(rp, "rp"); o.attr_to("entry_max");
    o.local(num, "num"); o.local(more, "more"); o.does("__add__"); o.local(rp, "rp"); o.attr_to("racers_max");
    for (const size_t j : out) o.lands(j, first);
    o.leave(keep);

    s.change(f->steps[n - 2].at, f->steps[n - 2].at, o.bytes());
    std::vector<uint8_t> c;
    const uint32_t depth = s.u32_at(f->counts + 4), locals = s.u32_at(f->counts + 8);
    Script::put32(c, 0);
    Script::put32(c, depth > 8 ? depth : 8);
    Script::put32(c, locals > entry + 1 ? locals : entry + 1);
    Script::put32(c, o.outside());
    Script::put32(c, (uint32_t)n + o.count());
    s.change(f->counts, f->counts + 20, c);
    return nullptr;
}

// Two pictures in a split race, however many cars there are.
inline const char* two_pictures(Script& s)
{
    const Func* const f = s.only("setupRaceOperator");
    if (!f) return "the function that sets up the pictures isn't there";
    const std::vector<Step>& v = f->steps;
    auto step = [&](const Step& x, uint8_t op) { std::vector<uint8_t> b; Script::put32(b, x.line); b.push_back(op); return b; };
    int done = 0;
    size_t where = 0;
    // 2.11: "in an online room, and with its split screen on: two" becomes "not in an online room, or with its split screen on: two".
    for (size_t k = 3; k + 7 < v.size(); k++)
        if (is(v[k - 2], ATTR, "game_mode") && is(v[k - 1], VAR, "gtengine::GameMode::ONLINE_ROOM") && is(v[k], BINARY, "__eq__") && v[k + 1].op == AND && v[k + 1].n == k + 6 &&
            is(v[k + 5], ATTR, "lounge_split_screen") && v[k + 6].op == JUMP_IFNOT && v[k + 7].op == INT && v[k + 7].n == 2) { done++; where = k; }
    if (done > 1) return "the pictures are counted twice";
    if (done == 1) {
        std::vector<uint8_t> b = step(v[where], BINARY);
        Script::put_var(b, s.name("__ne__"));
        s.change(v[where].at, v[where].end, b);
        b = step(v[where + 1], OR);
        Script::put32(b, v[where + 1].n);
        s.change(v[where + 1].at, v[where + 1].end, b);
        return nullptr;
    }
    // 1.00: the number of entries goes straight to the two places that hold it, in split races only.
    std::vector<size_t> hit;
    for (size_t k = 2; k + 2 < v.size(); k++)
        if (is(v[k - 2], VAR, "entry_set") && is(v[k - 1], ATTR, "entries") && is(v[k], ATTR, "size") && v[k + 1].op == VAR && is(v[k + 2], ATTR_TO, "window_max")) hit.push_back(k - 2);
    if (hit.size() != 2) return "the pictures are counted in another way";
    for (const size_t k : hit) {
        std::vector<uint8_t> b = step(v[k], INT);
        Script::put32(b, 2);
        s.change(v[k].at, v[k].end, b);
        s.change(v[k + 1].at, v[k + 1].end, step(v[k + 1], NIL));   // the same number of steps: the jumps stay right
        s.change(v[k + 2].at, v[k + 2].end, step(v[k + 2], POP));
    }
    return nullptr;
}

// The whole change. nullptr when done, else why the script stays as it is.
inline const char* change(const uint8_t* d, size_t size, int bots, std::vector<uint8_t>* out)
{
    Script s;
    if (!s.read(d, size)) return "it isn't a script this knows";
    if (const char* const why = add_opponents(s, bots < 0 ? 0 : bots > kMost ? kMost : bots)) return why;
    if (const char* const why = two_pictures(s)) return why;
    *out = s.bytes();
    return nullptr;
}

}  // namespace splitbots
