// Speed, power and torque in the unit the player picks.
//
// GT5_UNIT_SPEED    kmh, mph                unset = the game's choice (its Options > Units)
// GT5_UNIT_POWER    hp, ps, cv, ch, kw      unset = the game's choice
// GT5_UNIT_TORQUE   ftlb, kgfm, nm          unset = the game's choice
// All follow the settings registry, so the in-game menu changes them while the game runs (a page that is already open
// keeps its text until it is opened again). Unset, nothing here touches the game.
//
// The game has one object with its units, and everything it shows goes through it: the codes of the units, the
// conversions (the game counts in PS and kgf-m) and the names. Its language fills it in: American English HP, ft-lb and mph,
// British English BHP, kgf-m and mph, French CH and N-m, Spanish and Italian CV and N-m, German and Russian kW and N-m, Portuguese
// CV and kgf-m, Japanese PS and kgf-m. After that the game's options put the player's own choice for the distance (km or
// miles: the game's Options > Units). That page has rows for power, torque and temperature too, but hidden (read in
// Europe 2.11's page file; a US 2.11 player's screenshot shows the same), and what they save is never used.
//
//   +0x00 the language   +0x04 distance and speed: 0 km, 1 miles   +0x08 power: 0 PS, 1 HP, 2 kW
//   +0x0C torque: 0 kgf-m, 1 ft-lb, 2 N-m   +0x10 fuel consumption   +0x14 temperature (never shown)
//
// Here the two script functions the game's options call, MUnit.SetUnitSystemByLanguage and SetUnitOfVelocity, are run
// through a host function: after each of them the player's codes are put in the object, the game's own are remembered
// and come back when the setting is taken away.
//
// The names. "PS", "CV" and "CH" are one unit (code 0), named by the game's language: PS in English. For the player's
// choice the name is taken from the game's own list: its names by language (16 words, one a language) all get the one
// for that language, and the key under which the car pages look a name up (POWER_PS ...) is the one with that name. That
// second list is in another order than the codes: the game's own kW (German) looks up BHP there, kW picked here looks up
// kW.
//
// Found, not fixed: the two script functions by their names, in the code that registers them, the object in both of
// them, the lists by what is in them. Checked on the five executables at hand (Europe 1.00, Asia 1.00, Asia 2.01, Europe
// 2.11, whose code US 2.11 has too, Europe 2.17). One that doesn't have all of it is logged and left alone.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <mutex>

#include "gt5_find.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" void ps3_on_loaded(void (*fn)(void));
// The settings registry (ps3recomp runtime/settings/gt5_settings.h).
extern "C" int gt5_setting_is(const char* key, const char* value);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);

// The lifted function table (generated/ppu_recomp_table.cpp): guest address -> lifted function.
struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

typedef void (*Lifted)(ppu_context*);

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

int32_t simm(uint32_t w) { return (int32_t)(int16_t)(w & 0xFFFFu); }

Lifted lifted(uint32_t code)
{
    for (uint64_t i = 0; code && i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

void run(ppu_context* ctx, Lifted fn)
{
    fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

// ---- the choices -------------------------------------------------------------------------------------------------

struct Power {
    const char* value;   // GT5_UNIT_POWER
    uint32_t code;
    int named_by;        // the language whose name for code 0 is wanted; -1 = the name isn't touched
    int key;             // the key with that name, in kKeys
};
const Power kPower[] = {
    {"hp", 1, -1, 1}, {"ps", 0, 0, 0}, {"cv", 0, 4, 5}, {"ch", 0, 3, 3}, {"kw", 2, -1, 4},
};
struct Unit {
    const char* value;   // GT5_UNIT_TORQUE, GT5_UNIT_SPEED
    uint32_t code;
};
const Unit kTorque[] = {{"ftlb", 1}, {"kgfm", 0}, {"nm", 2}};
const Unit kSpeed[] = {{"kmh", 0}, {"mph", 1}};

// The game's lists: the names for code 0 (the first five languages are enough to know them) and the keys, which all
// start with POWER_.
const char* const kNames[] = {"PS", "PS", "PS", "CH", "CV"};
const char* const kKeys[] = {"PS", "HP", "BHP", "CH", "KW", "CV"};
const char kKeyStart[] = "POWER_";
const int kLanguages = 16, kKeyCount = 6;

const uint32_t kAtLanguage = 0, kAtSpeed = 4, kAtPower = 8, kAtTorque = 12;

// ---- what was found -----------------------------------------------------------------------------------------------

const char* s_missing = "the game's units";      // nullptr = everything was found
uint32_t s_object;
uint32_t s_names, s_names_own[kLanguages];       // the list of names, and what is in it
uint32_t s_keys, s_keys_own[kKeyCount];          // the list of keys
struct Call {
    uint32_t opd;
    Lifted game;
} s_system, s_distance;                          // SetUnitSystemByLanguage, SetUnitOfVelocity

// ---- the player's units in the game's object -------------------------------------------------------------------------

std::mutex s_mu;
bool s_wrapped;                                  // the two functions are run through here
bool s_in_call;                                  // one of them is running: its end puts the player's units in
bool s_put;                                      // the player's units are in the object
uint32_t s_own_speed, s_own_power, s_own_torque; // what the game had there
uint32_t s_put_speed, s_put_power, s_put_torque; // what was put there
const Power* s_power;                            // the player's choice, nullptr = the game's
const Unit *s_torque, *s_speed;

const char* power_name(uint32_t code) { return code == 1 ? "hp" : code == 2 ? "kw" : "ps/cv"; }
const char* torque_name(uint32_t code) { return code == 1 ? "ftlb" : code == 2 ? "nm" : "kgfm"; }

void name_units()   // under s_mu
{
    const int by = s_power ? s_power->named_by : -1;
    for (int i = 0; i < kLanguages; i++) wr32(s_names + 4u * (uint32_t)i, s_names_own[by < 0 ? i : by]);
    for (int i = 0; i < kKeyCount; i++)          // the game takes the key in the place of the code
        wr32(s_keys + 4u * (uint32_t)i, s_keys_own[s_power && (uint32_t)i == s_power->code ? s_power->key : i]);
}

void take_back()    // under s_mu (a value that is no longer the player's was put there by the game: it stays)
{
    if (!s_put) return;
    if (rd32(s_object + kAtSpeed) == s_put_speed) wr32(s_object + kAtSpeed, s_own_speed);
    if (rd32(s_object + kAtPower) == s_put_power) wr32(s_object + kAtPower, s_own_power);
    if (rd32(s_object + kAtTorque) == s_put_torque) wr32(s_object + kAtTorque, s_own_torque);
    s_put = false;
}

void put()          // under s_mu, after take_back
{
    const uint32_t speed = rd32(s_object + kAtSpeed), power = rd32(s_object + kAtPower), torque = rd32(s_object + kAtTorque);
    if (speed > 1 || power > 2 || torque > 2) return;   // not the units
    name_units();
    static uint32_t said = ~0u;
    const uint32_t language = rd32(s_object + kAtLanguage);
    const uint32_t say = (s_power ? (uint32_t)(s_power - kPower) : 15u) | (s_torque ? (uint32_t)(s_torque - kTorque) : 15u) << 4 |
                         power << 8 | torque << 10 | (language & 31u) << 12 | (s_speed ? s_speed->code : 3u) << 17 | speed << 19;
    if (say != said && (s_speed || s_power || s_torque || said != ~0u))
        fprintf(stderr, "[units] speed %s, power %s, torque %s (the game's own for its language %u: %s, %s, %s)\n",
                s_speed ? s_speed->value : "as in the game", s_power ? s_power->value : "as in the game",
                s_torque ? s_torque->value : "as in the game", language, speed ? "mph" : "kmh", power_name(power), torque_name(torque));
    said = say;
    if (!s_speed && !s_power && !s_torque) return;
    s_own_speed = speed;
    s_put_speed = s_speed ? s_speed->code : speed;
    wr32(s_object + kAtSpeed, s_put_speed);
    s_own_power = power;
    s_own_torque = torque;
    s_put_power = s_power ? s_power->code : power;
    s_put_torque = s_torque ? s_torque->code : torque;
    wr32(s_object + kAtPower, s_put_power);
    wr32(s_object + kAtTorque, s_put_torque);
    s_put = true;
}

// The game's function, with the game's own units in the object, then the player's.
void run_units(ppu_context* ctx, Lifted game)
{
    {
        std::lock_guard<std::mutex> lk(s_mu);
        take_back();
        s_in_call = true;
    }
    run(ctx, game);
    std::lock_guard<std::mutex> lk(s_mu);
    s_in_call = false;
    put();
}

void set_system(ppu_context* ctx) { run_units(ctx, s_system.game); }
void set_distance(ppu_context* ctx) { run_units(ctx, s_distance.game); }

void refresh(bool at_start)
{
    const Power* power = nullptr;
    const Unit *torque = nullptr, *speed = nullptr;
    for (const Power& p : kPower)
        if (gt5_setting_is("GT5_UNIT_POWER", p.value)) power = &p;
    for (const Unit& t : kTorque)
        if (gt5_setting_is("GT5_UNIT_TORQUE", t.value)) torque = &t;
    for (const Unit& v : kSpeed)
        if (gt5_setting_is("GT5_UNIT_SPEED", v.value)) speed = &v;
    std::lock_guard<std::mutex> lk(s_mu);
    if (!speed && !power && !torque && !s_wrapped) return;   // the game as it is
    if (s_missing) {
        static bool said;
        if (!said)
            fprintf(stderr, "[units] %s not found in this executable: GT5_UNIT_SPEED, GT5_UNIT_POWER and GT5_UNIT_TORQUE ignored\n", s_missing);
        said = true;
        return;
    }
    s_power = power;
    s_torque = torque;
    s_speed = speed;
    if (!s_wrapped) {
        wr32(s_system.opd, s_system.opd);
        wr32(s_distance.opd, s_distance.opd);
        s_wrapped = true;
    }
    if (s_in_call || at_start) return;             // at the start the game has no units yet: its first call brings them
    take_back();
    put();
}

void changed(const char*, const char*, const char*, void*) { refresh(false); }

// ---- the search ----------------------------------------------------------------------------------------------------

bool is_text(uint32_t ea, const char* text, const char* start = "")
{
    const size_t before = strlen(start), len = strlen(text) + 1;
    return ea >= 0x10000u && ea < 0x02000000u - before - len && !memcmp(vm_base + ea, start, before) &&
           !memcmp(vm_base + ea + before, text, len);
}

// The one list in the game's data whose words point at these texts.
uint32_t find_list(const char* const* text, int n, const char* start = "")
{
    const gt5_find_segs* s = gt5_find_segments();
    uint32_t found = 0;
    for (uint32_t ea = s->data_lo; ea + 4u * (uint32_t)kLanguages <= s->data_hi; ea += 4) {
        int i = 0;
        while (i < n && is_text(rd32(ea + 4u * (uint32_t)i), text[i], start)) i++;
        if (i < n) continue;
        if (found) return 0;
        found = ea;
    }
    return found;
}

// What a register holds before ea, looking a few instructions back: lis / addi, or a load from the TOC.
uint32_t held(uint32_t ea, uint32_t reg, uint32_t toc, int back)
{
    for (int k = 1; k <= back; k++) {
        const uint32_t w = rd32(ea - 4u * (uint32_t)k), op = w >> 26, rt = (w >> 21) & 31, ra = (w >> 16) & 31;
        if (rt != reg) continue;
        if (op == 15 && ra == 0) return (w & 0xFFFFu) << 16;
        if (op == 14 && ra != 0) {
            const uint32_t base = held(ea - 4u * (uint32_t)k, ra, toc, back);
            return base ? base + (uint32_t)simm(w) : 0;
        }
        if (op == 32) return ra == 2 && gt5_find_in_image(toc + (uint32_t)simm(w)) ? rd32(toc + (uint32_t)simm(w)) : 0;
    }
    return 0;
}

// The object, from SetUnitOfVelocity: it asks its argument for a number (a virtual call, bctrl) and stores it, the
// distance's code, at +4.
uint32_t object_in(uint32_t opd)
{
    const uint32_t code = gt5_find_opd_code(opd), toc = gt5_find_opd_toc(opd);
    for (uint32_t ea = code; code && ea < code + 60 * 4; ea += 4) {
        if (rd32(ea) != 0x4E800421u) continue;
        for (uint32_t k = 1; k <= 4; k++) {
            const uint32_t w = rd32(ea + 4 * k);
            if ((w & 0xFFE00000u) != 0x90600000u) continue;          // stw r3,d(rX)
            const uint32_t base = held(ea + 4 * k, (w >> 16) & 31, toc, 4);
            const uint32_t at = base + (uint32_t)simm(w) - 4;
            return base && gt5_find_in_image(at) ? at : 0;
        }
        return 0;
    }
    return 0;
}

// SetUnitSystemByLanguage calls the object's own function: r3 = the object.
bool calls_with(uint32_t opd, uint32_t object)
{
    const uint32_t code = gt5_find_opd_code(opd), toc = gt5_find_opd_toc(opd);
    for (uint32_t ea = code + 8; code && ea < code + 60 * 4; ea += 4)
        if (gt5_find_call_target(ea) && held(ea, 3, toc, 5) == object) return true;
    return false;
}

// The script functions are registered one after the other: r4 = the name, r5 = the descriptor, then a call. The
// registers are followed from one of the two names to the other.
bool find_calls(uint32_t from, uint32_t toc)
{
    uint32_t r4 = 0, r5 = 0, system = 0, distance = 0;
    for (uint32_t ea = from - 0x20; ea < from + 0x400; ea += 4) {
        const uint32_t w = rd32(ea), op = w >> 26, rt = (w >> 21) & 31, ra = (w >> 16) & 31;
        uint32_t* r = rt == 4 ? &r4 : rt == 5 ? &r5 : nullptr;
        if (op == 18) {
            if (is_text(r4, "SetUnitSystemByLanguage")) system = r5;
            if (is_text(r4, "SetUnitOfVelocity")) distance = r5;
        } else if (r && op == 15 && ra == 0) {
            *r = (w & 0xFFFFu) << 16;
        } else if (r && op == 14 && ra == rt) {
            *r += (uint32_t)simm(w);
        } else if (r && op == 32 && ra == 2 && toc && gt5_find_in_image(toc + (uint32_t)simm(w))) {
            *r = rd32(toc + (uint32_t)simm(w));
        }
    }
    const uint32_t object = distance ? object_in(distance) : 0;
    if (!object || !system || !calls_with(system, object)) return false;
    s_system = {system, lifted(gt5_find_opd_code(system))};
    s_distance = {distance, lifted(gt5_find_opd_code(distance))};
    s_object = object;
    return s_system.game && s_distance.game;
}

bool find_object()
{
    const uint32_t name = gt5_find_string("SetUnitSystemByLanguage", 0);
    uint32_t ref[64], toc[256];
    const int n = name ? gt5_find_refs(name, ref, 64) : 0, tocs = gt5_find_tocs(toc, 256);
    for (int i = 0; i < n && i < 64; i++) {
        const uint32_t w = rd32(ref[i]);
        if (((w >> 21) & 31) != 4) continue;                         // the name is the second argument
        if ((w >> 26) != 32) {                                       // lis / addi
            if (find_calls(ref[i], 0)) return true;
            continue;
        }
        for (int t = 0; t < tocs && t < 256; t++) {                  // from the TOC: the one with the name there
            const uint32_t slot = toc[t] + (uint32_t)simm(w);
            if (gt5_find_in_image(slot) && rd32(slot) == name && find_calls(ref[i], toc[t])) return true;
        }
    }
    return false;
}

const char* find_units()
{
    if (!find_object()) return "the game's units are";
    if (!(s_names = find_list(kNames, 5)) || !(s_keys = find_list(kKeys, kKeyCount, kKeyStart))) return "the units' names are";
    for (int i = 0; i < kLanguages; i++) s_names_own[i] = rd32(s_names + 4u * (uint32_t)i);
    for (int i = 0; i < kKeyCount; i++) s_keys_own[i] = rd32(s_keys + 4u * (uint32_t)i);
    ppu_register_function(s_system.opd, set_system);     // under the descriptors' addresses: nothing calls them until
    ppu_register_function(s_distance.opd, set_distance); // refresh points the descriptors at themselves
    return nullptr;
}

void units_loaded()
{
    s_missing = find_units();
    refresh(true);
    gt5_settings_on_change("GT5_UNIT_SPEED", changed, nullptr);
    gt5_settings_on_change("GT5_UNIT_POWER", changed, nullptr);
    gt5_settings_on_change("GT5_UNIT_TORQUE", changed, nullptr);
}

const int s_registered = (ps3_on_loaded(units_loaded), 0);

}  // namespace

// Whether this executable has what the three settings need (gt5_features.cpp, the F1 menu).
extern "C" int gt5_units_found(void) { return s_missing ? 0 : 1; }
// The game's own speed (0 km/h, 1 mph) and power (0 PS, 1 hp, 2 kW), under what the player picked; 0 = it has none yet.
extern "C" int gt5_units_own(int* speed, int* power)
{
    std::lock_guard<std::mutex> lk(s_mu);
    if (s_missing || !vm_base) return 0;
    const uint32_t v = s_put ? s_own_speed : rd32(s_object + kAtSpeed), p = s_put ? s_own_power : rd32(s_object + kAtPower);
    if (v > 1 || p > 2 || !(v | p | rd32(s_object + kAtLanguage) | rd32(s_object + kAtTorque))) return 0;
    *speed = (int)v;
    *power = (int)p;
    return 1;
}
