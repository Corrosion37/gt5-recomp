// gt5_vibration.cpp - the game's own limit on long vibration: log lines about it (GitHub #69), and the setting "Long
// vibration" (GT5_VIBRATION_STEADY=1), which keeps it at full strength. The game's own way unless chosen.
//
// The game's physics works out one level a car and step (60 a second): the strongest of braking / driving force with
// wheelspin, bumps, and kerbs plus hits. Then the game itself limits long vibration (read from its code: 1.00 0x00545E4C,
// Asia 1.00 0x00545E50, Asia 2.01 0x005D888C, 2.11 0x004A2A90, 2.17 0x004A4664, the same steps in all):
//     level > 48 of 255          count + 1, pause = 0
//     else, while count > 0      pause + 1; at 30 steps (half a second), or at a level of 32 or less with count > 450: count = 0
//     driving onto a kerb        count = 300 if it was more
//     strength                   full up to count 300 (5 s), down to an eighth at 420 (7 s), an eighth from there on
//     a hard bump                full for that step
// So a car that brakes or drives hard for long shakes the controller at an eighth, hits included, until the level has been
// low for half a second or a kerb comes. That is what a player feels as "the vibration went weak and came back later".
//
// The car's record, handed to GTPilot::InputInterface's 13th function every step: +1 the level sent, the count (16 bits)
// at +20 (1.00: +12), 2 further the pause, 3 further the strength (16 to 128; 0: the game gives this car none, because the
// computer or a replay drives it). Where the count is comes from the limiter's own code; without it there is no line and
// no row in the menu.
//
// Stays strong: after the game's step a count over 299 is put back to 299, so the next step counts to 300 at most and the
// strength is 128 of 128 in every step. The level itself stays what the game worked out. The kerb rule and the rule for a
// count over 450 have nothing left to do; half a second of pause sets the count to 0 as before. A car the computer drives
// has a count, strength and level of 0 in each step and keeps them. Turned on in the middle of a drive it works from the
// next step on; turned off, the game goes on counting from there: long vibration has faded about two seconds later.
//
// [bumps] GT5_BUMPS above 100: what the bumps, kerbs, gear changes and hits of this step add (gt5_bumps.h) goes on top of the level on
// its way to the controller; the car's record has the game's own again right after. One player only: the car read is player 1's.
#include "gt5_vibration.h"
#include "gt5_find.h"
#include "ppu_context.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t guest_addr, void (*func)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" unsigned long long cellPad_now_ms(void);
extern "C" volatile unsigned g_gt5_settings_gen;
extern "C" int gt5_setting_int(const char* key, int def);
extern "C" float gt5_bumps_shake(void);   // gt5_telemetry.cpp

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

void (*s_hand_on)(ppu_context*);       // the game's function
int s_count_at;                        // where the count is in a car's record
uint32_t s_option;                     // the game's vibration option, a byte for each player (0 off); 0 not found
thread_local bool t_reached;           // the running call got as far as a controller's port
gt5_vib::Tracker s_track[2];           // two players at most
uint32_t s_car[2];
int s_cars;
unsigned s_lines;
int s_state_said = -1;                 // what the last line said of the option and the setting
const unsigned kFullTo = 299;          // the last count after which the game's next step is still at full strength
bool s_steady;                         // the setting
unsigned s_gen = ~0u;
bool s_found;

bool steady()
{
    const unsigned g = g_gt5_settings_gen;
    if (g != s_gen) {
        s_gen = g;
        s_steady = gt5_setting_int("GT5_VIBRATION_STEADY", 0) > 0;
    }
    return s_steady;
}

uint32_t word(uint32_t ea) { return gt5_find_rd32(ea); }

void say(int player, uint32_t car, const char* text)
{
    if (s_lines >= 400) return;
    s_lines++;
    char opt[96] = "";
    if (s_option) {
        const int on = vm_base[s_option] != 0;
        snprintf(opt, sizeof opt, "; the game's vibration option is %s%s", on ? "on" : "OFF, so nothing is sent",
                 s_steady ? "; long vibration stays strong" : "");
    }
    fprintf(stderr, "[vibration] t=%llu player %d (car %u): %s%s\n", cellPad_now_ms(), player + 1, car, text, opt);
}

void hand_on(ppu_context* ctx)
{
    const uint32_t car = (uint32_t)ctx->gpr[4], rec = (uint32_t)ctx->gpr[5];
    t_reached = false;
    const float more = rec >= 0x10000 && rec <= 0xEFFFFF00u && s_cars == 1 && s_car[0] == car ? gt5_bumps_shake() : 0.0f;   // [bumps]
    const unsigned char own = more > 0.0f ? vm_base[rec + 1] : 0;
    if (more > 0.0f) {
        const int v = own + (int)(more * 255.0f);
        vm_base[rec + 1] = (unsigned char)(v > 255 ? 255 : v);
    }
    s_hand_on(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
    if (more > 0.0f) vm_base[rec + 1] = own;
    if (rec < 0x10000 || rec > 0xEFFFFF00u) return;
    unsigned char* const r = vm_base + rec;
    if (steady() && (unsigned)(r[s_count_at] << 8 | r[s_count_at + 1]) > kFullTo) {
        r[s_count_at] = (unsigned char)(kFullTo >> 8);
        r[s_count_at + 1] = (unsigned char)kFullTo;
    }
    int p = 0;
    while (p < s_cars && s_car[p] != car) p++;
    if (p == s_cars) {
        if (!t_reached) return;                       // not a player's car
        if (s_cars == 2) p = s_cars = 0;              // other cars than before: a new race
        s_car[p] = car;
        s_track[p] = gt5_vib::Tracker();
        s_cars = p + 1;
    }
    const int now = (s_option && vm_base[s_option] != 0) | (s_steady ? 2 : 0);
    if (s_option && t_reached && s_state_said != now) {   // at the first race, and when it changes
        s_state_said = now;
        say(p, car, "driving");
    }
    char text[240];
    if (s_track[p].step(t_reached, r[1], r[s_count_at] << 8 | r[s_count_at + 1], r[s_count_at + 3], text, sizeof text))
        say(p, car, text);
}

// The limiter: a comparison with 450, near it comparisons with 420 and 300, and `li rX,300` with `sth rX,N(r3)` behind it.
int find_count()
{
    static const uint32_t w[1] = {0x2B8001C2u}, m[1] = {0xFFE0FFFFu};
    uint32_t at[64];
    int n = gt5_find_pattern_all(w, m, 1, at, 64), found = 0;
    if (n > 64) n = 64;
    for (int i = 0; i < n; i++) {
        bool c420 = false, c300 = false;
        int off = 0;
        for (uint32_t ea = at[i] - 0x100; ea < at[i] + 0x100; ea += 4) {
            const uint32_t x = word(ea);
            if ((x & 0xFFE0FFFFu) == 0x2B8001A4u) c420 = true;
            if ((x & 0xFFE0FFFFu) == 0x2B80012Cu) c300 = true;
            if ((x & 0xFC1FFFFFu) == 0x3800012Cu)
                for (int k = 1; k <= 3 && !off; k++) {
                    const uint32_t y = word(ea + 4 * k);
                    if ((y & 0xFC1F0000u) == 0xB0030000u && (y & 0xFFFFu) < 64 && ((x ^ y) & 0x03E00000u) == 0) off = (int)(y & 0xFFFFu);
                }
        }
        if (!c420 || !c300 || !off) continue;
        if (found && found != off) return 0;
        found = off;
    }
    return found;
}

// The option: lbzx rA,rB,rC; cmpwi rA,0; bne +16; sth rA,..; lwz; sth rA,..; bl. rB or rC is the table: lis + addi (2.11,
// 2.17), or a load through r2 (1.00, 2.01), r2 as the function's descriptor names it.
uint32_t find_option()
{
    static const uint32_t w[7] = {0x7C0000AEu, 0x2F800000u, 0x409E0010u, 0xB0000000u, 0x80000000u, 0xB0000000u, 0x48000001u};
    static const uint32_t m[7] = {0xFFE007FFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFE00000u, 0xFC000000u, 0xFFE00000u, 0xFC000003u};
    uint32_t at[2];
    if (gt5_find_pattern_all(w, m, 7, at, 2) != 1) return 0;
    const unsigned a = word(at[0]) >> 16 & 31, b = word(at[0]) >> 11 & 31;
    uint32_t lo_reg = 32, lo = 0;
    for (uint32_t ea = at[0] - 4; ea > at[0] - 0x60; ea -= 4) {
        const uint32_t x = word(ea);
        const unsigned rt = x >> 21 & 31, ra = x >> 16 & 31;
        if ((x >> 26) == 14 && lo_reg == 32 && rt == ra && (rt == a || rt == b)) { lo_reg = rt; lo = (uint32_t)(int32_t)(int16_t)x; }
        else if ((x >> 26) == 15 && ra == 0 && rt == lo_reg) return (x << 16) + lo;
        else if ((x >> 26) == 32 && ra == 2 && lo_reg == 32 && (rt == a || rt == b)) {
            uint32_t fn = ea;
            while (fn > ea - 0x80 && (word(fn) & 0xFFFF0003u) != 0xF8210001u) fn -= 4;   // stdu r1,..(r1)
            const gt5_find_segs* s = gt5_find_segments();
            const uint32_t opd = s ? gt5_find_word(fn, s->data_lo, s->data_hi) : 0;
            const uint32_t toc = opd ? gt5_find_opd_toc(opd) : 0;
            return toc ? word(toc + (uint32_t)(int32_t)(int16_t)x) : 0;
        }
    }
    return 0;
}

void loaded()
{
    s_cars = 0;
    s_state_said = -1;
    s_found = false;
    s_count_at = find_count();
    s_option = find_option();
    if (s_option < 0x10000 || s_option >= 0x02000000) s_option = 0;
    const uint32_t opd = gt5_find_slot_opd(gt5_find_vtable("N7GTPilot14InputInterfaceE"), 12);
    const uint32_t code = opd ? gt5_find_opd_code(opd) : 0;
    s_hand_on = nullptr;
    for (uint64_t i = 0; code && i < function_table_count; i++)
        if (function_table[i].addr == code) s_hand_on = function_table[i].func;
    // it looks its cars' list up twice, lwz r0,12(rN) and lwz r3,12(rN), in all five releases
    int list = 0;
    for (uint32_t ea = code; code && ea < code + 0x60; ea += 4) {
        const uint32_t x = word(ea) & 0xFFE0FFFFu;
        list |= x == 0x8000000Cu ? 1 : x == 0x8060000Cu ? 2 : 0;
    }
    if (!s_count_at || !s_hand_on || list != 3) {
        fprintf(stderr, "[vibration] the game's vibration isn't where it's expected (0x%08X, count %d): no lines about it\n", code, s_count_at);
        return;
    }
    ppu_register_function(opd, hand_on);
    const uint32_t be = __builtin_bswap32(opd);
    memcpy(vm_base + opd, &be, 4);
    s_found = true;
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace

// From gt5_padmap.cpp: a car's feedback has come to a controller's port, so the car in hand is a player's.
extern "C" void gt5_vibration_reached(void) { t_reached = true; }

// The menu's row "Long vibration" is there only where it works.
extern "C" int gt5_vibration_found(void) { return s_found ? 1 : 0; }
