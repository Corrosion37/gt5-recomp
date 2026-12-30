// gt5_hardmode.cpp - opponents that fight (GT5_HARD_MODE: 1 Hard, 2 Brutal; the mod "Hard mode"). Off: nothing is touched.
//
// What the game does: when a race is set up, its script makes a car and a driver for each opponent, puts on the tyres the
// event allows and hands both to the race's entry list (RaceOperator.makeReservation), which copies them. The career's
// opponents nearly all drive at the most skill there is already (ai_skill 100), so skill alone changes little: they lose
// by their cars and by the room they leave.
//
// What this does, just before that copy, to an opponent's own copy of its car and driver:
//   - power and weight: the car's power ratio (permille) and weight (percent), the numbers the game's own power limiter and
//     weight handicap use;
//   - tyres one or two compounds softer, chosen by the game's own function for "tyres the event allows", up to Racing Soft.
//     Rain, dirt and snow tyres stay;
//   - nearly full skill for braking, corners and accelerating, where an event has less;
//   - the room they leave other cars ("roughness" 0..10; 2.01 and later only, 1.00's drivers have no such number).
// The career's races pay more for it (gt5_modevents.cpp, [hard]).
// The player's car is never touched, nor a B-Spec driver's (the game marks both as the player's own, "target"), nor a
// person's in a room (an online ID, or a driver who isn't the computer's), nor anything outside races against opponents:
// licence tests, special events, time trials and rally stages set their own cars (the event's game mode tells).
// A replay keeps the cars it was driven with, whatever the setting is now.
//
// Offsets (read from the code; the same on Europe and Asia 1.00, Asia 2.01, Europe and North America 2.11 and 2.17):
// a car or driver handle points to its data D. Car: D + 0x80 + 0x11E power ratio in permille (u16, 0 = 1000), + 0x120
// weight in percent (u16). Driver: D + 8 its kind in the top four bits (1 = the computer's), D + 0x5F braking, + 0x60
// corners, + 0x62 accelerating (bytes, 0 = 100), + 0x64 the roughness + 1 in bits 17..20, + 0x66 the overall skill + 1.
#include "ppu_context.h"

#include "gt5_find.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp
extern "C" int gt5_setting_int(const char* key, int def);
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);

typedef void (*Lifted)(ppu_context*);
struct gt5_func_entry { uint64_t addr; Lifted func; const char* name; };
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

#include "gt5_hardmode.h"

namespace {

std::atomic<int> s_mode{-1};     // the game mode of the event asked for last: 0 a single race, 4 a career race
Lifted s_tyres;                  // the game's "tyres between these two grades": r3 car, r4 most and r5 least in front,
uint32_t s_tyres_toc;            // r6 and r7 behind, r8 r9 two bytes it answers in, r10 1 = only look
Lifted s_front, s_rear;          // the grade of the tyres on the car: 0 Comfort Hard .. 10 Racing Super Soft, 11.. rain, dirt
std::atomic<unsigned> s_done{0};

bool guest(uint64_t a) { return a >= 0x10000 && a < 0xCFFF0000ull; }
uint32_t rd32(uint32_t a) { const unsigned char* p = vm_base + a; return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

Lifted lifted(uint32_t code)
{
    for (uint64_t i = 0; code && i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

// The r2 a function without a descriptor of its own runs with: the one its neighbours on both sides have.
uint32_t toc_near(uint32_t code)
{
    const gt5_find_segs* s = gt5_find_segments();
    uint32_t tocs[256];
    const int nt = gt5_find_tocs(tocs, 256);
    uint32_t below = 0, above = ~0u, tb = 0, ta = 0;
    for (uint32_t ea = s->data_lo; ea + 8 <= s->data_hi; ea += 4) {
        const uint32_t c = rd32(ea);
        if (c < s->code_lo || c >= s->code_hi || (c & 3)) continue;
        const uint32_t t = rd32(ea + 4);
        bool known = false;
        for (int i = 0; i < nt && i < 256 && !known; i++) known = tocs[i] == t;
        if (!known) continue;
        if (c <= code && c >= below) { below = c; tb = t; }
        if (c > code && c < above) { above = c; ta = t; }
    }
    return tb == ta ? tb : 0;
}

void loaded()
{
    if (!gt5_ppu_hook_in_build("race_reserve", nullptr, nullptr)) return;
    // nor r11,r5,r5; mflr r0; stdu r1,-0xE0(r1); std r19,0x78(r1); std r23,0x98(r1); 46 words in: bl <grade in front>, cmpw cr7,r25,r3
    static const uint32_t w[] = {0x7CAB28F8u, 0x7C0802A6u, 0xF821FF21u, 0xFA610078u, 0xFAE10098u};
    static const uint32_t m[] = {~0u, ~0u, ~0u, ~0u, ~0u};
    uint32_t at[8];
    const int n = gt5_find_pattern_all(w, m, 5, at, 8);
    uint32_t core = 0, rear = 0;
    for (int i = 0; i < n && i < 8; i++) {
        if (!gt5_find_call_target(at[i] + 0xB8) || rd32(at[i] + 0xBC) != 0x7F991800u) continue;
        for (uint32_t k = 0x1A0; k < 0x1E0; k += 4)   // bl <grade behind>, cmpw cr7,r23,r3
            if (rd32(at[i] + k + 4) == 0x7F971800u && gt5_find_call_target(at[i] + k)) { rear = at[i] + k; core = core ? ~0u : at[i]; }
    }
    if (!core || core == ~0u) { fprintf(stderr, "[hard] the tyres: not found in this version\n"); return; }
    s_tyres_toc = toc_near(core);
    if (!s_tyres_toc) return;
    s_front = lifted(gt5_find_call_target(core + 0xB8));
    s_rear = lifted(gt5_find_call_target(rear));
    s_tyres = s_front && s_rear ? lifted(core) : nullptr;
}
struct AtLoad { AtLoad() { ps3_on_loaded(loaded); } } s_at_load;

int64_t call(ppu_context* ctx, Lifted fn)
{
    ctx->gpr[2] = s_tyres_toc;
    fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
    return (int32_t)ctx->gpr[3];
}

// One or two compounds softer. Answers the grade in front before and after, for the log.
void softer(ppu_context* ctx, uint32_t car, int step, int* was, int* now)
{
    if (!s_tyres) return;
    const ppu_context keep = *ctx;                                    // every register as it was, afterwards
    const uint32_t sp = (uint32_t)keep.gpr[1] - 0x100u;                // a frame of our own under the caller's
    for (int i = 0; i < 8; i++) vm_base[sp + i] = (unsigned char)(keep.gpr[1] >> (56 - 8 * i));
    auto grade = [&](Lifted fn) { ctx->gpr[1] = sp; ctx->gpr[3] = car; return (int)call(ctx, fn); };
    const int f = grade(s_front), r = grade(s_rear);
    const int nf = gt5hard::tyre(f, step), nr = gt5hard::tyre(r, step);
    *was = *now = f;
    if (nf != f || nr != r) {
        ctx->gpr[1] = sp;
        ctx->gpr[3] = car;
        ctx->gpr[4] = (uint64_t)gt5hard::kSoftest;
        ctx->gpr[5] = (uint64_t)nf;
        ctx->gpr[6] = (uint64_t)gt5hard::kSoftest;
        ctx->gpr[7] = (uint64_t)nr;
        ctx->gpr[8] = sp + 0x80;
        ctx->gpr[9] = sp + 0x84;
        ctx->gpr[10] = 0;
        call(ctx, s_tyres);
        *now = grade(s_front);
    }
    *ctx = keep;
}

}  // namespace

extern "C" int gt5_hardmode_found(void)
{
    return gt5_ppu_hook_in_build("race_reserve", nullptr, nullptr) && gt5_ppu_hook_in_build("event_game_mode", nullptr, nullptr);
}

// The script asked an event for its game mode (r5 0) or set it: r3 the handle of the answer, a whole number.
extern "C" void gt5_hook_event_game_mode(ppu_context*, uint64_t r3, uint64_t, uint64_t r5, uint64_t)
{
    if ((int32_t)r5 > 0 || !vm_base || !guest(r3)) return;
    const uint32_t obj = rd32((uint32_t)r3);
    if (guest(obj)) s_mode.store((int)rd32(obj + 0x14), std::memory_order_relaxed);
}

// Before an entry is copied into the race's list: r4 the online ID, r6 target, r7 the car, r8 four drivers, r9 the main one.
extern "C" int gt5_pre_race_reserve(ppu_context* ctx)
{
    const int level = gt5_setting_int("GT5_HARD_MODE", 0);
    if (level != 1 && level != 2) return 0;
    const int mode = s_mode.load(std::memory_order_relaxed);
    const uint32_t id = (uint32_t)ctx->gpr[4], car = (uint32_t)ctx->gpr[7], list = (uint32_t)ctx->gpr[8], main = (uint32_t)ctx->gpr[9];
    if (!vm_base || (mode != 0 && mode != 4) || (ctx->gpr[6] & 0xFF) != 0 || !guest(car) || (guest(id) && vm_base[id])) return 0;
    const uint32_t d = rd32(car);
    if (!guest(d)) return 0;

    uint32_t drv[5];
    int n = 0;
    auto add = [&](uint32_t h) {                      // the main one is among the four as well: each driver once
        const uint32_t x = guest(h) ? rd32(h) : 0;
        if (!guest(x)) return;
        for (int i = 0; i < n; i++) if (drv[i] == x) return;
        drv[n++] = x;
    };
    add(main);
    if (guest(list)) for (uint32_t i = 0; i < 4; i++) add(rd32(list + 4 * i));
    if (!n) return 0;
    for (int i = 0; i < n; i++) if (!gt5hard::computer(vm_base + drv[i])) return 0;

    if (!gt5hard::car(vm_base + d, level)) return 0;   // done before: the same car entered again
    int was = -1, now = -1;
    softer(ctx, car, level, &was, &now);
    const bool rough = gt5_find_release() != GT5_REL_EU100 && gt5_find_release() != GT5_REL_AS100;
    for (int i = 0; i < n; i++) gt5hard::driver(vm_base + drv[i], level, rough);
    const unsigned done = s_done.fetch_add(1) + 1;
    if (done <= 3 || done % 100 == 0) {
        const unsigned char* p = vm_base + d + 0x80;
        fprintf(stderr, "[hard] opponent %u: power %d permille, weight %d %%, tyres %d -> %d\n", done, p[0x11E] << 8 | p[0x11F], p[0x120] << 8 | p[0x121], was, now);
    }
    return 0;
}
extern "C" void gt5_hook_race_reserve(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
