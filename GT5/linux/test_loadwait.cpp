// test_loadwait.cpp - gt5_loadwait.cpp without the game: what it finds in a real executable given as argument, and
// what its wraps do around stand-in functions (looks and sleeps, the beat, the logos' list) and to a page change that is
// made as the game makes one (its objects, its order, its virtual calls through the executable's own vtables).
// Build: clang++ -std=c++17 -I../src -I<ps3recomp>/runtime/ppu test_loadwait.cpp ../src/gt5_loadwait.cpp
// ../src/gt5_find.cpp; run once per executable: test_loadwait <EBOOT.elf>. Exit 0 = all found and all steps right.
#ifdef _WIN32
#define _CRT_NONSTDC_NO_DEPRECATE     // dup, close
#endif
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include <algorithm>
#include <chrono>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "gt5_find.h"
#include "ppu_context.h"

void gt5_busy_load(void) {}
typedef void (*Fn)(ppu_context*);
struct Entry { uint64_t addr; Fn func; const char* name; };

extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
static void (*s_on)(void);
static std::map<std::string, double> s_set;
volatile unsigned g_gt5_settings_gen = 1;
static int s_net;
static long long s_view = 1LL << 40;      // since a race view was drawn: none yet
static unsigned s_beat, s_hold, s_calls;
uint64_t (*g_sys_usleep_len)(uint64_t);
volatile unsigned long long g_fs_read_bytes, g_fs_read_us;
volatile unsigned g_fs_io_count, g_fs_open_count;
volatile unsigned g_vm_pages_faulted;
Entry function_table[64];
uint64_t function_table_count;
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
static std::map<uint32_t, Fn> s_reg;
void ppu_register_function(uint64_t a, Fn f) { s_reg[(uint32_t)a] = f; }
double gt5_setting_float(const char* k, double d) { return s_set.count(k) ? s_set[k] : d; }
void cellGcm_fast_beat(unsigned us, unsigned hold) { s_beat = us; s_hold = hold; s_calls++; }
int cellGcm_fast_beat_on(void) { return s_beat != 0; }
unsigned cellGcm_refresh_us(void) { return 16683; }
static unsigned s_clock;                  // the runtime's own count of beats: always on time
unsigned cellGcm_vblank_total(void) { return s_clock; }
uint32_t cellGcm_flip_present_count(void) { return 0; }
int gt5_loadwait_test_pace(int first, int least, int most, double t, unsigned beats, unsigned long long read_us);
int rsx_frame_rate_net_talks(void) { return s_net; }
long long gt5_race_view_age_ms(void) { return s_view; }
int gt5_loadwait_test_find(uint32_t*, uint32_t*, uint32_t*, int*);
int gt5_loadwait_test_known(uint32_t*, uint32_t*, uint32_t*, int*);
void gt5_loadwait_pass(int held);
int gt5_logos_found(void);
}

static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint32_t rd(uint32_t ea) { return be(vm_base + ea); }
static void put(uint32_t ea, uint32_t v) { for (int i = 0; i < 4; i++) vm_base[ea + i] = (unsigned char)(v >> (24 - 8 * i)); }
static float getf(uint32_t ea) { uint32_t v = rd(ea); float f; memcpy(&f, &v, 4); return f; }
static void putf(uint32_t ea, float f) { uint32_t v; memcpy(&v, &f, 4); put(ea, v); }

static int s_bad;
#define WANT(what, ok) do { if (!(ok)) { printf("  WRONG %s (line %d)\n", what, __LINE__); s_bad++; } } while (0)

// The pace of a race load: a PC that keeps at most `can` beats a second, `reading` of the time in file reads, a break
// of the looks after `pause` seconds (the display's beat meanwhile). The pace after two seconds.
static int paced(int least, int most, double can, double reading, double pause, int* top)
{
    double t = 5.0, b = 100.0, r = 0; int k = 0; *top = 0;
    for (int first = 1; t < 7.0; first = 0) {
        k = gt5_loadwait_test_pace(first, least, most, t, (unsigned)b, (unsigned long long)r);
        *top = k > *top ? k : *top;
        const double gap = pause > 0 && t - 5.0 < pause && t + 0.011 - 5.0 >= pause ? 0.4 : 0.011;
        const double want = gap > 0.1 ? 59.94 : 59.94 * k;
        b += gap * (want < can ? want : can); r += gap * reading * 1e6; t += gap;
    }
    return k;
}
static void pace_check(void)
{
    int top;
    WANT("a PC that keeps up: x8", paced(4, 8, 1e9, 0.1, 0, &top) == 8);
    WANT("the disk is what it waits for: x4", paced(4, 8, 1e9, 0.8, 0, &top) == 4 && top == 4);
    WANT("beats late at x4: x4", paced(4, 8, 150, 0.1, 0, &top) == 4 && top == 4);
    WANT("beats late at x8: back to x4 for good", paced(4, 8, 260, 0.1, 0, &top) == 4 && top == 8);
    WANT("a break of the looks is not lateness", paced(4, 8, 1e9, 0.1, 0.5, &top) == 8);
    WANT("... nor in the first stretch", paced(4, 8, 1e9, 0.1, 0.1, &top) == 8);
    WANT("a pace of the player's own", paced(2, 2, 1e9, 0.1, 0, &top) == 2 && top == 2);
}

// The addresses read by hand in each release (0 = not read there); order of kName in gt5_loadwait.cpp.
enum { ENTRY, CARS, TRACK, ONTRACK, SESSION, FIRST, READY, CHECKIN, COURSE, EXIT, STAGE, VIEW, WAIT, SYNC, N };
static const char* const kWhat[N] = { "hasEntryDone", "hasLoadingCarDone", "canEnterCourse", "inCourse", "inSession",
    "isFinishedFirstLoad", "isRenderReady", "checkIn", "requestLoadingCourse", "exitCourse", "isReadyRaceStage",
    "isUnderSetup", "wait", "sync" };
static const uint32_t kTruth[6][N] = {
    {},
    { 0x69C30, 0x83798, 0x835C0, 0x834D4, 0x821E8, 0x833E8, 0x849A4, 0x69D18, 0x83E18, 0x83C08, 0x71284, 0x3901C, 0x613ECC, 0x613ECC },   // EU 1.00
    { 0x69C34, 0x8379C, 0x835C4, 0x834D8, 0x821EC, 0x833EC, 0x849A8, 0, 0x83E1C, 0x83C0C },                    // Asia 1.00
    { 0x6A2D4, 0x84670, 0x8423C, 0, 0x82CCC, 0x83F90, 0x85820, 0x6A3A0, 0x84C04, 0, 0, 0, 0x565B30, 0x565B30 },   // 2.11
    { 0, 0, 0, 0, 0, 0, 0x85818, 0, 0, 0 },                                                                    // 2.17
    { 0x72A3C, 0x90978, 0x90644, 0x907A0, 0x8EE28, 0x90324, 0x91E40, 0, 0x91060, 0x90DE8 },                    // Asia 2.01
};
static const uint32_t kLogo[6][2] = { {0, 0}, {0x8E7928, 0x8E76C8}, {0x8E7928, 0x8E76C8}, {0x87474C, 0x874534},
    {0x876890, 0x876678}, {0xA56E4C, 0xA56BEC} };

// ---- stand-ins for the game's functions ------------------------------------------------------------------------
static const uint32_t OBJ = 0x02100000, OUT = 0x02101000, LOGO = 0x02102000, LIST = 0x02103000;
static int s_answer;              // 1 yes, 0 no, -1 nil
static std::vector<uint64_t> s_slept;
static void nap(uint64_t us) { s_slept.push_back(g_sys_usleep_len ? g_sys_usleep_len(us) : us); }
static void fake_poll(ppu_context* c) { vm_base[OBJ + 0x14] = s_answer > 0; put((uint32_t)c->gpr[3], s_answer < 0 ? 0 : OBJ); }
static void (*s_in_checkin)(void);        // while checkIn sleeps
static void fake_checkin(ppu_context*) { nap(300000); if (s_in_checkin) s_in_checkin(); nap(20000); }
static void fake_exit(ppu_context*) { WANT("exitCourse runs with the faster beat", s_beat && s_hold >= 500); }
static void fake_none(ppu_context*) {}
// [waits] context.wait / context.sync as in the disassembly (1.00: 5BB47C, 2.11: 5105D4): without an argument one beat, else
// int(60 s) of them. The questions answer by the beats that have gone by since the page began to wait.
static int s_beats, s_ready_at = -1;      // -1 = never
static uint32_t s_whom;                   // the object the questions must be asked of
static bool s_right = true;               // ... and were, on a stack below the script's
static const uint32_t STACK = 0x02180000, NUM = 0x02104000, ARGS = 0x02104100, SELF = 0x02104200;
static void fake_question(ppu_context* c, bool yes)
{
    const uint32_t self = (uint32_t)c->gpr[4], out = (uint32_t)c->gpr[3];
    if (rd(self) != s_whom || (uint32_t)c->gpr[1] > STACK || c->gpr[5] != 0) s_right = false;
    vm_base[OBJ + 0x14] = yes;
    put(out, OBJ);
    for (uint32_t a = (uint32_t)c->gpr[1] - 0x200; a < (uint32_t)c->gpr[1]; a += 4) put(a, 0xDEADBEEF);    // its own frame
}
static bool s_waits;                      // the waits' check runs: the questions go by the beats
static void fake_ready(ppu_context* c) { if (s_waits) fake_question(c, s_ready_at >= 0 && s_beats >= s_ready_at); else fake_poll(c); }
static void fake_view(ppu_context* c) { fake_question(c, !(s_ready_at >= 0 && s_beats >= s_ready_at)); }
static void fake_wait(ppu_context* c)
{
    s_beats += c->gpr[5] ? (int)(getf(rd((uint32_t)c->gpr[6]) + 0x14) * 60.0f) : 1;
    for (uint32_t a = (uint32_t)c->gpr[1] - 0x200; a < (uint32_t)c->gpr[1]; a += 4) put(a, 0xDEADBEEF);
}
static void fake_logo_wait(ppu_context*) {}
// The logo list's step as the game does it: time passes, a step that is over hands on to the next.
static void fake_logo_step(ppu_context* c)
{
    const uint32_t self = (uint32_t)c->gpr[3];
    uint32_t p = rd(self + 0x340);
    float t = getf(self + 0x34C) + (float)c->fpr[1], a = getf(self + 0x348);
    for (;;) {
        const uint32_t op = rd(p) >> 16, len = rd(p) & 0xFFFF;
        const float T = (float)len / 100.0f;
        if (!op) break;
        if (op == 2) a = T > 0 ? fminf(1.0f, t / T) : 1.0f;
        if (op == 3) a = 1.0f;
        if (op == 4) a = T > 0 ? fmaxf(0.0f, 1.0f - t / T) : 0.0f;
        if (op == 5) a = 0.0f;
        if (op != 1 && t < T) break;
        t = op == 1 ? 0.0f : t - T;
        p += 4;
    }
    put(self + 0x340, p); putf(self + 0x34C, t); putf(self + 0x348, a);
}

static void call(uint32_t opd, ppu_context& c)
{
    const uint32_t code = rd(opd);
    if (!s_reg.count(code)) { printf("  WRONG descriptor %08X isn't wrapped\n", opd); s_bad++; return; }
    s_reg[code](&c);
}

// ---- a page change as the game makes it ------------------------------------------------------------------------
// From the disassembly of all five executables, not from what the hook expects (addresses: Europe 1.00 / 2.11):
//   render context N   its own word +0x1DC (1.00), +0x1D0 (Asia 2.01) or +0x1CC (2.11, 2.17) is the root transition T:
//                      setter 0x6190F0 / 0x569994, getter 0x619420 / 0x569C7C; the constructor makes the first one.
//                      N +0x14 is the update context U: 0x612F2C / 0x564698 return [[N+0x14]+0x2A0] / +0x2B8, the time
//                      step. U's own bytes at T's offset are pad state, zero at first (constructor 0x5BB638 / 0x510664).
//   transition T       +0x14 page, +0x18 state, +0x1C phase, +0x20 out, +0x24 in, +0x38 state after the last step;
//                      constructor 0x60E828 / 0x560200: state 3, phase 2.
//   its step           0x60F400(T, N) / 0x560E34 once a frame (from 0x6196D4 / 0x569DC4): starts the animation in state
//                      0 or 2, and once its running flag is off state 0 -> 1, 2 -> 3; not over: then the page's step.
//   the page's step    0x5A1C64(page, N) / 0x4FC4A0: each actor's step with r3 = actor, r4 = N (0x6F9364 / 0x641874); an
//                      answer that isn't 0 stops it. A sequence steps its child with the same r4.
//   the script         setupTransition (a new T), pageOut, syncOut (a frame between two looks), the next page is made,
//                      pageIn: SequenceUtil and MRenderContext.startPage (0x630B28).
struct Layout {
    uint32_t transition, dt, vt_context, vt_time, vt_transition, vt_fade, vt_sequence, vt_scalar, vt_unknown;
    int slot[2], child;                       // vtable offsets of the steps; of the one a sequence calls
    uint32_t run_at, run_bit;                 // an actor's running flag
};
static const Layout kL100 = { 0x1DC, 0x2A0, 0x17CF0A0, 0x17CF268, 0x17CC720, 0x17D3308, 0x17CA058, 0x17CBC18, 0x17D6940,
                              {0x1C0, 0}, 0x1C0, 0x5C, 0x10 };
static const Layout kL201 = { 0x1D0, 0x2B8, 0x19613C8, 0x1961598, 0x195EA48, 0x1965930, 0x195C400, 0x195DEF0, 0x1968F08,
                              {0x1C8, 0x1CC}, 0x1CC, 0x68, 0x10000000 };
static const Layout kL211 = { 0x1CC, 0x2B8, 0x16F34B0, 0x16F3680, 0x16F0B60, 0x16F7A58, 0x16EE4D0, 0x16EFFF8, 0x16FB050,
                              {0x1C8, 0x1CC}, 0x1CC, 0x68, 0x10000000 };
static const Layout* L;

static const uint32_t N1 = 0x02110000, N2 = 0x02111000, U = 0x02112000, T1 = 0x02113000, T2 = 0x02113100, T3 = 0x02113200,
                      TDECOY = 0x02113300, PAGE = 0x02113800, AOUT = 0x02114000, AIN = 0x02114200, ACHILD = 0x02114400,
                      AOTHER = 0x02114600, NONE = 0;
struct Anim { float t = 0, len = 0, saw_min = 0, saw_max = 0; uint32_t child = 0; };
static std::map<uint32_t, Anim> s_anim;       // by the actor's address
static Fn s_unwrapped;

static bool running(uint32_t a) { return (rd(a + L->run_at) & L->run_bit) != 0; }
static void run(uint32_t a, bool on) { const uint32_t w = rd(a + L->run_at); put(a + L->run_at, on ? w | L->run_bit : w & ~L->run_bit); }
static void restart(uint32_t a) { s_anim[a].t = 0; if (s_anim[a].child) s_anim[s_anim[a].child].t = 0; }
static uint32_t step_slot(uint32_t a, int slot, uint32_t context)   // a virtual call, as the game's code makes it
{
    const uint32_t opd = rd(rd(a) + (uint32_t)slot), code = rd(opd);
    ppu_context c;
    memset(&c, 0, sizeof c);
    c.gpr[3] = a; c.gpr[4] = context;
    if (s_reg.count(code)) s_reg[code](&c);
    else if (rd(code) == 0x38600000 && rd(code + 4) == 0x4E800020) return 0;      // li r3,0 / blr
    else s_unwrapped(&c);                                                        // a class the hook doesn't know
    return (uint32_t)c.gpr[3] & 0xFF;
}
static void fake_step(ppu_context* c)
{
    const uint32_t a = (uint32_t)c->gpr[3], context = (uint32_t)c->gpr[4];
    Anim& m = s_anim[a];
    if (m.child) {                                                               // a sequence of one
        if (!running(m.child)) run(m.child, true);
        const uint32_t done = step_slot(m.child, L->child, context);
        if (done) run(m.child, false);
        c->gpr[3] = done;
        return;
    }
    const float dt = getf(rd(context + 0x14) + L->dt);
    if (m.saw_max == 0 || dt < m.saw_min) m.saw_min = dt;
    if (dt > m.saw_max) m.saw_max = dt;
    m.t += dt;
    c->gpr[3] = m.t >= m.len - 1e-4f;
}
static void actor_frame(uint32_t a, uint32_t context)                            // 0x6F9364 / 0x641874
{
    if (!running(a)) return;
    uint32_t done = step_slot(a, L->slot[0], context);
    if (!done && L->slot[1]) done = step_slot(a, L->slot[1], context);
    if (done) run(a, false);
}
static void game_frame(uint32_t n)                                               // 0x6196D4 -> 0x60F400
{
    const uint32_t tr = rd(n + L->transition);
    for (uint32_t s = 0; s <= 2; s += 2) {
        if (rd(tr + 0x18) != s) continue;
        const uint32_t a = rd(tr + (s ? 0x24 : 0x20));
        if (rd(tr + 0x1C) == 0) { put(tr + 0x1C, 1); if (a) run(a, true); }
        if (rd(tr + 0x1C) == 1 && (!a || !running(a))) { put(tr + 0x18, s + 1); put(tr + 0x1C, s ? 2 : 0); }
        break;
    }
    put(tr + 0x38, rd(tr + 0x18));
    if (rd(tr + 0x38) != 3)
        for (int w = 0x20; w <= 0x24; w += 4)
            if (rd(tr + (uint32_t)w)) actor_frame(rd(tr + (uint32_t)w), n);
    actor_frame(AOTHER, n);                                                      // something else that moves on the page
}
static void new_transition(uint32_t tr, uint32_t out, uint32_t in)               // 0x60E828 and the look for the two
{
    for (uint32_t i = 0; i < 0x3C; i += 4) put(tr + i, 0);
    put(tr, L->vt_transition); put(tr + 0x14, PAGE); put(tr + 0x18, 3); put(tr + 0x1C, 2); put(tr + 0x20, out);
    put(tr + 0x24, in); put(tr + 0x38, 3);
}
static void page_goes(uint32_t n, bool in)                                       // 0x60F80C / 0x60FB98
{
    const uint32_t tr = rd(n + L->transition), a = rd(tr + (in ? 0x24 : 0x20));
    if (rd(tr + 0x18) == (in ? 2u : 0u)) return;
    if (a) { run(a, false); restart(a); }
    put(tr + 0x18, in ? 2 : 0); put(tr + 0x1C, 0);
}

static int s_held = 1;
struct Seen { int out, gap, in, fast_out, fast_gap, fast_in; unsigned hold; };   // frames; beats that came faster
static Seen change(uint32_t n, uint32_t tr, uint32_t out, uint32_t in, int gap, void (*meanwhile)(int) = nullptr)
{
    Seen r = {};
    auto beat = [&](int& fast, bool anew = true) { if (anew) s_beat = 0; gt5_loadwait_pass(s_held); fast += s_beat != 0; };
    s_anim[AOTHER].saw_max = s_anim[AOUT].saw_max = s_anim[ACHILD].saw_max = 0;
    new_transition(tr, out, in);
    put(n + L->transition, tr);
    page_goes(n, false);
    while (rd(tr + 0x18) == 0 && r.out < 1000) { game_frame(n); r.out++; beat(r.fast_out); }
    if (rd(tr + 0x18) == 1) put(tr + 0x1C, 1);                                   // syncOut: onPageOutEnd
    for (; r.gap < gap; r.gap++) { if (meanwhile) meanwhile(r.gap); game_frame(n); beat(r.fast_gap); if (s_beat) r.hold = s_hold; }
    page_goes(n, true);
    while (rd(tr + 0x18) == 2 && r.in < 1000) { game_frame(n); r.in++; beat(r.fast_in, r.in > 1); }   // the first: the beat asked for is taken back
    for (int i = 0; i < 3; i++) { game_frame(n); beat(r.fast_in); }
    return r;
}
static bool about(int is, int want) { return is >= want && is <= want + 2; }

// What the hook says, line by line.
static FILE* s_said;
static int s_err = -1;
static void listen(bool on)
{
    fflush(stderr);
    if (on) { s_said = tmpfile(); if (!s_said) return; s_err = dup(2); dup2(fileno(s_said), 2); }
    else if (s_err >= 0) { dup2(s_err, 2); close(s_err); s_err = -1; }
}
static std::string said()
{
    std::string s;
    if (!s_said) return s;
    fflush(stderr);
    fseek(s_said, 0, SEEK_SET);
    for (int ch; (ch = fgetc(s_said)) != EOF;) s += (char)ch;
    fseek(s_said, 0, SEEK_END);
    return s;
}
static int count(const char* what)
{
    const std::string s = said();
    int n = 0;
    for (size_t p = 0; (p = s.find(what, p)) != std::string::npos; p++) n++;
    return n;
}

static void pages(const uint32_t* nat, bool long_one)
{
    static ppu_context c;
    static const uint32_t* s_nat;
    s_nat = nat;
    const int rel = gt5_find_release();
    L = rel == GT5_REL_EU100 || rel == GT5_REL_AS100 ? &kL100 : rel == GT5_REL_AS201 ? &kL201 : &kL211;
    s_unwrapped = fake_step;
    auto on = [&](const char* k, double v) { s_set[k] = v; g_gt5_settings_gen = g_gt5_settings_gen + 1; };
    auto defaults = [&] { s_set.clear(); g_gt5_settings_gen = g_gt5_settings_gen + 1; s_net = 0; s_beat = 0; s_view = 1LL << 40; s_held = 1; };
    auto named = [](uint32_t vt, const char* name) { return !strcmp((const char*)vm_base + rd(rd(vt - 4) + 4), name); };
    WANT("the classes are where the disassembly has them", named(L->vt_context, "17mRenderContextPS3") &&
         named(L->vt_time, "17mUpdateContextPS3") && named(L->vt_transition, "15mRootTransition") && named(L->vt_fade, "10mFadeActor") &&
         named(L->vt_sequence, "14mSequenceActor") && named(L->vt_scalar, "19mScalarInterpolator") && named(L->vt_unknown, "11mChaseActor"));

    defaults();
    const float dt = 1.0f / 60.0f;
    put(U, L->vt_time); putf(U + L->dt, dt);
    for (uint32_t n : {N1, N2}) { put(n, L->vt_context); put(n + 0x14, U); }
    new_transition(T1, NONE, NONE); put(N1 + L->transition, T1);                 // the constructor's own
    new_transition(T3, NONE, NONE); put(N2 + L->transition, T3);
    auto actor = [&](uint32_t a, uint32_t vt, float len, uint32_t child = 0) {
        put(a, vt); put(a + L->run_at, 0); s_anim[a] = Anim{}; s_anim[a].len = len; s_anim[a].child = child;
    };
    actor(AOUT, L->vt_fade, 0.5f); actor(ACHILD, L->vt_scalar, 0.4f); actor(AIN, L->vt_sequence, 0, ACHILD);
    actor(AOTHER, L->vt_fade, 1e9f); run(AOTHER, true);
    auto calm = [&] { return s_anim[AOTHER].saw_min == dt && s_anim[AOTHER].saw_max == dt && getf(U + L->dt) == dt; };
    const char* const kLine = "[load] page change: fade out ";

    // Something else where the transition should be (another layout): told once.
    listen(true);
    put(N1 + L->transition, PAGE);
    for (int i = 0; i < 2100; i++) actor_frame(AOTHER, N1);
    put(N1 + L->transition, T1);
    WANT("told once that there is no transition", count("no transition where it should be") == 1 && calm());

    // Animations of a class that the hook doesn't know: told once, by name.
    actor(AOUT, L->vt_unknown, 0.1f);
    Seen r = {};
    for (int i = 0; i < 8; i++) r = change(N1, i & 1 ? T2 : T1, AOUT, NONE, 2);
    WANT("an unknown animation keeps its pace", about(r.out, 6) && calm());
    WANT("told once that no fade ran faster, and what they are", count("no fade ran faster") == 1 && count("mChaseActor") == 1);
    actor(AOUT, L->vt_fade, 0.5f);

    // The page change itself: 30 + 24 frames in the game's own pace.
    int lines = count(kLine);
    r = change(N1, T1, AOUT, AIN, 6);
    printf("  page change of 30 + 6 + 24 frames: %d + %d + %d, faster beats %d / %d / %d\n", r.out, r.gap, r.in, r.fast_out, r.fast_gap, r.fast_in);
    WANT("the fade-out runs twice as fast", about(r.out, 15));
    WANT("the fade-in (a sequence with a child) runs twice as fast", about(r.in, 12));
    WANT("everything else keeps its pace, the time step is put back", calm());
    WANT("the faster beat only while no page is there", r.fast_out <= 1 && r.fast_gap >= 5 && !r.fast_in && r.hold == 60);
    WANT("the line in the log", count(kLine) == lines + 1);
    r = change(N1, T2, AOUT, AIN, 6);
    WANT("the next change (another transition) the same", about(r.out, 15) && about(r.in, 12) && r.fast_gap >= 5 && calm() && count(kLine) == lines + 2);

    // The update context's bytes where 1.00's hook once looked for the transition: one whose fade-out is something else.
    new_transition(TDECOY, AOTHER, AOTHER); put(U + L->transition, TDECOY);
    r = change(N1, T1, AOUT, AIN, 3);
    WANT("the transition is the render context's, not the update context's", about(r.out, 15) && calm());
    put(U + L->transition, 0);

    s_held = 0; r = change(N1, T1, AOUT, AIN, 4);
    WANT("a menu without a scene of its own", about(r.out, 15) && r.fast_gap >= 3 && calm());
    s_held = 1; lines = count(kLine);
    r = change(N1, T1, NONE, NONE, 5);
    WANT("a page without fades: the faster beat and the line", r.out == 1 && r.fast_gap >= 4 && !r.fast_in && count(kLine) == lines + 1);

    on("GT5_PAGE_SPEED", 1); r = change(N1, T1, AOUT, AIN, 5);
    WANT("GT5_PAGE_SPEED=1: nothing of it", about(r.out, 30) && about(r.in, 24) && !r.fast_out && !r.fast_gap && !r.fast_in && calm());
    // The fade-out before a race: 2 s of its own. Half a second as ever (15 frames), the rest four times as fast again.
    actor(AOUT, L->vt_fade, 2.0f);
    r = change(N1, T1, AOUT, AIN, 5);
    WANT("... nor of a long fade-out", about(r.out, 120) && calm());
    defaults(); r = change(N1, T1, AOUT, AIN, 5);
    printf("  a fade-out of 120 frames: %d\n", r.out);
    WANT("a long fade-out: the rest of it faster", about(r.out, 27) && about(r.in, 12) && calm() && s_anim[AOUT].saw_max < 8.1f / 60.0f);
    r = change(N1, T1, AOUT, AIN, 5);
    WANT("... each time anew", about(r.out, 27) && calm());
    s_view = 16; r = change(N1, T1, AOUT, AIN, 5);
    WANT("... with a race on the screen: its own pace, and the line says so", about(r.out, 120) && count("its own pace: a race on the screen") >= 1);
    defaults();
    lines = count("the longest sleep 0.30 s");
    r = change(N1, T1, AOUT, AIN, 5, [](int i) { if (i == 2) g_sys_usleep_len(300000); });
    WANT("a sleep between the pages is in the line", count("the longest sleep 0.30 s") == lines + 1);
    r = change(N1, T1, AOUT, AIN, 5);
    WANT("... only there", count("the longest sleep 0.30 s") == lines + 1);
    actor(AOUT, L->vt_fade, 0.5f);
    defaults(); on("GT5_PAGE_SPEED", 3); r = change(N1, T1, AOUT, AIN, 5);
    WANT("GT5_PAGE_SPEED=3", about(r.out, 10) && about(r.in, 8) && calm());
    defaults(); on("GT5_FAST_LOAD", 1); r = change(N1, T1, AOUT, AIN, 5);
    WANT("GT5_FAST_LOAD=1: the fades, not the beat", about(r.out, 15) && !r.fast_gap);

    defaults(); s_view = 16; r = change(N1, T1, AOUT, AIN, 5);
    WANT("a race on the screen is left alone", about(r.out, 30) && about(r.in, 24) && !r.fast_gap && calm());
    s_held = 0; r = change(N1, T1, AOUT, AIN, 5); WANT("... with its session running", about(r.out, 30) && !r.fast_gap);
    s_view = -1; r = change(N1, T1, AOUT, AIN, 5); WANT("no race camera known, not held: left alone", about(r.out, 30) && !r.fast_gap);
    s_held = 1; r = change(N1, T1, AOUT, AIN, 5); WANT("no race camera known, held: a menu", about(r.out, 15) && r.fast_gap >= 4);
    defaults(); s_net = 1; r = change(N1, T1, AOUT, AIN, 5);
    WANT("online: the game's own pace", about(r.out, 30) && about(r.in, 24) && !r.fast_gap && calm());

    // A race load that begins between the pages keeps its own pace, and the page's beat doesn't come back after it.
    defaults();
    static int s_after;
    auto look = [](int k, int answer) { memset(&c, 0, sizeof c); c.gpr[3] = OUT; s_answer = answer; call(s_nat[k], c); };
    static void (*s_look)(int, int);
    s_look = look;
    s_after = 0;
    r = change(N1, T1, AOUT, AIN, 12, [](int i) {
        if (i == 1) { memset(&c, 0, sizeof c); call(s_nat[COURSE], c); }
        if (i == 2) { s_look(CARS, 0); g_sys_usleep_len(100000); }
        if (i == 5) s_look(SESSION, 1);
        if (i == 6) s_look(READY, 1);
        if (i == 3 || i == 4 || i > 5) s_after += s_beat != 0;
    });
    WANT("a race load between the pages has its own pace", s_after == 0 && r.fast_gap <= 3 && !r.fast_in);
    // A scene behind a menu page (a frame between two looks): faster until its session begins.
    s_after = 0;
    r = change(N1, T1, AOUT, AIN, 12, [](int i) {
        if (i == 1) { memset(&c, 0, sizeof c); call(s_nat[COURSE], c); }
        if (i >= 2 && i < 6) s_look(CARS, 0);
        if (i == 6) s_look(SESSION, 1);
        if (i == 8) s_look(READY, 1);
        if (i > 7) s_after += s_beat != 0;
    });
    WANT("a menu's scene: faster until its session begins", r.fast_gap >= 5 && r.fast_gap <= 7 && s_after == 0);

    // That session is still there. Held by the menu, its clock stands: faster. Not held: its clock would run faster too.
    lines = count("(faster beat)");
    r = change(N1, T1, AOUT, AIN, 5);
    WANT("a session that the menu holds", about(r.out, 15) && r.fast_gap >= 4 && count("(faster beat)") == lines + 1);
    s_held = 0; r = change(N1, T1, AOUT, AIN, 5);
    WANT("a session that runs unseen: the fades, not the beat", about(r.out, 15) && about(r.in, 12) && !r.fast_gap && calm() && count("(a session runs)") == 1);
    memset(&c, 0, sizeof c); call(nat[EXIT], c);
    r = change(N1, T1, AOUT, AIN, 5); WANT("... until it is left", r.fast_gap >= 4);
    look(SESSION, 1); r = change(N1, T1, AOUT, AIN, 5); WANT("a session outside a load counts too", !r.fast_gap);
    memset(&c, 0, sizeof c); call(nat[EXIT], c);
    defaults();
    // The next page begins while checkIn sleeps, in a quarter of the time: its beat stays.
    s_after = 0;
    r = change(N1, T1, AOUT, AIN, 5, [](int i) {
        if (i != 3) return;
        s_in_checkin = [] { page_goes(N1, true); gt5_loadwait_pass(1); s_after = s_beat != 0 && s_hold >= 100; };
        memset(&c, 0, sizeof c); call(s_nat[CHECKIN], c);
        s_in_checkin = nullptr;
        s_look(READY, 1);
    });
    WANT("checkIn's own beat stays when the next page begins", s_after == 1);
    defaults();

    // Another context on the screen (a dialog's) doesn't take the place of the one that changes its page.
    r = change(N1, T1, AOUT, AIN, 6, [](int) { game_frame(N2); });
    WANT("a second context at rest", about(r.out, 15) && r.fast_gap >= 5 && calm());
    lines = count(kLine);
    r = change(N2, T3, AOUT, AIN, 6, [](int) { game_frame(N1); });
    WANT("the second context's own change", about(r.out, 15) && about(r.in, 12) && r.fast_gap >= 5 && calm() && count(kLine) == lines + 1);

    // The context is given back while no page is there (its memory is something else's now).
    r = change(N1, T1, AOUT, AIN, 8, [](int i) { if (i == 3) put(N1 + L->transition, AOTHER); if (i == 7) put(N1 + L->transition, T1); });
    WANT("the transition was let go", r.fast_gap >= 2 && r.fast_gap <= 4);

    // Nobody ends it: the faster beat ends by itself.
    if (long_one) {
        new_transition(T1, NONE, NONE); page_goes(N1, false);
        game_frame(N1); gt5_loadwait_pass(1); gt5_loadwait_pass(1);
        const auto t0 = std::chrono::steady_clock::now();
        double last = 0, t = 0;
        while (t < 5.6) {
            s_beat = 0; gt5_loadwait_pass(1);
            t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            if (s_beat) last = t;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        printf("  a page that never comes: faster for %.1f s\n", last);
        WANT("5 s at most", last > 4.8 && last < 5.1);
    }
    WANT("told only once", count("no fade ran faster") == 1);
    defaults();
    const std::string s = said();
    listen(false);
    printf("  log: %d lines; the first ones:\n", (int)std::count(s.begin(), s.end(), '\n'));
    size_t p = 0;
    for (int i = 0; i < 9 && p < s.size(); i++) { const size_t e = s.find('\n', p); printf("    %s\n", s.substr(p, e - p).c_str()); if (e == std::string::npos) break; p = e + 1; }
}

static void logic(const uint32_t* nat, const uint32_t* logo)
{
    static ppu_context c;
    auto look = [&](int k, int answer) {
        memset(&c, 0, sizeof c); c.gpr[3] = OUT; s_answer = answer; call(nat[k], c);
    };
    auto slept = [&](uint64_t us) { return g_sys_usleep_len(us); };
    auto on = [&](const char* k, double v) { s_set[k] = v; g_gt5_settings_gen = g_gt5_settings_gen + 1; };
    s_set.clear(); g_gt5_settings_gen = g_gt5_settings_gen + 1; s_net = 0; s_beat = 0;

    WANT("a plain sleep stays", slept(100000) == 100000 && slept(1000) == 1000);
    look(READY, 0);
    WANT("no load: only the look comes sooner", slept(100000) == 16000 && !s_beat);
    WANT("only once per look", slept(100000) == 100000);
    s_slept.clear();
    memset(&c, 0, sizeof c); call(nat[CHECKIN], c);
    WANT("checkIn's 300 ms in a quarter of the time", s_slept.size() == 2 && s_slept[0] == 75000 && s_slept[1] == 20000 && s_beat == 4170);
    s_beat = 0;
    look(CARS, 0);
    WANT("no beat before the script sleeps", !s_beat);
    look(CARS, 0); WANT("another length is meant", slept(30000) == 30000 && !s_beat && slept(100000) == 100000);
    look(CARS, 0);
    WANT("a look behind the loading screen", slept(100000) == 10000 && s_beat == 4170 && s_hold == 150);
    look(CARS, 1); WANT("yes: the next sleep is meant", slept(100000) == 100000);
    look(ENTRY, -1); WANT("nil: not a wait", slept(100000) == 100000);
    look(SESSION, 0); slept(100000);
    look(SESSION, 1); WANT("session: the display's beat", s_beat == 0);
    look(FIRST, 0); WANT("first pictures: faster again", slept(100000) == 10000 && s_beat == 4170);
    look(FIRST, 1); WANT("over: the display's beat", s_beat == 0);
    look(READY, 0); slept(100000); WANT("ready: faster", s_beat == 4170);
    look(READY, 1); WANT("ready: the display's beat", s_beat == 0);
    look(READY, 0); WANT("after the load only the look", slept(100000) == 16000 && !s_beat);

    // The pace goes by the beats the game takes, not by the runtime's clock, which is on time either way.
    for (int slow = 0; slow < 2; slow++) {
        memset(&c, 0, sizeof c); call(nat[CHECKIN], c);
        const auto t0 = std::chrono::steady_clock::now();
        double t = 0, due = 0, took = 0; unsigned top = 0;
        while (t < 0.9) {
            look(CARS, 0); slept(100000);
            const unsigned pace = 16683 / s_beat;
            top = pace > top ? pace : top;
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
            const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), beats = (now - t) * 1e6 / s_beat;
            t = now; s_clock += (unsigned)(beats + 0.5); due += slow ? beats * 0.6 : beats;
            for (; took + 1 <= due; took++) gt5_loadwait_pass(1);
        }
        printf("  a load on a PC that takes %s: up to %u times as fast\n", slow ? "6 of 10 beats" : "every beat", top);
        WANT("the pace follows the game's own beats", top == (slow ? 4u : 8u));
        look(READY, 1);
    }

    // A scene behind a page: looks with a frame between them, then one that sleeps at the end.
    memset(&c, 0, sizeof c); call(nat[COURSE], c);
    for (int i = 0; i < 5; i++) { look(CARS, 0); look(TRACK, 0); }
    WANT("looks without sleeps: no beat", !s_beat);
    look(READY, 0); WANT("nor at its end", slept(100000) == 16000 && !s_beat);
    look(READY, 1);

    s_net = 1; memset(&c, 0, sizeof c); s_slept.clear(); call(nat[CHECKIN], c); look(CARS, 0);
    WANT("online: the game's own pace", s_slept[0] == 300000 && slept(100000) == 100000 && !s_beat);
    look(READY, 1); s_net = 0;
    on("GT5_FAST_LOAD", 0); call(nat[CHECKIN], c); look(CARS, 0);
    WANT("GT5_FAST_LOAD=0: the game's own pace", slept(100000) == 100000 && !s_beat);
    look(READY, 1);
    on("GT5_FAST_LOAD", 2); call(nat[CHECKIN], c); look(CARS, 0);
    WANT("GT5_FAST_LOAD=2", slept(100000) == 10000 && s_beat == 8341);
    look(READY, 1); s_beat = 0; s_set.clear(); g_gt5_settings_gen = g_gt5_settings_gen + 1;
    memset(&c, 0, sizeof c); call(nat[EXIT], c); WANT("after exitCourse the display's beat", s_beat == 0);

    // A race that runs: never faster.
    s_beat = 4170; gt5_loadwait_pass(0); WANT("a running race takes the beat back", s_beat == 0);
    s_beat = 4170; gt5_loadwait_pass(1); WANT("a menu leaves it to run out", s_beat == 4170); s_beat = 0;

    // The logos: the list of 1.00, cut at different moments; how long until the end (and the brightness never jumps).
    static const uint16_t kList[] = { 1,0, 2,25, 3,200, 4,25, 1,1, 2,25, 3,200, 4,10, 1,2, 2,25, 3,200, 4,25, 0,0 };
    for (int mode = 0; mode < 6; mode++) {
        const float ready = mode == 0 ? 0.0f : mode == 1 ? 0.1f : mode == 2 ? 1.6f : mode == 3 ? 2.4f : mode == 4 ? 7.4f : 1.6f;
        if (mode == 5) on("GT5_LOGOS", 1);
        const uint32_t self = LOGO + 0x400u * (uint32_t)mode;
        for (size_t i = 0; i < sizeof kList / 2; i++) { vm_base[LIST + 2 * i] = 0; vm_base[LIST + 2 * i + 1] = (unsigned char)kList[i]; }
        put(self + 0x340, LIST); putf(self + 0x348, 0); putf(self + 0x34C, 0);
        float t = 0, was = 0, jump = 0; bool told = false;
        while (rd(rd(self + 0x340)) >> 16 && t < 20) {
            if (!told && t >= ready) { told = true; memset(&c, 0, sizeof c); c.gpr[3] = self; call(logo[1], c); }
            memset(&c, 0, sizeof c); c.gpr[3] = self; c.fpr[1] = 1.0 / 60.0;
            call(logo[0], c);
            const float a = getf(self + 0x348);
            if (fabsf(a - was) > jump) jump = fabsf(a - was);
            was = a; t += 1.0f / 60.0f;
        }
        printf("  logos: ready at %.1f s, over at %.2f s%s, largest step of brightness %.2f\n", (double)ready, (double)t,
               mode == 5 ? " (GT5_LOGOS=1)" : "", (double)jump);
        WANT("the logos end", mode == 5 ? t > 7.0f : t <= ready + 0.35f);
        WANT("no jump in brightness", jump < 0.2f);
    }
    WANT("the menu shows the row for them (GT5_LOGOS)", gt5_logos_found() == 1);
    s_set.clear(); g_gt5_settings_gen = g_gt5_settings_gen + 1;
}

// ---- [waits] ---------------------------------------------------------------------------------------------------
static uint32_t vtable_of(const char* cls)                    // by the class's type information
{
    const size_t n = strlen(cls) + 1;
    for (uint32_t a = 0x10000; a + n < 0x02000000; a++)
        if (vm_base[a] == (unsigned char)cls[0] && !memcmp(vm_base + a, cls, n))
            for (uint32_t t = 0x10000; t < 0x02000000; t += 4)
                if (rd(t) == a)
                    for (uint32_t v = 0x10000; v < 0x02000000; v += 4)
                        if (rd(v) == t - 4 && rd(v + 4) >= 0x10000 && rd(v + 4) < 0x02000000 && rd(rd(v + 4)) < 0x02000000) return v + 4;
    return 0;
}
static void waits(const uint32_t* nat)
{
    static ppu_context c;
    const uint32_t vt = vtable_of("6hFloat");
    WANT("the number's class", vt != 0);
    auto on = [&](const char* k, double v) { s_set[k] = v; g_gt5_settings_gen = g_gt5_settings_gen + 1; };
    // the page asks (or calls) `what`, then waits `s` seconds; ready = beats until the thing is there. The beats it took
    auto page = [&](int what, float s, int ready, int waiter = WAIT) {
        put(NUM, vt); putf(NUM + 0x14, s); put(ARGS, NUM);
        s_whom = 0x02105000 + 0x100u * (uint32_t)(what + 1); put(SELF, s_whom);
        s_beats = 0; s_ready_at = ready; s_right = true;
        for (uint32_t a = STACK; a < STACK + 0x200; a += 4) put(a, a);
        if (what >= 0) {
            memset(&c, 0, sizeof c); c.gpr[1] = STACK; c.gpr[3] = OUT; c.gpr[4] = SELF; put(OUT, 0);
            call(nat[what], c);
            put(SELF, 0);                                     // the script's stack goes on
        }
        memset(&c, 0, sizeof c);
        c.gpr[1] = STACK; c.gpr[2] = 0x1234; c.gpr[3] = OUT; c.gpr[4] = SELF; c.gpr[5] = 1; c.gpr[6] = ARGS;
        call(nat[waiter], c);
        bool kept = c.gpr[1] == STACK && c.gpr[2] == 0x1234;
        for (uint32_t a = STACK; a < STACK + 0x200; a += 4) kept = kept && rd(a) == a;
        WANT("asked of the right object, the script's stack as it was", s_right && kept);
        return s_beats;
    };
    s_set.clear(); g_gt5_settings_gen = g_gt5_settings_gen + 1; s_net = 0; s_beat = 0; s_waits = true;
    s_err = -1; listen(true);
    WANT("after checkIn: until the entry is done", page(CHECKIN, 1.0f, 0, SYNC) == 1 && page(CHECKIN, 1.0f, 20) == 20);
    WANT("... at most what the page says", page(CHECKIN, 1.0f, -1) == 60);
    WANT("after requestLoadingCourse a tenth of a second", page(COURSE, 1.0f, 0, SYNC) == 6 && page(COURSE, 0.1f, 0) == 6);
    WANT("a course that isn't there yet", page(TRACK, 0.5f, 7) == 7 && page(TRACK, 0.5f, -1) == 30);
    WANT("... and one that is: the wait is meant", page(TRACK, 0.5f, 0) == 30);
    WANT("a view: a tenth of a second more", page(VIEW, 1.0f, 10) == 16 && page(VIEW, 1.0f, 58) == 60 && page(VIEW, 1.0f, -1) == 60);
    WANT("the car's picture for the garage: as it is", page(VIEW, 0.3f, 2) == 18);
    const bool old = gt5_find_release() == GT5_REL_EU100 || gt5_find_release() == GT5_REL_AS100;     // its script is known
    WANT("the licence test's stage", page(STAGE, 3.0f, 100) == (old ? 6 : 180) && page(STAGE, 3.0f, 0) == 180);
    WANT("a page's other waits", page(-1, 0.5f, 0) == 30 && page(CARS, 0.5f, 100) == 30 && page(SESSION, 2.0f, 100) == 120 && page(EXIT, 1.0f, 0) == 60);
    const std::string t = said();
    WANT("a line says what was saved", count("fixed wait of 1.0 s after checkIn took 0.02 s") == 1);
    s_net = 1; WANT("online: in full", page(CHECKIN, 1.0f, 0) == 60 && page(TRACK, 0.5f, 7) == 30); s_net = 0;
    on("GT5_FAST_LOAD", 1); WANT("GT5_FAST_LOAD=1: in full", page(CHECKIN, 1.0f, 0) == 60 && page(COURSE, 1.0f, 0) == 60 && page(TRACK, 0.5f, 7) == 30);
    listen(false);
    s_set.clear(); g_gt5_settings_gen = g_gt5_settings_gen + 1; s_waits = false; s_beat = 0;
    printf("  a page's fixed waits: checkIn 1.0 s -> 0.02 s, requestLoadingCourse 1.0 s -> 0.1 s, the others until the thing is there\n");
}

int main(int argc, char** argv)
{
    if (argc != 2) return 2;                 // gt5_find.cpp looks once per run which release it is
    vm_base = (unsigned char*)calloc(1, 0x02200000);
    pace_check();
    const int a = 1;
    {
        std::vector<unsigned char> d;
        FILE* f = fopen(argv[a], "rb");
        if (!f) { printf("%s: can't open\n", argv[a]); return 2; }
        fseek(f, 0, SEEK_END);
        d.resize((size_t)ftell(f));
        fseek(f, 0, SEEK_SET);
        if (fread(d.data(), 1, d.size(), f) != d.size()) return 2;
        fclose(f);
        memset(vm_base, 0, 0x02200000);
        const uint32_t ph = be(&d[0x24]);
        for (int i = 0; i < d[0x39]; i++) {
            const unsigned char* p = &d[ph + 0x38 * i];
            const uint32_t off = be(p + 12), va = be(p + 20), fs = be(p + 36);
            if (be(p) == 1 && fs && va + fs <= 0x02000000) memcpy(vm_base + va, &d[off], fs);
        }
        const int rel = gt5_find_release();
        uint32_t nat[N], logo[2], step[24];
        int steps = 0;
        const auto t0 = std::chrono::steady_clock::now();
        const int ok = gt5_loadwait_test_find(nat, logo, step, &steps);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        printf("%s: %s, %s in %.0f ms\n", argv[a], gt5_find_release_name(), ok ? "all found" : "NOT ALL FOUND", ms);
        if (!ok) s_bad++;
        for (int k = 0; k < N; k++) {
            const uint32_t code = nat[k] ? rd(nat[k]) : 0, want = kTruth[rel][k];
            printf("  %-22s %08X code %08X%s\n", kWhat[k], nat[k], code, !want ? "" : want == code ? " as read" : "  WRONG");
            if (want && want != code) s_bad++;
        }
        for (int k = 0; k < 2; k++) {
            const uint32_t code = logo[k] ? rd(logo[k]) : 0;
            printf("  logos %-16s %08X code %08X%s\n", k ? "wait" : "step", logo[k], code, kLogo[rel][k] == code ? " as read" : "  WRONG");
            if (kLogo[rel][k] != code) s_bad++;
        }
        printf("  page animations: %d:", steps);
        for (int i = 0; i < steps; i++) printf(" %08X", rd(step[i]));
        printf("\n  as a kKnown line: {");
        for (int k = 0; k < N; k++) printf("%s{0x%X, 0x%X}", k ? ", " : "", nat[k], nat[k] ? rd(nat[k]) : 0);
        printf("}, {{0x%X, 0x%X}, {0x%X, 0x%X}}, {", logo[0], rd(logo[0]), logo[1], rd(logo[1]));
        for (int i = 0; i < steps; i++) printf("%s{0x%X, 0x%X}", i ? ", " : "", step[i], rd(step[i]));
        printf("}\n");
        if (!ok) return 1;
        {   uint32_t n2[N], l2[2], p2[24];
            int c2 = 0;
            const auto t1 = std::chrono::steady_clock::now();
            const int have = gt5_loadwait_test_known(n2, l2, p2, &c2);
            printf("  the kKnown line: %s, %.3f ms\n", have ? "taken" : "NOT TAKEN",
                   std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count());
            WANT("the kKnown line is what the search finds", have && c2 == steps && !memcmp(n2, nat, sizeof nat) &&
                 !memcmp(l2, logo, sizeof logo) && !memcmp(p2, step, sizeof(uint32_t) * (size_t)steps));
        }
        function_table_count = 0;
        auto fake = [&](uint32_t opd, Fn fn) { function_table[function_table_count++] = {rd(opd), fn, ""}; };
        for (int k = 0; k < N; k++) fake(nat[k], k < CHECKIN || k == STAGE ? fake_ready : k == CHECKIN ? fake_checkin : k == EXIT ? fake_exit : k == VIEW ? fake_view :
                                             k >= WAIT ? fake_wait : fake_none);
        fake(logo[0], fake_logo_step); fake(logo[1], fake_logo_wait);
        for (int i = 0; i < steps; i++) fake(step[i], fake_step);
        s_reg.clear();
        s_on();
        logic(nat, logo);
        waits(nat);
        pages(nat, rel == GT5_REL_EU100);
    }
    printf("%s\n", s_bad ? "FAILED" : "ok");
    return s_bad ? 1 : 0;
}
