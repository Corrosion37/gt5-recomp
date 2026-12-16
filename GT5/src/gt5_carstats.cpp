// Car stats: the "cars" part of GT5/mods/<name>/mod.json changes a car's numbers in the game's car database (the
// SpecDB, /specdb/<folder> in the game's volume) as the game reads them, so the car drives, and its spec sheet
// reads, with the new ones. Nothing in the game's files changes: with the mod off the car is as it always was.
//
//   "cars": {"_500_f_68": {"weight": 450, "power": "x1.5"}, "m3_04": {"CHASSIS+6:u16": 1400}}
//
// The keys are the game's car labels (its GENERIC_CAR table's; mods\car_labels.txt lists them once the database has
// been read; a mod that is on with an empty "cars" part is enough for that). The key "*" is every car: its fields go
// to each car that has no entry of its own for the same field (in any mod that is on). A value that is a number
// sets the field, "x1.5" multiplies it, "+20" / "-20" adds. Named fields:
//   weight  kg       CHASSIS (68-byte rows): +6, and +12 (a second copy; 0 in some cars, then left so)
//   power   PS       ENGINE (116-byte rows): +28 the figure the game shows; the torque curve scales with it, and
//                    the curve is what drives: 24 points of u16 kgfm x 100 from +34 (byte +87 says how many are
//                    used), at rpm / 100 in the bytes from +88 (power = torque x rpm / 716.2, which is what +28
//                    holds). Some race cars have 0 at +28: their figure is taken from the curve and +28 stays 0.
//   torque  kgfm     ENGINE: +30 (x 100) the figure; scales the same curve (0 in some race cars, as above)
//   rev_limit  rpm   ENGINE: +84 (/ 100), kept at or under +85 (the curve's last rpm); +112 (a second rpm, most
//                    likely the shift point, the same as +84 in most cars) follows it down, and up where it was equal
//   drag    Cd       CHASSIS: +44 (x 100), "0.30"; kept in 0.01..2.55
//   front_weight  %  CHASSIS: +34, the share of the weight on the front wheels; kept in 20..80
//   price   credits  GENERIC_CAR (47-byte rows): +8 u32, the dealer's price
// (worked out from the game's own rows, GT5_CARSTATS_LOG, against its spec sheets: Fiat 500 F '68 = 520 kg, 18 PS,
// 3.10 kgfm; the newer four from the game's code that reads the rows). Any other column can be named raw: "<table>+<byte offset>:<u8|s8|u16|s16|u32|s32|f32>", the table by
// its name (CHASSIS) or its labels' prefix (ch), the offset in the row as the game decodes it.
// A mod is on as gt5_modjson.h says (GT5_MOD_<NAME>, else its "default"); the launcher marks a player with one on
// in online parties, and in LAN play the name ends in "-mod" (tag_name).
// Two mods that change the same field of the same car: the one that comes first in the mods' order (gt5_modjson.h:
// the launcher's Mods page, top first) keeps it and the other's change is left out (logged); a car's own entry comes
// before "*" in any mod. (Before the order existed both changes were applied one after the other, in name order.)
//
// How: at build time scripts/ppu_native_patch.py gives the two functions of the game that hand out a row of a table
// (by row ID and by index; both decode the row into the caller's buffer) a hook (src/native/ppu_natives.txt, "hook:"
// lines, pinned to each release's lifted text, or to the game's own code where two copies of the game lift the same
// code to other text: North America 2.11). At load a line says whether both hooks are in this build (when a mod
// with a "cars" part is on). The first time the game reads a row, gt5_volread.cpp reads the
// database's files with the game's own file code (the game itself reads a table's labels only when it looks a row up
// by name), and this waits for them (at most 15 s): each table's name, row length and row IDs, and its labels (car
// label -> row ID). A table the game hands over is known by its row count, row length and row IDs (hashed); after
// the game decodes a row of it, the changes for that row are written into the caller's copy. A change is written
// once per copy: a copy that already holds what was written is left (the game may hand out the same buffer again).
// A release whose functions are not pinned gets no hook, and the cars are as they were.
//
// GT5_CARSTATS_LOG=1: every row the game reads, once ("[carstats] row CHASSIS len 68 id 0xB38: ..."), to work out
// columns. Windows only for now (the database is read by gt5_volread.cpp).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <math.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <tuple>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "gt5_modjson.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
#ifdef _WIN32
extern "C" int gt5_volread_specdb(void (*got)(const char*, const unsigned char*, unsigned), unsigned wait_ms);
#endif
extern "C" int gt5_modfiles_count(void);   // gt5_modfiles.cpp: how many mod files replace the game's own

// ---- which hooks of src/native/ppu_natives.txt are in this build ---------------------------------------------------
// scripts/ppu_native_patch.py adds to each lifted file it gives a hook or wrap a static initializer that calls
// gt5_ppu_hook_note before main. The list is zero-initialised data, so the order the files' initializers run in does
// not matter.
namespace {
struct HookNote { const char* name; unsigned addr; int how; };
HookNote g_hook_notes[64];
int g_hook_n;
}  // namespace

extern "C" int gt5_ppu_hook_note(const char* name, unsigned addr, int how)
{
    if (g_hook_n < (int)(sizeof g_hook_notes / sizeof g_hook_notes[0])) g_hook_notes[g_hook_n++] = {name, addr, how};
    return g_hook_n;
}

// The names of the hooks and wraps built in, in one line.
extern "C" void gt5_ppu_hook_list(char* out, size_t cap)
{
    size_t n = 0;
    if (cap) out[0] = 0;
    for (int i = 0; i < g_hook_n && n + 1 < cap; i++) {
        const int w = snprintf(out + n, cap - n, "%s%s", i ? " " : "", g_hook_notes[i].name);
        if (w < 0) break;
        n += (size_t)w;
    }
}

// 1 when the hook or wrap <name> is built in, with its address and how it was pinned (0 the lifted text, 1 the game's
// code); 0 when it is not.
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how)
{
    for (int i = 0; i < g_hook_n; i++)
        if (strcmp(g_hook_notes[i].name, name) == 0) {
            if (addr) *addr = g_hook_notes[i].addr;
            if (how) *how = g_hook_notes[i].how;
            return 1;
        }
    return 0;
}

namespace {

using gt5mod::JVal;

uint32_t be32(const unsigned char* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
uint32_t rd32(uint32_t a) { return be32(vm_base + a); }

std::string upper(std::string s)
{
    for (char& c : s) if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    return s;
}

enum Type : uint8_t { U8, S8, U16, S16, U32, S32, F32 };
const char* type_name(Type t)
{
    static const char* n[] = {"u8", "s8", "u16", "s16", "u32", "s32", "f32"};
    return n[t];
}
int type_size(Type t) { return t <= S8 ? 1 : t <= S16 ? 2 : 4; }

enum Kind : uint8_t { Raw, Weight, Power, Torque, RevLimit, Drag, FrontWeight, Price };
struct Named { const char* name; Kind kind; const char* table; uint32_t len; };   // len: the row layout it knows
const Named kNamed[] = {
    {"weight", Weight, "CHASSIS", 68},
    {"power", Power, "ENGINE", 116},
    {"torque", Torque, "ENGINE", 116},
    {"rev_limit", RevLimit, "ENGINE", 116},
    {"drag", Drag, "CHASSIS", 68},
    {"front_weight", FrontWeight, "CHASSIS", 68},
    {"price", Price, "GENERIC_CAR", 47},
};

struct Change {
    std::string mod, car, field;
    Kind kind = Raw;
    std::string table;        // as written: a table's name or its labels' prefix
    uint32_t off = 0;
    Type type = U16;
    uint32_t need_len = 0;    // a named field: only in rows this long (another layout: left out)
    char op = '=';            // '=' set, '*' multiply, '+' add
    double v = 0;
};

// A table of the database: from its .dbt (row count, row length, the hash of its IDs) and .idi (labels).
struct Table {
    std::string prefix;       // the labels' common start ("ch" for "ch__500_f_68_a"), "" none
    uint32_t count = 0, len = 0;
    uint64_t key = 0;         // 0: no .dbt seen
    std::unordered_map<std::string, uint32_t> ids;
};

std::shared_mutex g_mu;
std::vector<Change> g_changes;                                   // from the mods (fixed once read)
std::map<std::string, Table> g_db;                               // table name (upper case) -> table
std::unordered_map<uint64_t, std::string> g_bykey;               // key -> table name ("" two tables alike)
struct Seen { std::string name; uint32_t count, len, lo, hi; };
std::unordered_map<uint32_t, Seen> g_seen;                       // a table's data address -> which it is
std::unordered_map<std::string, std::vector<const Change*>> g_rows;   // "<TABLE>:<row id>" -> changes
std::atomic<bool> g_done{false};                                 // the database has been read (or never will be)
bool g_any, g_log;
bool g_want;   // a mod that is on has a "cars" part, perhaps empty: the database is read (mods\car_labels.txt)
int g_logged;

// A table's key: its row count, row length and row IDs (the head of the .dbt; the game reads its IDs from there too).
uint64_t table_key(const unsigned char* p, uint64_t size)
{
    if (size < 16 || be32(p) != 0x47544442u) return 0;   // "GTDB"
    const uint32_t count = be32(p + 8);
    if (16ull + 8ull * count > size) return 0;
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](uint32_t v) { for (int i = 0; i < 4; i++) h = (h ^ ((v >> (8 * i)) & 0xFF)) * 1099511628211ull; };
    mix(count);
    mix(be32(p + 12));
    for (uint32_t i = 0; i < count; i++) mix(be32(p + 16 + 8 * i));
    return h ? h : 1;
}

bool parse_value(const JVal& v, char* op, double* out)
{
    if (v.kind == JVal::Num) { *op = '='; *out = v.n; return true; }
    if (v.kind != JVal::Str || v.s.empty()) return false;
    const char c = v.s[0];
    const char* p = v.s.c_str() + ((c == 'x' || c == 'X' || c == '*' || c == '+') ? 1 : 0);
    char* e = nullptr;
    const double d = strtod(p, &e);
    if (!e || e == p || *e) return false;
    *op = (c == 'x' || c == 'X' || c == '*') ? '*' : (c == '+' || c == '-') ? '+' : '=';
    *out = d;
    return true;
}

// A name from kNamed, or "<table>+<offset>:<type>".
bool parse_field(const std::string& f, Change* c)
{
    for (const Named& k : kNamed)
        if (f == k.name) { c->kind = k.kind; c->table = k.table; c->need_len = k.len; return true; }
    const size_t plus = f.find('+'), colon = f.find(':');
    if (plus == std::string::npos || colon == std::string::npos || colon < plus || plus == 0) return false;
    c->kind = Raw;
    c->table = f.substr(0, plus);
    char* e = nullptr;
    const unsigned long o = strtoul(f.c_str() + plus + 1, &e, 0);
    if (!e || *e != ':' || o > 4096) return false;
    c->off = (uint32_t)o;
    const std::string t = f.substr(colon + 1);
    for (int i = 0; i <= F32; i++)
        if (t == type_name((Type)i)) { c->type = (Type)i; return true; }
    return false;
}

void read_mods()
{
    std::error_code ec;
    for (const auto& f : gt5mod::mod_folders()) {
        const auto mj = f / "mod.json";
        if (!std::filesystem::is_regular_file(mj, ec)) continue;
        JVal doc;
        if (!gt5mod::read_json(mj, &doc)) continue;   // gt5_moddata.cpp says so
        const JVal* cars = doc.get("cars");
        if (!cars || cars->kind != JVal::Obj) continue;
        const JVal* nm = doc.get("name");
        const std::string folder = f.filename().string();
        const std::string name = nm && nm->kind == JVal::Str && !nm->s.empty() ? nm->s : folder;
        std::string env;
        if (!gt5mod::mod_on(name, doc, &env)) {
            fprintf(stderr, "[carstats] %s off (%s)\n", name.c_str(), env.c_str());
            continue;
        }
        g_want = true;
        size_t n = 0;
        for (const auto& car : cars->obj) {
            if (car.second.kind != JVal::Obj) continue;
            for (const auto& fv : car.second.obj) {
                Change c;
                c.mod = name; c.car = car.first; c.field = fv.first;
                if (!parse_field(fv.first, &c) || !parse_value(fv.second, &c.op, &c.v)) {
                    fprintf(stderr, "[carstats] %s: %s: \"%s\" is not a field and value this knows (left out)\n",
                            name.c_str(), car.first.c_str(), fv.first.c_str());
                    continue;
                }
                g_changes.push_back(c);
                n++;
            }
        }
        fprintf(stderr, "[carstats] %s on: %zu change(s) to %zu car(s) (%s)\n", name.c_str(), n, cars->obj.size(),
                env.c_str());
    }
    g_any = !g_changes.empty();
}

// ---- the database's files, as gt5_volread.cpp reads them ----------------------------------------------------------
void take_labels(Table& t, const unsigned char* p, unsigned size)
{
    if (size < 16 || be32(p) != 0x47544944u) return;   // "GTID"
    const uint32_t n = be32(p + 4);
    if (16ull + 8ull * n > size) return;
    const uint64_t base = 16ull + 8ull * n;
    std::unordered_map<std::string, uint32_t> prefixes;
    for (uint32_t i = 0; i < n; i++) {
        const uint64_t so = base + be32(p + 16 + 8 * i);
        if (so + 2 > size) return;
        const uint32_t l = (uint32_t)(p[so] << 8 | p[so + 1]);
        if (so + 2 + l > size) return;
        std::string label((const char*)p + so + 2, l);
        while (!label.empty() && label.back() == 0) label.pop_back();
        const size_t us = label.find('_');
        if (us != std::string::npos && us > 0) prefixes[label.substr(0, us)]++;
        t.ids[label] = be32(p + 20 + 8 * i);
    }
    for (const auto& kv : prefixes)
        if (kv.second * 20 >= n * 19) t.prefix = kv.first;   // 95 % of the labels share it
}

// mods\car_labels.txt: every car label of this game, for writing a mod.
void write_labels()
{
    auto it = g_db.find("GENERIC_CAR");
    if (it == g_db.end() || it->second.ids.empty()) return;
    std::vector<std::string> l;
    for (const auto& kv : it->second.ids) l.push_back(kv.first);
    std::sort(l.begin(), l.end());
    std::string s = "# The car labels of this game (its GENERIC_CAR table), for the \"cars\" part of a mod.json.\n";
    for (const auto& x : l) s += x + "\n";
    std::string old;
    if (gt5mod::read_file("mods/car_labels.txt", &old) && old == s) return;
    if (FILE* f = fopen("mods/car_labels.txt", "wb")) {
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
    }
}

// Every file read: tie the changes to rows (under the write lock).
void finish()
{
    std::unordered_map<std::string, std::string> alias;   // prefix -> table ("" two tables share it)
    for (const auto& kv : g_db) {
        if (kv.second.prefix.empty()) continue;
        auto a = alias.find(kv.second.prefix);
        if (a == alias.end()) alias[kv.second.prefix] = kv.first;
        else a->second.clear();
    }
    size_t rows = 0, left = 0;
    // The table a change names: its name, or its labels' prefix. nullptr: not in this game, or another layout.
    auto table_of = [&](const Change& c, std::string* name) -> const Table* {
        *name = upper(c.table);
        if (!g_db.count(*name)) {
            auto al = alias.find(c.table);
            *name = al != alias.end() ? al->second : "";
        }
        auto t = g_db.find(*name);
        if (name->empty() || t == g_db.end() || !t->second.key) {
            fprintf(stderr, "[carstats] %s: %s: no table \"%s\" in this game (left out)\n", c.mod.c_str(), c.car.c_str(),
                    c.table.c_str());
            return nullptr;
        }
        if (c.need_len && t->second.len != c.need_len) {
            fprintf(stderr, "[carstats] %s: %s: this game's %s rows are not the layout \"%s\" knows (left out)\n",
                    c.mod.c_str(), c.car.c_str(), name->c_str(), c.field.c_str());
            return nullptr;
        }
        return &t->second;
    };
    // A car's own row in a table: "<prefix>_<car>_a", "<prefix>_<car>", or the label as it is.
    auto row_of = [](const Table& t, const std::string& car) {
        const auto& ids = t.ids;
        const std::string& pre = t.prefix;
        auto it = pre.empty() ? ids.end() : ids.find(pre + "_" + car + "_a");
        if (it == ids.end() && !pre.empty()) it = ids.find(pre + "_" + car);
        if (it == ids.end()) it = ids.find(car);   // a row label given whole
        return it;
    };
    // [order] "<TABLE>:<row id>:<field>" -> the mod whose change it is. g_changes are in the mods' order (gt5_modjson.h):
    // where two mods change the same value of the same car, the first keeps it and the other's change is left out;
    // a car's own entry (in any mod) comes before "*" (in any mod).
    std::unordered_map<std::string, std::string> own, star;
    size_t dropped = 0;
    for (const Change& c : g_changes) {
        if (c.car == "*") continue;
        std::string name;
        const Table* t = table_of(c, &name);
        if (!t) { left++; continue; }
        auto it = row_of(*t, c.car);
        if (it == t->ids.end()) {
            fprintf(stderr, "[carstats] %s: no %s row for car \"%s\" in this game (left out)\n", c.mod.c_str(),
                    name.c_str(), c.car.c_str());
            left++;
            continue;
        }
        const std::string key = name + ":" + std::to_string(it->second);
        auto taken = own.find(key + ":" + c.field);
        if (taken != own.end()) {
            if (taken->second != c.mod)
                fprintf(stderr, "[carstats] %s: %s %s left out: the mod %s changes it too, and comes first\n",
                        c.mod.c_str(), c.car.c_str(), c.field.c_str(), taken->second.c_str());
            dropped++;
            continue;
        }
        g_rows[key].push_back(&c);
        own[key + ":" + c.field] = c.mod;
        rows++;
    }
    // "*": every car of the game's car list that has no entry of its own for the field.
    auto cars = g_db.find("GENERIC_CAR");
    for (const Change& c : g_changes) {
        if (c.car != "*") continue;
        std::string name;
        const Table* t = table_of(c, &name);
        if (!t) { left++; continue; }
        if (cars == g_db.end() || cars->second.ids.empty()) {
            fprintf(stderr, "[carstats] %s: * %s: this game's car list was not read (left out)\n", c.mod.c_str(),
                    c.field.c_str());
            left++;
            continue;
        }
        size_t n = 0, other = 0;
        std::string first;
        for (const auto& car : cars->second.ids) {
            auto it = row_of(*t, car.first);
            if (it == t->ids.end()) continue;
            const std::string key = name + ":" + std::to_string(it->second);
            if (own.count(key + ":" + c.field)) continue;
            auto taken = star.find(key + ":" + c.field);
            if (taken != star.end()) {   // another mod's "*" for this field came first
                if (taken->second != c.mod) { other++; if (first.empty()) first = taken->second; }
                continue;
            }
            star[key + ":" + c.field] = c.mod;
            g_rows[key].push_back(&c);
            n++;
        }
        fprintf(stderr, "[carstats] %s: * %s: %zu car(s)\n", c.mod.c_str(), c.field.c_str(), n);
        if (other)
            fprintf(stderr, "[carstats] %s: * %s left out for %zu car(s): the mod %s changes it for every car too, and "
                            "comes first\n", c.mod.c_str(), c.field.c_str(), other, first.c_str());
        rows++;
    }
    fprintf(stderr, "[carstats] %zu table(s) known; %zu change(s) ready, %zu left out", g_db.size(), rows, left);
    if (dropped) fprintf(stderr, ", %zu left to a mod that comes first", dropped);
    fprintf(stderr, "\n");
    write_labels();
}

void got_file(const char* path, const unsigned char* p, unsigned size)
{
    std::unique_lock<std::shared_mutex> lk(g_mu);
    if (!path) {   // the end
        finish();
        g_done = true;
        return;
    }
    std::string file = path;
    const size_t sl = file.rfind('/');
    if (sl != std::string::npos) file = file.substr(sl + 1);
    if (file.size() < 5) return;
    const std::string ext = file.substr(file.size() - 4), name = upper(file.substr(0, file.size() - 4));
    Table& t = g_db[name];
    if (ext == ".dbt") {
        if (size < 16 || be32(p) != 0x47544442u) return;
        t.count = be32(p + 8);
        t.len = be32(p + 12);
        t.key = table_key(p, size);
        if (!t.key) return;
        auto it = g_bykey.find(t.key);
        if (it == g_bykey.end()) g_bykey[t.key] = name;
        else if (it->second != name) it->second.clear();   // two tables alike: neither is changed
    } else if (ext == ".idi") {
        take_labels(t, p, size);
    }
}

// The database, once: the first row the game reads waits for it.
void read_db()
{
    static std::once_flag once;
    std::call_once(once, [] {
#ifdef _WIN32
        fprintf(stderr, "[carstats] the game reads its first car database row: the database is read now (at most "
                        "15 s)\n");
        if (gt5_volread_specdb(got_file, 15000) < 0) g_done = true;   // not read: the cars stay as they are
#else
        fprintf(stderr, "[carstats] car stats work in the Windows build only for now: the cars are as they were\n");
        g_done = true;
#endif
    });
}

// Which table starts at data ("" not one of the database's, or not known yet).
std::string table_name(uint32_t data, uint32_t count, uint32_t len)
{
    const uint32_t lo = count ? rd32(data + 0x10) : 0, hi = count ? rd32(data + 0x10 + 8 * (count - 1)) : 0;
    {
        std::shared_lock<std::shared_mutex> lk(g_mu);
        auto it = g_seen.find(data);
        if (it != g_seen.end() && it->second.count == count && it->second.len == len && it->second.lo == lo &&
            it->second.hi == hi)
            return it->second.name;
    }
    if (!g_done) return "";
    const uint64_t key = table_key(vm_base + data, 16ull + 8ull * count);
    std::unique_lock<std::shared_mutex> lk(g_mu);
    auto k = g_bykey.find(key);
    const std::string name = k != g_bykey.end() ? k->second : "";
    g_seen[data] = {name, count, len, lo, hi};
    return name;
}

double get(uint32_t a, Type t)
{
    const uint8_t* p = vm_base + a;
    switch (t) {
    case U8: return p[0];
    case S8: return (int8_t)p[0];
    case U16: return (uint16_t)(p[0] << 8 | p[1]);
    case S16: return (int16_t)(p[0] << 8 | p[1]);
    case U32: return (double)rd32(a);
    case S32: return (double)(int32_t)rd32(a);
    case F32: { const uint32_t u = rd32(a); float f; memcpy(&f, &u, 4); return f; }
    }
    return 0;
}

void put(uint32_t a, Type t, double v)
{
    uint8_t* p = vm_base + a;
    auto clampi = [&](double lo, double hi) { return v < lo ? lo : v > hi ? hi : floor(v + 0.5); };
    switch (t) {
    case U8: p[0] = (uint8_t)clampi(0, 255); break;
    case S8: p[0] = (uint8_t)(int8_t)clampi(-128, 127); break;
    case U16: { const uint16_t u = (uint16_t)clampi(0, 65535); p[0] = u >> 8; p[1] = u & 0xFF; break; }
    case S16: { const uint16_t u = (uint16_t)(int16_t)clampi(-32768, 32767); p[0] = u >> 8; p[1] = u & 0xFF; break; }
    case U32: { const uint32_t u = __builtin_bswap32((uint32_t)clampi(0, 4294967295.0)); memcpy(p, &u, 4); break; }
    case S32: { const uint32_t u = __builtin_bswap32((uint32_t)(int32_t)clampi(-2147483648.0, 2147483647.0)); memcpy(p, &u, 4); break; }
    case F32: { const float f = (float)v; uint32_t u; memcpy(&u, &f, 4); u = __builtin_bswap32(u); memcpy(p, &u, 4); break; }
    }
}

double apply_op(const Change& c, double was) { return c.op == '*' ? was * c.v : c.op == '+' ? was + c.v : c.v; }

// What a change wrote, per (change, copy, column): a copy that already holds it is not changed again.
std::mutex g_wm;
std::map<std::tuple<const Change*, uint32_t, uint32_t>, std::pair<double, double>> g_wrote;   // -> (was, now)

// One column: now_of(what is there) written once to this copy. Returns the value now there.
template <class F>
double one_as(const Change& c, uint32_t out, uint32_t off, Type t, F now_of, double* was_out)
{
    const uint32_t a = out + off;
    const double cur = get(a, t);
    std::lock_guard<std::mutex> lk(g_wm);
    auto& w = g_wrote[{&c, out, off}];
    if (w.first != w.second && cur == w.second) { *was_out = w.first; return cur; }   // already written
    put(a, t, now_of(cur));
    w = {cur, get(a, t)};
    *was_out = cur;
    return w.second;
}

// One column: the change applied once to this copy.
double one(const Change& c, uint32_t out, uint32_t off, Type t, double* was_out)
{
    return one_as(c, out, off, t, [&](double cur) { return apply_op(c, cur); }, was_out);
}

// The engine's figure from its torque curve: the most torque (kgfm), or the most torque x rpm / 716.2 (PS).
double curve_figure(uint32_t out, bool power)
{
    uint32_t n = vm_base[out + 87];
    if (n < 1 || n > 24) n = 24;
    double best = 0;
    for (uint32_t i = 0; i < n; i++) {
        const double t = get(out + 34 + 2 * i, U16) / 100.0;
        const double v = power ? t * vm_base[out + 88 + i] * 100.0 / 716.2 : t;
        if (v > best) best = v;
    }
    return best;
}

void apply(const Change& c, uint32_t out, uint32_t len)
{
    double was = 0, now = 0;
    switch (c.kind) {
    case Raw:
        if (c.off + type_size(c.type) > len) return;
        now = one(c, out, c.off, c.type, &was);
        break;
    case Weight: {
        now = one(c, out, 6, U16, &was);
        double w2;
        if (get(out + 12, U16) != 0) one(c, out, 12, U16, &w2);   // the second copy, where the car has one
        break;
    }
    case Power:
    case Torque: {
        // The game drives by the curve alone (it copies all 24 points and their rpm bytes); +28 and +30 are what it
        // shows. A figure that is 0 (some race cars) is taken from the curve instead, and stays 0.
        const uint32_t anchor = c.kind == Power ? 28 : 30;
        const double scale = c.kind == Power ? 1.0 : 100.0;
        const bool shown = get(out + anchor, U16) != 0;
        const double cur = shown ? get(out + anchor, U16) / scale : curve_figure(out, c.kind == Power);
        if (cur <= 0) return;
        std::lock_guard<std::mutex> lk(g_wm);
        auto& w = g_wrote[{&c, out, anchor}];
        if (w.first != w.second && cur == w.second) { was = w.first; now = cur; break; }   // already written
        double target = apply_op(c, cur);
        if (target < 0) target = 0;
        const double f = target / cur;
        for (uint32_t i = 0; i < 24; i++) put(out + 34 + 2 * i, U16, get(out + 34 + 2 * i, U16) * f);
        if (c.kind == Power) {
            put(out + 30, U16, get(out + 30, U16) * f);
            if (shown) put(out + 28, U16, target);
        } else {
            put(out + 28, U16, get(out + 28, U16) * f);
            if (shown) put(out + 30, U16, target * 100.0);
        }
        was = cur;
        now = shown ? get(out + anchor, U16) / scale : curve_figure(out, c.kind == Power);
        w = {was, now};
        break;
    }
    case RevLimit: {
        // +84 the limiter, +85 the curve's last rpm (the game's top rpm is the larger of +85 and +84 + 200 rpm: past
        // +85 there is no curve), +112 a second rpm that is never above +84 in the game's own cars but one.
        const double top = get(out + 85, U8), lim0 = get(out + 84, U8);
        now = one_as(c, out, 84, U8, [&](double cur) {
            double v = floor(apply_op(c, cur * 100.0) / 100.0 + 0.5);
            if (top > 0 && v > top) v = top;
            return v < 10 ? 10 : v;
        }, &was);
        const double lim = now;
        double w2;
        one_as(c, out, 112, U8, [&](double cur) { return cur >= lim0 || cur > lim ? lim : cur; }, &w2);
        was *= 100.0;
        now *= 100.0;
        break;
    }
    case Drag:
        now = one_as(c, out, 44, U8, [&](double cur) {
            const double v = floor(apply_op(c, cur / 100.0) * 100.0 + 0.5);
            return v < 1 ? 1 : v;
        }, &was) / 100.0;
        was /= 100.0;
        break;
    case FrontWeight:
        now = one_as(c, out, 34, U8, [&](double cur) {
            const double v = apply_op(c, cur);
            return v < 20 ? 20 : v > 80 ? 80 : v;
        }, &was);
        break;
    case Price:
        now = one_as(c, out, 8, U32, [&](double cur) {
            const double v = apply_op(c, cur);
            return v < 0 ? 0 : v > 999999999.0 ? 999999999.0 : v;
        }, &was);
        break;
    }
    static std::mutex tm;
    static std::unordered_map<const Change*, bool> told;   // once per change
    bool first;
    {
        std::lock_guard<std::mutex> tl(tm);
        first = !told[&c];
        told[&c] = true;
    }
    if (first) fprintf(stderr, "[carstats] %s: %s %s %g -> %g\n", c.mod.c_str(), c.car.c_str(), c.field.c_str(), was, now);
}

void row_hook(ppu_context* ctx, uint32_t table, uint32_t key, uint32_t out, bool by_index)
{
    if (!g_any && !g_want && !g_log) return;
    if (!vm_base || table < 0x10000 || out < 0x10000) return;
    const uint32_t data = rd32(table + 4);
    if (data < 0x10000 || rd32(data) != 0x47544442u) return;   // "GTDB"
    const uint32_t count = rd32(data + 8), len = rd32(data + 12);
    if (!count || count > 200000 || !len || len > 4096) return;
    uint32_t id = key;
    if (by_index) {
        if (key >= count) return;
        id = rd32(data + 0x10 + 8 * key);
    } else if ((uint32_t)ctx->gpr[3] == 0) {
        return;   // not found: nothing was written
    }
    if (g_any || g_want) read_db();
    const std::string name = table_name(data, count, len);
    if (g_log && g_logged < 4000) {
        static std::mutex lm;
        static std::unordered_map<uint64_t, bool> seen;
        std::lock_guard<std::mutex> lk(lm);
        if (!seen[(uint64_t)data << 32 | id]) {
            seen[(uint64_t)data << 32 | id] = true;
            std::string hex;
            char b[4];
            for (uint32_t i = 0; i < len; i++) { snprintf(b, sizeof b, "%02X", vm_base[out + i]); hex += b; }
            fprintf(stderr, "[carstats] row %s len %u id 0x%X: %s\n", name.empty() ? "?" : name.c_str(), len, id,
                    hex.c_str());
            g_logged++;
        }
    }
    if (!g_any || name.empty()) return;
    std::shared_lock<std::shared_mutex> lk(g_mu);
    auto it = g_rows.find(name + ":" + std::to_string(id));
    if (it == g_rows.end()) return;
    for (const Change* c : it->second) {
        if (c->need_len && c->need_len != len) continue;
        apply(*c, out, len);
    }
}

// In LAN play (and online parties, which play over it) a player whose cars have changed stats shows it: the PS3 user
// name, and the online name made from it, end in "-mod" (at most 16 characters in all, as online names are).
void tag_name()
{
    const char* l = getenv("GT5_LAN");
    if (!(l && atoi(l) != 0)) return;
    const char* u = getenv("PS3_USER_NAME");
    std::string base = u && *u ? u : "Player";
    if (base.size() >= 4 && base.compare(base.size() - 4, 4, "-mod") == 0) return;   // already (the launcher's)
    size_t cut = base.size() < 12 ? base.size() : 12;
    while (cut > 0 && cut < base.size() && ((unsigned char)base[cut] & 0xC0) == 0x80) cut--;   // whole characters
    base.resize(cut);
    while (!base.empty() && base.back() == ' ') base.pop_back();
    const std::string name = base + "-mod";
#ifdef _WIN32
    _putenv_s("PS3_USER_NAME", name.c_str());
#else
    setenv("PS3_USER_NAME", name.c_str(), 1);
#endif
    fprintf(stderr, "[mods] LAN play with mods that change the cars or the game's files: your name shows as \"%s\"\n",
            name.c_str());
}

// At load, when a car-stats mod is on: whether the game's two row functions have their hooks in this build
// (scripts/ppu_native_patch.py leaves a hook out when this copy's function is not the one it was pinned on; the build
// log's "[ppu-native]" lines say which). Without them nothing here runs: the cars are as they were and
// mods\car_labels.txt is not written.
void hooks_said()
{
#ifdef _WIN32
    unsigned a_id = 0, a_ix = 0;
    int how_id = 0, how_ix = 0;
    const bool id = gt5_ppu_hook_in_build("specdb_row_id", &a_id, &how_id) != 0;
    const bool ix = gt5_ppu_hook_in_build("specdb_row_index", &a_ix, &how_ix) != 0;
    if (id && ix)
        fprintf(stderr, "[carstats] the car database hooks are in this build (rows by ID 0x%08X, by index 0x%08X; "
                        "pinned by %s)\n", a_id, a_ix, how_id || how_ix ? "the game's code" : "the lifted text");
    else
        fprintf(stderr, "[carstats] the car database hooks are %s in this build for this copy of the game: car-stats "
                        "mods change nothing and mods\\car_labels.txt is not written (the build log's \"[ppu-native]\" "
                        "lines say why)\n", id || ix ? "only partly" : "not");
#endif
}

void carstats_loaded()
{
    const char* c = getenv("GT5_COLLECT");
    if (c && atoi(c) != 0) return;   // the collect pass drives no car
    const char* l = getenv("GT5_CARSTATS_LOG");
    g_log = l && atoi(l) != 0;
    read_mods();
    if (g_want || g_log) hooks_said();
    if (g_any || gt5_modfiles_count() > 0) tag_name();   // gt5_modfiles.cpp: a mod's files replace the game's own
}

const int s_registered = (ps3_on_loaded(carstats_loaded), 0);

}  // namespace

// A row handed out by row ID (r3 table, r4 row ID, r5 the caller's buffer; result: the row's length, 0 = no such row).
extern "C" void gt5_hook_specdb_row_id(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    row_hook(ctx, (uint32_t)r3, (uint32_t)r4, (uint32_t)r5, false);
}

// A row handed out by index (r3 table, r4 index, r5 the caller's buffer).
extern "C" void gt5_hook_specdb_row_index(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    row_hook(ctx, (uint32_t)r3, (uint32_t)r4, (uint32_t)r5, true);
}
