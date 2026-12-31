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
//                    A curve too strong for those 16 bits: see [bigcurve]. At most 65,535 PS, +28's own limit.
//   torque  kgfm     ENGINE: +30 (x 100) the figure; scales the same curve (0 in some race cars, as above)
//   rev_limit  rpm   ENGINE: +84 (/ 100), kept at or under +85 (the curve's last rpm); +112 (a second rpm, most
//                    likely the shift point, the same as +84 in most cars) follows it down, and up where it was equal
//   drag    Cd       CHASSIS: +44 (x 100), "0.30"; kept in 0.01..2.55
//   front_weight  %  CHASSIS: +34, the share of the weight on the front wheels; kept in 20..80
//   price   credits  GENERIC_CAR (47-byte rows): +8 u32, the dealer's price
//   gear1 .. gear8   GEAR (45-byte rows): +0, +2, ... u16 x 1000, the ratios of the gearbox the car comes with
//                    ("gear4": 0.875). Only where the row holds a ratio: a gearbox whose ratios the game works out
//                    itself (a customizable one, most race cars') has 0 there and is left alone.
//   final_drive      GEAR: +28 (x 1000), the final drive the car starts with; +24 and +26, the least and most the
//                    tuning screen allows, are widened to take it in. Goes to every gearbox of the car: the one it
//                    comes with (row "_a") and the close, super-close and customizable ones of the tuning shop
//                    ("_b", "_c", "_d"). Kept at 0.1 or more.
//   gear_max_speed  km/h  GEAR: +39 (in 10 km/h), the top of the Max Speed setting of a gearbox whose ratios the
//                    game works out from it (byte +37 is 1; +38 is the setting's low end, +40 where it starts).
//                    Every such gearbox of the car; kept between the low end and 2550.
//                    (GEAR worked out from the game's rows: Fiat 500 F '68 = 3.700 / 2.067 / 1.300 / 0.875, final
//                    5.125; the customizable gearboxes' three bytes are 240-480-410 for the Veyron, 220-460-330 for
//                    the 458 Italia. Not yet seen at work in a race.)
//   engine  a car    ENGINE: the whole row becomes that car's (its label: "engine": "gt_r_v_spec_ii_n1_94"), so the
//                    car drives with the other car's engine: its torque curve, rev limit, the figures and engine
//                    texts the game shows, and its engine sound (the row's first word, below). Any row layout: the
//                    two rows are of the same table. The car's own tuning parts (power stages, turbo kits, which
//                    the game applies as percentages) still apply on top, and so do power / torque / rev_limit
//                    changes of any mod (the swap is applied first). The turbo the other car comes with, or none, goes
//                    with it ([turbo]): the boost gauge and the sound of the blow-off valve.
//   gearbox  a car   GEAR: that car's gearbox (its ratios, final drive and Max Speed range: +0..+40; +41 on belongs to the
//                    tuning shop's part and stays), each of the car's gearboxes from the other car's of the same kind
//                    ("_a" the one it comes with, "_b" "_c" "_d" the shop's); one the other car hasn't is left as it is.
//                    With "engine": an engine that makes its power at 8,000 rpm is no faster in a car geared for 5,000.
//   engine_sound  a car  ENGINE: +0 u32 becomes that car's: the engine sound number. With "engine", the car's
//                    own label keeps its own sound; alone, it changes only the sound. From the game's code (1.00
//                    0x53C3C8, 2.11 0x499948): the sound number a car is built with is this word of the car's
//                    ENGINE row, read through the row-by-ID function hooked here (MCarParameter getSoundID; the
//                    race car's sound data takes it at 1.00 0x331940); the sound files are carsound/engine/<number>.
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
// [grip] The tyre grip settings (GT5_GRIP_*, gt5_grip.cpp) are changes of their own to TIRECOMPOUND+1 (the grip level),
// added after the mods' (a mod that changes the same compound comes first), and applied only while gt5_grip_now()
// says so (the race last entered is not a time or drift trial).
//
// [bigcurve] A point of the curve is 16 bits: at most 655.34 kgfm, about 5,900 PS at 6,500 rpm (65535 is the game's
// "no value": the engine's set-up reads it as -0.01 kgfm, so a curve clamped there gave 0 PS and a car that doesn't
// move). The set-up (Europe 1.00 0x0055EA40, 2.11 0x004BE604) is the only reader of the curve in the car's data
// (24 points at +0xD8), and works in floats from there: point x 0.01 x the car's power ratio (+0x108, permille) x its
// tuning parts x 9.8. So a stronger curve is written divided by one factor, which keeps its shape, and the set-up's
// wrap (wrap:engine_setup) puts that factor on the power ratio while the set-up runs: the car drives with, and the
// tuning screens show, the full numbers. The car's data is known by its curve's 24 points, wherever the game copied it.
// Without the wrap in the build the curve is held to 655.34 kgfm at its strongest point, its shape kept.
//
// GT5_CARSTATS_LOG=1: every row the game reads, once ("[carstats] row CHASSIS len 68 id 0xB38: ..."), to work out
// columns. Windows only for now (the database is read by gt5_volread.cpp).
// [carlist] [lists] For the launcher's windows the game writes, from the player's own disc, mods\car_labels.txt,
// car_codes.txt, car_colours.txt, car_specs.txt and car_facts.txt (the cars by name, with all their figures) and
// mods\pictures.pak (gt5_volread.cpp: a photo of each car, a map and a photo of each track): beside the first start of
// each copy of the game, and again when its files changed (each ends with the line that says which files it was made
// from, see carlist_current). The launcher has the pass without a window make them when it needs them before that.
// GT5_CAR_LIST=0: never.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <math.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include <algorithm>
#include <atomic>
#include <map>
#include <tuple>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "gt5_modjson.h"
#include "gt5_specdb_rows.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
#ifdef _WIN32
extern "C" int gt5_volread_specdb(void (*got)(const char*, const unsigned char*, unsigned), unsigned wait_ms);
extern "C" void gt5_volread_specdb_more(int on);
extern "C" size_t gt5_volread_files_line(char* out, size_t cap);   // [carlist] which game files the database is from
extern "C" int gt5_volread_pictures_there(const char* from);       // [lists] mods\pictures.pak is made from these files
#endif
extern "C" int gt5_modfiles_count(void);   // gt5_modfiles.cpp: how many mod files replace the game's own
extern "C" void gt5_modfiles_sound(unsigned id);   // [swapsound] an engine sound another car gets
extern "C" int gt5_grip_rows(const char** labels, int* pct, const char** keys, int max);   // [grip] gt5_grip.cpp
extern "C" int gt5_grip_now(void);

// ---- which hooks of src/native/ppu_natives.txt are in this build ---------------------------------------------------
// scripts/ppu_native_patch.py adds to each lifted file it gives a hook or wrap a static initializer that calls
// gt5_ppu_hook_note before main. The list is zero-initialised data, so the order the files' initializers run in does
// not matter.
namespace {
struct HookNote { const char* name; unsigned addr; int how; };
HookNote g_hook_notes[256];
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

enum Kind : uint8_t { Raw, Weight, Power, Torque, RevLimit, Drag, FrontWeight, Price, Engine, EngineSound, Gear, FinalDrive,
                      GearMaxSpeed, Gearbox };
struct Named { const char* name; Kind kind; const char* table; uint32_t len; };   // len: the row layout it knows
const Named kNamed[] = {
    {"weight", Weight, "CHASSIS", 68},
    {"power", Power, "ENGINE", 116},
    {"torque", Torque, "ENGINE", 116},
    {"rev_limit", RevLimit, "ENGINE", 116},
    {"drag", Drag, "CHASSIS", 68},
    {"front_weight", FrontWeight, "CHASSIS", 68},
    {"price", Price, "GENERIC_CAR", 47},
    {"final_drive", FinalDrive, "GEAR", 45},
    {"gear_max_speed", GearMaxSpeed, "GEAR", 45},
    {"engine", Engine, "ENGINE", 0},              // any layout: a whole row of the same table
    {"engine_sound", EngineSound, "ENGINE", 0},   // +0 u32 (rows of at least 4 bytes)
    {"gearbox", Gearbox, "GEAR", 45},
};
bool by_car(Kind k) { return k == Engine || k == EngineSound || k == Gearbox; }   // the value is a car label
bool every_gearbox(Kind k) { return k == FinalDrive || k == GearMaxSpeed || k == Gearbox; }   // each of the car's GEAR rows

struct Change {
    std::string mod, car, field;
    Kind kind = Raw;
    std::string table;        // as written: a table's name or its labels' prefix
    uint32_t off = 0;
    Type type = U16;
    uint32_t need_len = 0;    // a named field: only in rows this long (another layout: left out)
    char op = '=';            // '=' set, '*' multiply, '+' add
    double v = 0;
    std::string from;         // engine / engine_sound: the car whose engine row it takes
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
std::map<std::string, gt5specdb::Dbt> g_src;                     // ENGINE, CHASSIS, DRIVETRAIN: rows decoded here
std::unordered_map<const Change*, std::vector<uint8_t>> g_donor;   // engine / engine_sound: the other car's row
std::map<std::pair<const Change*, uint32_t>, std::vector<uint8_t>> g_boxes;   // gearbox: the other car's row for each of the car's
std::atomic<bool> g_done{false};                                 // the database has been read (or never will be)
bool g_any, g_log;
bool g_want;   // a mod that is on has a "cars" part, perhaps empty: the database is read (mods\car_labels.txt)
bool g_drive_mod;   // [lapfile] a mod that is on changes more than a price or an engine's sound (set once at load)
int g_logged;
// [carlist] "# Made from the game's files: files <...>\n" (gt5_volread.cpp's files line), set at load when the
// database may be read; "" when it can't be told (not Windows, no executable or volume found, or a mod's files
// replace game files this start). The last line of car_codes.txt and car_colours.txt.
std::string g_from;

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
    if (f.size() == 5 && f.compare(0, 4, "gear") == 0 && f[4] >= '1' && f[4] <= '8') {   // gear1 .. gear8
        c->kind = Gear; c->table = "GEAR"; c->need_len = 45; c->off = 2u * (uint32_t)(f[4] - '1'); c->type = U16;
        return true;
    }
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
        const std::string folder = gt5mod::name_of(f);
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
                const bool label = parse_field(fv.first, &c) && by_car(c.kind);
                if (label && fv.second.kind == JVal::Str && !fv.second.s.empty()) c.from = fv.second.s;
                if (label ? c.from.empty() : !parse_field(fv.first, &c) || !parse_value(fv.second, &c.op, &c.v)) {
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

// [grip] The tyre grip settings as changes: "TIRECOMPOUND+1:u8" times the percent, for each compound row of the families
// set (gt5_grip.cpp; none in LAN play, with ghost sharing, or without the race-entry wrap). Their mod name starts with
// kGripMod: row_hook applies them only while gt5_grip_now() says so.
const char kGripMod[] = "tyre grip";
void grip_add()
{
    const char* label[16];
    const char* key[16];
    int pct[16];
    const int n = gt5_grip_rows(label, pct, key, 16);
    for (int i = 0; i < n; i++) {
        Change c;
        c.mod = std::string(kGripMod) + " (" + key[i] + ")";
        c.car = label[i];
        c.field = "TIRECOMPOUND+1:u8";
        if (!parse_field(c.field, &c)) continue;
        c.op = '*';
        c.v = pct[i] / 100.0;
        g_changes.push_back(c);
    }
    if (n) g_want = true;
    g_any = !g_changes.empty();
}
bool is_grip(const Change& c) { return c.mod.compare(0, sizeof kGripMod - 1, kGripMod) == 0; }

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

// [carlist] mods\car_codes.txt: every car label with its number (its GENERIC_CAR row ID, which the save's garage and
// the game's db\system.db call car_code), for the launcher's Car collection window (scripts\save_tracker.py): the
// game's prize, used car and gift lists name a car by its label, the garage and its car list by this number.
// Written with car_labels.txt, and with GT5_CAR_LIST=1 (the database is then read for this alone).
void write_codes()
{
    auto it = g_db.find("GENERIC_CAR");
    if (it == g_db.end() || it->second.ids.empty()) return;
    std::vector<std::pair<std::string, uint32_t>> l(it->second.ids.begin(), it->second.ids.end());
    std::sort(l.begin(), l.end());
    std::string s = "# The cars of this game (its GENERIC_CAR table): label, a tab, its number (car_code in the save's\n"
                    "# garage and in db\\system.db). Written by the game when it reads its car database.\n";
    for (const auto& x : l) s += x.first + "\t" + std::to_string(x.second) + "\n";
    s += g_from;   // last: a file cut short has no such line, so it is written again
    std::string old;
    if (gt5mod::read_file("mods/car_codes.txt", &old) && old == s) return;
    if (FILE* f = fopen("mods/car_codes.txt", "wb")) {
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
        fprintf(stderr, "[carlist] mods\\car_codes.txt written: %zu cars\n", l.size());
    }
}

// A car's own row in a table: "<prefix>_<car>_a", "<prefix>_<car>", or the label as it is.
std::unordered_map<std::string, uint32_t>::const_iterator row_of(const Table& t, const std::string& car)
{
    const auto& ids = t.ids;
    const std::string& pre = t.prefix;
    auto it = pre.empty() ? ids.end() : ids.find(pre + "_" + car + "_a");
    if (it == ids.end() && !pre.empty()) it = ids.find(pre + "_" + car);
    if (it == ids.end()) it = ids.find(car);   // a row label given whole
    return it;
}

// The rows of a table a change is for: the car's own row; for the final drive and the Max Speed range each of the
// car's gearboxes (the one it comes with, "_a", and the tuning shop's close, super-close and customizable ones,
// "_b" "_c" "_d"; the game's GEAR labels end in nothing else).
std::vector<uint32_t> rows_for(const Table& t, const Change& c, const std::string& car)
{
    std::vector<uint32_t> out;
    if (every_gearbox(c.kind) && !t.prefix.empty())
        for (const char* suffix : {"_a", "_b", "_c", "_d"}) {
            auto it = t.ids.find(t.prefix + "_" + car + suffix);
            if (it != t.ids.end() && std::find(out.begin(), out.end(), it->second) == out.end()) out.push_back(it->second);
        }
    if (out.empty()) {
        auto it = row_of(t, car);
        if (it != t.ids.end()) out.push_back(it->second);
    }
    return out;
}

// A car's stock row of a table, decoded here from the table's file (the tables in g_src). false: none.
bool car_row(const char* table, const std::string& car, std::vector<uint8_t>* out)
{
    auto t = g_db.find(table);
    auto s = g_src.find(table);
    if (t == g_db.end() || s == g_src.end()) return false;
    auto it = row_of(t->second, car);
    return it != t->second.ids.end() && s->second.row(it->second, out);
}

uint32_t u16_at(const std::vector<uint8_t>& r, size_t o) { return o + 2 <= r.size() ? (uint32_t)(r[o] << 8 | r[o + 1]) : 0; }

// An engine row's figure: +28 PS / +30 kgfm x 100, or from its torque curve where the figure is 0 (some race cars).
double engine_figure(const std::vector<uint8_t>& r, bool power)
{
    if (r.size() < 116) return 0;
    const uint32_t shown = u16_at(r, power ? 28 : 30);
    if (shown) return power ? shown : shown / 100.0;
    uint32_t n = r[87];
    if (n < 1 || n > 24) n = 24;
    double best = 0;
    for (uint32_t i = 0; i < n; i++) {
        const double t = u16_at(r, 34 + 2 * i) / 100.0;
        const double v = power ? t * r[88 + i] * 100.0 / 716.2 : t;
        if (v > best) best = v;
    }
    return best;
}

// mods\car_specs.txt: every car's stock figures, for the launcher's Engine swap window (before / after). Only the
// layouts the named fields know (ENGINE 116, CHASSIS 68 bytes); other layouts give 0 (the window shows "?").
void write_specs()
{
    auto cars = g_db.find("GENERIC_CAR");
    if (cars == g_db.end() || cars->second.ids.empty() || !g_src.count("ENGINE")) return;
    static const char* kDrive[] = {"FR", "FF", "4WD", "MR", "RR"};
    std::vector<std::string> lines;
    std::vector<uint8_t> en, ch, dt;
    for (const auto& kv : cars->second.ids) {
        const bool e = car_row("ENGINE", kv.first, &en) && en.size() == 116;
        const bool c = car_row("CHASSIS", kv.first, &ch) && ch.size() == 68;
        const bool d = car_row("DRIVETRAIN", kv.first, &dt) && dt.size() == 21 && dt[16] < 5;
        char b[256];
        snprintf(b, sizeof b, "%s\t%.0f\t%.2f\t%u\t%u\t%u\t%s", kv.first.c_str(), e ? engine_figure(en, true) : 0.0,
                 e ? engine_figure(en, false) : 0.0, e ? en[84] * 100u : 0u, c ? u16_at(ch, 6) : 0u,
                 e ? gt5specdb::be32(en.data()) : 0u, d ? kDrive[dt[16]] : "?");
        lines.push_back(b);
    }
    std::sort(lines.begin(), lines.end());
    std::string s = "# The cars of this game with their stock figures (written by the game when a mod with a \"cars\" part\n"
                    "# is on), for the launcher's Engine swap window. Tab-separated: car label, power PS, torque kgfm,\n"
                    "# rev limit rpm, weight kg, engine sound number, drive (0 or ?: not known for this car).\n";
    for (const auto& l : lines) s += l + "\n";
    std::string old;
    if (gt5mod::read_file("mods/car_specs.txt", &old) && old == s) return;
    if (FILE* f = fopen("mods/car_specs.txt", "wb")) {
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
    }
}

// [revs] mods\car_sounds.txt: each car's model code (the <model> of car/hq/<model>),
// engine sound number, rev limit and label, for the engines at the dealerships (gt5_showcar.cpp).
std::string db_text(uint32_t n);           // [carcolours] below
std::string model_code(uint32_t n)        // string n of UnistrDB.sdb, "" when it is no model's
{
    const std::string s = db_text(n);
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_')) return "";
    return s;
}
void write_sounds()
{
    auto cars = g_db.find("GENERIC_CAR");
    auto va = g_src.find("VARIATION");
    if (cars == g_db.end() || va == g_src.end()) return;
    std::vector<std::string> lines;
    std::vector<uint8_t> v, en;
    for (const auto& kv : cars->second.ids) {
        const int64_t i = va->second.index_of(kv.second);
        if (i < 0 || !va->second.row_at((uint32_t)i, &v) || v.size() < 4) continue;
        const std::string model = model_code(gt5specdb::be32(v.data()));
        if (model.empty() || !car_row("ENGINE", kv.first, &en) || en.size() < 88) continue;
        lines.push_back(model + "\t" + std::to_string(gt5specdb::be32(en.data())) + "\t" + std::to_string(en[84] * 100u) + "\t" + kv.first);
    }
    std::sort(lines.begin(), lines.end());
    std::string s = "# Each car's model code, engine sound number, rev limit and label (GT5_CAR_LIST=1).\n";
    for (const auto& l : lines) s += l + "\n";
    s += g_from;   // last, as in car_codes.txt
    if (FILE* f = fopen("mods/car_sounds.txt", "wb")) {
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
        fprintf(stderr, "[carlist] mods\\car_sounds.txt written: %zu cars\n", lines.size());
    }
}

// engine / engine_sound: the other car's ENGINE row, decoded now (the game may never ask for it). false: left out.
bool take_donor(const Change& c, const std::string& table)
{
    if (c.car == "*") {
        fprintf(stderr, "[carstats] %s: * %s: an engine is given car by car, not to every car (left out)\n",
                c.mod.c_str(), c.field.c_str());
        return false;
    }
    std::vector<uint8_t> r;
    if (!car_row(table.c_str(), c.from, &r)) {
        fprintf(stderr, "[carstats] %s: %s %s: no %s row for car \"%s\" in this game (left out)\n", c.mod.c_str(),
                c.car.c_str(), c.field.c_str(), table.c_str(), c.from.c_str());
        return false;
    }
    if (r.size() < 4) return false;
    g_donor[&c] = r;
    gt5_modfiles_sound(gt5specdb::be32(r.data()));
    return true;
}

bool g_list;                              // [carcolours] GT5_CAR_LIST=1: VARIATION and the strings are kept too
std::vector<uint8_t> g_strs;              // UnistrDB.sdb

// [carcolours] Any string n of UnistrDB.sdb (the colours' names have spaces): tabs and new lines made spaces. "" none.
std::string db_text(uint32_t n)
{
    const std::vector<uint8_t>& b = g_strs;
    if (b.size() < 16 || be32(b.data()) != 0x47545354u) return "";   // "GTST"
    const uint32_t count = be32(b.data() + 4);
    const uint64_t base = 16ull + 4ull * count;
    if (n >= count || base > b.size()) return "";
    const uint64_t at = base + be32(b.data() + 16 + 4 * n);
    if (at + 2 > b.size()) return "";
    const uint32_t l = (uint32_t)(b[at] << 8 | b[at + 1]);
    if (at + 2 + l > b.size()) return "";
    std::string s((const char*)b.data() + at + 2, l);
    while (!s.empty() && s.back() == 0) s.pop_back();
    for (char& c : s)
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    return s;
}

// [carlist] A list this game's database gives nothing for: only the line that says which files it was made from, so the next start
// doesn't read the database for it again. One with rows in it stays.
void only_from(const char* path)
{
    std::string old;
    if (g_from.empty() || (gt5mod::read_file(path, &old) && old.find('\t') != std::string::npos)) return;
    if (FILE* f = fopen(path, "wb")) { fwrite(g_from.data(), 1, g_from.size(), f); fclose(f); }
}

// [carcolours] mods\car_colours.txt (GT5_CAR_LIST=1), for the launcher's car colour window (scripts\save_edit.py
// set-colour): each car's colours from its VARIATION rows. Seen on Europe 1.00: a car has rows numbered 1..n (word +4,
// all 1088 cars), the row's English name is string +12 of UnistrDB.sdb, and the save's colour number is that row
// number less one (2 of 2 cars: a Silvia's 5 = row 6 "Deep Marine Blue Pearl", the paint item the game gave with it;
// a BEAT's 0 = row 1).
void write_colours()
{
    auto cars = g_db.find("GENERIC_CAR");
    auto va = g_src.find("VARIATION");
    if (cars == g_db.end() || cars->second.ids.empty() || va == g_src.end() || g_strs.empty()) {
        if (g_list) {
            fprintf(stderr, "[carcolours] mods\\car_colours.txt has no colours: %s\n",
                    va == g_src.end() ? "the VARIATION table was not read" : "the database's strings were not read");
            only_from("mods/car_colours.txt");
        }
        return;
    }
    const gt5specdb::Dbt& t = va->second;
    std::vector<std::pair<std::string, uint32_t>> l(cars->second.ids.begin(), cars->second.ids.end());
    std::sort(l.begin(), l.end());
    std::string s = "# The colours of each car of this game (its VARIATION rows): label, its number (car_code), the\n"
                    "# colour's number as the save keeps it (the garage's colour), its name. Written by the game\n"
                    "# (GT5_CAR_LIST=1).\n";
    size_t rows = 0;
    std::vector<uint8_t> v;
    for (const auto& c : l) {
        int64_t i = t.index_of(c.second);
        if (i < 0) continue;
        while (i > 0 && t.id_at((uint32_t)i - 1) == c.second) i--;
        for (; i < (int64_t)t.count && t.id_at((uint32_t)i) == c.second; i++) {
            if (!t.row_at((uint64_t)i, &v) || v.size() < 16) continue;
            const uint32_t n = be32(v.data() + 4);
            if (n < 1 || n > 255) continue;
            s += c.first + "\t" + std::to_string(c.second) + "\t" + std::to_string(n - 1) + "\t" + db_text(be32(v.data() + 12)) + "\n";
            rows++;
        }
    }
    if (rows) s += g_from;   // [carlist] last, as in car_codes.txt; a list with no colour is never taken as done
    std::string old;
    if (gt5mod::read_file("mods/car_colours.txt", &old) && old == s) return;
    if (FILE* f = fopen("mods/car_colours.txt", "wb")) {
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
        fprintf(stderr, "[carcolours] mods\\car_colours.txt written: %zu colours\n", rows);
    }
}

// [lists] mods\car_facts.txt: what a car is, for every window of the launcher that names one: its name as the game shows
// it, its maker, year and level, what it costs, its figures, what its engine is and the engine's torque curve. A tab
// between: label, number (car_code), name with the maker, name without, maker, year (0: none), level, price (Cr.),
// power PS, torque kgfm, rev limit rpm, weight kg, drive, engine sound number, displacement, cylinders, valves,
// aspiration, curve ("rpm:kgfm x 100" with a space between), the number of its model (its files' name: car/hq/00030021).
// GENERIC_CAR (47 bytes): +8 price, +16 level, +32 year. CAR_NAME_ALPHABET (12 bytes): strings of UnistrDB.sdb, +0 the
// name with the maker, +8 without it. ENGINE (116 bytes): strings +4 displacement, +8 cylinders, +12 valves, +16
// aspiration. Seen on Europe 1.00 (1088 cars); where a table is laid out otherwise its figures stay empty.
void write_facts()
{
    auto cars = g_db.find("GENERIC_CAR");
    auto gc = g_src.find("GENERIC_CAR"), na = g_src.find("CAR_NAME_ALPHABET"), va = g_src.find("VARIATION");
    if (cars == g_db.end() || cars->second.ids.empty() || g_strs.empty()) { only_from("mods/car_facts.txt"); return; }
    static const char* kDrive[] = {"FR", "FF", "4WD", "MR", "RR"};
    std::vector<std::pair<std::string, uint32_t>> l(cars->second.ids.begin(), cars->second.ids.end());
    std::sort(l.begin(), l.end());
    std::string s = "# The cars of this game, written by the game from the player's own disc for the launcher's windows.\n"
                    "# label, number, name, name without maker, maker, year, level, price, PS, kgfm, rev limit, kg, drive,\n"
                    "# sound, displacement, cylinders, valves, aspiration, curve (rpm:kgfm x 100), model\n";
    size_t named = 0;
    std::vector<uint8_t> g, n, en, ch, dt;
    auto one = [](std::string t) {   // spaces together, "-" is the game's "nothing"
        std::string o;
        for (char c : t) if (c != ' ' || (!o.empty() && o.back() != ' ')) o += c;
        while (!o.empty() && o.back() == ' ') o.pop_back();
        return o == "-" || o == "- cc" ? std::string() : o;
    };
    auto maker_of = [](const std::string& full, const std::string& brief) {   // the long name is the maker, then the name
        const size_t w = brief.find(' ') == std::string::npos ? brief.size() : brief.find(' ');
        for (size_t at = full.find(' '); w && at != std::string::npos; at = full.find(' ', at + 1))
            if (full.compare(at + 1, w, brief, 0, w) == 0) return full.substr(0, at);
        return std::string();
    };
    // A car whose name has no maker in it ("MINI COOPER S", "Clio Renault Sport") has a maker named further on in it, the one of the other cars with its
    // tuner's number (GENERIC_CAR +40), or its maker's (+39), or else its first word. One maker is written one way.
    std::unordered_map<unsigned, std::map<std::string, int>> makers;
    std::map<std::string, std::map<std::string, int>> ways;
    for (const auto& c : l)
        if (gc != g_src.end() && na != g_src.end() && gc->second.row(c.second, &g) && g.size() == 47 &&
            na->second.row(c.second, &n) && n.size() == 12) {
            const std::string m = maker_of(one(db_text(be32(n.data()))), one(db_text(be32(n.data() + 8))));
            if (!m.empty()) { makers[g[40]][m]++; makers[256u + g[39]][m]++; ways[upper(m)][m]++; }
        }
    for (const auto& c : l) {
        const bool gg = gc != g_src.end() && gc->second.row(c.second, &g) && g.size() == 47;
        const bool nn = na != g_src.end() && na->second.row(c.second, &n) && n.size() == 12;
        const bool e = car_row("ENGINE", c.first, &en) && en.size() == 116;
        const bool k = car_row("CHASSIS", c.first, &ch) && ch.size() == 68;
        const bool d = car_row("DRIVETRAIN", c.first, &dt) && dt.size() == 21 && dt[16] < 5;
        const std::string full = nn ? one(db_text(be32(n.data()))) : "", brief = nn ? one(db_text(be32(n.data() + 8))) : "";
        std::string maker = maker_of(full, brief);
        auto most = [](const std::map<std::string, int>& of) {
            int top = 0;
            std::string is;
            for (const auto& m : of) if (m.second > top) { top = m.second; is = m.first; }
            return is;
        };
        if (maker.empty())   // a maker's name inside the car's own
            for (const auto& w : ways) if ((" " + upper(full) + " ").find(" " + w.first + " ") != std::string::npos) maker = w.first;
        if (maker.empty() && gg) maker = most(makers[g[40]]);
        if (maker.empty() && gg) maker = most(makers[256u + g[39]]);
        if (maker.empty()) maker = full.substr(0, full.find(' '));
        else maker = most(ways[upper(maker)]);
        // ("2007 HPA Motorsports": the year of the car is not its maker's)
        if (maker.size() > 5 && maker[4] == ' ' && (maker.rfind("19", 0) == 0 || maker.rfind("20", 0) == 0) && isdigit((unsigned char)maker[2])) maker = maker.substr(5);
        if (!full.empty()) named++;
        char b[256];
        snprintf(b, sizeof b, "\t%u\t%u\t%u\t%.0f\t%.2f\t%u\t%u\t%s\t%u", gg ? u16_at(g, 32) : 0u,
                 gg ? be32(g.data() + 16) : 0u, gg ? be32(g.data() + 8) : 0u, e ? engine_figure(en, true) : 0.0,
                 e ? engine_figure(en, false) : 0.0, e ? en[84] * 100u : 0u, k ? u16_at(ch, 6) : 0u,
                 d ? kDrive[dt[16]] : "", e ? be32(en.data()) : 0u);
        s += c.first + "\t" + std::to_string(c.second) + "\t" + full + "\t" + brief + "\t" + maker + b;
        for (int i = 0; i < 4; i++) s += "\t" + (e ? one(db_text(be32(en.data() + 4 + 4 * i))) : std::string());
        s += "\t";
        uint32_t p = e ? en[87] : 0;
        if (p > 24) p = 24;
        for (uint32_t i = 0; i < p; i++)
            s += (i ? " " : "") + std::to_string(en[88 + i] * 100u) + ":" + std::to_string(u16_at(en, 34 + 2 * i));
        std::string model;   // the first string of any of its colours
        const int64_t v1 = va == g_src.end() ? -1 : va->second.index_of(c.second);
        if (v1 >= 0 && va->second.row_at((uint64_t)v1, &n) && n.size() >= 16) model = db_text(be32(n.data()));
        if (model.size() != 8 || model.find_first_not_of("0123456789") != std::string::npos) model.clear();
        s += "\t" + model + "\n";
    }
    s += g_from;
    std::string old;
    if (gt5mod::read_file("mods/car_facts.txt", &old) && old == s) return;
    if (FILE* f = fopen("mods/car_facts.txt", "wb")) {
        fwrite(s.data(), 1, s.size(), f);
        fclose(f);
        fprintf(stderr, "[lists] mods\\car_facts.txt written: %zu cars, %zu with their name\n", l.size(), named);
    }
}

// gearbox: the other car's gearbox of the same kind as the row `id` of this one. false: it has none.
bool take_gearbox(const Change& c, uint32_t id)
{
    auto t = g_db.find("GEAR");
    auto s = g_src.find("GEAR");
    if (t == g_db.end() || s == g_src.end() || c.car == "*") return false;
    for (const char* suffix : {"_a", "_b", "_c", "_d"}) {
        const auto mine = t->second.ids.find(t->second.prefix + "_" + c.car + suffix), other = t->second.ids.find(t->second.prefix + "_" + c.from + suffix);
        if (mine == t->second.ids.end() || mine->second != id) continue;
        std::vector<uint8_t> r;
        if (other == t->second.ids.end() || !s->second.row(other->second, &r) || r.size() != 45) return false;
        g_boxes[{&c, id}] = r;
        return true;
    }
    return false;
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
        const std::vector<uint32_t> ids = rows_for(*t, c, c.car);
        if (ids.empty()) {
            fprintf(stderr, "[carstats] %s: no %s row for car \"%s\" in this game (left out)\n", c.mod.c_str(),
                    name.c_str(), c.car.c_str());
            left++;
            continue;
        }
        bool tied = false, said = false, lost = false;
        for (uint32_t id : ids) {   // one row, but for a change that goes to each of the car's gearboxes
            const std::string key = name + ":" + std::to_string(id);
            auto taken = own.find(key + ":" + c.field);
            if (taken != own.end()) {
                if (taken->second != c.mod && !said)
                    fprintf(stderr, "[carstats] %s: %s %s left out: the mod %s changes it too, and comes first\n",
                            c.mod.c_str(), c.car.c_str(), c.field.c_str(), taken->second.c_str());
                said = true;
                continue;
            }
            if (c.kind == Gearbox ? !take_gearbox(c, id) : by_car(c.kind) && !take_donor(c, name)) { lost = true; continue; }
            g_rows[key].push_back(&c);
            own[key + ":" + c.field] = c.mod;
            tied = true;
        }
        if (tied) rows++;
        else if (lost) left++;
        else dropped++;
    }
    // "*": every car of the game's car list that has no entry of its own for the field.
    auto cars = g_db.find("GENERIC_CAR");
    for (const Change& c : g_changes) {
        if (c.car != "*") continue;
        std::string name;
        const Table* t = table_of(c, &name);
        if (!t) { left++; continue; }
        if (by_car(c.kind) && !take_donor(c, name)) { left++; continue; }   // says why
        if (cars == g_db.end() || cars->second.ids.empty()) {
            fprintf(stderr, "[carstats] %s: * %s: this game's car list was not read (left out)\n", c.mod.c_str(),
                    c.field.c_str());
            left++;
            continue;
        }
        size_t n = 0, other = 0;
        std::string first;
        for (const auto& car : cars->second.ids) {
            bool tied = false, lost = false;
            for (uint32_t id : rows_for(*t, c, car.first)) {
                const std::string key = name + ":" + std::to_string(id);
                if (own.count(key + ":" + c.field)) continue;
                auto taken = star.find(key + ":" + c.field);
                if (taken != star.end()) {   // another mod's "*" for this field came first
                    if (taken->second != c.mod) { lost = true; if (first.empty()) first = taken->second; }
                    continue;
                }
                star[key + ":" + c.field] = c.mod;
                g_rows[key].push_back(&c);
                tied = true;
            }
            if (tied) n++;
            else if (lost) other++;
        }
        fprintf(stderr, "[carstats] %s: * %s: %zu car(s)\n", c.mod.c_str(), c.field.c_str(), n);
        if (other)
            fprintf(stderr, "[carstats] %s: * %s left out for %zu car(s): the mod %s changes it for every car too, and "
                            "comes first\n", c.mod.c_str(), c.field.c_str(), other, first.c_str());
        rows++;
    }
    // A row's engine swap first, then its engine sound, then the rest (power x1.2 is of the swapped engine).
    auto rank = [](const Change* c) { return c->kind == Engine || c->kind == Gearbox ? 0 : c->kind == EngineSound ? 1 : 2; };
    for (auto& kv : g_rows)
        std::stable_sort(kv.second.begin(), kv.second.end(),
                         [&](const Change* a, const Change* b) { return rank(a) < rank(b); });
    fprintf(stderr, "[carstats] %zu table(s) known; %zu change(s) ready, %zu left out", g_db.size(), rows, left);
    if (dropped) fprintf(stderr, ", %zu left to a mod that comes first", dropped);
    fprintf(stderr, "\n");
    write_labels();
    write_codes();   // [carlist]
    write_colours();   // [carcolours]
    write_specs();
    if (g_list) write_facts();   // [lists]
    write_sounds();   // [revs]
    g_src.erase("GEAR");
    g_src.erase("VARIATION");    // only the lists needed these
    g_src.erase("CAR_NAME_ALPHABET");
    std::vector<uint8_t>().swap(g_strs);
    if (!g_any) g_want = false;  // no mod asks for a row: the game's rows go through untouched, and unasked, from here on
}

void got_file(const char* path, const unsigned char* p, unsigned size)
{
    std::unique_lock<std::shared_mutex> lk(g_mu);
    if (!path) {   // the end
        finish();
        g_done = true;
        return;
    }
    if (g_list) {   // [carcolours] the database's strings
        const std::string pa = path;
        if (pa.size() > 12 && pa.compare(pa.size() - 12, 12, "UnistrDB.sdb") == 0) { g_strs.assign(p, p + size); return; }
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
        if (name == "ENGINE" || name == "CHASSIS" || name == "DRIVETRAIN" || name == "GEAR" || name == "TURBINEKIT" ||   // rows decoded here (engine swaps)
            (g_list && (name == "VARIATION" || name == "GENERIC_CAR" || name == "CAR_NAME_ALPHABET"))) {   // the lists
            gt5specdb::Dbt d;
            if (d.open(p, size)) g_src[name] = std::move(d);
        }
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
        gt5_volread_specdb_more(g_list ? 1 : 0);   // [carcolours] the strings, [lists] the pictures
        if (!g_any) {   // [lists] no mod waits for it: the game goes on, and is not even held for the look at its code
            fprintf(stderr, "[lists] the lists of the game's cars and their pictures are made now, beside the game\n");
            std::thread([] { if (gt5_volread_specdb(got_file, 0) < 0) g_done = true; }).detach();
            return;
        }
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

// ---- [bigcurve] engines stronger than the curve's 16 bits (the header says how) ---------------------------------------
const double kPointMax = 65534;    // a point of the curve; 65535 is the game's "no value"
const double kOverMax = 25;        // the car's own power ratio is at most 2,550 permille: both stay in +0x108's 16 bits
struct EngineRow {                 // one engine row while the changes are applied to it
    int over = 1000;               // the curve's points are the real ones divided by over / 1000
    double torque = 0;             // the figure of +30 where it doesn't fit there, else 0
};
struct BigCurve { uint8_t points[48]; int over; };
std::vector<BigCurve> g_big;                     // the curves written divided
std::mutex g_big_mu;
std::atomic<bool> g_big_any{false};
std::mutex g_setup_mu;                           // held while a set-up runs with the raised power ratio
struct Raised { uint32_t car = 0; int was = 0, now = 0; };
thread_local Raised t_raised;

bool setup_wrapped()
{
    static const bool in = gt5_ppu_hook_in_build("engine_setup", nullptr, nullptr) != 0;
    return in;
}

int curve_points(uint32_t out) { const int n = vm_base[out + 87]; return n < 1 || n > 24 ? 24 : n; }

// The curve times f, every point; where the strongest is too much for its 16 bits, all are written divided.
void scale_curve(uint32_t out, double f, EngineRow* e)
{
    const int n = curve_points(out);
    const double real = e->over / 1000.0;
    double top = 0;
    for (int i = 0; i < n; i++) {
        const double v = get(out + 34 + 2 * i, U16);
        if (v <= kPointMax) top = std::max(top, v * real * f);
    }
    const int over = top < kPointMax + 0.5 ? 1000 : (int)ceil(top / kPointMax * 1000.0);
    for (int i = 0; i < 24; i++) {
        const double v = get(out + 34 + 2 * i, U16);
        if (v > kPointMax) continue;   // "no value" stays that
        put(out + 34 + 2 * i, U16, std::min(kPointMax, v * real * f * 1000.0 / over));
    }
    e->over = over;
}

// The most f can be for this row: its strongest point, and the PS figure (+28) where the row has one.
double most_f(uint32_t out, const EngineRow& e)
{
    double top = 0;
    for (int i = 0, n = curve_points(out); i < n; i++) {
        const double v = get(out + 34 + 2 * i, U16);
        if (v <= kPointMax) top = std::max(top, v * e.over / 1000.0);
    }
    double f = top > 0 ? kPointMax * (setup_wrapped() ? kOverMax : 1.0) / top : 1e9;
    const double ps = get(out + 28, U16);
    if (ps > 0) f = std::min(f, 65535.0 / ps);
    return f;
}

// The divided curve is remembered with its factor. Two engines whose points came out alike but not their factors: this
// one is divided a little more, until its points are its own.
void remember_curve(uint32_t out, EngineRow* e)
{
    std::lock_guard<std::mutex> lk(g_big_mu);
    for (int tries = 0; tries < 200; tries++) {
        const BigCurve* same = nullptr;
        for (const BigCurve& b : g_big) if (memcmp(b.points, vm_base + out + 34, 48) == 0) { same = &b; break; }
        if (same && same->over == e->over) return;
        if (!same) {
            BigCurve b;
            memcpy(b.points, vm_base + out + 34, 48);
            b.over = e->over;
            g_big.push_back(b);
            g_big_any.store(true, std::memory_order_release);
            return;
        }
        const int over = e->over + 1 + e->over / 1000;
        for (int i = 0; i < 24; i++) {
            const double v = get(out + 34 + 2 * i, U16);
            if (v <= kPointMax) put(out + 34 + 2 * i, U16, v * e->over / over);
        }
        e->over = over;
    }
}

// The factor of a car's data (its curve at +0xD8, how many points at +0xBF): 0 when it is none of ours. The set-up
// itself fills a last point that is 0 with the one before it, in the car's data.
int curve_over(uint32_t car)
{
    const uint8_t* p = vm_base + car + 0xD8;
    const int last = vm_base[car + 0xBF] - 1;
    std::lock_guard<std::mutex> lk(g_big_mu);
    for (const BigCurve& b : g_big) {
        bool same = true;
        for (int i = 0; i < 24 && same; i++) {
            same = memcmp(b.points + 2 * i, p + 2 * i, 2) == 0;
            if (!same && i == last && i > 0) same = !b.points[2 * i] && !b.points[2 * i + 1] && memcmp(p + 2 * i, p + 2 * i - 2, 2) == 0;
        }
        if (same) return b.over;
    }
    return 0;
}

// What the game was last given in a buffer, for the engine rows: the second hook of one look-up finds the row as the
// first left it, and changes nothing again.
struct Given { uint32_t id; std::vector<uint8_t> row; };
std::unordered_map<uint32_t, Given> g_given;     // under g_wm
bool given_already(uint32_t out, uint32_t len, uint32_t id)
{
    std::lock_guard<std::mutex> lk(g_wm);
    auto g = g_given.find(out);
    return g != g_given.end() && g->second.id == id && g->second.row.size() == len && memcmp(g->second.row.data(), vm_base + out, len) == 0;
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

// e: the engine row this is part of (ENGINE rows of the layout the named fields know), else nullptr.
void apply(const Change& c, uint32_t out, uint32_t len, EngineRow* e)
{
    double was = 0, now = 0;
    bool held = false;        // [bigcurve] stopped at the most an engine can have
    switch (c.kind) {
    case Raw:
        if (c.off + type_size(c.type) > len) return;
        if (e && c.type == U16 && c.off >= 34 && c.off < 82) {   // a point of the curve, perhaps written divided
            const double real = e->over / 1000.0;
            now = one_as(c, out, c.off, U16, [&](double cur) { return std::min(kPointMax, apply_op(c, cur * real) / real); }, &was) * real;
            was *= real;
            break;
        }
        now = one(c, out, c.off, c.type, &was);
        if (e && c.off == 30) e->torque = 0;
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
        if (!e) return;
        const bool power = c.kind == Power;
        const double ps = get(out + 28, U16), kgfm100 = e->torque > 0 ? e->torque : get(out + 30, U16);
        const bool shown = (power ? ps : kgfm100) != 0;
        const double cur = !shown ? curve_figure(out, power) * e->over / 1000.0 : power ? ps : kgfm100 / 100.0;
        if (cur <= 0) return;
        double target = apply_op(c, cur);
        if (target < 0) target = 0;
        double f = target / cur;
        const double most = most_f(out, *e);
        if (f > most) { f = most; target = cur * f; held = true; }
        scale_curve(out, f, e);
        const double t2 = !power && shown ? target * 100.0 : kgfm100 * f;
        put(out + 28, U16, power && shown ? target : ps * f);
        put(out + 30, U16, t2);
        e->torque = t2 > 65535 ? t2 : 0;
        was = cur;
        now = !shown ? curve_figure(out, power) * e->over / 1000.0 : power ? get(out + 28, U16) : t2 > 65535 ? t2 / 100.0 : get(out + 30, U16) / 100.0;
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
    case Gear: {
        // A ratio x 1000. 0: the car has no such gear, or the game works this gearbox's ratios out itself.
        if (get(out + c.off, U16) == 0) {
            static std::mutex gm;
            static std::unordered_map<const Change*, bool> said;
            std::lock_guard<std::mutex> gl(gm);
            if (!said[&c]) {
                said[&c] = true;
                fprintf(stderr, "[carstats] %s: %s %s: this gearbox holds no ratio there (no such gear, or the game "
                                "works its ratios out itself): left as it is\n", c.mod.c_str(), c.car.c_str(),
                        c.field.c_str());
            }
            return;
        }
        now = one_as(c, out, c.off, U16, [&](double cur) {
            const double v = floor(apply_op(c, cur / 1000.0) * 1000.0 + 0.5);
            return v < 50 ? 50 : v > 65535 ? 65535 : v;
        }, &was) / 1000.0;
        was /= 1000.0;
        break;
    }
    case FinalDrive: {
        // +28 what the car starts with; +24 / +26 the tuning screen's range, widened to take the new figure in.
        now = one_as(c, out, 28, U16, [&](double cur) {
            const double v = floor(apply_op(c, cur / 1000.0) * 1000.0 + 0.5);
            return v < 100 ? 100 : v > 65535 ? 65535 : v;
        }, &was);
        if (get(out + 24, U16) > now) put(out + 24, U16, now);
        if (get(out + 26, U16) < now) put(out + 26, U16, now);
        was /= 1000.0;
        now /= 1000.0;
        break;
    }
    case GearMaxSpeed: {
        // Only a gearbox with a Max Speed setting: +37 is 1, and +38 <= +40 <= +39 (10 km/h each).
        const double lo = get(out + 38, U8);
        if (vm_base[out + 37] != 1 || vm_base[out + 39] == 0 || vm_base[out + 39] < lo) return;
        now = one_as(c, out, 39, U8, [&](double cur) {
            const double v = floor(apply_op(c, cur * 10.0) / 10.0 + 0.5);
            return v < lo ? lo : v > 255 ? 255 : v;
        }, &was) * 10.0;
        was *= 10.0;
        break;
    }
    case Gearbox: return;   // give_gearbox: it needs the row's number
    case Engine: {
        // The whole row, every time the game hands the car's engine row out (it has just decoded its own into the
        // buffer); the changes after it in the row's list then apply to the swapped engine.
        auto d = g_donor.find(&c);
        if (d == g_donor.end() || d->second.size() != len) return;
        const std::vector<uint8_t> own(vm_base + out, vm_base + out + len);
        if (memcmp(vm_base + out, d->second.data(), len) != 0) memcpy(vm_base + out, d->second.data(), len);
        was = engine_figure(own, true);
        now = engine_figure(d->second, true);
        static std::mutex em;
        static std::unordered_map<const Change*, bool> said;
        std::lock_guard<std::mutex> el(em);
        if (!said[&c] && len >= 116) {
            said[&c] = true;
            fprintf(stderr, "[carstats] %s: %s engine from %s: %.0f -> %.0f PS, %.1f -> %.1f kgfm, rev limit %u -> %u "
                            "rpm, engine sound %u -> %u\n", c.mod.c_str(), c.car.c_str(), c.from.c_str(), was, now,
                    engine_figure(own, false), engine_figure(d->second, false), own[84] * 100u, d->second[84] * 100u,
                    gt5specdb::be32(own.data()), gt5specdb::be32(d->second.data()));
        }
        break;
    }
    case EngineSound: {
        auto d = g_donor.find(&c);
        if (d == g_donor.end() || len < 4 || d->second.size() < 4) return;
        was = rd32(out);
        if (memcmp(vm_base + out, d->second.data(), 4) != 0) memcpy(vm_base + out, d->second.data(), 4);
        now = rd32(out);
        break;
    }
    }
    static std::mutex tm;
    static std::unordered_map<const Change*, bool> told;   // once per change
    bool first;
    {
        std::lock_guard<std::mutex> tl(tm);
        first = !told[&c];
        told[&c] = true;
    }
    if (first && c.kind != Engine)   // an engine swap said more above
        fprintf(stderr, "[carstats] %s: %s %s %g -> %g%s\n", c.mod.c_str(), c.car.c_str(), c.field.c_str(), was, now,
                !held ? "" : setup_wrapped() ? " (the most an engine can have in the game)" :
                " (the most this build can give it: the hook for stronger engines is not in it)");
}

// The other car's gearbox, every time the game hands the car's own out (the changes after it then apply to it).
void give_gearbox(const Change& c, uint32_t out, uint32_t len, uint32_t id)
{
    auto g = g_boxes.find({&c, id});
    if (g == g_boxes.end() || len != 45) return;
    const double was = get(out + 28, U16) / 1000.0, now = (g->second[28] << 8 | g->second[29]) / 1000.0;
    memcpy(vm_base + out, g->second.data(), 41);
    static std::mutex m;
    static std::map<std::pair<const Change*, uint32_t>, bool> said;
    std::lock_guard<std::mutex> l(m);
    if (!said[{&c, id}]) {
        said[{&c, id}] = true;
        fprintf(stderr, "[carstats] %s: %s gearbox from %s: final drive %.3f -> %.3f\n", c.mod.c_str(), c.car.c_str(), c.from.c_str(), was, now);
    }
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
    if (!g_any && !g_log) return;   // only the lists are wanted: the game doesn't wait for them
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
    const bool engine = name == "ENGINE" && len == 116;
    if (engine && given_already(out, len, id)) return;
    EngineRow e;
    for (const Change* c : it->second) {
        if (c->need_len && c->need_len != len) continue;
        if (c->kind == Gearbox) { give_gearbox(*c, out, len, id); continue; }
        if (is_grip(*c) && !gt5_grip_now()) continue;   // [grip] a time or drift trial, or no race entered yet
        apply(*c, out, len, engine ? &e : nullptr);
    }
    if (!engine) return;
    if (e.over != 1000) remember_curve(out, &e);
    std::lock_guard<std::mutex> wl(g_wm);
    g_given[out] = {id, std::vector<uint8_t>(vm_base + out, vm_base + out + len)};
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
                        "pinned by %s), the one for engines above 655 kgfm %s\n", a_id, a_ix,
                how_id || how_ix ? "the game's code" : "the lifted text", setup_wrapped() ? "too" : "is not");
    else
        fprintf(stderr, "[carstats] the car database hooks are %s in this build for this copy of the game: car-stats "
                        "mods change nothing and mods\\car_labels.txt is not written (the build log's \"[ppu-native]\" "
                        "lines say why)\n", id || ix ? "only partly" : "not");
#endif
}

// [carlist] The line g_from holds for this start ("" when it can't be told: then the lists are always written again).
// A mod's files can replace the game's own (gt5_modfiles.cpp), the database's perhaps too: such a start gets "", so a
// list made while one was on is never taken as the game's own.
std::string from_line()
{
#ifdef _WIN32
    if (gt5_modfiles_count() > 0) return "";
    char b[640];
    if (!gt5_volread_files_line(b, sizeof b)) return "";
    return std::string("# Made from the game's files: ") + b + "\n";
#else
    return "";
#endif
}

#ifdef _WIN32
// [carlist] The lists and the pictures are this game's already: they end (the pictures' list: starts) with this start's
// g_from line (the same executable, disc volume and installed game mods as when they were written). A start that can't
// tell (a mod replaces the game's files) takes the ones that are there.
bool carlist_current(const char** why)
{
    for (const char* p : {"mods/car_codes.txt", "mods/car_colours.txt", "mods/car_facts.txt", "mods/car_sounds.txt"}) {   // [revs] the last
        std::string s;
        if (!gt5mod::read_file(p, &s)) { *why = "a list isn't there yet"; return false; }
        if (s.size() < g_from.size() || s.compare(s.size() - g_from.size(), g_from.size(), g_from) != 0) {
            *why = "a list was made from other game files (another version, a game mod, or before this check)";
            return false;
        }
    }
    char b[640];
    if (!gt5_volread_pictures_there(!g_from.empty() && gt5_volread_files_line(b, sizeof b) ? b : "")) {
        *why = "the pictures aren't there yet, or are another game's";
        return false;
    }
    *why = "";
    return true;
}
#endif

void carstats_loaded()
{
    const char* c = getenv("GT5_COLLECT");
    if (c && atoi(c) != 0) return;   // the collect pass drives no car
    const char* l = getenv("GT5_CARSTATS_LOG");
    g_log = l && atoi(l) != 0;
    read_mods();
    for (const Change& c : g_changes)   // [lapfile] before the grip rows join them
        if (c.kind != Price && c.kind != EngineSound) g_drive_mod = true;
    grip_add();   // [grip]
    // [carlist] The lists of the game's cars and their pictures, for the launcher's windows: made beside the first start
    // of each copy of the game, and again when its files changed. A start whose lists are there reads nothing for them.
    // GT5_CAR_LIST=0: never.
    const char* cl = getenv("GT5_CAR_LIST");
    const bool list_on = !(cl && *cl && atoi(cl) == 0);
    if (g_want || list_on) g_from = from_line();
#ifdef _WIN32
    const char* why = "";
    if (list_on && !carlist_current(&why)) {
        g_want = true;
        g_list = true;
        fprintf(stderr, "[lists] mods\\car_*.txt and mods\\pictures.pak are made once the game reads its car database "
                        "(%s)\n", why);
    }
#endif
    if (g_want || g_log) hooks_said();
    if (g_any || gt5_modfiles_count() > 0) tag_name();   // gt5_modfiles.cpp: a mod's files replace the game's own
}

const int s_registered = (ps3_on_loaded(carstats_loaded), 0);

}  // namespace

// [lists] The pass without a window (gt5_volread.cpp, GT5_LISTS=1): no mod and no car, only the lists. begin, then every
// file of the database, then nullptr.
extern "C" void gt5_carlists_begin(void)
{
#ifdef _WIN32
    char b[640];
    _mkdir("mods");
    g_from = gt5_volread_files_line(b, sizeof b) ? std::string("# Made from the game's files: ") + b + "\n" : std::string();
#endif
    g_list = true;
}
extern "C" void gt5_carlists_file(const char* path, const unsigned char* p, unsigned size) { got_file(path, p, size); }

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

// [turbo] A car's turbo goes into its driving data (r3 the car's parts and settings, r4 the driving data, r5 the TURBINEKIT
// row of the part it has). Every car has such a part: "tk_<car>_a" for one that comes with a turbo, "na" for one that
// doesn't (723 of the 1,088). The boost itself is kept with the car's settings, in the save. So a car with another car's engine
// kept its own turbo: a GT-R with an engine without one showed a boost gauge and hissed. Here the driving data gets the figures of
// the engine's own car instead. The save and the car's settings are not touched. A turbo kit from the tuning shop
// (row +10: 1 to 4, 0 the part the car comes with) stays what it is.
extern "C" void gt5_hook_turbo_setup(ppu_context*, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    if (!g_any || !vm_base) return;
    const uint32_t car = (uint32_t)r3, drive = (uint32_t)r4, row = (uint32_t)r5;
    if (car < 0x10000 || drive < 0x10000 || row < 0x10000 || vm_base[row + 10]) return;
    const uint32_t engine = rd32(car + 0x44);   // the row number of its ENGINE part (the TURBINEKIT's: +0x70; the same in all five releases)
    std::shared_lock<std::shared_mutex> lk(g_mu);
    auto it = g_rows.find("ENGINE:" + std::to_string(engine));
    if (it == g_rows.end()) return;
    for (const Change* c : it->second) {
        if (c->kind != Engine) continue;
        auto t = g_db.find("TURBINEKIT");
        auto s = g_src.find("TURBINEKIT");
        if (t == g_db.end() || s == g_src.end() || t->second.prefix.empty()) return;
        std::vector<uint8_t> r;
        const auto kit = t->second.ids.find(t->second.prefix + "_" + c->from + "_a");
        const bool turbo = kit != t->second.ids.end() && s->second.row(kit->second, &r) && r.size() == 21;
        if (!turbo) r.assign(21, 0);
        static const struct { uint8_t from; uint16_t to; } k[] = {{11, 0x113}, {12, 0x118}, {13, 0x116}, {14, 0x11A}, {15, 0x119}, {16, 0x117}, {17, 0x11B}};
        bool other = false;
        for (const auto& f : k) {
            other |= vm_base[drive + f.to] != r[f.from];
            vm_base[drive + f.to] = r[f.from];
        }
        static std::mutex m;
        static std::map<const Change*, bool> said;
        std::lock_guard<std::mutex> l(m);
        if (other && !said[c]) {
            said[c] = true;
            fprintf(stderr, "[carstats] %s: %s: %s\n", c->mod.c_str(), c->car.c_str(),
                    turbo ? "the turbo of its new engine" : "no turbo, as its new engine");
        }
        return;
    }
}

// [bigcurve] The engine's set-up (r3 the engine it fills, r4 the car's data): a car whose curve was written divided has
// the factor on its power ratio (+0x108, permille, 0 = 1000) while the set-up runs, and not after.
extern "C" int gt5_pre_engine_setup(ppu_context* ctx)
{
    if (!g_big_any.load(std::memory_order_acquire)) return 0;
    const uint32_t car = (uint32_t)ctx->gpr[4];
    if (!vm_base || car < 0x10000) return 0;
    const int over = curve_over(car);
    if (!over) return 0;
    g_setup_mu.lock();   // until the hook below: two set-ups of one car's data at a time would raise it twice
    const int was = (int)get(car + 0x108, U16);
    put(car + 0x108, U16, (was ? was : 1000) * (double)over / 1000.0);
    t_raised = {car, was, (int)get(car + 0x108, U16)};
    return 0;
}

extern "C" void gt5_hook_engine_setup(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    const Raised r = t_raised;
    if (!r.car) return;
    t_raised = Raised();
    put(r.car + 0x108, U16, r.was);
    // 2.01 and later keep the ratio in the engine too (+0x108, a float, 1 without one), for how the gearbox behaves in a
    // car whose power an event has changed: that stays the car's own.
    const uint32_t at = (uint32_t)r3 + 0x108;
    if ((float)get(at, F32) == (float)r.now * 0.001f) put(at, F32, r.was ? (float)r.was * 0.001f : 1.0f);
    g_setup_mu.unlock();
}

// [lapfile] For gt5_telemetry.cpp's lap file: 1 when a mod that is on changes the cars beyond a price or an engine's
// sound (an engine swap, power, weight, any table field), on whichever car. A lap driven in this run is then marked,
// and the launcher's Laps to Discord doesn't post it to a time trial. The tyre grip settings are not counted here:
// gt5_grip_now() says whether the race being driven takes them.
extern "C" int gt5_cars_mod_changes(void) { return g_drive_mod ? 1 : 0; }
