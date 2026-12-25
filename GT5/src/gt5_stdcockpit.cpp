// gt5_stdcockpit.cpp - standard cars with the cockpit of their premium relative (GT5_STD_COCKPIT=1; the row "Standard car
// cockpits"). Written from the game's code and its files; NOT seen in a race yet (see "Not known" below).
//
// What the game does (2.11; Europe and North America have the same code; 2.17 has the same functions, word for word but
// for the branches, and Asia 2.01 the same with the info's place in the car 0x20 lower):
//   - Since the 2.00 update every standard car has an interior file of its own (/car/interior/<model>): a dark shape of
//     the cabin, 40 to 260 KB; a premium car's has 1.1 MB and more. It is asked for (0x002D289C kind 3, from 0x002C7670)
//     only for the car a player drives (the car's byte +0xF0), never for the others in the race.
//   - It is lit and drawn as a real cabin when the car is a premium one, or when bit 0x20 of the first half word of the
//     car's /car/info file is set (0x002C48FC, 0x002C6930, 0x002C8FF8, 0x002C9058). 14 standard cars have that bit: race
//     cars and open cars with a real interior file. Without it the cabin stays dark.
//   - The driver's eye is entry 0x19 of the info's list of places (+0x40 how many, +0x44 where, 32 bytes each: x, y, z,
//     three angles, field of view); the steering wheel's place is entry 0x1D (x, y, z, 0, sine, cosine of its tilt).
// What this does: for the standard cars listed in gt5_stdcockpit_pairs.h, the interior and the dials (/car/meter) the
// game asks for are the listed premium car's (gt5_modfiles.cpp's path lookup hook; a mod's own file wins), and once
// the car's info is in memory (hook:car_info on the function that hands it out) the bit is set and the two places are
// the premium car's: what the game's own files say for a standard car with a real cabin. Only in memory, only for the
// car a player drives. The body, the lights, the wheels and all driving numbers stay the car's own.
// The list was made from 2.11's files: the same car, else its family, else the same maker's nearest in size, with the
// wheel on the same side. Every other standard car keeps the game's dark cabin.
// The dials go with the cabin only: the dealership and the garage ask for a car's dials without its cabin (a premium car's
// model there has one of its own), and with another car's dials a standard car's body came out black there.
// 1.00 has no cabin and no driver's eye for standard cars (its info files have 26 places, the eye's isn't one of them): there
// the option does nothing and says so.
// Not known (no game was run): how well body and cabin meet (pillars, the top of the dash, the doors), and whether the
// driver's hands, which come with the car's body, hold the other cabin's wheel.
#include "ppu_context.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp

namespace {

struct StdDonor { const char* code; const char* label; float eye[3]; float wheel[5]; };
struct StdPair { const char* code; const char* label; int donor; char how; };
#include "gt5_stdcockpit_pairs.h"
const int kPairs = (int)(sizeof kStdPairs / sizeof kStdPairs[0]);
const int kDonors = (int)(sizeof kStdDonors / sizeof kStdDonors[0]);

bool s_v201;                           // Asia 2.01: two of the premium cars came later (kLater), its cars keep their dark cabin
uint32_t s_info_in_car = 0x390;        // the car's object: its info's holder (the function's r3 is this place); Asia 2.01 0x370
const uint32_t kNameInCar = 0x104;     // its model's name, 12 bytes
const uint32_t kCabinInCar = 0xF0;     // byte: the car has its cabin loaded (a player drives it)
const uint32_t kEye = 0x19, kWheel = 0x1D, kPlace = 32;

// Premium cars that aren't on 1.00's disc: whether 2.01 has them isn't known, and a file that isn't there isn't tried out.
const char* const kLater[] = {"00370025", "00080012"};   // Volkswagen 1200 '66, Jaguar XJR-9 '88

std::atomic<bool> g_on{false};
std::mutex g_mu;                        // the two lists of what was said
int g_lines;
char g_said[48][40];

uint32_t rd32(uint32_t a) { const unsigned char* p = vm_base + a; return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
float rdf(uint32_t a) { const uint32_t v = rd32(a); float f; memcpy(&f, &v, 4); return f; }
void wrf(uint32_t a, float f)
{
    uint32_t v;
    memcpy(&v, &f, 4);
    unsigned char* p = vm_base + a;
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
}
bool guest(uint64_t a, uint32_t n) { return a >= 0x10000 && a + n <= 0xD0000000ull; }

// True the first time in this session for this text (at most 48 of them).
bool first(const char* key)
{
    std::lock_guard<std::mutex> lk(g_mu);
    for (int i = 0; i < g_lines; i++)
        if (!strcmp(g_said[i], key)) return false;
    if (g_lines >= 48) return false;
    snprintf(g_said[g_lines++], sizeof g_said[0], "%s", key);
    return true;
}

// Whose cabin was swapped, and when: the game asks for the dials of the same car right after it.
struct Cabin { char code[16]; std::chrono::steady_clock::time_point at; } g_cabins[4];
int g_cabin_n;
const int kDialsAfter = 30;             // seconds; a slow disk's loading, but not the way from a race back to the garage

void cabin_asked(const char* code)
{
    std::lock_guard<std::mutex> lk(g_mu);
    Cabin& c = g_cabins[g_cabin_n++ & 3];
    snprintf(c.code, sizeof c.code, "%s", code);
    c.at = std::chrono::steady_clock::now();
}
bool cabin_was_asked(const char* code)
{
    std::lock_guard<std::mutex> lk(g_mu);
    const auto now = std::chrono::steady_clock::now();
    for (const Cabin& c : g_cabins)
        if (c.code[0] && !strcmp(c.code, code) && now - c.at < std::chrono::seconds(kDialsAfter)) return true;
    return false;
}

// The pair of a model code (n characters), or null. The list is sorted by code.
const StdPair* pair_of(const char* code, size_t n)
{
    int a = 0, b = kPairs - 1;
    while (a <= b) {
        const int m = (a + b) / 2;
        int c = strncmp(kStdPairs[m].code, code, n);
        if (!c && kStdPairs[m].code[n]) c = 1;
        if (!c) {
            if (s_v201)
                for (const char* l : kLater)
                    if (!strcmp(kStdDonors[kStdPairs[m].donor].code, l)) return nullptr;
            return &kStdPairs[m];
        }
        if (c < 0) a = m + 1; else b = m - 1;
    }
    return nullptr;
}

const char* how_text(char h) { return h == 't' ? "the same car" : h == 'f' ? "its family" : "the maker's nearest in size"; }

void loaded()
{
    const char* v = getenv("GT5_STD_COCKPIT");
    if (!(v && atoi(v) != 0)) return;
    unsigned at = 0;
    if (!gt5_ppu_hook_in_build("car_info", &at, nullptr) || !gt5_ppu_hook_in_build("modfile_alias", nullptr, nullptr)) {
        fprintf(stderr, "[std-cockpit] not for this version of the game (it needs 2.01, 2.11 or 2.17): standard cars keep the game's own "
                        "view\n");
        return;
    }
    if (at == 0x0035B7CC) { s_info_in_car = 0x370; s_v201 = true; }
    g_on = true;
    fprintf(stderr, "[std-cockpit] on: %d standard cars get the cockpit of one of %d premium cars (hook at 0x%08X)\n", kPairs, kDonors,
            at);
}

struct AtLoad { AtLoad() { ps3_on_loaded(loaded); } } g_at_load;

}  // namespace

// For the menu: whether this copy of the game can have it.
extern "C" int gt5_stdcockpit_found(void)
{
    return gt5_ppu_hook_in_build("car_info", nullptr, nullptr) && gt5_ppu_hook_in_build("modfile_alias", nullptr, nullptr) ? 1 : 0;
}

extern "C" int gt5_stdcockpit_on(void) { return g_on.load(std::memory_order_relaxed) ? 1 : 0; }

// gt5_modfiles.cpp's path lookup hook (the game holds its device list's lock there: a look-up in a fixed list, no file
// work): 1 and the path to use for `key` (normalised: "car/interior/00030002"), or 0 = as the game asked.
extern "C" int gt5_stdcockpit_alias(const char* key, char* out, size_t cap)
{
    if (!g_on.load(std::memory_order_relaxed) || !key || strncmp(key, "car/", 4) != 0) return 0;
    const bool cabin = !strncmp(key + 4, "interior/", 9), dials = !cabin && !strncmp(key + 4, "meter/", 6);
    if (!cabin && !dials) return 0;
    const char* code = key + (cabin ? 13 : 10);
    const size_t n = strlen(code);
    if (!n || n > 12 || strchr(code, '/')) return 0;
    const char* what = cabin ? "cockpit" : "dials";
    const StdPair* p = pair_of(code, n);
    if (!p) {
        if (first(key)) fprintf(stderr, "[std-cockpit] the game asks for the %s of %s: a premium car or one without a pair, its own\n",
                                what, code);
        return 0;
    }
    if (dials && !cabin_was_asked(p->code)) return 0;     // a menu shows the car: the game's own way
    const StdDonor& d = kStdDonors[p->donor];
    const int l = snprintf(out, cap, "/car/%s/%s", cabin ? "interior" : "meter", d.code);
    if (l < 0 || (size_t)l >= cap) return 0;
    if (cabin) cabin_asked(p->code);
    if (first(key)) fprintf(stderr, "[std-cockpit] the game asks for the %s of %s (%s): %s's (%s), %s\n", what, p->label, p->code, d.label,
                            d.code, how_text(p->how));
    return 1;
}

// src/native/ppu_natives.txt, hook:car_info: runs after the game's function that hands out a car's info file in memory (r3 on
// entry the car's holder of it; the result the info, 0 while it is not loaded).
extern "C" void gt5_hook_car_info(ppu_context* ctx, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    if (!g_on.load(std::memory_order_relaxed)) return;
    const uint32_t info = (uint32_t)ctx->gpr[3], car = (uint32_t)r3 - s_info_in_car;
    if (!guest(info, 0x80) || (info & 3) || !guest(car, s_info_in_car + 4)) return;
    if (vm_base[info + 1] & 0x20) return;            // a real cabin already: the game's own bit, or done here
    if (!vm_base[car + kCabinInCar]) return;         // a car without its cabin
    const char* name = (const char*)vm_base + car + kNameInCar;
    const size_t n = strnlen(name, 12);
    if (n < 4) return;
    const StdPair* p = pair_of(name, n);
    if (!p) return;
    const uint32_t places = rd32(info + 0x40), at = rd32(info + 0x44);
    char key[40];
    snprintf(key, sizeof key, "info/%s", p->code);
    if (places <= kWheel || places > 64 || !guest(at, places * kPlace)) {
        if (first(key)) fprintf(stderr, "[std-cockpit] %s (%s): its info file has %u places, no driver's eye: left as it is\n", p->label,
                                p->code, places);
        return;
    }
    const StdDonor& d = kStdDonors[p->donor];
    const uint32_t eye = at + kEye * kPlace, wheel = at + kWheel * kPlace;
    const float e[3] = {rdf(eye), rdf(eye + 4), rdf(eye + 8)};
    for (int i = 0; i < 3; i++) wrf(eye + 4 * i, d.eye[i]);
    for (int i = 0; i < 3; i++) wrf(wheel + 4 * i, d.wheel[i]);
    wrf(wheel + 16, d.wheel[3]);
    wrf(wheel + 20, d.wheel[4]);
    vm_base[info + 1] |= 0x20;                       // last: the bit is also the mark that this is done
    if (first(key)) fprintf(stderr, "[std-cockpit] %s (%s): cabin lit as a real one, the driver's eye %.3f %.3f %.3f -> %.3f %.3f %.3f "
                                    "(%s's)\n", p->label, p->code, e[0], e[1], e[2], d.eye[0], d.eye[1], d.eye[2], d.label);
}
