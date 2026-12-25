// gt5_chaseswing.cpp - how closely the chase view turns with the car (PS3_CHASE_MOVE; the row "Chase camera movement").
// The game's own movement unless chosen. Written from the game's code; NOT seen in a race yet.
//
// What the game does: the chase view's direction hangs on the car's by a spring and a damper, for each axis:
//     speed += (difference * spring - speed * damper) * frame time;  direction += speed * frame time
// so in a steady turn the camera trails the car by turning speed * damper / spring: 30 / 300 = a tenth of a second for the
// turn left and right (60 degrees a second: 6 degrees behind). There is no largest angle.
//   - 2.11 and 2.17 (class GTCamera::ChaseViewCamera2, 0x004841F4 / 0x00484C24): three springs (30, 300, 200) and three
//     dampers (10, 30, 20) in memory, written once at the start of the game (2.11 0x00484670; 0x017FDF40 and 0x017FDF50).
//   - 1.00 and Asia 1.00 / 2.01 (GTCamera::ChaseViewCamera, 0x00524DB8 / 0x00524DBC / 0x005B7614): springs 20 and 300 and
//     one damper 30, read before every step from the block of the camera's numbers (+0x54, +0x58, +0x60).
// What this does: a weaker spring for the turn left and right, only while that function runs, so the camera trails longer;
// the damper stays, because a stronger one would shake at low frame rates. So that the car doesn't leave the picture in a
// spin, the spring grows with the camera's turning speed, up to the game's own: spring = damper * (1 / lag + speed / angle).
// In a steady turn the camera then trails by speed / (1 / lag + speed / angle): lag * speed in a slow turn, never more than
// the angle in a fast one. (The larger of the two parts instead of their sum would swing to and fro without end.)
// Up and down, roll, distance and height are the game's (PS3_CHASE_DIST / PS3_CHASE_HEIGHT change those, gt5_cockpit.cpp).
#include "ppu_context.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" int gt5_setting_int(const char* key, int def);
extern "C" double gt5_setting_float(const char* key, double if_unset);

namespace {

uint32_t s_block;          // 2.11 and 2.17: where the springs are (three numbers, 0x10 further the dampers)
int s_toc_word;            // 1.00 and Asia: the camera's block is at *(r2 + this)
bool s_found;

float s_lag, s_angle;      // seconds behind the car, 0 = the game's; the largest angle in radians, 0 = none
unsigned s_gen = ~0u;
bool s_said;
thread_local uint32_t t_at;       // the spring changed for the running call, and the game's value
thread_local uint32_t t_was;

uint32_t rd32(uint32_t a) { const unsigned char* p = vm_base + a; return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
void wr32(uint32_t a, uint32_t v)
{
    unsigned char* p = vm_base + a;
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
}
float rdf(uint32_t a) { const uint32_t v = rd32(a); float f; memcpy(&f, &v, 4); return f; }
uint32_t bits(float f) { uint32_t v; memcpy(&v, &f, 4); return v; }
bool guest(uint64_t a) { return a >= 0x10000 && a < 0xCFFF0000ull && !(a & 3); }

void loaded()
{
    unsigned at = 0;
    if (!gt5_ppu_hook_in_build("chase_follow", &at, nullptr) || !guest(at)) return;
    // 1.00: lwz r8,D(r2) ... lfs f0,0x54(r8) ... lfs f13,0x58(r8) ... lfs f13,0x60(r8)
    if ((rd32(at + 0x14) >> 16) == 0x8102 && rd32(at + 0x34) == 0xC0080054u && rd32(at + 0x44) == 0xC1A80058u && rd32(at + 0x54) == 0xC1A80060u) {
        s_toc_word = (int16_t)(rd32(at + 0x14) & 0xFFFF);
        s_found = true;
        return;
    }
    // 2.11: lis r11,H ... addi r11,r11,L; li r0,0x20; li r9,0x30 ... lvx v1,r11,r0 ... lvx v0,r11,r9
    const uint32_t hi = rd32(at + 0x2B8), lo = rd32(at + 0x2C4);
    if ((hi >> 16) == 0x3D60 && (lo >> 16) == 0x396B && rd32(at + 0x2C8) == 0x38000020u && rd32(at + 0x2CC) == 0x39200030u &&
        rd32(at + 0x2E4) == 0x7C2B00CEu && rd32(at + 0x2EC) == 0x7C0B48CEu) {
        s_block = ((hi & 0xFFFF) << 16) + (uint32_t)(int32_t)(int16_t)(lo & 0xFFFF) + 0x20;
        s_found = guest(s_block);
    }
}

struct AtLoad { AtLoad() { ps3_on_loaded(loaded); } } s_at_load;

void read_settings()
{
    s_gen = g_gt5_settings_gen;
    const int move = gt5_setting_int("PS3_CHASE_MOVE", 0);
    double ms = move == 1 ? 250.0 : move == 2 ? 500.0 : 0.0, deg = move == 1 ? 30.0 : move == 2 ? 40.0 : 0.0;
    const double own_ms = gt5_setting_float("PS3_CHASE_LAG", 0.0), own_deg = gt5_setting_float("PS3_CHASE_ANGLE", 0.0);
    if (own_ms > 0.0) ms = own_ms < 50.0 ? 50.0 : own_ms > 1000.0 ? 1000.0 : own_ms;
    if (own_deg > 0.0) deg = own_deg < 5.0 ? 5.0 : own_deg > 90.0 ? 90.0 : own_deg;
    s_lag = (float)(ms / 1000.0);
    s_angle = (float)(deg * 3.14159265358979 / 180.0);
    s_said = false;
}

}  // namespace

// For the menu: whether this copy of the game can have it.
extern "C" int gt5_chaseswing_found(void) { return s_found ? 1 : 0; }

// src/native/ppu_natives.txt, wrap:chase_follow. Before the game's step of the chase view's direction (r3 the camera's part: its
// turning speed at +0x24): the spring this step works with.
extern "C" int gt5_pre_chase_follow(ppu_context* ctx)
{
    t_at = 0;
    if (g_gt5_settings_gen != s_gen) read_settings();
    if (s_lag <= 0.0f || !s_found) return 0;
    uint32_t spring, damper;
    if (s_block) {
        spring = s_block + 4;
        damper = s_block + 0x14;
    } else {
        const uint32_t toc = (uint32_t)ctx->gpr[2] + (uint32_t)s_toc_word;
        const uint32_t b = guest(toc) ? rd32(toc) : 0;
        if (!guest(b)) return 0;
        spring = b + 0x58;
        damper = b + 0x60;
    }
    const uint32_t self = (uint32_t)ctx->gpr[3];
    if (!guest(self)) return 0;
    const float k = rdf(spring), c = rdf(damper), v = fabsf(rdf(self + 0x24));
    if (!(k >= 1.0f && k <= 5000.0f) || !(c >= 0.1f && c <= 500.0f)) return 0;     // not the numbers this was made for
    const float want = c / s_lag;
    float use = want;
    if (s_angle > 0.0f && v < 1000.0f) use += v * c / s_angle;
    if (use > k && use > want) use = want > k ? want : k;
    t_at = spring;
    t_was = rd32(spring);
    wr32(spring, bits(use));
    if (!s_said) {
        s_said = true;
        char most[48] = "";
        if (s_angle > 0.0f) snprintf(most, sizeof most, ", less in fast ones: up to %.0f degrees", s_angle * 57.29578f);
        fprintf(stderr, "[chasecam] chase view: trails the car by %.0f ms in slow turns (the game's %.0f; spring %.0f -> %.0f, damper %.0f)%s\n",
                s_lag * 1000.0f, 1000.0f * c / k, k, want, c, most);
    }
    return 0;
}

// And after it: the game's own number back.
extern "C" void gt5_hook_chase_follow(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t)
{
    if (t_at) wr32(t_at, t_was);
    t_at = 0;
}
