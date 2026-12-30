// test_splitbots.cpp - the change to the split-screen race's script (src/gt5_splitbots.h) on a small script of its own, run by a small
// machine for such scripts: who is in the race before and after, how many pictures, tracks with less room, broken scripts.
// Build: clang++ -std=c++20 -I../src test_splitbots.cpp   Exit 0 = all right.
//   test_splitbots <GameParameterUtilImpl.adc> [<where the changed one goes>]    the same on a script of your own game
#include <stdio.h>
#include <stdlib.h>

#include <functional>
#include <memory>

#include "gt5_splitbots.h"

using namespace splitbots;

static int s_bad;
static void ok(bool good, const char* what) { printf("  %s %s\n", good ? "ok   " : "WRONG", what); s_bad += !good; }

// ---- the machine -------------------------------------------------------------------------------------------------------------------
struct Obj;
typedef std::shared_ptr<Obj> P;
struct Val { enum K { None, Num, Ob, Loc, Mem } k = None; long long n = 0; P o; std::string m; };
struct Obj { std::string kind; std::map<std::string, Val> a; std::vector<Val> l; std::function<Val(std::vector<Val>&)> f; };
static Val num(long long n) { Val v; v.k = Val::Num; v.n = n; return v; }
static Val obj(const std::string& kind) { Val v; v.k = Val::Ob; v.o = std::make_shared<Obj>(); v.o->kind = kind; return v; }
static Val fun(std::function<Val(std::vector<Val>&)> f) { Val v = obj("function"); v.o->f = std::move(f); return v; }
static bool truth(const Val& v) { return v.k == Val::Ob || (v.k == Val::Num && v.n); }
static bool same(const Val& a, const Val& b) { return a.k == b.k && a.n == b.n && a.o == b.o; }

struct World {
    std::map<std::string, Val> g;
    int now = 0;                       // the setting as it is now
    bool hook = true;                  // gt5_onemake.cpp is in the build
    int room = 16;                     // the most cars of the track
    int gives = -1;                    // how many cars the choice has: -1 as many as asked, -2 none at all
    long long asked_all = 0, asked_players = 0;
    size_t deepest = 0;
    std::string wrong;

    Val& outside(const std::string& n) { const auto it = g.find(n); return it != g.end() ? it->second : (g[n] = obj(n)); }
    static Val entry() { Val e = obj("entry"); e.o->a["player_no"] = num(-1); return e; }
    Val get(const Val& on, const std::string& n)
    {
        if (on.k != Val::Ob) { wrong = "." + n + " of nothing"; return Val(); }
        P o = on.o;
        if (o->kind == "list") {
            if (n == "size") return num((long long)o->l.size());
            if (n == "push") return fun([o](std::vector<Val>& v) { o->l.push_back(v.at(0)); return Val(); });
            if (n == "resize") return fun([o](std::vector<Val>& v) { const size_t was = o->l.size(); o->l.resize((size_t)v.at(0).n); for (size_t i = was; i < o->l.size(); i++) o->l[i] = entry(); return Val(); });
        }
        if (n == "isInstanceOf") return fun([o](std::vector<Val>& v) { return num(v.at(0).o->kind == o->kind); });
        const auto it = o->a.find(n);
        return it != o->a.end() ? it->second : (o->a[n] = obj(o->kind + "." + n));
    }
    void put(const Val& to, const Val& v, std::vector<Val>& loc)
    {
        if (to.k == Val::Loc) { loc.at((size_t)to.n) = v; return; }
        if (to.k != Val::Mem) { wrong = "a value goes nowhere"; return; }
        to.o->a[to.m] = v;
        uint32_t out;
        if (hook && to.o->kind == "entry_generate" && to.m == "generate_type" && answer((uint32_t)to.o->a["entry_num"].n, now, &out)) to.o->a["entry_num"] = num(out);
    }

    Val run(const Script& s, const Func& f, std::vector<Val> args)
    {
        const uint32_t depth = s.u32_at(f.counts + 4), locals = s.u32_at(f.counts + 8), others = s.u32_at(f.counts + 12);
        std::vector<Val> loc(locals), st;
        for (size_t i = 0; i < args.size(); i++) loc.at(i + 1) = args[i];
        auto pop = [&] { if (st.empty()) { wrong = "an empty stack"; return Val(); } Val v = st.back(); st.pop_back(); return v; };
        for (size_t p = 0, k = 0; p < f.steps.size() && wrong.empty(); k++) {
            if (k > 100000) { wrong = "it never ends"; break; }
            const Step& x = f.steps[p++];
            const std::string last = x.names.empty() ? "" : x.names.back();
            if ((x.op == VAR || x.op == VAR_TO) && x.n >= (x.names.size() == 1 ? locals : others)) { wrong = last + " lies outside"; break; }
            switch (x.op) {
            case VAR: st.push_back(x.names.size() == 1 ? loc[x.n] : outside(last)); break;
            case VAR_TO: { Val v; v.k = Val::Loc; v.n = x.n; st.push_back(v); break; }
            case ATTR: st.push_back(get(pop(), last)); break;
            case ATTR_TO: { Val o = pop(), v; if (o.k != Val::Ob) { wrong = last + " of nothing"; break; } v.k = Val::Mem; v.o = o.o; v.m = last; st.push_back(v); break; }
            case AT: { const Val i = pop(), l = pop(); if (l.k != Val::Ob || i.n < 0 || (size_t)i.n >= l.o->l.size()) { wrong = "outside a list"; break; } st.push_back(l.o->l[(size_t)i.n]); break; }
            case SET: { const Val to = pop(), v = pop(); put(to, v, loc); break; }
            case INT: case 0x41: st.push_back(num(x.n)); break;
            case NIL: st.push_back(Val()); break;
            case POP: pop(); break;
            case LIST: st.push_back(obj("list")); if (x.n) wrong = "a list with something in it"; break;
            case BINARY: {
                const Val b = pop(), a = pop();
                st.push_back(last == "__eq__" ? num(same(a, b)) : last == "__ne__" ? num(!same(a, b)) : last == "__lt__" ? num(a.n < b.n) : last == "__gt__" ? num(a.n > b.n) : last == "__ge__" ? num(a.n >= b.n)
                             : last == "__add__" ? num(a.n + b.n) : last == "__sub__" ? num(a.n - b.n) : Val());
                if (st.back().k == Val::None) wrong = "what is " + last;
                if ((last != "__eq__" && last != "__ne__") && (a.k != Val::Num || b.k != Val::Num)) wrong = last + " of what is no number";
                break;
            }
            case 0x22: { const Val a = pop(); st.push_back(num(!truth(a))); break; }
            case UNARY_SET: { const Val to = pop(); const Val was = loc.at((size_t)to.n); loc[(size_t)to.n] = num(was.n + 1); st.push_back(was); break; }
            case CALL: { std::vector<Val> a(x.n); for (size_t i = x.n; i-- > 0;) a[i] = pop(); const Val fn = pop(); st.push_back(fn.k == Val::Ob && fn.o->f ? fn.o->f(a) : Val()); break; }
            case JUMP: p = x.n; break;
            case JUMP_IF: if (truth(pop())) p = x.n; break;
            case JUMP_IFNOT: if (!truth(pop())) p = x.n; break;
            case AND: if (!truth(st.back())) p = x.n; else pop(); break;
            case OR: if (truth(st.back())) p = x.n; else pop(); break;
            case LEAVE: for (size_t i = x.n; i < loc.size(); i++) loc[i] = Val(); break;
            case STATE: return x.n == 1 ? pop() : Val();
            default: wrong = "a step the machine doesn't know";
            }
            if (st.size() > deepest) deepest = st.size();
            if (st.size() > depth) wrong = "the stack is deeper than the function says";
        }
        return Val();
    }
};

static const std::string kStatus = std::string("GAME_") + "STATUS";

static Val new_race()
{
    Val gp = obj("gp"), event = obj("event"), set = obj("entry_set"), gen = obj("entry_generate"), track = obj("track");
    gen.o->a["entry_num"] = num(0);
    gen.o->a["ai_skill"] = num(80);
    set.o->a["entries"] = obj("list");
    set.o->a["entry_generate"] = gen;
    event.o->a["entry_set"] = set;
    event.o->a["track"] = track;
    gp.o->a["event"] = event;
    return gp;
}

struct Race {
    std::string wrong;
    long long cars = 0, max1 = 0, max2 = 0, skill = 0, left = 0;
    std::string who, grid;             // P a player, c a car parameter, t a thin car, - neither
    Val gp;
};

static Race make(const std::vector<uint8_t>& script, World& w, int players)
{
    Race r;
    Script s;
    if (!s.read(script.data(), script.size())) { r.wrong = "the script can't be read"; return r; }
    w.outside("gtengine::GenerateType::NONE") = num(0);
    w.outside("gtengine::MGameParameter") = fun([](std::vector<Val>&) { return new_race(); });
    w.outside("gtengine::MSpecDB::getCourseMaxEntry") = fun([&w](std::vector<Val>&) { return num(w.room); });
    w.outside("gtengine::MCarParameter").o->kind = "car parameter";
    w.outside("generateEntry_SPEC_DB") = fun([&w](std::vector<Val>& a) {
        if (a.size() != 5 || a[0].o->kind != "event" || a[1].o->kind != "list" || a[2].o->kind != "entry_generate") { w.wrong = "the choice of cars is asked wrongly"; return Val(); }
        w.asked_all = a[3].n; w.asked_players = a[4].n;
        if (w.gives == -2) return Val();
        Val l = obj("list");
        for (long long i = 0, n = w.gives < 0 ? a[3].n - a[4].n : w.gives; i < n; i++) l.o->l.push_back(obj(i % 3 ? "thin car" : "car parameter"));
        return l;
    });
    Val cp = obj("list"), dp = obj("list");
    for (int i = 0; i < players; i++) { cp.o->l.push_back(obj("player's car")); dp.o->l.push_back(obj("player")); }
    r.gp = w.run(s, *s.only("createSplitBattle"), {num(5), cp, dp});
    r.wrong = w.wrong;
    if (r.wrong.empty() && (r.gp.k != Val::Ob || r.gp.o->kind != "gp")) r.wrong = "no race comes back";
    if (!r.wrong.empty()) return r;
    Obj& event = *r.gp.o->a["event"].o;
    Obj& set = *event.a["entry_set"].o;
    Obj& gen = *set.a["entry_generate"].o;
    Obj& rp = *event.a["race_parameter"].o;
    for (Val& e : set.a["entries"].o->l) {
        const bool c = e.o->a.count("car_parameter"), t = e.o->a.count("car");
        r.who += e.o->a["player_no"].n >= 0 ? 'P' : c && !t ? 'c' : t && !c ? 't' : '-';
    }
    if (rp.a.count("grid_list")) for (Val& g : rp.a["grid_list"].o->l) r.grid += (r.grid.empty() ? "" : " ") + std::to_string(g.n);
    r.max1 = rp.a["entry_max"].n; r.max2 = rp.a["racers_max"].n; r.skill = gen.a["ai_skill"].n; r.left = gen.a["entry_num"].n;
    return r;
}

// How many pictures a race of this kind gets.
static long long pictures(const std::vector<uint8_t>& script, const char* mode, int cars, bool room_split, std::string* wrong)
{
    Script s;
    if (!s.read(script.data(), script.size())) { *wrong = "the script can't be read"; return -1; }
    World w;
    Val gp = new_race();
    Obj& event = *gp.o->a["event"].o;
    event.a["game_mode"] = w.outside(mode);
    for (int i = 0; i < cars; i++) event.a["entry_set"].o->a["entries"].o->l.push_back(World::entry());
    event.a["entry_set"].o->a["entry_generate"].o->a["generate_type"] = w.outside("gtengine::GenerateType::NONE");
    Val option = w.get(w.get(w.outside(kStatus), "user_profile"), "option");
    option.o->a["lounge_split_screen"] = num(room_split);
    const Func& f = *s.only("setupRaceOperator");
    std::vector<Val> a{gp};
    while (a.size() < f.params.size()) a.push_back(Val());
    w.run(s, f, a);
    *wrong = w.wrong;
    Obj& ro = *w.outside("RaceOperator").o;
    Obj& org = *w.outside("ORG").o;
    const long long one = ro.a.count("window_max") ? ro.a["window_max"].n : 0, two = org.a.count("window_max") ? org.a["window_max"].n : 0;
    if (one != two) *wrong = "two numbers of pictures";
    return one;
}

// ---- a small script of its own -----------------------------------------------------------------------------------------------------
struct Maker {
    std::map<std::string, uint32_t> at;
    std::vector<std::string> names;
    std::vector<uint8_t> code;
    uint32_t sym(const std::string& s) { const auto it = at.find(s); if (it != at.end()) return it->second; names.push_back(s); return at[s] = (uint32_t)names.size() - 1; }
    // One step a line: "<what> <words>". A name with :: lies outside the function.
    void func(const char* name, std::vector<std::string> params, uint32_t depth, uint32_t locals, uint32_t others, std::vector<std::string> steps)
    {
        code.insert(code.end(), {1, 0, 0, 0, FUNC_DEF});
        Script::put_var(code, sym(name));
        head(params, depth, locals, others, (uint32_t)steps.size());
        uint32_t line = 100;
        for (const std::string& t : steps) {
            char what[32] = "", a[96] = "", b[96] = "";
            sscanf(t.c_str(), "%31s %95s %95s", what, a, b);
            Script::put32(code, line++);
            const std::string w = what;
            auto path = [&] {
                std::vector<std::string> v;
                std::string s = a, x;
                if (s[0] == ':') { s = s.substr(1); v.push_back(s); v.push_back(s); }
                else if (s.find("::") != std::string::npos) { for (size_t p = 0, q; p != std::string::npos; p = q == std::string::npos ? q : q + 2) { q = s.find("::", p); v.push_back(s.substr(p, q == std::string::npos ? q : q - p)); } v.push_back(s); }
                else v.push_back(s);
                Script::put32(code, (uint32_t)v.size());
                for (const std::string& n : v) Script::put_var(code, sym(n));
            };
            auto n = [&](uint8_t o) { code.push_back(o); Script::put32(code, (uint32_t)atoi(a)); };
            if (w == "var" || w == "to") { code.push_back(w == "var" ? VAR : VAR_TO); path(); Script::put32(code, (uint32_t)atoi(b)); }
            else if (w == "attr" || w == "attrto") { code.push_back(w == "attr" ? ATTR : ATTR_TO); path(); }
            else if (w == "op") { code.push_back(BINARY); Script::put_var(code, sym(a)); }
            else if (w == "inc") { code.push_back(UNARY_SET); Script::put_var(code, sym("__post_incr__")); }
            else if (w == "int") n(INT); else if (w == "call") n(CALL); else if (w == "jump") n(JUMP); else if (w == "ifnot") n(JUMP_IFNOT); else if (w == "and") n(AND); else if (w == "or") n(OR);
            else if (w == "leave") { code.push_back(LEAVE); Script::put32(code, 0); Script::put32(code, (uint32_t)atoi(a)); }
            else if (w == "end") { code.push_back(STATE); code.push_back((uint8_t)atoi(a)); }
            else code.push_back(w == "set" ? SET : w == "at" ? AT : w == "nil" ? NIL : POP);
        }
    }
    void head(const std::vector<std::string>& params, uint32_t depth, uint32_t locals, uint32_t others, uint32_t steps)
    {
        code.push_back(1); code.push_back(12);
        Script::put_var(code, sym("made.ad"));
        code.push_back(0);
        Script::put32(code, (uint32_t)params.size());
        for (size_t i = 0; i < params.size(); i++) { Script::put_var(code, sym(params[i])); Script::put32(code, (uint32_t)i + 1); }
        Script::put32(code, 0);
        for (uint32_t v : {0u, depth, locals, others, steps}) Script::put32(code, v);
    }
    std::vector<uint8_t> bytes(uint32_t funcs)
    {
        std::vector<uint8_t> body = std::move(code);
        code.clear();
        head({}, 1, 1, 0, funcs);
        std::vector<uint8_t> o{'A', 'D', 'C', 'H', '0', '1', '2', 0};
        Script::put_var(o, (uint32_t)names.size());
        for (const std::string& s : names) { Script::put_var(o, (uint32_t)s.size()); o.insert(o.end(), s.begin(), s.end()); }
        o.insert(o.end(), code.begin(), code.end());
        o.insert(o.end(), body.begin(), body.end());
        return o;
    }
};

static std::vector<uint8_t> made(bool newer, int spoil = 0)
{
    Maker m;
    for (int i = 0; i < 140; i++) m.sym("filler" + std::to_string(i));   // so that names have numbers of one byte and of two
    m.func("generateEntry_SPEC_DB", {"event", "player_cp_list", "entry_generate", "entry_num", spoil == 1 ? "x" : "player_num"}, 1, 6, 0, {"nil", "end 1"});
    std::vector<std::string> race = {
        "var gtengine::MGameParameter 0", "call 0", "to gp 5", "set",
        "var cp_list 2", "attr size", "to num 4", "set",
        "var gp 5", "attr event", "to event 6", "set",
        "var event 6", "attr race_parameter", "to rp 7", "set",
        "var num 4", "var rp 7", "attrto entry_max", "set",
        "var num 4", "var rp 7", "attrto racers_max", "set",
        "var event 6", "attr entry_set", "to entry_set 8", "set",
        "var entry_set 8", "attr entries", "attr resize", "var num 4", "call 1", "pop",
        "int 0", "to i 9", "set",
        "var i 9", "var num 4", "op __lt__", spoil == 2 ? "ifnot 70" : "ifnot 68",
        "var entry_set 8", "attr entries", "var i 9", "at", "to entry 10", "set",
        "var i 9", "var entry 10", "attrto player_no", "set",
        "var cp_list 2", "var i 9", "at", "var entry 10", "attrto car_parameter", "set",
        "var dp_list 3", "var i 9", "at", "var entry 10", "attrto driver_parameter", "set",
        "leave 10", "to i 9", "inc", "pop", "jump 37",
        "leave 9", "var gp 5", "end 1"};
    if (spoil == 3) race.back() = "end 0";
    m.func("createSplitBattle", {"course", "cp_list", "dp_list"}, 2, 11, 1, race);
    const std::vector<std::string> head = {"var gp 1", "attr event", "to event 2", "set", "var event 2", "attr entry_set", "to entry_set 3", "set"};
    std::vector<std::string> v = head;
    if (newer) for (const char* t : {
        "var event 2", "attr game_mode", "var gtengine::GameMode::SPLIT_BATTLE 0", "op __eq__", "or 17",
        "var event 2", "attr game_mode", "var gtengine::GameMode::ONLINE_ROOM 1", "op __eq__", "ifnot 46",
        "var entry_set 3", "attr entries", "attr size", "to windowCount 4", "set",
        "var event 2", "attr game_mode", "var gtengine::GameMode::ONLINE_ROOM 1", "op __eq__", "and 32",
        "var :GAME_STATUS 2", "attr user_profile", "attr option", "attr lounge_split_screen",
        "ifnot 36", "int 2", "to windowCount 4", "set",
        "var windowCount 4", "var :RaceOperator 3", "attrto window_max", "set",
        "var windowCount 4", "var :ORG 4", "attrto window_max", "set", "nil", "pop"}) v.push_back(t);
    else for (const char* t : {
        "var event 2", "attr game_mode", "var gtengine::GameMode::SPLIT_BATTLE 0", "op __eq__", "ifnot 25",
        "var entry_set 3", "attr entries", "attr size", "var :RaceOperator 1", "attrto window_max", "set",
        "var entry_set 3", "attr entries", "attr size", "var :ORG 2", "attrto window_max", "set"}) v.push_back(t);
    v.push_back("int 1");
    v.push_back("end 1");
    m.func("setupRaceOperator", {"gp"}, 3, 5, 5, v);
    return m.bytes(3);
}

static void all(const std::vector<uint8_t>& was, bool newer)
{
    std::vector<uint8_t> is;
    const char* const why = change(was.data(), was.size(), 6, &is);
    ok(!why, why ? why : "the script can be changed");
    if (why) return;
    std::string wrong;
    { World w; w.now = 6; const Race r = make(was, w, 2); ok(r.wrong.empty() && r.who == "PP" && r.max2 == 2 && r.grid.empty(), "before: the two players and nobody else"); }
    {
        World w; w.now = 6;
        const Race r = make(is, w, 2);
        if (!r.wrong.empty()) printf("        %s\n", r.wrong.c_str());
        ok(r.wrong.empty() && r.who == "PPcttctt", "after: two players and six opponents, each with a car");
        ok(r.max1 == 8 && r.max2 == 8 && w.asked_all == 8 && w.asked_players == 2, "eight cars everywhere");
        ok(r.grid == "2 3 4 5 6 7 0 1", "the players start behind them");
        ok(r.skill == (long long)kSkill && r.left == 0, "their strength, and nothing left behind");
        printf("        the stack: %zu deep\n", w.deepest);
    }
    { World w; w.now = 3; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who == "PPctt", "the number changed while playing counts"); }
    { World w; w.now = 0; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who == "PP" && r.max2 == 2 && r.grid.empty() && r.left == 0 && r.skill == 80, "turned off while playing: the game's own race"); }
    { World w; w.hook = false; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who == "PPcttctt" && r.left == 0, "a build without the question: the number from the start"); }
    { World w; w.now = 14; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who.size() == 16 && r.max1 == 16, "fourteen: sixteen cars"); }
    { World w; w.now = 10; w.room = 7; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who == "PPcttct" && r.max1 == 7, "a track for seven cars: five opponents"); }
    { World w; w.now = 10; w.room = 2; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who == "PP" && r.max1 == 2, "a track for two: none"); }
    { World w; w.now = 10; w.room = 0; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who == "PP" && r.max1 == 2, "a track that doesn't say: none"); }
    { World w; w.now = 6; w.gives = 4; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who == "PPcttc" && r.max1 == 6 && r.grid == "2 3 4 5 0 1", "fewer cars to choose from: as many as there are"); }
    { World w; w.now = 6; w.gives = 0; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who == "PP" && r.max1 == 2 && r.grid == "0 1", "no car to choose from: the two players"); }
    { World w; w.now = 6; w.gives = -2; const Race r = make(is, w, 2); ok(r.wrong.empty() && r.who == "PP" && r.max1 == 2, "no answer: the two players"); }
    { World w; w.now = 6; const Race r = make(is, w, 0); ok(r.wrong.empty() && r.who.empty() && r.max1 == 0, "the car selection's empty race stays empty"); }
    ok(pictures(is, "gtengine::GameMode::SPLIT_BATTLE", 8, false, &wrong) == 2 && wrong.empty(), "eight cars: two pictures");
    if (!wrong.empty()) printf("        %s\n", wrong.c_str());
    ok(pictures(was, "gtengine::GameMode::SPLIT_BATTLE", 8, false, &wrong) == 8 && wrong.empty(), "(it would have been eight)");
    ok(pictures(is, "gtengine::GameMode::SPLIT_BATTLE", 2, false, &wrong) == 2 && wrong.empty(), "two cars: two pictures");
    ok(pictures(is, "gtengine::GameMode::SINGLE_RACE", 12, false, &wrong) == pictures(was, "gtengine::GameMode::SINGLE_RACE", 12, false, &wrong), "a race alone: as before");
    if (newer)
        for (int cars : {1, 5}) for (bool split : {false, true})
            ok(pictures(is, "gtengine::GameMode::ONLINE_ROOM", cars, split, &wrong) == pictures(was, "gtengine::GameMode::ONLINE_ROOM", cars, split, &wrong) && wrong.empty(), "an online room: as before");
}

int main(int argc, char** argv)
{
    if (argc > 1) {
        std::vector<uint8_t> d, o;
        if (FILE* f = fopen(argv[1], "rb")) { for (int c; (c = fgetc(f)) != EOF;) d.push_back((uint8_t)c); fclose(f); }
        Script s;
        bool newer = false;
        if (s.read(d.data(), d.size())) for (const std::string& n : s.names) newer |= n == "lounge_split_screen";
        printf("%s: %zu bytes\n", newer ? "2.x" : "1.00", d.size());
        all(d, newer);
        if (argc > 2 && !change(d.data(), d.size(), 6, &o)) if (FILE* f = fopen(argv[2], "wb")) { fwrite(o.data(), 1, o.size(), f); fclose(f); }
        printf(s_bad ? "%d WRONG\n" : "all right\n", s_bad);
        return s_bad != 0;
    }
    for (int newer = 0; newer < 2; newer++) { printf(newer ? "a script as in 2.x\n" : "a script as in 1.00\n"); all(made(newer != 0), newer != 0); }

    printf("scripts it leaves alone\n");
    std::vector<uint8_t> o;
    for (int spoil = 1; spoil <= 3; spoil++) { const auto d = made(true, spoil); const char* const why = change(d.data(), d.size(), 6, &o); ok(why && o.empty(), why ? why : "changed"); }
    const auto good = made(true);
    int through = 0, broken = 0;
    unsigned seed = 1;
    auto rnd = [&] { seed = seed * 1103515245u + 12345u; return seed >> 16 & 0x7FFF; };
    for (size_t n = 0; n < good.size(); n++) { o.clear(); through += !change(good.data(), n, 6, &o); }
    ok(!through, "cut short at every byte");
    for (int k = 0; k < 40000; k++) {
        std::vector<uint8_t> d = good;
        for (int i = 0; i < 1 + k % 3; i++) d[rnd() % d.size()] = (uint8_t)rnd();
        o.clear();
        if (change(d.data(), d.size(), 6, &o)) broken++;
        else { Script s; if (!s.read(o.data(), o.size())) { ok(false, "a changed script can't be read"); break; } }
    }
    printf("        40000 broken ones: %d refused, no crash\n", broken);
    printf(s_bad ? "%d WRONG\n" : "all right\n", s_bad);
    return s_bad != 0;
}
