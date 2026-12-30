// gt5_autopilot.cpp - [autopilot] the game's AI drives the player's car, on and off at any moment of a race
// (Giovana 575's request, 17 Dec 2026). Off at every start unless GT5_AUTOPILOT=1; setAuto is hooked when it is
// first switched on.
//
// The same bytes say whether the player drives at all (gt5_driven.h), for the F1 menu's pause and the port's own displays: the first
// getter below is wrapped from the start for that.
//
// GT5 has the switch itself. Every car in a race has an AI driver object that follows the race all the time, the
// player's car too; which of the two steers a car is one byte of its driver object:
//   * GTPilot::CarDriver: +8 = driven by the AI, +9 = stopped (held on the grid), +0xA = locked (the two below do
//     nothing). Two virtual functions set the first two, setStop(bool) and setAuto(bool), both in the base class as
//     `lbz r0,0xA(r3); cmpwi r0,0; bnelr; stb r4,8 (or 9)(r3); blr`. CarDriverHuman's own setAuto calls that one and
//     then tells the car's AI about the change (its event 2), so the AI starts from the car as it is.
//   * The physics' input step asks GTPilot::InputInterface each tick who drives car N: 1 (the AI's pedals and wheel)
//     when that byte is set, 0 (the controller) when not. The controller's rumble and the look buttons go by it too.
//   * The game uses it before the start, in the pit lane and after the finish: setAuto(1), and setAuto(0) at the go.
// (Read from the code of all five releases: Europe / Asia 1.00, Asia 2.01, Europe / US 2.11, Europe 2.17;
// wip_v0102\check1217\ap.)
//
// So switching on is one call of the game's own setAuto(1) on the player's driver, and off is setAuto(0):
//   * the call is made from the driver's own update: its last virtual calls are two one-byte getters (`lbz r3,E(r3);
//     blr`, then E+1), made only while the driver has a car. gt5_telemetry.cpp wraps the second; the first is wrapped
//     here, and does what the getter does, then this file's step. Same thread as the game's own calls.
//   * setAuto is wrapped to see the game's: its setAuto(1) (the finish, the pits) takes the car over from us, and its
//     setAuto(0) while we drive is left out, or the car would change hands for a moment.
//   * the car is taken only once the controller has had it for kSettleS (so after the go, and after a pit stop), in a
//     race view, never in a replay, and never in LAN play (GT5_LAN), where it would race real people.
//
// With two players on one screen both cars are driven by the AI. How fast it is and whether it pits by itself are the
// game's: nothing here changes the AI.
//
// Found at load by the classes' type names and the base setAuto's five instructions, checked against the lifted
// functions; where anything is missing there is no autopilot and no row for it (gt5_autopilot_found).
#include <atomic>
#include <chrono>
#include <mutex>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ppu_context.h"
#include "gt5_driven.h"
#include "gt5_find.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" int rsx_replay_on(void);              // rsx_frame_rate.c: 1 a replay is on the screen, 0 no, -1 not known
extern "C" int gt5_hardcore_wanted(void);        // gt5_hardcore.cpp: the hardcore career, no autopilot
extern "C" long long gt5_race_view_age_ms(void); // gt5_freecam.cpp: -1 not known
extern "C" int gt5_hud_on_screen(void);          // gt5_hud.cpp: the race display is there
extern "C" int gt5_autopilot_state(void);
extern "C" int (*volatile g_gt5_race_driven)(void);   // libs/input/cellPad.c: may the menu pause the race

// The lifted function table (generated/ppu_recomp_table.cpp): guest address -> lifted function.
struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

const uint32_t kAuto = 8, kStop = 9, kLocked = 10;   // CarDriver's three bytes
const double kSettleS = 0.4;         // the controller has had the car this long before the AI takes it
const double kGoneS = 1.0;           // no step this long: the driver isn't in a race any more

uint32_t s_vp;                       // CarDriverHuman's vptr (vtable + 8)
uint32_t s_set_opd, s_set_toc;       // its setAuto
uint32_t s_get_opd;                  // the first of the two getters
int32_t s_get_disp;
void (*s_set_fn)(ppu_context*);
bool s_found, s_lan;
std::atomic<bool> s_wrapped{false};

std::atomic<int> s_want{0};          // switched on by the player
std::atomic<int64_t> s_drive_us{0};  // the last step of a car we have handed to the AI

struct Driver {
    uint32_t self = 0;
    double seen = 0.0;               // its last step
    double pad_since = 0.0;          // since when the controller has had it (0 = it hasn't)
    bool ours = false;               // the AI drives it because of us
    double hold_since = 0.0;         // [ap-grid] since when the game has held it or driven it (0 = it hasn't)
    bool was_held = false, was_auto = false;   // [ap-grid] which of the two, until the controller gets it
};
std::mutex s_mx;                     // s_drv, s_driven; never held over a call into the game
Driver s_drv[4];                     // one a player on this PC; two with split screen
gt5_driven s_driven;
gt5_driven s_hands;                  // the same whether the race display is there or not

double now_s()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

uint8_t rd8(uint32_t ea) { return vm_base[ea]; }
void wr32(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}
uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}
bool plausible(uint32_t ea) { return !(ea & 3u) && ea >= 0x00010000u && ea < 0xE0000000u; }

void drain(ppu_context* ctx)
{
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

Driver* driver_of(uint32_t self, double now)     // s_mx held
{
    Driver* old = &s_drv[0];
    for (Driver& d : s_drv) {
        if (d.self == self) {
            if (now - d.seen > kGoneS) {   // another race's driver at this address
                d.ours = false; d.pad_since = 0.0;
                d.hold_since = 0.0; d.was_held = d.was_auto = false;
            }
            return &d;
        }
        if (d.seen < old->seen) old = &d;
    }
    *old = Driver();
    old->self = self;
    return old;
}

// The game's setAuto(on) on this driver, as a call from the function whose place our wrapper has taken: a frame of
// our own under the caller's, and the registers that function must keep put back.
void set_auto(ppu_context* ctx, uint32_t self, int on)
{
    const uint64_t s1 = ctx->gpr[1], s2 = ctx->gpr[2], s3 = ctx->gpr[3], s4 = ctx->gpr[4], lr = ctx->lr;
    const uint32_t sp = (uint32_t)s1 - 0x100u;
    wr32(sp, (uint32_t)(s1 >> 32));
    wr32(sp + 4, (uint32_t)s1);
    ctx->gpr[1] = sp;
    ctx->gpr[2] = s_set_toc;
    ctx->gpr[3] = self;
    ctx->gpr[4] = (uint64_t)on;
    s_set_fn(ctx);
    drain(ctx);
    ctx->gpr[1] = s1; ctx->gpr[2] = s2; ctx->gpr[3] = s3; ctx->gpr[4] = s4;
    ctx->lr = lr;
}

// Once each update of a player's driver, with a car.
void step(ppu_context* ctx, uint32_t self)
{
    const double now = now_s();
    const bool is_auto = rd8(self + kAuto) != 0, held = rd8(self + kStop) != 0, locked = rd8(self + kLocked) != 0;
    const long long view = gt5_race_view_age_ms();
    const bool may = s_want.load(std::memory_order_relaxed) != 0 && !s_lan && !gt5_hardcore_wanted() && rsx_replay_on() != 1 && view < 1000;
    int call = -1;
    double grid_s = -1.0;                            // [ap-grid] the controller just got the car back from a hold
    bool grid_auto = false;
    {
        std::lock_guard<std::mutex> lk(s_mx);
        Driver* d = driver_of(self, now);
        d->seen = now;
        if (d->ours && !is_auto) d->ours = false;    // not ours any more: another race's driver, or the game changed it
        if (is_auto || held) {
            d->pad_since = 0.0;
            if (!d->ours) {                          // [ap-grid] the game's hold or the game's AI, not ours
                if (d->hold_since == 0.0) d->hold_since = now;
                d->was_held |= held;
                d->was_auto |= is_auto;
            }
        }
        else if (d->pad_since == 0.0) {
            d->pad_since = now;
            if (d->was_held && may) { grid_s = now - d->hold_since; grid_auto = d->was_auto; }
            d->hold_since = 0.0; d->was_held = d->was_auto = false;
        }
        if (d->ours) {
            if (!may && !locked) { call = 0; d->ours = false; }
        } else if (may && !is_auto && !held && !locked && now - d->pad_since >= kSettleS) {
            call = 1;
            d->ours = true;
        }
        if (d->ours) s_drive_us.store((int64_t)(now * 1e6), std::memory_order_relaxed);
        else if (call == 0) s_drive_us.store(0, std::memory_order_relaxed);
    }
    // [ap-grid] Keroppi (Discord, 17 Dec): at a standing start nobody revs the car, so the AI takes it standing at
    // idle. Whether the game's AI had the car while it was held on the grid says what a fix can be (hand it over
    // on the grid, or rev it ourselves): one line each time the controller gets the car back from a hold.
    if (grid_s >= 0.0)
        fprintf(stderr, "[autopilot] the car is yours after being held %.1f s (the game's AI had it then: %s); the AI "
                        "takes it in %.1f s, from where it stands\n", grid_s, grid_auto ? "yes" : "no", kSettleS);
    if (call < 0) return;
    set_auto(ctx, self, call);
    const bool is = rd8(self + kAuto) != 0;
    if (is != (call != 0)) {
        fprintf(stderr, "[autopilot] the game didn't hand the car over (driver 0x%08X)\n", self);
        std::lock_guard<std::mutex> lk(s_mx);
        Driver* d = driver_of(self, now);
        d->ours = false;
        d->pad_since = now + 2.0;                    // not again at once
        s_drive_us.store(0, std::memory_order_relaxed);
        return;
    }
    fprintf(stderr, call ? "[autopilot] the AI drives now (driver 0x%08X)\n" : "[autopilot] you drive now (driver 0x%08X)\n", self);
}

void getter_hook(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    const uint64_t r = rd8(self + (uint32_t)s_get_disp);   // the getter itself: lbz r3,disp(r3); blr
    if (plausible(self) && rd32(self) == s_vp) {
        if (s_wrapped.load(std::memory_order_relaxed)) step(ctx, self);
        const bool mine = (!rd8(self + kAuto) && !rd8(self + kStop)) || gt5_autopilot_state() == 2, display = gt5_hud_on_screen() != 0;
        std::lock_guard<std::mutex> lk(s_mx);
        s_driven.update(self, now_s(), mine, display);
        s_hands.update(self, now_s(), mine, true);
    }
    ctx->gpr[3] = r;
}

// The game's own setAuto calls (ours go straight to the function).
void set_hook(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];
    const bool on = (ctx->gpr[4] & 0xFF) != 0;
    if (plausible(self) && rd32(self) == s_vp) {
        std::lock_guard<std::mutex> lk(s_mx);
        for (Driver& d : s_drv) {
            if (d.self != self || !d.ours) continue;
            if (!on && s_want.load(std::memory_order_relaxed) && rd8(self + kAuto)) return;   // it stays with the AI
            d.ours = false;
            s_drive_us.store(0, std::memory_order_relaxed);
        }
    }
    s_set_fn(ctx);
    drain(ctx);
}

void wrap()
{
    if (s_wrapped.exchange(true)) return;
    // The descriptor's own address stands in for the function: the virtual call lands in the wrapper. One aligned
    // word: a driver on another thread sees the old or the new one.
    wr32(s_set_opd, s_set_opd);
}

// The F1 menu asks as it opens, and goes on asking while it is open.
int driven()
{
    if (!gt5_hud_on_screen() || rsx_replay_on() == 1) return 0;
    std::lock_guard<std::mutex> lk(s_mx);
    return s_driven.hands(now_s()) ? 1 : 0;
}

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t k = 0; k < function_table_count; k++)
        if (function_table[k].addr == code) return function_table[k].func;
    return nullptr;
}

void find_all()
{
    const uint32_t vh = gt5_find_vtable("N7GTPilot14CarDriverHumanE");
    const uint32_t vi = gt5_find_vtable("N7GTPilot14CarDriverIdiotE");   // a driver with the base class's setAuto
    if (!vh || !vi) { fprintf(stderr, "[autopilot] the driver classes aren't found in this executable: no autopilot\n"); return; }
    static const uint32_t kSetAuto[5] = {0x8803000A, 0x2F800000, 0x4C9E0020, 0x98830008, 0x4E800020};
    int set = -1, get = -1;
    for (int s = 0; s < 40 && set < 0; s++) {
        const uint32_t c = gt5_find_opd_code(gt5_find_slot_opd(vi, s));
        if (!c) continue;
        int k = 0;
        while (k < 5 && gt5_find_rd32(c + 4 * (uint32_t)k) == kSetAuto[k]) k++;
        if (k == 5) set = s;
    }
    for (int s = 30; s < 90 && get < 0; s++) {
        // The second may be gt5_telemetry.cpp's already (its descriptor names itself then).
        const uint32_t o0 = gt5_find_slot_opd(vh, s), o1 = gt5_find_slot_opd(vh, s + 1);
        const uint32_t c0 = gt5_find_opd_code(o0);
        if (!c0 || !o1 || gt5_find_rd32(c0 + 4) != 0x4E800020) continue;
        const uint32_t a0 = gt5_find_rd32(c0);
        if ((a0 >> 16) != 0x8863) continue;
        const uint32_t w1 = gt5_find_rd32(o1), c1 = w1 == o1 ? 0 : gt5_find_opd_code(o1);
        if (w1 == o1 || (c1 && gt5_find_rd32(c1) == a0 + 1 && gt5_find_rd32(c1 + 4) == 0x4E800020)) {
            get = s;
            s_get_opd = o0;
            s_get_disp = (int16_t)(a0 & 0xFFFF);
        }
    }
    s_set_opd = set >= 0 ? gt5_find_slot_opd(vh, set) : 0;
    const uint32_t code = s_set_opd ? gt5_find_opd_code(s_set_opd) : 0;
    s_set_fn = code ? lifted(code) : nullptr;
    if (set < 0 || get < 0 || !s_set_fn || s_set_opd == s_get_opd) {
        fprintf(stderr, "[autopilot] the driver's functions aren't as expected (%d, %d, 0x%08X): no autopilot\n", set, get, code);
        return;
    }
    s_set_toc = gt5_find_opd_toc(s_set_opd);
    s_vp = vh + 8;
    ppu_register_function(s_set_opd, set_hook);
    ppu_register_function(s_get_opd, getter_hook);
    wr32(s_get_opd, s_get_opd);
    g_gt5_race_driven = driven;
    const char* l = getenv("GT5_LAN");
    s_lan = l && atoi(l) != 0;
    s_found = true;
    const char* e = getenv("GT5_AUTOPILOT");
    const bool at_start = e && atoi(e) != 0;
    if (at_start && !s_lan) { s_want.store(1); wrap(); }
    fprintf(stderr, "[autopilot] ready (the game's setAuto 0x%08X, function %d of the driver)%s\n", code, set,
            !at_start ? "" : s_lan ? "; GT5_AUTOPILOT=1 is not used in LAN play" : "; on from the start (GT5_AUTOPILOT=1)");
}

const int s_registered = (ps3_on_loaded(find_all), 0);

}  // namespace

// ---- for the menu (gt5_menu.cpp, gt5_menu_ui.cpp); any thread --------------------------------------------------

// The port's own displays have their place on the screen: the race display is there and the player has had the car. Not known in this
// executable, or a replay: as soon as the race display is there.
extern "C" int gt5_race_shown(void)
{
    if (!gt5_hud_on_screen()) return 0;
    if (!s_found || rsx_replay_on() == 1) return 1;
    std::lock_guard<std::mutex> lk(s_mx);
    return s_driven.show(now_s()) ? 1 : 0;
}

// The player has the car, or the autopilot they switched on: 1 yes, 0 no, -1 not known in this executable. Any thread.
extern "C" int gt5_race_hands(void)
{
    if (!s_found) return -1;
    std::lock_guard<std::mutex> lk(s_mx);
    return s_hands.hands(now_s()) ? 1 : 0;
}

// How many players drive on this PC right now: two with split screen (gt5_courselive.cpp asks before it changes the track).
extern "C" int gt5_drivers_here(void)
{
    const double now = now_s();
    int n = 0;
    std::lock_guard<std::mutex> lk(s_mx);
    for (const Driver& d : s_drv) if (d.self && now - d.seen < 0.5) n++;
    return n;
}

extern "C" int gt5_autopilot_found(void) { return s_found ? 1 : 0; }
extern "C" int gt5_autopilot_lan(void) { return s_lan ? 1 : 0; }     // LAN play: not there
extern "C" int gt5_autopilot_on(void) { return s_want.load(std::memory_order_relaxed); }

// 1 on, 0 off, -1 not possible (LAN play, or not in this executable).
extern "C" int gt5_autopilot_set(int on)
{
    if (!s_found || s_lan || (on && gt5_hardcore_wanted())) return on ? -1 : 0;
    if (on) wrap();
    if (s_want.exchange(on ? 1 : 0) != (on ? 1 : 0)) fprintf(stderr, "[autopilot] switched %s\n", on ? "on" : "off");
    return on ? 1 : 0;
}

// 0 off, 1 on but not driving (no race, the start, the pits, a replay), 2 the AI drives the player's car.
extern "C" int gt5_autopilot_state(void)
{
    if (!s_want.load(std::memory_order_relaxed)) return 0;
    const int64_t t = s_drive_us.load(std::memory_order_relaxed);
    return t && now_s() - (double)t * 1e-6 < kGoneS ? 2 : 1;
}
