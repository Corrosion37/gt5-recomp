// gt5_stdcockpit.cpp - standard cars with the cockpit of their premium relative (GT5_STD_COCKPIT=1; the row "Standard car
// cockpits"). Written from the game's code and its files; what was looked at in the game: see "Seen in 2.11" below.
//
// What the game does (2.11; Europe and North America have the same code; 2.17 has the same functions, word for word but
// for the branches, and Asia 2.01 the same with the info's place in the car 0x20 lower):
//   - Since the 2.00 update every standard car has an interior file of its own (/car/interior/<model>): a dark shape of
//     the cabin, 40 to 260 KB; a premium car's has 1.1 MB and more. It is asked for (0x002D289C kind 3, from 0x002C7670)
//     only for the car a player drives (the car's byte +0xF0), never for the others in the race.
//   - It is lit and drawn as a real cabin when the car is a premium one, or when bit 0x20 of the first half word of the
//     car's /car/info file is set (0x002C48FC, 0x002C6930, 0x002C8FF8, 0x002C9058). 14 standard cars have that bit: race
//     cars and open cars with a real interior file. Without it the cabin stays dark.
//   - The driver's eye is entry 0x1A of the info's list of places (+0x40 how many, +0x44 where, 32 bytes each: x, y, z,
//     three angles, field of view, flags; 0x00475BC4 asks for that number, 0x1B is the view back from the same seat). The hands
//     are put on a steering wheel whose numbers begin what the info says of the driver (GTPilot::CarGeometry; +0x50 where, behind the list in every
//     file): x, y, z, 0, sine and cosine of its tilt, its radius (read one by one from 0x0028358C, 0x00283D44 and 0x00283D64).
//     Up to v1.3.0 this file wrote both one entry too early, into places nobody asks for: the eye and the hands stayed where
//     the car's own dark cabin has them, up to 17 and 21 cm away.
//   - A premium cabin's steering wheel, gear lever and wipers hang on joints of its model (the header's +0x98 how many, +0x9C
//     where, 0x80 bytes each, +0xA0 their names). The car keeps one table of where its joints are (car +0x9B4, 32 bytes a joint),
//     as long as the BODY's model has joints, and hands the same table to the body and to the cabin (0x002BA06C, called twice from
//     0x002C1420). A premium car's body has all the joints of its cabin. A standard car's body has one (one car's has six): for the
//     rest the game read what lies behind the table, and the wheel, whose points are given from its joint, was not to be seen.
// What this does: for the standard cars listed in gt5_stdcockpit_pairs.h, the interior and the dials (/car/meter) the
// game asks for are the listed premium car's (gt5_modfiles.cpp's path lookup hook; a mod's own file wins), and once
// the car's info is in memory (hook:car_info on the function that hands it out) the bit is set and the two places are
// the premium car's: what the game's own files say for a standard car with a real cabin. Only in memory, only for the
// car a player drives. The body, the lights, the wheels and all driving numbers stay the car's own.
// And where the car's table is shorter than the cabin's joints (wrap:cabin_joints), that one call gets a table of its own, made
// from the cabin's model: every joint in its rest place, the one named "steering" turned by the angle the captured car carries
// for it (+0x60, the angle the driver's hands are at). The gear lever stays in its middle place while the hand moves.
// The list was made from 2.11's files: the same car, else its family, else the same maker's nearest in size, with the
// wheel on the same side. Every other standard car keeps the game's dark cabin.
// The dials go with the cabin only: the dealership and the garage ask for a car's dials without its cabin (a premium car's
// model there has one of its own), and with another car's dials a standard car's body came out black there.
// 1.00 has no cabin and no driver's eye for standard cars (its info files have 26 places, the eye's isn't one of them): there
// the option does nothing and says so.
// Seen in 2.11 (cockpit view, the wheel straight and turned fully both ways): Skyline GTS-R (R31) '87, Esprit V8 SE '98 and, with
// the wheel on the left, Corvette Z06 (C5) '00: the driver's hands hold the other cabin's wheel. That was with the eye and the hands
// still at the car's own places (above); with the premium car's: Skyline GT-R V-spec N1 (R34) '99, right.
// The door mirrors: from the cockpit the game draws the cabin and the body's model 6 (GTBE_INTERIOR_SHARE), never the body itself. The two
// glasses are models 3 and 4 of the cabin; what holds them is in the cabin of most premium cars, but seven of the cabins used here
// count on their own body's model 6 for it, and a standard car's is empty: 42 cars of the list had two glasses in the air. For those
// (gt5_stdcockpit_mirrors.h) wrap:model_draw has the body's unused model 4 drawn there instead, made at the first picture from the
// cockpit: the mirrors' housings of the car's own body, in its own paint, each set behind its glass. The list says which triangles
// they are (numbers only, the shapes stay in the game's file) and has a check sum of what they were counted in: with another body
// file there are no housings, and then no glass either. Not seen in the game yet.
// Which car it is, is told by the two files that are drawn (the check sums of the cabin's glasses and of the body's triangles), not by a
// name: what is drawn is an object of its own (0x2700 bytes, made at 0x002C7670: the body +0x40, the cabin +0x70), and neither the
// model's name nor the byte "a player drives it" is in it; those are the car's (+0x104, +0xF0). The first version took the one for the
// other, found no name and did nothing, without a word. Bodies with the same triangles have the same places here, to 0.2 mm.
// Not known: how well body and cabin meet (pillars, the top of the dash, the doors) in the other cars of the list; 2.01 and 2.17.
#include "gt5_memwatch.h"
#include "ppu_context.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <mutex>

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp

namespace {

struct StdDonor { const char* code; const char* label; float eye[3]; float wheel[6]; };
struct StdPair { const char* code; const char* label; int donor; char how; };
#include "gt5_stdcockpit_pairs.h"
struct StdShell { uint16_t tris, bytes; uint32_t sum; uint16_t run[2][3][2]; };
struct StdHousing { uint8_t part, piece, side, shell; };
struct StdMirrors { const char* code; uint32_t glass; uint8_t first, count; struct Side { float turn, move[3]; } side[2]; };
#include "gt5_stdcockpit_mirrors.h"
const int kPairs = (int)(sizeof kStdPairs / sizeof kStdPairs[0]);
const int kDonors = (int)(sizeof kStdDonors / sizeof kStdDonors[0]);

bool s_v201;                           // Asia 2.01: two of the premium cars came later (kLater), its cars keep their dark cabin
uint32_t s_info_in_car = 0x390;        // the car's object: its info's holder (the function's r3 is this place); Asia 2.01 0x370
const uint32_t kNameInCar = 0x104;     // its model's name, 12 bytes
const uint32_t kCabinInCar = 0xF0;     // byte: the car has its cabin loaded (a player drives it)
const uint32_t kEye = 0x1A, kPlace = 32;
const uint32_t kDriver = 0x50, kWheelTilt = 16, kWheelRadius = 24;     // the info's part about the driver, and where the steering wheel's tilt and radius lie in it
// The car as it is drawn, another object than the one above: what this picture is drawn from (Asia 2.01 0x1154), its cabin's model, its table of joints.
uint32_t s_view_in_car = 0x1174;
const uint32_t kCabinModel = 0x70, kJointsFrom = 0x9B4, kJointsTo = 0x9B8;
// The cabins in the list have 9 to 24 joints. Of the game's other 900 cars with a cabin file, five (00570015, 00570018, 01690001,
// 01690002, 01690004) have 3 where their detailed body has 1: those stay as the game has them.
const uint32_t kMinJoints = 9, kMaxJoints = 64;

// Premium cars that aren't on 1.00's disc: whether 2.01 has them isn't known, and a file that isn't there isn't tried out.
const char* const kLater[] = {"00370025", "00080012"};   // Volkswagen 1200 '66, Jaguar XJR-9 '88

std::atomic<bool> g_on{false};
std::mutex g_mu;                        // the two lists of what was said
int g_lines;
char g_said[48][40];

uint32_t rd16(uint32_t a) { const unsigned char* p = vm_base + a; return (uint32_t)p[0] << 8 | p[1]; }
uint32_t rd32(uint32_t a) { const unsigned char* p = vm_base + a; return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
float rdf(uint32_t a) { const uint32_t v = rd32(a); float f; memcpy(&f, &v, 4); return f; }
void wr32(uint32_t a, uint32_t v)
{
    unsigned char* p = vm_base + a;
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
}
void wrf(uint32_t a, float f) { uint32_t v; memcpy(&v, &f, 4); wr32(a, v); }
bool guest(uint64_t a, uint32_t n) { return a >= 0x10000 && a + n <= 0xD0000000ull; }

// True the first time in this session for this text (at most 48 of them; `most`: fewer, for what a dealer's list of cars brings many of).
bool first(const char* key, int most = 48)
{
    std::lock_guard<std::mutex> lk(g_mu);
    for (int i = 0; i < g_lines; i++)
        if (!strcmp(g_said[i], key)) return false;
    if (g_lines >= most) return false;
    snprintf(g_said[g_lines++], sizeof g_said[0], "%s", key);
    return true;
}

// Whose cabin was swapped, and when: the game asks for the dials of the same car right after it.
struct Cabin { char code[16]; std::chrono::steady_clock::time_point at; } g_cabins[4];
int g_cabin_n;
char g_last_cabin[16];                  // the car whose cabin the game asked for last, swapped or not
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

// Whether one of the last four cabins swapped was for this car.
bool cabin_swapped(const char* code)
{
    std::lock_guard<std::mutex> lk(g_mu);
    for (const Cabin& c : g_cabins) if (!strcmp(c.code, code)) return true;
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

// --- the cabin's joints ---

struct Joint { float q[4], p[3]; };     // a turn (x, y, z, w) and a place, as in the game's table

// a, then b in a's own axes (the game's 0x00B30CE0).
void turn_mul(const float* a, const float* b, float* out)
{
    const float r[4] = {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
                        a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
    memcpy(out, r, sizeof r);
}
void turn_axis(float* q, int axis, float angle)
{
    float r[4] = {0, 0, 0, std::cos(angle * 0.5f)};
    r[axis] = std::sin(angle * 0.5f);
    turn_mul(q, r, q);
}
Joint joint_in(const Joint& parent, const Joint& j)
{
    Joint o;
    const float v[4] = {j.p[0], j.p[1], j.p[2], 0}, back[4] = {-parent.q[0], -parent.q[1], -parent.q[2], parent.q[3]};
    float t[4];
    turn_mul(parent.q, v, t);
    turn_mul(t, back, t);
    for (int i = 0; i < 3; i++) o.p[i] = parent.p[i] + t[i];
    turn_mul(parent.q, j.q, o.q);
    return o;
}

// The model's joints in the car, all in their rest place, the steering wheel's turned by `steer` (radians, within the joint's own
// limits). Joint record: +4 its parent, +0xF which limits hold (bit 0 / bit 3 the turn about x), +0x28 / +0x34 those limits, +0x40
// turn, +0x50 place, +0x5C three more angles. False when the model isn't as expected. `wheel`: the steering wheel's joint or -1.
bool cabin_joints(uint32_t model, uint32_t n, float steer, Joint* out, int* wheel)
{
    const uint32_t at = rd32(model + 0x9C), names = rd16(model + 0x9A), name_at = rd32(model + 0xA0);
    if (!guest(at, n * 0x80) || names > 256 || (names && !guest(name_at, names * 8))) return false;
    *wheel = -1;
    for (uint32_t i = 0; i < names; i++) {
        const uint32_t text = rd32(name_at + 8 * i), j = rd32(name_at + 8 * i + 4);
        if (j < n && guest(text, 9) && !memcmp(vm_base + text, "steering", 9)) *wheel = (int)j;
    }
    Joint own[kMaxJoints];
    int parent[kMaxJoints];
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t j = at + i * 0x80;
        for (int k = 0; k < 4; k++) own[i].q[k] = rdf(j + 0x40 + 4 * k);
        for (int k = 0; k < 3; k++) own[i].p[k] = rdf(j + 0x50 + 4 * k);
        for (int k = 2; k >= 0; k--) turn_axis(own[i].q, k, rdf(j + 0x5C + 4 * k));
        parent[i] = (int16_t)rd16(j + 4);
        if (parent[i] >= (int)n) return false;
        if ((int)i != *wheel) continue;
        const uint32_t limits = vm_base[j + 0xF];
        const float low = rdf(j + 0x28), high = rdf(j + 0x34);
        float a = steer;
        if ((limits & 1) && a < low) a = low;
        if ((limits & 8) && a > high) a = high;
        turn_axis(own[i].q, 0, a);
    }
    for (uint32_t i = 0; i < n; i++) {
        out[i] = own[i];
        uint32_t steps = 0;
        for (int p = parent[i]; p >= 0; p = parent[p]) {
            if (++steps > n) return false;               // a ring
            out[i] = joint_in(own[p], out[i]);
        }
        for (float f : out[i].q) if (!std::isfinite(f)) return false;
        for (float f : out[i].p) if (!std::isfinite(f)) return false;
    }
    return true;
}

// The steering wheel's angle in the captured car this picture is drawn from: what its own function for it (the class's table
// +0x78; 2.11 0x002A6240, the same words in 2.17 and 2.01) works out from the two captured moments. Another class: straight on.
bool captured_steer(uint32_t car, float* angle)
{
    const uint32_t view = rd32(car + s_view_in_car);
    if (!guest(view, 0x20) || !guest(rd32(view), 0x7C)) return false;
    const uint32_t entry = rd32(rd32(view) + 0x78);
    if (!guest(entry, 4)) return false;
    const uint32_t code = rd32(entry);
    static const uint32_t kWords[6] = {0x81230010, 0x81630014, 0xC003001C, 0xC0230018, 0xC1A90060, 0xC18B0060};
    if (!guest(code, sizeof kWords)) return false;
    for (int i = 0; i < 6; i++) if (rd32(code + 4 * i) != kWords[i]) return false;
    const uint32_t a = rd32(view + 0x10), b = rd32(view + 0x14);
    if (!guest(a, 0x64) || !guest(b, 0x64)) return false;
    const float v = rdf(view + 0x18) * rdf(a + 0x60) + rdf(view + 0x1C) * rdf(b + 0x60);
    if (!std::isfinite(v)) return false;
    *angle = v;
    return true;
}

// The calls of this thread that run on a frame of ours: that frame and the caller's own stack pointer. The wrapped function can't
// come back to itself (in 2.11 the eleven functions it reaches call nothing through a pointer and never it), so one place would do;
// kept per call all the same. The stack grows down: a call still running has its frame above the stack pointer of any call it
// makes, so an entry at or below that is a call the game left without returning (its longjmp), and is dropped.
struct Lowered { uint32_t frame, sp; };
struct LoweredList {
    Lowered e[4];
    int n = 0;
    void drop(uint32_t sp) { while (n && e[n - 1].frame <= sp) n--; }
    bool full() const { return n == 4; }
    void add(uint32_t frame, uint32_t sp) { e[n++] = {frame, sp}; }
    // The caller's stack pointer when the call that ends ran on a frame of ours, else 0.
    uint32_t end(uint32_t r1) { return n && e[n - 1].frame == r1 ? e[--n].sp : 0; }
};
thread_local LoweredList t_lowered;

// --- the door mirrors' housings ---

const uint32_t kModels = 0x30, kParts = 0x38, kModelLen = 0x30, kPartLen = 0x30;  // a model file's two lists, and how long one of each is
const uint32_t kCockpitModel = 6, kSpareModel = 4, kGlasses[2] = {3, 4};    // the body's (see the top of this file); the cabin's left and right glass
const uint32_t kOwnBytes = 0x4000;                                           // the 42 need up to 11.7 KB

// A body with its housings made: its list of parts, ours and the file's own, and where ours lies.
struct Housed { std::atomic<uint32_t> table{0}; uint32_t model = 0, was = 0, mem = 0; };
Housed g_housed[8];
int g_housed_n;
std::mutex g_housed_mu;

uint32_t check_sum(uint32_t at, uint32_t n, uint32_t sum)      // CRC-32, to be continued
{
    sum = ~sum;
    for (uint32_t i = 0; i < n; i++) {
        sum ^= vm_base[at + i];
        for (int k = 0; k < 8; k++) sum = sum >> 1 ^ (0xEDB88320u & (0u - (sum & 1u)));
    }
    return ~sum;
}

// A piece's triangle list: how many bits an index has, how many indexes there are (twice) and 0, 16 bits each; the indexes, highest
// bit first, filled up to two bytes; then two bits a triangle: 3 three new points, else one new one and an edge of the one before.
const uint32_t kMostTris = 2048;
bool list_read(uint32_t at, uint32_t bytes, uint32_t tris, uint16_t (*out)[3])
{
    const unsigned char* const p = vm_base + at;
    const uint32_t bits = rd16(at), n = rd16(at + 2), codes = 8 + (n * bits + 15) / 16 * 2;
    if (!bits || bits > 16 || rd16(at + 4) != n || rd16(at + 6) || codes + (tris * 2 + 7) / 8 > bytes) return false;
    uint32_t bit = 64, used = 0;
    const auto next = [&] {
        uint32_t v = 0;
        for (uint32_t k = 0; k < bits; k++, bit++) v = v << 1 | (p[bit >> 3] >> (7 - (bit & 7)) & 1u);
        used++;
        return (uint16_t)v;
    };
    uint16_t t[3] = {0, 0, 0};
    for (uint32_t i = 0; i < tris; i++) {
        const uint32_t code = p[codes + i / 4] >> (6 - i % 4 * 2) & 3u;
        if (used + (code == 3 ? 3 : 1) > n) return false;
        if (code == 3) { t[0] = next(); t[1] = next(); t[2] = next(); }
        else {
            const uint16_t a = code == 0 ? t[0] : code == 1 ? t[2] : t[1], b = code == 0 ? t[2] : code == 1 ? t[1] : t[0];
            t[0] = a; t[1] = b; t[2] = next();
        }
        memcpy(out[i], t, sizeof t);
    }
    return used == n;
}
uint32_t list_bytes(uint32_t bits, uint32_t tris) { return 8 + (tris * 3 * bits + 15) / 16 * 2 + (tris * 2 + 7) / 8 + 2; }
// Every triangle with three points of its own. The memory is 0 before.
void list_write(uint32_t at, uint32_t bits, const uint16_t (*t)[3], uint32_t tris)
{
    unsigned char* const p = vm_base + at;
    const uint32_t n = tris * 3, codes = 8 + (n * bits + 15) / 16 * 2;
    p[1] = (unsigned char)bits; p[2] = p[4] = (unsigned char)(n >> 8); p[3] = p[5] = (unsigned char)n;
    uint32_t bit = 64;
    for (uint32_t i = 0; i < n; i++)
        for (uint32_t k = bits; k--; bit++) if (t[i / 3][i % 3] >> k & 1u) p[bit >> 3] |= (unsigned char)(0x80u >> (bit & 7));
    for (uint32_t i = 0; i < tris; i++) p[codes + i / 4] |= (unsigned char)(3u << (6 - i % 4 * 2));
}

// The port's own memory for one body, taken piece by piece.
struct Room {
    uint32_t at, end;
    uint32_t take(uint32_t n)
    {
        const uint32_t p = (at + 127) & ~127u;
        if (p + n > end) return 0;
        at = p + n;
        memset(vm_base + p, 0, n);
        return p;
    }
};

// A part of the body with nothing but one side's housing: `part` (kPartLen bytes) becomes a copy of the shell's part with a shape of its own. The
// shape uses the file's points and has its own triangle list. What the game reads of a shape: a record (0x40 bytes, +0x30 a block, +0x3C its
// bytes); the block, all in one piece (+4 a head at +0x10, +8 the block itself, the head's +4 an entry at +0x20: +4 the number of its first
// piece, +7 how many, +8 their list); a piece, in one piece as well (+0 its points at +0x50, +4 its triangles at +0x40: how many, the list's bytes, where
// it is; +0x1C how long it is behind its first 0x20 bytes). Null when done, else why not.
const char* housing_part(uint32_t part, const StdHousing& h, const StdShell& s, uint32_t out, Room* room, uint32_t* tris)
{
    const uint32_t rec = rd32(part + 0x2C);
    if (!guest(rec, 0x40)) return "a part without a shape";
    const uint32_t block = rd32(rec + 0x30), size = rd32(rec + 0x3C);
    if (!guest(block, 0x80) || size < 0x40 || size > 0x80) return "another kind of shape";
    const uint32_t head = block + 0x10, entry = block + 0x20, list = block + 0x30, pieces = vm_base[entry + 7];
    if (rd32(block + 4) != head || rd32(block + 8) != block || rd32(head + 4) != entry || rd32(entry + 8) != list || pieces <= h.piece || pieces > 4)
        return "another kind of shape";
    const uint32_t z = rd32(list + 4 * h.piece);
    if (!guest(z, 0x90)) return "another kind of piece";
    const uint32_t tri = z + 0x40, runs = rd32(z + 0xC), whole = (0x20 + rd32(z + 0x1C) + 15) & ~15u;
    if (rd32(z + 4) != tri || rd32(z) != z + 0x50 || whole < 0x90 || whole > 0x800 || !guest(z, whole) || runs - z > whole - 0x24)
        return "another kind of piece";
    const uint32_t from = rd32(tri + 8);
    if (rd16(tri) != s.tris || rd16(tri + 2) || rd16(tri + 4) != s.bytes || !guest(from, s.bytes) || check_sum(from, s.bytes, 0) != s.sum || s.tris > kMostTris)
        return "not the body the list was made from";
    static uint16_t all[kMostTris][3], own[kMostTris][3];                // one body at a time (g_housed_mu)
    if (!list_read(from, s.bytes, s.tris, all)) return "another kind of triangle list";
    uint32_t n = 0;
    for (const auto& r : s.run[h.side])
        for (uint32_t i = r[0]; i < r[1]; i++) memcpy(own[n++], all[i], sizeof all[i]);
    const uint32_t bits = rd16(from), bytes = list_bytes(bits, n);
    const uint32_t rec2 = room->take(0x40), block2 = room->take(size), z2 = room->take(whole), list2 = room->take(bytes + 16);
    if (!n || !rec2 || !block2 || !z2 || !list2) return "no room";

    list_write(list2, bits, own, n);
    memcpy(vm_base + z2, vm_base + z, whole);
    const uint32_t places[7] = {0, 4, 8, 0xC, 0x10, 0x24, 0x28};
    for (uint32_t p : places) if (rd32(z2 + p) - z < whole) wr32(z2 + p, rd32(z2 + p) - z + z2);
    const uint32_t runs2 = runs - z + z2;
    for (uint32_t p = 0xC; p <= 0x20; p += 4) if (rd32(runs2 + p) - z < whole) wr32(runs2 + p, rd32(runs2 + p) - z + z2);
    const uint32_t tri2 = z2 + 0x40;
    wr32(tri2, n << 16);
    wr32(tri2 + 4, bytes << 16 | rd16(tri + 6));
    wr32(tri2 + 8, list2);

    memcpy(vm_base + block2, vm_base + block, size);
    wr32(block2 + 4, block2 + 0x10);
    wr32(block2 + 8, block2);
    wr32(block2 + 0x14, block2 + 0x20);
    if (rd32(block2 + 0x18) - block < size) wr32(block2 + 0x18, rd32(block2 + 0x18) - block + block2);
    wr32(block2 + 0x24, (rd16(entry + 4) + h.piece) << 16 | (uint32_t)vm_base[entry + 6] << 8 | 1u);
    wr32(block2 + 0x28, block2 + 0x30);
    wr32(block2 + 0x30, z2);

    memcpy(vm_base + rec2, vm_base + rec, 0x40);
    wr32(rec2 + 0x30, block2);
    memcpy(vm_base + out, vm_base + part, kPartLen);
    wr32(out + 0x24, (rd32(part + 0x24) & 0xFF000000u) | n);
    wr32(out + 0x2C, rec2);
    *tris += n;
    return nullptr;
}

// The body's spare model gets a script that draws the housings, each side set behind its glass. All of it stands in `mem` (kOwnBytes) before
// the file's record of that model and then its list of parts are changed. Null when done, else why not; *table the new list.
const char* housings_make(uint32_t model, const StdMirrors& m, uint32_t mem, uint32_t* table, uint32_t tris[2])
{
    const uint32_t models = rd32(model + kModels), parts = rd32(model + kParts), n = rd16(model + 0x14);
    if (rd16(model + 0x10) <= kCockpitModel || !guest(models, (kCockpitModel + 1) * kModelLen) || !n || n > 1000 || !guest(parts, n * kPartLen) || rd32(model + 0xA8))
        return "another kind of body file";
    for (uint32_t e : {kSpareModel, kCockpitModel}) {
        const uint32_t s = rd32(models + e * kModelLen + 0x18);
        if (!guest(s, 1) || vm_base[s]) return "a body with a cockpit part of its own";
    }
    Room room{mem, mem + kOwnBytes};
    *table = room.take((n + m.count) * kPartLen);
    if (!*table) return "no room";
    memcpy(vm_base + *table, vm_base + parts, n * kPartLen);
    unsigned char script[512];
    uint32_t len = 0, made = 0;
    tris[0] = tris[1] = 0;
    for (int side = 0; side < 2; side++) {
        const StdMirrors::Side& a = m.side[side];
        const float c = std::cos(a.turn), s = std::sin(a.turn);
        const float at[16] = {c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, a.move[0], a.move[1], a.move[2], 1};
        script[len++] = 0x0E;                            // remember where things are drawn
        script[len++] = 0x11;                            // from here on: there
        for (float f : at) {
            uint32_t v;
            memcpy(&v, &f, 4);
            for (int k = 24; k >= 0; k -= 8) script[len++] = (unsigned char)(v >> k);
        }
        for (int i = m.first; i < m.first + m.count; i++) {
            const StdHousing& h = kStdHousings[i];
            if (h.side != side) continue;
            if (h.part >= n) return "not the body the list was made from";
            const uint32_t to = n + made++;
            if (const char* why = housing_part(parts + h.part * kPartLen, h, kStdShells[h.shell], *table + to * kPartLen, &room, &tris[side])) return why;
            script[len++] = 0x3C;                        // draw this part, in its own material
            script[len++] = (unsigned char)(to >> 8);
            script[len++] = (unsigned char)to;
            script[len++] = 0;
            script[len++] = 0;
        }
        script[len++] = 0x0F;                            // back to where they were
    }
    script[len++] = 0;
    const uint32_t code = room.take(len);
    if (!code) return "no room";
    memcpy(vm_base + code, script, len);
    // as big as the whole body, and only among what can't be seen through: what the premium bodies' cockpit model says of itself
    const uint32_t spare = models + kSpareModel * kModelLen;
    memcpy(vm_base + spare, vm_base + models, 0x18);
    wr32(spare + 0x1C, len);
    wr32(spare + 0x2C, 0xFFFF0006u);
    wr32(spare + 0x18, code);
    std::atomic_thread_fence(std::memory_order_release);
    wr32(model + kParts, *table);
    return nullptr;
}

// The check sum of the cabin's two glasses (their scripts): which of the list's cabins it is, or another one (a mod may bring its own).
bool glass_sum(uint32_t cabin, uint32_t* sum)
{
    if (!guest(cabin, 0xE4) || rd16(cabin + 0x10) <= kGlasses[1] || !guest(rd32(cabin + kModels), (kGlasses[1] + 1) * kModelLen)) return false;
    uint32_t have = 0;
    for (uint32_t g : kGlasses) {
        const uint32_t r = rd32(cabin + kModels) + g * kModelLen, at = rd32(r + 0x18), n = rd32(r + 0x1C);
        if (!n || n > 256 || !guest(at, n)) return false;
        have = check_sum(at, n, have);
    }
    *sum = have;
    return true;
}
bool glass_listed(uint32_t sum)
{
    for (const StdMirrors& m : kStdMirrors) if (m.glass == sum) return true;
    return false;
}
void glass_away(uint32_t cabin)
{
    for (uint32_t g : kGlasses) vm_base[rd32(rd32(cabin + kModels) + g * kModelLen + 0x18)] = 0;
}

// The body's own model for the cockpit view: a premium car's has something in it.
bool cockpit_part(uint32_t model)
{
    const uint32_t models = rd32(model + kModels);
    if (rd16(model + 0x10) <= kCockpitModel || !guest(models, (kCockpitModel + 1) * kModelLen)) return false;
    const uint32_t script = rd32(models + kCockpitModel * kModelLen + 0x18);
    return guest(script, 1) && vm_base[script];
}

// A number for the two files as they lie there: their places, their heads, the cabin's glasses and whether the body has a cockpit part.
uint64_t two_files(uint32_t cabin, uint32_t model)
{
    uint64_t h = 0xCBF29CE484222325ull;
    const auto add = [&h](uint32_t v) { h = (h ^ v) * 0x100000001B3ull; };
    for (uint32_t f : {cabin, model}) {
        add(f);
        for (uint32_t i = 0x10; i < 0x48; i += 4) add(rd32(f + i));
    }
    add(cockpit_part(model));
    const uint32_t models = rd32(cabin + kModels);
    if (rd16(cabin + 0x10) > kGlasses[1] && guest(models, (kGlasses[1] + 1) * kModelLen))
        for (uint32_t g : kGlasses) {
            const uint32_t at = rd32(models + g * kModelLen + 0x18), n = rd32(models + g * kModelLen + 0x1C);
            if (n && n <= 256 && guest(at, n)) for (uint32_t i = 0; i < n; i++) add(vm_base[at + i]);
        }
    return h;
}
std::atomic<uint64_t> g_left[8];        // the pairs of files that were looked at lately and left as they are (split screen: two cars in every picture)
std::atomic<uint32_t> g_left_at{0};
bool left_alone(uint64_t h)
{
    for (const auto& e : g_left) if (e.load(std::memory_order_relaxed) == h) return true;
    return false;
}
void leave_alone(uint64_t h) { if (!left_alone(h)) g_left[g_left_at.fetch_add(1, std::memory_order_relaxed) % 8u].store(h, std::memory_order_relaxed); }

// Whether the spare model of this body, seen from this cabin, holds its mirrors' housings; made at the first picture from the cockpit.
bool housed(uint32_t cabin, uint32_t model)
{
    const uint32_t table = rd32(model + kParts);
    for (const Housed& h : g_housed) if (table && h.table.load(std::memory_order_acquire) == table) return true;     // an empty place has 0
    if (left_alone(two_files(cabin, model))) return false;
    std::lock_guard<std::mutex> lk(g_housed_mu);
    if (rd32(model + kParts) != table) return false;         // another thread was here first: the next picture has them
    char last[16], key[40];
    { std::lock_guard<std::mutex> lk2(g_mu); memcpy(last, g_last_cabin, sizeof last); }

    uint32_t glass = 0;
    const char* const left = cockpit_part(model) ? "its body has a part of its own for this view" : !glass_sum(cabin, &glass) ? "its cabin has no two glasses" :
                             !glass_listed(glass) ? "its cabin isn't one of the nine whose mirrors have no housing" : nullptr;
    if (left) {
        leave_alone(two_files(cabin, model));
        snprintf(key, sizeof key, "left/%s/%.12s", last, left);
        if (first(key)) fprintf(stderr, "[std-cockpit] cockpit view, the last cabin asked for was %s's: the door mirrors stay as they are (%s)\n", last[0] ? last : "?", left);
        return false;
    }

    Housed* h = nullptr;
    for (Housed& e : g_housed) if (e.model == model) h = &e;
    if (!h) {
        h = &g_housed[g_housed_n++ & 7];
        // eight bodies later: should the one that had this place still be there, it goes back to its file's own
        if (h->table && guest(h->model, 0xE4) && rd32(h->model + kParts) == h->table) {
            wr32(rd32(h->model + kModels) + kSpareModel * kModelLen + 0x18, rd32(rd32(h->model + kModels) + kCockpitModel * kModelLen + 0x18));
            wr32(h->model + kParts, h->was);
        }
    }
    h->table = 0;
    if (!h->mem) h->mem = gt5_memwatch_own(kOwnBytes, 128);
    // The cars of the list with this cabin: first those that were given one lately, then the others. The first whose triangles are in this body is it.
    uint32_t mine = 0, tris[2] = {0, 0};
    const StdMirrors* fits = nullptr;
    const char* why = h->mem ? nullptr : "no memory";
    for (int lately = 1; h->mem && lately >= 0 && !fits; lately--)
        for (const StdMirrors& m : kStdMirrors) {
            if (m.glass != glass || cabin_swapped(m.code) != (lately != 0)) continue;
            const char* const no = housings_make(model, m, h->mem, &mine, tris);
            if (!no) { fits = &m; break; }
            if (!why) why = no;
        }
    if (!fits) {
        glass_away(cabin);
        leave_alone(two_files(cabin, model));
        snprintf(key, sizeof key, "mirrors/%s", last);
        if (first(key))
            fprintf(stderr, "[std-cockpit] cockpit view, the last cabin asked for was %s's: no housings for the door mirrors (%s), so no glass there either\n",
                    last[0] ? last : "?", why ? why : "no such car");
        return false;
    }
    h->model = model;
    h->was = table;
    h->table.store(mine, std::memory_order_release);
    snprintf(key, sizeof key, "mirrors/%s", fits->code);
    if (first(key)) fprintf(stderr, "[std-cockpit] %s: the door mirrors get the housings of its own body (%u and %u triangles)\n", fits->code, tris[0], tris[1]);
    return true;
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
    if (at == 0x0035B7CC) { s_info_in_car = 0x370; s_view_in_car = 0x1154; s_v201 = true; }
    g_on = true;
    if (!gt5_ppu_hook_in_build("cabin_joints", nullptr, nullptr))
        fprintf(stderr, "[std-cockpit] the steering wheel can't be placed in this version of the game: most of these cabins have none\n");
    if (!gt5_ppu_hook_in_build("model_draw", nullptr, nullptr))
        fprintf(stderr, "[std-cockpit] the door mirrors can't get their housings in this version of the game\n");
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
    if (cabin) {
        std::lock_guard<std::mutex> lk(g_mu);
        snprintf(g_last_cabin, sizeof g_last_cabin, "%s", code);
    }
    if (!p) {
        if (first(key, 24)) fprintf(stderr, "[std-cockpit] the game asks for the %s of %s: a premium car or one without a pair, its own\n",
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
    if (places <= kEye || places > 64 || !guest(at, places * kPlace)) {
        if (first(key)) fprintf(stderr, "[std-cockpit] %s (%s): its info file has %u places, no driver's eye: left as it is\n", p->label,
                                p->code, places);
        return;
    }
    const StdDonor& d = kStdDonors[p->donor];
    const uint32_t eye = at + kEye * kPlace, wheel = rd32(info + kDriver);
    const float e[3] = {rdf(eye), rdf(eye + 4), rdf(eye + 8)};
    for (int i = 0; i < 3; i++) wrf(eye + 4 * i, d.eye[i]);
    // the hands' wheel: only where it is what every file has there, a turn and the radius of a wheel
    const bool hands = guest(wheel, 32) && std::fabs(rdf(wheel + kWheelTilt) * rdf(wheel + kWheelTilt) + rdf(wheel + kWheelTilt + 4) * rdf(wheel + kWheelTilt + 4) - 1) < 0.01f &&
                       rdf(wheel + kWheelRadius) > 0.05f && rdf(wheel + kWheelRadius) < 0.4f;
    float w[4] = {0, 0, 0, 0};
    if (hands) {
        for (int i = 0; i < 3; i++) { w[i] = rdf(wheel + 4 * i); wrf(wheel + 4 * i, d.wheel[i]); }
        w[3] = rdf(wheel + kWheelRadius);
        wrf(wheel + kWheelTilt, d.wheel[3]);
        wrf(wheel + kWheelTilt + 4, d.wheel[4]);
        wrf(wheel + kWheelRadius, d.wheel[5]);
    }
    vm_base[info + 1] |= 0x20;                       // last: the bit is also the mark that this is done
    if (!first(key)) return;
    fprintf(stderr, "[std-cockpit] %s (%s): cabin lit as a real one, the driver's eye %.3f %.3f %.3f -> %.3f %.3f %.3f (%s's)\n", p->label,
            p->code, e[0], e[1], e[2], d.eye[0], d.eye[1], d.eye[2], d.label);
    if (hands)
        fprintf(stderr, "[std-cockpit] %s: the hands on a wheel at %.3f %.3f %.3f, radius %.3f -> %.3f %.3f %.3f, radius %.3f\n", p->code, w[0],
                w[1], w[2], w[3], d.wheel[0], d.wheel[1], d.wheel[2], d.wheel[5]);
    else
        fprintf(stderr, "[std-cockpit] %s: its info file says nothing known of the driver's wheel: the hands stay as they are\n", p->code);
}

// src/native/ppu_natives.txt, wrap:cabin_joints: the function that works out a model's joint matrices for a car (r3 the model, r4
// the car's table of joints or 0; r31 the car, in both its callers). For a cabin with more joints than the table has, r4 becomes
// a table of the cabin's own, in a frame under the caller's as any function makes one; the game's function then runs as ever.
extern "C" int gt5_pre_cabin_joints(ppu_context* ctx)
{
    if (!g_on.load(std::memory_order_relaxed)) return 0;
    const uint32_t sp = (uint32_t)ctx->gpr[1];
    t_lowered.drop(sp);
    const uint32_t model = (uint32_t)ctx->gpr[3], table = (uint32_t)ctx->gpr[4], car = (uint32_t)ctx->gpr[31];
    if (!guest(model, 0xA4) || !guest(car, s_view_in_car + 4) || rd32(car + kCabinModel) != model) return 0;
    const uint32_t from = rd32(car + kJointsFrom), to = rd32(car + kJointsTo), n = rd16(model + 0x98);
    if (table && table != from) return 0;
    const uint32_t have = from && to > from ? (to - from) / 32 : 0;
    if (n <= have || n < kMinJoints || n > kMaxJoints) return 0;     // the car's own table will do: every premium car
    Joint j[kMaxJoints];
    int wheel;
    float steer = 0;
    const bool captured = captured_steer(car, &steer);
    // The game's function reads 28 of each joint's 32 bytes, in single words, and nothing behind the last joint.
    if (!cabin_joints(model, n, steer, j, &wheel)) return 0;
    const uint32_t size = 0x80 + n * 32;
    if (sp < size || !guest(sp - size, size) || t_lowered.full()) return 0;
    const uint32_t frame = sp - size, mine = frame + 0x80;
    wr32(frame, 0);
    wr32(frame + 4, sp);
    for (uint32_t i = 0; i < n; i++) {
        for (int k = 0; k < 4; k++) wrf(mine + i * 32 + 4 * k, j[i].q[k]);
        for (int k = 0; k < 3; k++) wrf(mine + i * 32 + 16 + 4 * k, j[i].p[k]);
        wr32(mine + i * 32 + 28, 0);
    }
    ctx->gpr[1] = frame;
    ctx->gpr[4] = mine;
    t_lowered.add(frame, sp);
    char key[40];
    snprintf(key, sizeof key, "joints/%u/%u/%d/%d", n, have, wheel, captured);
    if (first(key)) fprintf(stderr, "[std-cockpit] the cabin has %u joints, the car %u: placed from the cabin's own model, %s%s\n", n, have,
                            wheel < 0 ? "no joint for a steering wheel" : "with the steering wheel",
                            wheel < 0 || captured ? "" : " (straight on: no captured angle)");
    return 0;
}
extern "C" void gt5_hook_cabin_joints(ppu_context* ctx, uint64_t, uint64_t, uint64_t, uint64_t)
{
    if (const uint32_t sp = t_lowered.end((uint32_t)ctx->gpr[1])) ctx->gpr[1] = sp;
}

// src/native/ppu_natives.txt, wrap:model_draw: the function that draws one model of a file (r3 the file, r4 the model's number, r5 what the car
// keeps with the file, r6 flags). The cockpit view's two calls for the body's model 6 get the spare one with the mirrors' housings instead.
// Not taken, and why: once for each reason and the last cabin asked for.
int not_taken(const char* why)
{
    static std::atomic<uint32_t> before{0};
    char last[16], key[40];
    { std::lock_guard<std::mutex> lk(g_mu); memcpy(last, g_last_cabin, sizeof last); }
    snprintf(key, sizeof key, "not/%s/%.16s", last, why);
    uint32_t h = 1;
    for (const char* p = key; *p; p++) h = h * 31 + (unsigned char)*p;
    if (before.exchange(h, std::memory_order_relaxed) != h && first(key))
        fprintf(stderr, "[std-cockpit] cockpit view, the last cabin asked for was %s's: the door mirrors stay as they are (%s)\n", last[0] ? last : "?", why);
    return 0;
}

// They are told by the caller's own words: r6 comes from +0xC of its view, whose +4 is the car as it is drawn and whose byte +8 says "from the cockpit".
extern "C" int gt5_pre_model_draw(ppu_context* ctx)
{
    if ((uint32_t)ctx->gpr[4] != kCockpitModel || !g_on.load(std::memory_order_relaxed)) return 0;
    const uint32_t back = (uint32_t)ctx->lr, model = (uint32_t)ctx->gpr[3];
    if (!guest(model, 0xE4)) return 0;
    if (guest(back, 4) && back >= 0x10018 && !(back & 3))
        for (uint32_t at = back - 8; at >= back - 0x18; at -= 4) {
            const uint32_t w = rd32(at);
            if ((w & 0xFFE0FFFFu) != 0x80C0000Cu) continue;              // lwz r6, 0xC(view)
            const uint32_t view = (uint32_t)ctx->gpr[w >> 16 & 31];
            if (!guest(view, 0x10)) return not_taken("no view where the caller has it");
            if (!vm_base[view + 8]) return 0;                            // from outside: nothing to say
            const uint32_t drawn = rd32(view + 4);
            if (!guest(drawn, s_view_in_car + 4)) return not_taken("the view has no car");
            const uint32_t cabin = rd32(drawn + kCabinModel);
            if (!guest(cabin, 0xE4)) return not_taken("the car is drawn without a cabin");
            if (housed(cabin, model)) ctx->gpr[4] = kSpareModel;
            return 0;
        }
    static std::atomic<bool> said{false};
    if (!said.exchange(true)) fprintf(stderr, "[std-cockpit] a body's part for the cockpit view is drawn from 0x%08X, not from the cockpit view: left alone\n", back);
    return 0;
}
extern "C" void gt5_hook_model_draw(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
