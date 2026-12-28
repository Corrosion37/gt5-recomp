// gt5_gt7.h - the player's car in Gran Turismo 7's "Simulator Interface" packet, for programs made for GT7
// (dashboards, SimHub's GT7 game, motion and shaker programs). Used by gt5_telemetry.cpp with GT5_TELEMETRY=gt7;
// kept apart, with no game or runtime code in it, so that a small test program can build packets too
// (wip_v0102/overhaul/mods/telemetry/gt7_test: the packets are decoded there the way those programs do it).
//
// The layout and the packet encryption are as the GT7 community documented them (sources in the tracker job's
// notes and docs/FAQ.md); this code is written here. A program sends one byte to UDP port 33739 ("A", "B" or "~":
// which packet it wants); the packets then go to its address, port 33740, encrypted with Salsa20 (key: the first
// 32 bytes of the text below, nonce: a word of the packet itself). What GT5 doesn't have is zero.
#pragma once
#include <stdint.h>
#include <string.h>

namespace gt7 {

enum { SIZE_A = 296, SIZE_B = 316, SIZE_T = 344, MAGIC = 0x47375330, SEED_AT = 0x40 };

inline uint32_t rotl(uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }
inline uint32_t rd32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
inline void wr32(unsigned char* p, uint32_t v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
inline void wr16(unsigned char* p, int v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
inline void wrf(unsigned char* p, float f) { uint32_t u; memcpy(&u, &f, 4); wr32(p, u); }

// Salsa20/20 (D. J. Bernstein's specification), 32-byte key, 8-byte nonce, block counter from 0: xors n bytes.
inline void salsa20_xor(const unsigned char key[32], const unsigned char nonce[8], unsigned char* data, int n)
{
    static const unsigned char sigma[16] = {'e', 'x', 'p', 'a', 'n', 'd', ' ', '3', '2', '-', 'b', 'y', 't', 'e', ' ', 'k'};
    uint32_t in[16];
    in[0] = rd32(sigma); in[5] = rd32(sigma + 4); in[10] = rd32(sigma + 8); in[15] = rd32(sigma + 12);
    for (int i = 0; i < 4; i++) { in[1 + i] = rd32(key + 4 * i); in[11 + i] = rd32(key + 16 + 4 * i); }
    in[6] = rd32(nonce); in[7] = rd32(nonce + 4);
    uint64_t block = 0;
    for (int at = 0; at < n; at += 64, block++) {
        in[8] = (uint32_t)block; in[9] = (uint32_t)(block >> 32);
        uint32_t x[16];
        memcpy(x, in, sizeof x);
        for (int r = 0; r < 10; r++) {
            // columns
            x[4] ^= rotl(x[0] + x[12], 7);  x[8] ^= rotl(x[4] + x[0], 9);   x[12] ^= rotl(x[8] + x[4], 13);  x[0] ^= rotl(x[12] + x[8], 18);
            x[9] ^= rotl(x[5] + x[1], 7);   x[13] ^= rotl(x[9] + x[5], 9);  x[1] ^= rotl(x[13] + x[9], 13);  x[5] ^= rotl(x[1] + x[13], 18);
            x[14] ^= rotl(x[10] + x[6], 7); x[2] ^= rotl(x[14] + x[10], 9); x[6] ^= rotl(x[2] + x[14], 13);  x[10] ^= rotl(x[6] + x[2], 18);
            x[3] ^= rotl(x[15] + x[11], 7); x[7] ^= rotl(x[3] + x[15], 9);  x[11] ^= rotl(x[7] + x[3], 13);  x[15] ^= rotl(x[11] + x[7], 18);
            // rows
            x[1] ^= rotl(x[0] + x[3], 7);   x[2] ^= rotl(x[1] + x[0], 9);   x[3] ^= rotl(x[2] + x[1], 13);   x[0] ^= rotl(x[3] + x[2], 18);
            x[6] ^= rotl(x[5] + x[4], 7);   x[7] ^= rotl(x[6] + x[5], 9);   x[4] ^= rotl(x[7] + x[6], 13);   x[5] ^= rotl(x[4] + x[7], 18);
            x[11] ^= rotl(x[10] + x[9], 7); x[8] ^= rotl(x[11] + x[10], 9); x[9] ^= rotl(x[8] + x[11], 13);  x[10] ^= rotl(x[9] + x[8], 18);
            x[12] ^= rotl(x[15] + x[14], 7); x[13] ^= rotl(x[12] + x[15], 9); x[14] ^= rotl(x[13] + x[12], 13); x[15] ^= rotl(x[14] + x[13], 18);
        }
        unsigned char ks[64];
        for (int i = 0; i < 16; i++) wr32(ks + 4 * i, x[i] + in[i]);
        for (int i = 0; i < 64 && at + i < n; i++) data[at + i] ^= ks[i];
    }
}

// A heartbeat sender gt5_telemetry.cpp answers without GT5_TELEMETRY_ANY=1: an address of the player's own networks,
// ranges the internet doesn't route, so a forged heartbeat can't turn the game into a sender of 344-byte packets to
// a stranger: 10/8, 172.16/12, 192.168/16 (private), 169.254/16 (link-local), 127/8 (this PC) and 100.64/10 (shared
// address space: Tailscale and similar). a: the IPv4 address in host order (its first number in the top byte).
inline bool home_sender(uint32_t a)
{
    return (a >> 24) == 10u || (a & 0xFFF00000u) == 0xAC100000u || (a & 0xFFFF0000u) == 0xC0A80000u ||
           (a & 0xFFFF0000u) == 0xA9FE0000u || (a >> 24) == 127u || (a & 0xFFC00000u) == 0x64400000u;
}

// The packet the heartbeat byte asks for: 'A' (and anything else), 'B' or '~'. Its size and the word its nonce mixes in.
inline int size_for(int beat) { return beat == 'B' ? SIZE_B : beat == '~' ? SIZE_T : SIZE_A; }
inline uint32_t mix_for(int size) { return size == SIZE_B ? 0xDEADBEEFu : size == SIZE_T ? 0x55FABB4Fu : 0xDEADBEAFu; }

// Encrypts a filled packet in place: seed goes at 0x40 of what is sent.
inline void seal(unsigned char* p, int size, uint32_t seed)
{
    static const char text[] = "Simulator Interface Packet GT7 ver 0.0";
    unsigned char nonce[8];
    wr32(nonce, seed ^ mix_for(size));
    wr32(nonce + 4, seed);
    salsa20_xor((const unsigned char*)text, nonce, p, size);
    wr32(p + SEED_AT, seed);
}

// What the port knows of the car, in GT7's terms (filled by gt5_telemetry.cpp from Gt5CarState).
struct Car {
    float vel[3];                  // m/s
    float rpm, speed_ms, boost, oil_pressure;
    float fuel_pct;                // 0..100; 100 when the race doesn't use fuel (as GT7 sends then)
    int lap, laps_total;           // 0 = unknown
    int best_ms, last_ms;          // -1 = none yet
    int alert_rpm;                 // the shift light's rpm, 0 = unknown
    int gear;                      // 0 = reverse, 1.. forward (as GT5 keeps it)
    float throttle, accel, brake;  // 0..1
    bool shift_light, handbrake;
    bool on_track;                 // the player drives; false: a page, the pause, a replay
    float wheel_ms[4];             // how fast each tyre's tread runs, front left, front right, rear left, rear right; forwards = positive
    float spring_m;                // the springs' travel from where they rest, one value for all four
};
enum { TYRE_CM = 33 };             // GT5 has the tread's speed, GT7's packet the wheel's turning and its radius: any radius gives the speed back

// Fills and seals one packet of size SIZE_A, SIZE_B or SIZE_T; returns its size.
inline int build(const Car& c, int size, uint32_t packet_id, uint32_t seed, unsigned char* p)
{
    memset(p, 0, size);
    wr32(p + 0x00, MAGIC);
    for (int i = 0; i < 3; i++) wrf(p + 0x10 + 4 * i, c.vel[i]);
    wrf(p + 0x3C, c.rpm);
    wrf(p + 0x44, c.fuel_pct);
    wrf(p + 0x48, 100.0f);
    wrf(p + 0x4C, c.speed_ms);
    wrf(p + 0x50, c.boost + 1.0f);           // GT7 sends the boost plus one; its readers take one off
    wrf(p + 0x54, c.oil_pressure);
    wr32(p + 0x70, packet_id);
    wr16(p + 0x74, c.lap);
    wr16(p + 0x76, c.laps_total);
    wr32(p + 0x78, (uint32_t)c.best_ms);
    wr32(p + 0x7C, (uint32_t)c.last_ms);
    wr16(p + 0x84, -1);                       // the grid place and the field before the start: -1 in a race
    wr16(p + 0x86, -1);
    wr16(p + 0x88, c.alert_rpm);
    wr16(p + 0x8A, c.alert_rpm);
    // A program works out each wheel's slip from these: left at zero, a moving car had four locked wheels (TacticalTurtleneck, 27 Dec 2026).
    // GT7's wheels turn the other way than the car goes.
    for (int i = 0; i < 4; i++) {
        wrf(p + 0xA4 + 4 * i, c.wheel_ms[i] * (-100.0f / TYRE_CM));
        wrf(p + 0xB4 + 4 * i, TYRE_CM / 100.0f);
        wrf(p + 0xC4 + 4 * i, 0.25f + c.spring_m);
    }
    unsigned flags = c.on_track ? 1u : 0u;
    if (c.gear > 0 && c.on_track) flags |= 1u << 3;   // in gear
    if (c.shift_light) flags |= 1u << 5;      // the rev alert
    if (c.handbrake) flags |= 1u << 6;
    wr16(p + 0x8E, (int)flags);
    const int g = c.gear < 0 ? 0 : c.gear > 14 ? 14 : c.gear;
    p[0x90] = (unsigned char)(g | (15 << 4));    // no suggested gear
    float t = c.throttle < 0 ? 0 : c.throttle > 1 ? 1 : c.throttle, b = c.brake < 0 ? 0 : c.brake > 1 ? 1 : c.brake;
    p[0x91] = (unsigned char)(t * 255.0f + 0.5f);
    p[0x92] = (unsigned char)(b * 255.0f + 0.5f);
    if (size >= SIZE_T) {
        float a = c.accel < 0 ? 0 : c.accel > 1 ? 1 : c.accel;
        p[0x13C] = (unsigned char)(a * 255.0f + 0.5f);
        p[0x13D] = p[0x92];
    }
    seal(p, size, seed);
    return size;
}

}  // namespace gt7
