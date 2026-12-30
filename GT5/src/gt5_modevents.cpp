// Event changes: a mod's "events" part changes numbers in the game's event files as the game loads them: the prize
// money, the experience, the number of laps, the opponents' skill and any other number an event file holds.
// Nothing in the game's files changes: with the mod off an event is as it always was.
//
//   GT5\mods\my-events\mod.json
//   {"name": "my-events", "description": "Twice the prize money, longer races.", "default": false,
//    "events": {"*": {"prize": "x2", "laps": "x2"},
//               "aspec_race/r101": {"prize": 50000}}}
//
// The game's events are XML files in its volume, textdata/gt5/<folder>/<file>.xml (aspec_race, bspec_race and
// special_event on Europe 1.00), with one <event> per race: <prize value="4100" /> lines in its prize table (first
// place first), <point value="240" /> lines (the experience), <race_limit_laps value="3" />, <ai_skill value="100" />
// and many more. A key of "events" is such a file, as "<folder>/<file>" without ".xml", or "*" for every event file;
// a file's own entry comes before "*", field by field. A field is a tag's name, and it reaches every
// <tag value="number" /> of that name in the file; three have a name of their own: "experience" (point), "laps"
// (race_limit_laps) and "opponents" (ai_skill, ai_skill_breaking and ai_skill_cornering). A value is a number (set),
// "x1.5" (times), "+2" or "-2". A number below 0 in the file means "not used here" and is left alone; laps stay at
// least 1 where the file has laps; the result is a whole number from 0 to 2147483647.
// "catch_up" reaches the six <param value="..." /> of a race's <boost_params> (only there): the game's catch-up of
// the field (its script sets them with setBoostParams: boost_f, boost_r, their most and their least); 0 is how some
// of the game's own events have it, what each number does exactly has not been worked out.
// A key may also be a whole folder, "aspec_race/*": it comes after a file's own entry and before "*".
//
// [start] One field is a word: "start" (the tag start_type), "grid" or "rolling" (the game's own two-by-two rolling
// start, ROLLING_DL, as its oval races have on Europe 1.00; GRID, ROLLING2 and ROLLING_DL are taken as written too).
// It changes only the career's races (aspec_race and bspec_race), only an event that starts on the grid or rolling
// already, and never an endurance race (one by time, or of 40 laps or more): licences, special events, time trials,
// rally and drift events keep their own start whatever a mod says.
//
// [shuffle] "shuffle": a seed (a whole number), in "aspec_race/*", "bspec_race/*" or "*": the folder's list of events
// (gamelist.xml) puts the events in other places, within places that have the same number of races, the same kind
// (championship or not) and a required level in the same band of five (0-4, 5-9, ...). The game keeps a place's
// results, prize car and category, and reads the event in it (races, cars allowed, prize money, name, flyer) from the
// file the list names, so every event is still there once, with its own rules: the career can still be finished.
// The same seed gives the same career on every PC.
//
// How: gt5_modfiles.cpp sees every file the game loads whole, after the game's own load (gt5_hook_modfile_load), and
// hands the event files here. The text is rewritten in the game's buffer at the same length: digits a number gains
// are taken from the indentation of the lines, digits it loses are given back as spaces, so the buffer, its size and
// everything the game knows about the file stay as they were. A file with no room for it is left as it is (logged).
// A file a mod replaces (its files folder) is taken as the mod wrote it.
// Two mods with the same field for the same file (or both for "*"): the one that comes first in the mods' order
// (gt5_modjson.h, the launcher's Mods page) keeps it; a file's own entry still comes before "*" of any mod.
//
// [laps] GT5_RACE_LAPS: the laps of every race of the career, A-Spec and B-Spec, as a value like the ones above ("1",
// "x0.5", "+2"): All settings > Race > Laps in a race in the launcher and the F1 menu, and the Laps box of the launcher's Events
// window (until 23 Dec 2026 that box was "laps" in "*" of the mod event-changes; the launcher moves an old value here).
// Read each time the game opens an event, so it counts from the next one. It stands where that entry stood: after a
// mod's own number for an event or its folder, before any mod's "*". Special events and licences keep their laps: a
// driving school's two laps or a rally stage are part of the task.
//
// [hard] GT5_HARD_MODE (gt5_hardmode.cpp): what a race of the career's A-Spec events pays, half as much again on Hard and twice as much on
// Brutal, on top of a mod's own number; the hardcore career (GT5_HARDCORE, where no car can be sold) pays half as much again too. Read like the laps each time the game opens an event.
//
// GT5_EVENTS_LOG=1: one line per event file changed ("[events] aspec_race/r101: 48 number(s) changed").
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <initializer_list>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "gt5_eventtext.h"
#include "gt5_modjson.h"

extern "C" size_t gt5_setting_str(const char* key, char* buf, size_t cap);
extern "C" int gt5_setting_int(const char* key, int def);
extern "C" int gt5_hardmode_found(void);
extern "C" int gt5_hardcore_wanted(void);   // gt5_hardcore.cpp
extern "C" int gt5_hardcore_found(void);

namespace {

using gt5mod::JVal;

struct Op { char kind; double v; std::string w; };   // '=' set, 'x' times, '+' add (negative for "-2"), 'w' a word

// field (a tag's name) -> what to do, for one file or for "*"
typedef std::map<std::string, Op> Fields;

std::map<std::string, Fields> g_files;   // "<folder>/<file>" (lower case) -> its own fields; "*" = every event file
std::once_flag g_once;
bool g_log;
size_t g_count;                          // fields read in all
std::mutex g_said_mu;
std::unordered_set<std::string> g_said;

// [start] The words are kept in small letters here (settings_check.py takes every string of capitals and underscores
// in the code for a setting) and written to the file in capitals, as the game has them.
std::string small(const std::string& w)
{
    std::string s;
    for (char c : w) s += (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
    return s;
}

std::string capitals(const std::string& w)
{
    std::string s;
    for (char c : w) s += (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
    return s;
}

// [start] The start a "start" field asks for, in small letters ("" = not one this knows).
std::string start_word(const JVal& v)
{
    if (v.kind != JVal::Str) return "";
    const std::string s = small(v.s);
    if (s == "grid") return "grid";
    if (s == "rolling" || s == "rolling_dl") return "rolling_dl";
    if (s == "rolling2") return "rolling2";
    return "";
}

// [start] A start of a race the field may change (the file's word, small letters): on the grid or rolling (not a
// pit, rally, standing, free start...).
bool start_changeable(const std::string& s)
{
    return s == "grid" || s == "grid_flying" || (s.compare(0, 7, "rolling") == 0 && s != "rolling_nolimit");
}

bool parse_op(const JVal& v, Op* op)
{
    if (v.kind == JVal::Num) { *op = Op{'=', v.n, {}}; return v.n >= 0; }
    if (v.kind != JVal::Str || v.s.empty()) return false;
    const char* s = v.s.c_str();
    char kind = '=';
    if (*s == 'x' || *s == 'X' || *s == '*') { kind = 'x'; s++; }
    else if (*s == '+') { kind = '+'; s++; }
    else if (*s == '-') { kind = '-'; s++; }
    char* end = nullptr;
    const double d = strtod(s, &end);
    if (end == s || *end || !(d >= 0) || d > 2147483647.0) return false;
    *op = kind == '-' ? Op{'+', -d, {}} : Op{kind, d, {}};
    return true;
}

// [laps] What GT5_RACE_LAPS asks for; false: nothing (not set, or no such value).
bool setting_laps(Op* op)
{
    char v[24];
    gt5_setting_str("GT5_RACE_LAPS", v, sizeof v);
    if (!v[0]) return false;
    JVal j;
    j.kind = JVal::Str;
    j.s = v;
    return parse_op(j, op);
}

bool tag_name_ok(const std::string& s)
{
    if (s.empty() || s.size() > 48) return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}

std::map<std::string, std::string> g_owner;   // "<file key>|<tag>" -> the mod whose change it is

// [order] The first mod in the mods' order (gt5_modjson.h, the launcher's Mods page) with a field of a file keeps it;
// another mod's change to the same field of the same file is left out (logged).
void add_field(Fields* f, const std::string& file, const std::string& tag, const Op& op, const std::string& mod)
{
    if (f->emplace(tag, op).second) {
        g_count++;
        g_owner[file + "|" + tag] = mod;
        return;
    }
    const std::string& first = g_owner[file + "|" + tag];
    if (first != mod)
        fprintf(stderr, "[events] %s: %s %s left out: the mod %s changes it too, and comes first\n", mod.c_str(),
                file.c_str(), tag.c_str(), first.c_str());
}

void collect()
{
    const char* l = getenv("GT5_EVENTS_LOG");
    g_log = l && atoi(l) != 0;
    const char* c = getenv("GT5_COLLECT");
    if (c && atoi(c) != 0) return;
    std::error_code ec;
    for (const auto& folder : gt5mod::mod_folders()) {
        const auto mj = folder / "mod.json";
        JVal doc;
        if (!std::filesystem::is_regular_file(mj, ec) || !gt5mod::read_json(mj, &doc)) continue;
        const JVal* ev = doc.get("events");
        if (!ev) continue;
        const JVal* nm = doc.get("name");
        const std::string name = nm && nm->kind == JVal::Str && !nm->s.empty() ? nm->s : gt5mod::name_of(folder);
        if (ev->kind != JVal::Obj) {
            fprintf(stderr, "[events] %s: \"events\" holds an event file (or \"*\") with its values, such as "
                            "{\"*\": {\"prize\": \"x2\"}} (left out)\n", name.c_str());
            continue;
        }
        std::string env;
        if (!gt5mod::mod_on(name, doc, &env)) {
            fprintf(stderr, "[events] %s off (%s)\n", name.c_str(), env.c_str());
            continue;
        }
        size_t n = 0, bad = 0;
        for (const auto& kv : ev->obj) {
            std::string key = kv.first;
            for (char& ch : key) {
                if (ch == '\\') ch = '/';
                if (ch >= 'A' && ch <= 'Z') ch = (char)(ch + 32);
            }
            if (key.size() > 4 && key.compare(key.size() - 4, 4, ".xml") == 0) key.resize(key.size() - 4);
            while (!key.empty() && key[0] == '/') key.erase(0, 1);
            if (key.compare(0, 13, "textdata/gt5/") == 0) key.erase(0, 13);
            const size_t star = key.find('*');   // a star only as "*" or as a whole folder, "aspec_race/*"
            const bool folder = key.size() > 2 && star == key.size() - 1 && key.find('/') == key.size() - 2;
            if (star != std::string::npos && key != "*" && !folder) key.clear();
            if (key.empty() || kv.second.kind != JVal::Obj) { bad++; continue; }
            Fields& f = g_files[key];
            for (const auto& fv : kv.second.obj) {
                Op op;
                if (fv.first == "start" || fv.first == "start_type") {   // [start]
                    const std::string w = start_word(fv.second);
                    const bool career = key == "*" || key.compare(0, 11, "aspec_race/") == 0 ||
                                        key.compare(0, 11, "bspec_race/") == 0;
                    if (w.empty() || !career) {
                        fprintf(stderr, "[events] %s: %s: \"%s\" left out (%s)\n", name.c_str(), kv.first.c_str(),
                                fv.first.c_str(), w.empty() ? "it is \"grid\" or \"rolling\""
                                                            : "the start changes only the career's races");
                        bad++;
                        continue;
                    }
                    add_field(&f, key, "start_type", Op{'w', 0, w}, name);
                    n++;
                    continue;
                }
                if (fv.first == "shuffle") {   // [shuffle] a seed, for a folder's (or every) list of events
                    const bool where = key == "*" || key == "aspec_race/*" || key == "bspec_race/*" ||
                                       key == "aspec_race/gamelist" || key == "bspec_race/gamelist";
                    const JVal& s = fv.second;
                    if (!where || s.kind != JVal::Num || !(s.n >= 0) || s.n > 2147483647.0 ||
                        s.n != (double)(long long)s.n) {
                        fprintf(stderr, "[events] %s: %s: \"shuffle\" left out (%s)\n", name.c_str(), kv.first.c_str(),
                                where ? "it is a whole number, the seed"
                                      : "it goes in \"aspec_race/*\", \"bspec_race/*\" or \"*\"");
                        bad++;
                        continue;
                    }
                    add_field(&f, key, "#shuffle", Op{'s', s.n, {}}, name);
                    n++;
                    continue;
                }
                if (!tag_name_ok(fv.first) || !parse_op(fv.second, &op)) {
                    fprintf(stderr, "[events] %s: %s: \"%s\" left out (a field is a tag's name in small letters, a value "
                                    "is a number, \"x1.5\", \"+2\" or \"-2\")\n", name.c_str(), kv.first.c_str(),
                            fv.first.c_str());
                    bad++;
                    continue;
                }
                if (fv.first == "experience") add_field(&f, key, "point", op, name);
                else if (fv.first == "laps") add_field(&f, key, "race_limit_laps", op, name);
                else if (fv.first == "catch_up") add_field(&f, key, "param", op, name);   // [catch-up] boost_params
                else if (fv.first == "opponents") {
                    add_field(&f, key, "ai_skill", op, name);
                    add_field(&f, key, "ai_skill_breaking", op, name);
                    add_field(&f, key, "ai_skill_cornering", op, name);
                } else add_field(&f, key, fv.first, op, name);
                n++;
            }
        }
        fprintf(stderr, "[events] %s on: %zu change(s) read, %zu left out (%s)\n", name.c_str(), n, bad, env.c_str());
    }
    for (auto it = g_files.begin(); it != g_files.end();)
        it = it->second.empty() ? g_files.erase(it) : std::next(it);
}

// [hard] What the prizes are multiplied by (1: hard mode and the hardcore career are off, or not in this release of the game).
double hard_prize()
{
    const int level = gt5_setting_int("GT5_HARD_MODE", 0);
    const double hard = (level == 1 || level == 2) && gt5_hardmode_found() ? level == 1 ? 1.5 : 2.0 : 1.0;
    return gt5_hardcore_wanted() && gt5_hardcore_found() ? hard * 1.5 : hard;
}

// The new number for one <tag value="old" />.
long long apply(const std::string& tag, const Op& op, long long old)
{
    if (old < 0) return old;   // "not used here"
    double v = op.kind == '=' ? op.v : op.kind == 'x' ? (double)old * op.v : (double)old + op.v;
    if (!(v >= 0)) v = 0;
    if (v > 2147483647.0) v = 2147483647.0;
    long long r = (long long)(v + 0.5);
    if (tag == "race_limit_laps") {
        if (old == 0) return 0;   // not a race by laps
        if (r < 1) r = 1;
    }
    return r;
}

// Back to the size the game knows (gt5_eventtext.h). False when there is no room (said once for the file).
bool fit(std::string& out, size_t n, const std::string& id)
{
    const size_t excess = gt5event::fit(out, n);
    if (!excess) return true;
    std::lock_guard<std::mutex> lk(g_said_mu);
    if (g_said.insert(id).second)
        fprintf(stderr, "[events] %s: no room for the longer numbers (%zu byte(s) short): left as it is\n", id.c_str(), excess);
    return false;
}

// [shuffle] The list of a folder's events (textdata/gt5/<aspec_race|bspec_race>/gamelist.xml), one line per place in
// the menus: <game id="103" file_id="107" level="1" event_count="3" is_championship="1"/>. The game keeps the place's
// results, its prize car and its category by id, and reads the event itself (its races, cars allowed, prize money,
// name and flyer) from r<file_id>.xml. Shuffled: the file_ids of places that have the same number of races, the same
// championship flag and a level in the same band of five (0-4, 5-9, ...), by the seed. Every event is still there once,
// a level or two from where it was, with its own rules, so the career can still be finished.
int shuffle_list(const std::string& id, unsigned char* buf, size_t n, uint64_t seed)
{
    const char* p = (const char*)buf;
    const std::string_view sv(p, n);
    struct Place { size_t at, len; std::string file; };
    std::map<std::string, std::vector<size_t>> groups;   // "band/races/championship" -> places, in the file's order
    std::vector<Place> places;
    auto attr = [](std::string_view g, const char* name, size_t* at) -> std::string_view {
        const std::string pat = std::string(" ") + name + "=\"";
        const size_t a = g.find(pat);
        if (a == std::string_view::npos) return {};
        const size_t v = a + pat.size(), e = g.find('"', v);
        if (e == std::string_view::npos) return {};
        if (at) *at = v;
        return g.substr(v, e - v);
    };
    size_t at = 0;
    while ((at = sv.find("<game ", at)) != std::string_view::npos) {
        size_t end = sv.find('>', at);
        if (end == std::string_view::npos) break;
        const std::string_view g = sv.substr(at, end - at);
        size_t fat = 0;
        const std::string_view file = attr(g, "file_id", &fat), level = attr(g, "level", nullptr),
                               races = attr(g, "event_count", nullptr), champ = attr(g, "is_championship", nullptr);
        bool digits = !file.empty() && file.size() <= 9;
        for (char c : file) digits &= c >= '0' && c <= '9';
        if (digits && !level.empty() && !races.empty()) {
            const int band = atoi(std::string(level).c_str()) / 5;
            groups[std::to_string(band) + "/" + std::string(races) + "/" + std::string(champ)].push_back(places.size());
            places.push_back(Place{at + fat, file.size(), std::string(file)});
        }
        at = end;
    }
    // splitmix64, the same on every build (std::shuffle is not)
    uint64_t s = seed * 0x9E3779B97F4A7C15ull ^ (id.compare(0, 6, "bspec_") == 0 ? 0xB5ull : 0xA5ull);
    auto next = [&s]() {
        uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    };
    std::vector<std::string> now(places.size());
    for (size_t k = 0; k < places.size(); k++) now[k] = places[k].file;
    for (auto& g : groups) {
        std::vector<size_t>& v = g.second;
        for (size_t k = v.size(); k > 1; k--) {
            const size_t j = (size_t)(next() % k);
            std::swap(now[v[k - 1]], now[v[j]]);
        }
    }
    int moved = 0;
    std::string out;
    out.reserve(n + 64);
    size_t from = 0;
    for (size_t k = 0; k < places.size(); k++) {
        out.append(p + from, places[k].at - from);
        out += now[k];
        from = places[k].at + places[k].len;
        moved += now[k] != places[k].file;
    }
    out.append(p + from, n - from);
    if (!moved || !fit(out, n, id)) return 0;
    memcpy(buf, out.data(), n);
    std::lock_guard<std::mutex> lk(g_said_mu);
    if (g_said.insert(id).second)
        fprintf(stderr, "[events] %s: shuffled with seed %llu: %d of %zu events in another place\n", id.c_str(),
                (unsigned long long)seed, moved, places.size());
    return moved;
}

}  // namespace

// The event file `key` (the game's path, normalised: lower case, '/' separators, no leading '/') as the game just
// loaded it, `size` bytes at `buf`: rewritten in place at the same size when a mod changes it. Returns the number
// of numbers changed (0: untouched).
extern "C" int gt5_modevents_apply(const char* key, unsigned char* buf, uint64_t size)
{
    std::call_once(g_once, collect);
    if (!key || !buf || size < 32 || size > (8u << 20)) return 0;
    const size_t kl = strlen(key);
    if (kl < 18 || strncmp(key, "textdata/gt5/", 13) != 0 || strcmp(key + kl - 4, ".xml") != 0) return 0;
    const std::string id(key + 13, kl - 13 - 4);
    const Fields* own = nullptr;
    const Fields* dir = nullptr;   // "<folder>/*"
    const Fields* all = nullptr;
    auto it = g_files.find(id);
    if (it != g_files.end()) own = &it->second;
    const size_t slash = id.find('/');
    if (slash != std::string::npos) {
        it = g_files.find(id.substr(0, slash) + "/*");
        if (it != g_files.end()) dir = &it->second;
    }
    it = g_files.find("*");
    if (it != g_files.end()) all = &it->second;
    const bool career = id.compare(0, 11, "aspec_race/") == 0 || id.compare(0, 11, "bspec_race/") == 0;
    Op laps{};
    const bool laps_set = career && setting_laps(&laps);   // [laps]
    const double pays = id.compare(0, 11, "aspec_race/") == 0 ? hard_prize() : 1.0;   // [hard]
    if (!own && !dir && !all && !laps_set && pays == 1.0) return 0;
    auto find_op = [&](const std::string& tag) -> const Op* {
        auto in = [&](const Fields* f) -> const Op* {
            if (!f) return nullptr;
            auto o = f->find(tag);
            return o != f->end() ? &o->second : nullptr;
        };
        if (const Op* o = in(own)) return o;
        if (const Op* o = in(dir)) return o;
        return laps_set && tag == "race_limit_laps" ? &laps : in(all);
    };
    const char* p = (const char*)buf;
    const size_t n = (size_t)size;
    if (id == "aspec_race/gamelist" || id == "bspec_race/gamelist") {   // [shuffle]
        const Op* s = find_op("#shuffle");
        return s ? shuffle_list(id, buf, n, (uint64_t)s->v) : 0;
    }
    // an event file: <GameParameter in its first lines
    {
        const size_t look = n < 400 ? n : 400;
        bool is = false;
        for (size_t i = 0; i + 14 <= look && !is; i++) is = memcmp(p + i, "<GameParameter", 14) == 0;
        if (!is) return 0;
    }
    // [start] The career's events in this file: where each one is and whether it is an endurance race (by time, or
    // of 40 laps or more), whose start stays as it is.
    struct Ev { size_t from, to; bool endurance; };
    std::vector<Ev> evs;
    if (career && find_op("start_type")) {
        const std::string_view sv(p, n);
        size_t at = 0;
        while ((at = sv.find("<event>", at)) != std::string_view::npos) {
            size_t to = sv.find("</event>", at);
            if (to == std::string_view::npos) to = n;
            const std::string_view e = sv.substr(at, to - at);
            bool endurance = e.find("<complete_type value=\"BYTIME\"") != std::string_view::npos;
            const size_t lp = e.find("<race_limit_laps value=\"");
            if (lp != std::string_view::npos) endurance |= atoi(std::string(e.substr(lp + 24, 12)).c_str()) >= 40;
            evs.push_back(Ev{at, to, endurance});
            at = to;
        }
    }
    // [catch-up] <param> is changed only inside <boost_params> (the race's catch-up, its six numbers).
    std::vector<std::pair<size_t, size_t>> boost;
    if (find_op("param")) {
        const std::string_view sv(p, n);
        size_t at = 0;
        while ((at = sv.find("<boost_params>", at)) != std::string_view::npos) {
            size_t to = sv.find("</boost_params>", at);
            if (to == std::string_view::npos) to = n;
            boost.emplace_back(at, to);
            at = to;
        }
    }
    size_t ev_i = 0, boost_i = 0;
    std::string out;
    out.reserve(n + 256);
    int changed = 0;
    size_t i = 0;
    while (i < n) {
        if (p[i] != '<') { out += p[i++]; continue; }
        // <name value="digits"
        size_t j = i + 1;
        while (j < n && ((p[j] >= 'a' && p[j] <= 'z') || (p[j] >= '0' && p[j] <= '9') || p[j] == '_')) j++;
        const size_t name_end = j;
        if (name_end == i + 1 || j + 8 >= n || memcmp(p + j, " value=\"", 8) != 0) { out += p[i++]; continue; }
        j += 8;
        const size_t num = j;
        const std::string tag(p + i + 1, name_end - i - 1);
        const Op* op = find_op(tag);
        if (op && op->kind == 'w') {   // [start] <start_type value="GRID" />
            while (j < n && ((p[j] >= 'A' && p[j] <= 'Z') || (p[j] >= '0' && p[j] <= '9') || p[j] == '_')) j++;
            if (j == num || j - num > 32 || j >= n || p[j] != '"') { out += p[i++]; continue; }
            const std::string old = small(std::string(p + num, j - num));
            while (ev_i < evs.size() && evs[ev_i].to <= i) ev_i++;
            const bool in_event = ev_i < evs.size() && evs[ev_i].from <= i;
            out.append(p + i, num - i);
            if (career && in_event && !evs[ev_i].endurance && start_changeable(old) && old != op->w) {
                out += capitals(op->w);
                changed++;
            } else out.append(p + num, j - num);
            i = j;
            continue;
        }
        if (j < n && p[j] == '-') j++;
        const size_t digits = j;
        while (j < n && p[j] >= '0' && p[j] <= '9') j++;
        if (j == digits || j - digits > 10 || j >= n || p[j] != '"') { out += p[i++]; continue; }
        if (op && tag == "param") {
            while (boost_i < boost.size() && boost[boost_i].second <= i) boost_i++;
            if (!(boost_i < boost.size() && boost[boost_i].first <= i)) op = nullptr;
        }
        const bool more = pays != 1.0 && tag == "prize";
        if (!op && !more) { out.append(p + i, j - i); i = j; continue; }
        const long long old = strtoll(std::string(p + num, j - num).c_str(), nullptr, 10);
        long long now = op ? apply(tag, *op, old) : old;
        if (more) now = apply(tag, Op{'x', pays, ""}, now);
        out.append(p + i, num - i);
        if (now != old) {
            out += std::to_string(now);
            changed++;
        } else out.append(p + num, j - num);
        i = j;
    }
    if (!changed || !fit(out, n, id)) return 0;
    memcpy(buf, out.data(), n);
    if (laps_set && find_op("race_limit_laps") == &laps) {
        char v[24];
        gt5_setting_str("GT5_RACE_LAPS", v, sizeof v);
        fprintf(stderr, "[events] %s: laps %s (GT5_RACE_LAPS)\n", id.c_str(), v);
    }
    if (g_log) {
        std::lock_guard<std::mutex> lk(g_said_mu);
        if (g_said.insert(id).second) fprintf(stderr, "[events] %s: %d number(s) changed\n", id.c_str(), changed);
    }
    return changed;
}

// Is there anything to change in an event file: a mod's events part, [laps] the setting or [hard] the prizes (a menu can change both).
extern "C" int gt5_modevents_wanted(void)
{
    std::call_once(g_once, collect);
    Op op{};
    return g_count > 0 || setting_laps(&op) || hard_prize() != 1.0 ? 1 : 0;
}

// [hard] The career's own races (rivals, the one-car run, traffic: gt5_career.cpp) stand behind an event's own after all of the
// above, with prizes of their own: the harder opponents are in them too, so they pay more too.
std::string gt5_hard_prizes(std::string races)
{
    const double pays = hard_prize();
    static const std::string mark = "<prize value=\"";
    for (size_t at = pays == 1.0 ? std::string::npos : races.find(mark); at != std::string::npos; at = races.find(mark, at)) {
        at += mark.size();
        const size_t end = races.find('"', at);
        if (end == std::string::npos) break;
        const long long was = strtoll(races.c_str() + at, nullptr, 10);
        if (was > 0) races.replace(at, end - at, std::to_string(apply("prize", Op{'x', pays, ""}, was)));
    }
    return races;
}

// How many event changes the mods that are on bring (0: none).
extern "C" int gt5_modevents_count(void)
{
    std::call_once(g_once, collect);
    return (int)g_count;
}
