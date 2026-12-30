// [passcard] The car the player has just overtaken: its maker and name on a small card for four seconds (Giovana 575).
//
// GT5_HUD_OVERTAKE=1 (off by default), from the next race: the names are read as the cars enter a race, so nothing is looked up
// while driving.
//
// What it reads, in every release's own code (wip_v0102\deck1221\w50\passcard_static.py checks the five executables) [V = read there]:
//   * the race order and the cars of the race: gt5_telemetry.cpp (Asia 2.01's order isn't known: no card there);
//   * a car's number: the race car (GTVehicle::CarObject) keeps its parameter at +8, whose data has the 64-bit number at +0x88 [V];
//   * its name: the function behind the script's getCarName, name(number, buffer, size): the full name out of the game's car
//     database, in the language the game runs in [V]. Found by its shape: it asks for the car's row in table 0x32 and copies
//     string 0x70(r1); its twin before it copies the short name, 0x78(r1);
//   * its maker: the function behind getTunerCode, maker(number, &country, &maker): the bytes 0x97(r1) and 0x98(r1), the first of
//     the two functions of that shape [V]; the number's meaning is the game's own list (gt5_passcard.h).
// Both functions are the game's own readers of its database in memory. They are called on the game's thread that enters the cars
// (the race_enter wrap of src/native/ppu_natives.txt, after the game's function), where the game reads the same database itself.
// [I: not seen in a race yet.]
//
// No picture of the car: the game drops its small car pictures when a race loads, as far as its scripts show; one would have to be
// read from the disc.
//
// GT5_HUD_NAMES=cars (discussion 236): the running order in a race names the cars, not their drivers; also while a race runs. The
// name is the short one, without the maker (the first of the twins above). On 2.11 and 2.17 the race's step writes every driver's
// name into the race display's state, by one small function (the row_name wrap): the car's goes there instead, and the display
// writes a row anew when its name has changed. 1.00 asks for the name once, when it fills a row: gt5_hud.cpp. Nothing else reads
// the names from either place: the results, the save and the replay keep the drivers.
//
// Log: "[passcard] ..." once at the start of the first race with it, and when something doesn't add up.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <unordered_map>

#include "gt5_find.h"
#include "gt5_passcard.h"
#include "gt5_telemetry.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_indirect_call_to(ppu_context* ctx, uint32_t target);
extern "C" int gt5_setting_bool(const char* key, int if_unset);
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" int gt5_hud_rows_found(void);                                            // gt5_hud.cpp: 1.00's rows can be written
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" void gt5_telemetry_refresh_wants(void);
extern "C" int gt5_telemetry_race_found(void);                                      // gt5_telemetry.cpp: the race's order can be read
extern "C" int gt5_telemetry_race_cars(uint32_t organizer, uint64_t* car, int max); // ... the numbers of the cars entered so far
extern "C" int rsx_replay_on(void);                                                 // 1 a replay, 0 not, -1 can't tell
struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };   // ppu_recomp.h
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

uint32_t s_name, s_maker;      // the two functions
uint32_t s_short;              // the short name's; 0: not found, the full name does
uint32_t s_toc;                // their TOC; 0: the caller's (2.11, 2.17: one TOC for all)
bool s_found;
std::atomic<bool> s_on{false};
std::atomic<bool> s_beyond{false};

std::atomic<bool> s_rows{false};   // GT5_HUD_NAMES=cars
bool s_rows_found;                 // the names can be had, and the rows be written

struct Car { std::string maker, name, brief; };
std::mutex s_mx;               // the names and the cards
std::unordered_map<uint64_t, Car> s_cars;
const int kSlots = 64;
uint64_t s_slot[kSlots];       // the race's cars in the order they entered: their numbers
int s_slots;
struct Brief { std::atomic<uint32_t> gen{0}; char text[32]; } s_brief[kSlots];   // their short names, read without a lock (odd gen: being written)
passcard::Rule s_rule;         // the race update's thread only
struct Up { Car car; int place; double t; };
Up s_wait[4];
int s_waiting;
Up s_up;
bool s_is_up;

const double kShow = 4.0, kShowOthersWait = 1.5, kSoft = 0.25;

double now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// ---- finding the two functions ------------------------------------------------------------------------------------

uint32_t bl_target(uint32_t ea)
{
    const uint32_t w = gt5_find_rd32(ea);
    if ((w & 0xFC000003u) != 0x48000001u) return 0;
    return ea + (uint32_t)((int32_t)(w << 6) >> 6 & ~3);
}

bool registered(uint32_t ea)
{
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == ea) return true;
    return false;
}

uint32_t find_name(uint32_t text)      // 0x70: the full name, 0x78: the short one
{
    // stdu r1,-0x90(r1) ; mflr r0 ; std r30 ; mr r30,r4 ; addi r4,r1,0x70 ; std r31 ; std r0 ; mr r31,r5 ; bl <row> ; clrlwi r3,r3,24
    static const uint32_t w[] = {0xF821FF71u, 0x7C0802A6u, 0xFBC10080u, 0x7C9E2378u, 0x38810070u,
                                 0xFBE10088u, 0xF80100A0u, 0x7CBF2B78u, 0x48000001u, 0x5463063Eu};
    static const uint32_t m[] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, 0xFC000003u, ~0u};
    uint32_t at[16], hit = 0;
    const int n = gt5_find_pattern_all(w, m, 10, at, 16);
    if (n < 1 || n > 16) return 0;
    for (int i = 0; i < n; i++) {
        const uint32_t row = bl_target(at[i] + 32);
        bool table = false;                                          // li r5,0x32: the row is the car's name
        for (uint32_t k = 0; k < 16 && row; k++) table = table || gt5_find_rd32(row + 4 * k) == 0x38A00032u;
        if (!table) continue;
        for (uint32_t k = 12; k < 18; k++) {
            const uint32_t x = gt5_find_rd32(at[i] + 4 * k);
            if (x >> 16 != 0x8081u) continue;                         // lwz r4,D(r1)
            if ((x & 0xFFFFu) == text) { if (hit) return 0; hit = at[i]; }
            break;
        }
    }
    return hit;
}

uint32_t find_maker()
{
    static const uint32_t w[] = {0x88010097u, 0x89210098u}, m[] = {~0u, ~0u};   // lbz r0,0x97(r1) ; lbz r9,0x98(r1)
    uint32_t at[4];
    if (gt5_find_pattern_all(w, m, 2, at, 4) != 2) return 0;
    uint32_t f = 0;
    for (uint32_t ea = at[0]; ea > at[0] - 96 && !f; ea -= 4)
        if (gt5_find_rd32(ea) == 0xF821FF51u) f = ea;                 // stdu r1,-0xb0(r1)
    // std r30 ; mr r30,r4 (the country's place) and mr r31,r5 (the maker's) in its first ten words
    bool a = false, b = false;
    for (uint32_t k = 1; k < 10 && f; k++) {
        a = a || gt5_find_rd32(f + 4 * k) == 0x7C9E2378u;
        b = b || gt5_find_rd32(f + 4 * k) == 0x7CBF2B78u;
    }
    return a && b ? f : 0;
}

// The TOC a function runs with, from the stub others reach it through: std r2,40(r1) ; addis r2,r2,X ; addi r2,r2,Y ; b f. The one TOC of
// this executable that is (another one) + X * 65536 + Y. 0 with *stub false: there is no stub.
uint32_t toc_of(uint32_t f, bool* stub)
{
    static const uint32_t w[] = {0xF8410028u, 0x3C420000u, 0x38420000u, 0x48000000u}, m[] = {~0u, 0xFFFF0000u, 0xFFFF0000u, 0xFC000003u};
    uint32_t tocs[64], hit = 0;
    const int nt = gt5_find_tocs(tocs, 64);
    *stub = false;
    for (uint32_t ea = gt5_find_pattern(w, m, 4, 0); ea; ea = gt5_find_pattern(w, m, 4, ea + 4)) {
        const uint32_t b = gt5_find_rd32(ea + 12);
        if (ea + 12 + (uint32_t)((int32_t)(b << 6) >> 6 & ~3) != f) continue;
        *stub = true;
        const uint32_t d = ((gt5_find_rd32(ea + 4) & 0xFFFFu) << 16) + (uint32_t)(int32_t)(int16_t)(gt5_find_rd32(ea + 8) & 0xFFFFu);
        for (int i = 0; i < nt && i < 64; i++)
            for (int j = 0; j < nt && j < 64; j++)
                if (tocs[i] + d == tocs[j]) {
                    if (hit && hit != tocs[j]) return 0;
                    hit = tocs[j];
                }
    }
    return hit;
}

// ---- the names of a race's cars -----------------------------------------------------------------------------------

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

void wr32(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}

// The game's answers for one car, on the game's thread, in a frame of our own under the caller's.
Car ask(ppu_context* ctx, uint64_t number)
{
    Car c;
    const uint64_t r1 = ctx->gpr[1], r2 = ctx->gpr[2], lr = ctx->lr;
    const uint32_t sp = (uint32_t)r1 - 0x200u, text = sp + 0x80, two = sp + 0x70;
    if ((uint32_t)r1 < 0x00020000u || (uint32_t)r1 >= 0xF0000000u || (r1 & 15u)) return c;
    wr32(sp, (uint32_t)(r1 >> 32));
    wr32(sp + 4, (uint32_t)r1);
    memset(vm_base + sp + 0x70, 0, 0x190);
    ctx->gpr[1] = sp;
    if (s_toc) ctx->gpr[2] = s_toc;
    ctx->gpr[3] = number; ctx->gpr[4] = text; ctx->gpr[5] = 0x100;
    ps3_indirect_call_to(ctx, s_name);
    const char* s = (const char*)vm_base + text;
    auto take = [s](std::string& to, size_t most) {
        if (memchr(s, 0, 0x100)) to.assign(s, strnlen(s, most));
        // not in the middle of a letter
        while (to.size() == most && !to.empty()) {
            const unsigned char last = (unsigned char)to.back();
            to.pop_back();
            if ((last & 0xC0u) != 0x80u) break;
        }
    };
    take(c.name, sizeof(Gt5PassCard::name) - 1);
    if (s_short) {
        memset(vm_base + text, 0, 0x100);
        if (s_toc) ctx->gpr[2] = s_toc;
        ctx->gpr[3] = number; ctx->gpr[4] = text; ctx->gpr[5] = 0x100;
        ps3_indirect_call_to(ctx, s_short);
    }
    take(c.brief, sizeof(Gt5PassCard::name) - 1);
    if (s_toc) ctx->gpr[2] = s_toc;
    ctx->gpr[3] = number; ctx->gpr[4] = two; ctx->gpr[5] = two + 4;
    ps3_indirect_call_to(ctx, s_maker);
    if (ctx->gpr[3] & 0xFFu) c.maker = passcard::maker_name((int)rd32(two + 4));
    ctx->gpr[1] = r1; ctx->gpr[2] = r2; ctx->lr = lr;
    return c;
}

void put_up(const Car& c, int place, double t)      // under s_mx
{
    if (s_waiting == 4) { for (int i = 0; i < 3; i++) s_wait[i] = s_wait[i + 1]; s_waiting = 3; }
    s_wait[s_waiting++] = Up{c, place, t};
}

// A name that fits the running order's column, which ends at the picture's edge: 19 letters (a letter beyond Latin takes two places).
// A longer one goes without its year, then without what is in brackets, then without its end.
const int kColumn = 19;
int places(const std::string& s, size_t upto = std::string::npos)
{
    int n = 0;
    for (size_t i = 0; i < s.size() && i < upto; i++) {
        const unsigned char c = (unsigned char)s[i];
        if ((c & 0xC0u) != 0x80u) n += c >= 0xE0u ? 2 : 1;
    }
    return n;
}
std::string fitted(std::string s)
{
    const auto trim = [&] { while (!s.empty() && s.back() == ' ') s.pop_back(); };
    if (places(s) > kColumn && s.size() > 4 && s[s.size() - 3] == '\'' && isdigit((unsigned char)s.back())) { s.resize(s.size() - 3); trim(); }
    if (places(s) > kColumn && s.back() == ')' && s.rfind('(') != std::string::npos && s.rfind('(') > 3) { s.resize(s.rfind('(')); trim(); }
    if (places(s) > kColumn || s.size() >= sizeof(Brief::text)) {
        while (!s.empty() && (places(s) > kColumn - 2 || s.size() > sizeof(Brief::text) - 4)) {
            while (!s.empty() && ((unsigned char)s.back() & 0xC0u) == 0x80u) s.pop_back();
            if (!s.empty()) s.pop_back();
        }
        trim();
        s += "...";
    }
    return s;
}

// The short names of the race's cars, by their place in the race. Under s_mx.
void briefs(const uint64_t* car, int n)
{
    for (int i = 0; i < kSlots; i++) {
        const uint64_t c = i < n ? car[i] : 0;
        if (c == s_slot[i]) continue;
        s_slot[i] = c;
        Brief& b = s_brief[i];
        const auto it = c ? s_cars.find(c) : s_cars.end();
        const uint32_t g = b.gen.load(std::memory_order_relaxed);
        b.gen.store(g + 1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        snprintf(b.text, sizeof b.text, "%s", it == s_cars.end() ? "" : fitted(it->second.brief).c_str());
        b.gen.store(g + 2, std::memory_order_release);
    }
    s_slots = n;
}

void read_rows(const char*, const char*, const char*, void*)
{
    s_rows.store(s_rows_found && gt5_setting_is("GT5_HUD_NAMES", "cars") != 0);
}

void read_setting(const char*, const char*, const char*, void*)
{
    const bool on = s_found && gt5_setting_bool("GT5_HUD_OVERTAKE", 0) != 0;
    if (s_on.exchange(on) == on) return;
    gt5_telemetry_refresh_wants();
}

}  // namespace

// Called by gt5_telemetry.cpp when the game is loaded, after it has looked for the race's order.
extern "C" void gt5_passcard_start(void)
{
    s_name = find_name(0x70);
    s_short = s_name ? find_name(0x78) : 0;
    s_maker = find_maker();
    bool a = false, b = false;
    uint32_t ta = 0, tb = 0;
    if (s_name && s_maker) { ta = toc_of(s_name, &a); tb = toc_of(s_maker, &b); }
    const bool toc = s_name && s_maker && a == b && ta == tb && (!a || ta);
    s_toc = toc ? ta : 0;
    const bool hook = gt5_ppu_hook_in_build("race_enter", nullptr, nullptr) != 0;
    const bool funcs = s_name && s_maker && registered(s_name) && registered(s_maker);
    s_found = toc && hook && funcs && gt5_telemetry_race_found();
    if (s_short && !registered(s_short)) s_short = 0;
    s_rows_found = s_found && (gt5_ppu_hook_in_build("row_name", nullptr, nullptr) != 0 || gt5_hud_rows_found());
    gt5_settings_on_change("GT5_HUD_NAMES", read_rows, nullptr);
    read_rows(nullptr, nullptr, nullptr, nullptr);
    if (gt5_setting_is("GT5_HUD_NAMES", "cars"))
        fprintf(stderr, "[passcard] the running order: %s (short name %08X)\n", s_rows_found ? "the cars' names" :
                "GT5_HUD_NAMES is set, but this executable doesn't have all it needs: the drivers' names", s_short);
    gt5_settings_on_change("GT5_HUD_OVERTAKE", read_setting, nullptr);
    if (gt5_setting_bool("GT5_HUD_OVERTAKE", 0)) {
        if (s_found) fprintf(stderr, "[passcard] overtaken cars are named (name %08X, maker %08X, toc %08X)\n", s_name, s_maker, s_toc);
        else fprintf(stderr, "[passcard] GT5_HUD_OVERTAKE is set, but this executable doesn't have all it needs (name %08X, maker %08X%s%s%s%s):"
                             " no card\n", s_name, s_maker, toc ? "" : ", toc", funcs ? "" : ", not callable", hook ? "" : ", no car entry in this build",
                     gt5_telemetry_race_found() ? "" : ", no race order");
        read_setting(nullptr, nullptr, nullptr, nullptr);
    }
}

// gt5_racecars.cpp's gt5_hook_race_enter: a car has entered a race (r3 was the Organizer). Its name, and those of any car entered before
// that isn't known yet. ctx is as the game's function left it; the result in r3 stays.
extern "C" void gt5_passcard_race_enter(ppu_context* ctx, uint32_t organizer)
{
    if (!s_on.load(std::memory_order_relaxed) && !s_rows_found) return;   // the running order's: always, the switch works in a race
    uint64_t car[passcard::MAX];
    const int n = gt5_telemetry_race_cars(organizer, car, passcard::MAX);
    const uint64_t r3 = ctx->gpr[3];
    for (int i = 0; i < n; i++) {
        if (!car[i]) continue;
        {
            std::lock_guard<std::mutex> lk(s_mx);
            if (s_cars.count(car[i])) continue;
        }
        const Car c = ask(ctx, car[i]);
        if (passcard::beyond_latin(c.name.c_str())) s_beyond.store(true);
        static int said;
        if (said < 3) {
            said++;
            fprintf(stderr, "[passcard] car %016llX: \"%s\", \"%s\", \"%s\"\n", (unsigned long long)car[i], c.maker.c_str(), c.name.c_str(), c.brief.c_str());
        }
        std::lock_guard<std::mutex> lk(s_mx);
        if (s_cars.size() > 2000) s_cars.clear();
        s_cars[car[i]] = c;
    }
    ctx->gpr[3] = r3;
    std::lock_guard<std::mutex> lk(s_mx);
    briefs(car, n > 0 ? n : 0);
}

// The running order names the cars: is it wanted, can it be had, and the name for a row (32 bytes; false: the driver's stays).
extern "C" int gt5_passcard_rows(void) { return s_rows.load(std::memory_order_relaxed) ? 1 : 0; }
extern "C" int gt5_passcard_rows_found(void) { return s_rows_found ? 1 : 0; }
extern "C" int gt5_passcard_row(uint32_t slot, char out[32])
{
    if (slot >= (uint32_t)kSlots) return 0;
    const Brief& b = s_brief[slot];
    for (int tries = 0; tries < 8; tries++) {
        const uint32_t g = b.gen.load(std::memory_order_acquire);
        if (g & 1u) continue;
        memcpy(out, b.text, 32);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (b.gen.load(std::memory_order_relaxed) == g) return out[0] != 0;
    }
    return 0;
}

// The race display's state is given a car's driver's name: r3 the state, r4 the car, r5 the name. 1: written here.
extern "C" int gt5_pre_row_name(ppu_context* ctx)
{
    if (!s_rows.load(std::memory_order_relaxed)) return 0;
    char text[64] = {};
    if (!gt5_passcard_row((uint32_t)ctx->gpr[4], text)) return 0;
    const uint32_t to = (uint32_t)ctx->gpr[3] + 0x3375u + 64u * (uint32_t)ctx->gpr[4];
    memcpy(vm_base + to, text, 64);
    ctx->gpr[3] = to;
    return 1;
}
extern "C" void gt5_hook_row_name(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

extern "C" int gt5_passcard_found(void) { return s_found ? 1 : 0; }
extern "C" int gt5_passcard_wanted(void) { return s_on.load(std::memory_order_relaxed) ? 1 : 0; }
extern "C" int gt5_passcard_beyond_latin(void) { return s_on.load(std::memory_order_relaxed) && s_beyond.load(std::memory_order_relaxed) ? 1 : 0; }

extern "C" void gt5_passcard_update(double t, const int* order, int n, int me, const float* away_m, const uint64_t* car)
{
    if (rsx_replay_on() == 1) { s_rule.n = 0; return; }        // a replay: none, and the next race starts afresh
    const int k = s_rule.feed(t, order, n, me, away_m);
    if (k < 0) return;
    int place = 0;
    for (int i = 0; i < n; i++) if (order[i] == me) place = i + 1;
    std::lock_guard<std::mutex> lk(s_mx);
    auto it = car[k] ? s_cars.find(car[k]) : s_cars.end();
    if (it == s_cars.end() || (it->second.name.empty() && it->second.maker.empty())) {
        static bool said;                                      // switched on in the middle of a race, say
        if (!said) { said = true; fprintf(stderr, "[passcard] an overtaken car's name isn't known (it is read as a race loads)\n"); }
        return;
    }
    put_up(it->second, place, now_s());
}

extern "C" int gt5_passcard_read(Gt5PassCard* out)
{
    if (!s_on.load(std::memory_order_relaxed)) return 0;
    const double t = now_s();
    std::lock_guard<std::mutex> lk(s_mx);
    if (s_is_up && t - s_up.t >= (s_waiting ? kShowOthersWait : kShow)) s_is_up = false;
    while (!s_is_up && s_waiting) {
        s_up = s_wait[0];
        for (int i = 1; i < s_waiting; i++) s_wait[i - 1] = s_wait[i];
        s_waiting--;
        if (t - s_up.t > 6.0) continue;                        // nobody drew it in time (the menu was open)
        s_up.t = t;
        s_is_up = true;
    }
    if (!s_is_up) return 0;
    snprintf(out->maker, sizeof out->maker, "%s", s_up.car.maker.c_str());
    snprintf(out->name, sizeof out->name, "%s", s_up.car.name.c_str());
    out->place = s_up.place;
    const double in = t - s_up.t, left = kShow - in;
    out->alpha = (float)(in < kSoft ? in / kSoft : left < kSoft ? left / kSoft : 1.0);
    return 1;
}
