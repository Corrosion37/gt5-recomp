// test_loadwait.cpp - gt5_loadwait.cpp without the game: what it finds in a real executable given as argument, and
// what its wraps do around stand-in functions (looks and sleeps, the beat, the logos' list, a page change's fades).
// Build: clang++ -std=c++17 -I../src -I<ps3recomp>/runtime/ppu test_loadwait.cpp ../src/gt5_loadwait.cpp
// ../src/gt5_find.cpp; run once per executable: test_loadwait <EBOOT.elf>. Exit 0 = all found and all steps right.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <chrono>
#include <map>
#include <string>
#include <vector>

#include "gt5_find.h"
#include "ppu_context.h"

typedef void (*Fn)(ppu_context*);
struct Entry { uint64_t addr; Fn func; const char* name; };

extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
static void (*s_on)(void);
static std::map<std::string, double> s_set;
volatile unsigned g_gt5_settings_gen = 1;
static int s_net;
static unsigned s_beat, s_hold, s_calls;
uint64_t (*g_sys_usleep_len)(uint64_t);
volatile unsigned long long g_fs_read_bytes, g_fs_read_us;
volatile unsigned g_fs_io_count, g_fs_open_count;
Entry function_table[64];
uint64_t function_table_count;
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
static std::map<uint32_t, Fn> s_reg;
void ppu_register_function(uint64_t a, Fn f) { s_reg[(uint32_t)a] = f; }
double gt5_setting_float(const char* k, double d) { return s_set.count(k) ? s_set[k] : d; }
void cellGcm_fast_beat(unsigned us, unsigned hold) { s_beat = us; s_hold = hold; s_calls++; }
int cellGcm_fast_beat_on(void) { return s_beat != 0; }
unsigned cellGcm_refresh_us(void) { return 16683; }
unsigned cellGcm_vblank_total(void) { return 0; }
int rsx_frame_rate_net_talks(void) { return s_net; }
int gt5_loadwait_test_find(uint32_t*, uint32_t*, uint32_t*, int*);
int gt5_loadwait_test_known(uint32_t*, uint32_t*, uint32_t*, int*);
void gt5_loadwait_pass(int held);
}

static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint32_t rd(uint32_t ea) { return be(vm_base + ea); }
static void put(uint32_t ea, uint32_t v) { for (int i = 0; i < 4; i++) vm_base[ea + i] = (unsigned char)(v >> (24 - 8 * i)); }
static float getf(uint32_t ea) { uint32_t v = rd(ea); float f; memcpy(&f, &v, 4); return f; }
static void putf(uint32_t ea, float f) { uint32_t v; memcpy(&v, &f, 4); put(ea, v); }

static int s_bad;
#define WANT(what, ok) do { if (!(ok)) { printf("  WRONG %s (line %d)\n", what, __LINE__); s_bad++; } } while (0)

// The addresses read by hand in each release (0 = not read there); order of kName in gt5_loadwait.cpp.
enum { ENTRY, CARS, TRACK, ONTRACK, SESSION, FIRST, READY, CHECKIN, COURSE, EXIT, N };
static const char* const kWhat[N] = { "hasEntryDone", "hasLoadingCarDone", "canEnterCourse", "inCourse", "inSession",
    "isFinishedFirstLoad", "isRenderReady", "checkIn", "requestLoadingCourse", "exitCourse" };
static const uint32_t kTruth[6][N] = {
    {},
    { 0x69C30, 0x83798, 0x835C0, 0x834D4, 0x821E8, 0x833E8, 0x849A4, 0x69D18, 0x83E18, 0x83C08 },              // EU 1.00
    { 0x69C34, 0x8379C, 0x835C4, 0x834D8, 0x821EC, 0x833EC, 0x849A8, 0, 0x83E1C, 0x83C0C },                    // Asia 1.00
    { 0x6A2D4, 0x84670, 0x8423C, 0, 0x82CCC, 0x83F90, 0x85820, 0x6A3A0, 0x84C04, 0 },                          // 2.11
    { 0, 0, 0, 0, 0, 0, 0x85818, 0, 0, 0 },                                                                    // 2.17
    { 0x72A3C, 0x90978, 0x90644, 0x907A0, 0x8EE28, 0x90324, 0x91E40, 0, 0x91060, 0x90DE8 },                    // Asia 2.01
};
static const uint32_t kLogo[6][2] = { {0, 0}, {0x8E7928, 0x8E76C8}, {0x8E7928, 0x8E76C8}, {0x87474C, 0x874534},
    {0x876890, 0x876678}, {0xA56E4C, 0xA56BEC} };

// ---- stand-ins for the game's functions ------------------------------------------------------------------------
static const uint32_t OBJ = 0x02100000, OUT = 0x02101000, LOGO = 0x02102000, LIST = 0x02103000, CTX = 0x02104000,
                      NAT = 0x02105000, TRANS = 0x02106000, ACT_OUT = 0x02107000, ACT_IN = 0x02107100, OTHER = 0x02107200;
static int s_answer;              // 1 yes, 0 no, -1 nil
static uint32_t s_dt_at;
static float s_saw_dt;
static int s_step_ret;
static std::vector<uint64_t> s_slept;
static void nap(uint64_t us) { s_slept.push_back(g_sys_usleep_len ? g_sys_usleep_len(us) : us); }
static void fake_poll(ppu_context* c) { vm_base[OBJ + 0x14] = s_answer > 0; put((uint32_t)c->gpr[3], s_answer < 0 ? 0 : OBJ); }
static void fake_checkin(ppu_context*) { nap(300000); nap(20000); }
static void fake_exit(ppu_context*) { WANT("exitCourse runs with the faster beat", s_beat && s_hold >= 500); }
static void fake_none(ppu_context*) {}
static void fake_logo_wait(ppu_context*) {}
static void fake_step(ppu_context* c) { s_saw_dt = getf(s_dt_at); c->gpr[3] = (uint64_t)s_step_ret; }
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

static void logic(const uint32_t* nat, const uint32_t* logo, const uint32_t* step, int steps)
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
    s_set.clear(); g_gt5_settings_gen = g_gt5_settings_gen + 1;

    // A page change.
    const int rel = gt5_find_release();
    const uint32_t toff = rel == GT5_REL_EU100 || rel == GT5_REL_AS100 ? 0x1DC : rel == GT5_REL_AS201 ? 0x1D0 : 0x1CC;
    s_dt_at = NAT + (rel == GT5_REL_EU100 || rel == GT5_REL_AS100 ? 0x2A0 : 0x2B8);
    put(CTX + 0x14, NAT); put(NAT + toff, TRANS); put(TRANS + 0x20, ACT_OUT); put(TRANS + 0x24, ACT_IN);
    putf(s_dt_at, 0.0166f);
    auto stepped = [&](uint32_t actor, int ret) {
        memset(&c, 0, sizeof c); c.gpr[3] = actor; c.gpr[4] = CTX; s_step_ret = ret; call(step[steps - 1], c);
        WANT("the time step is put back", getf(s_dt_at) == 0.0166f);
        WANT("the answer is the game's", c.gpr[3] == (uint64_t)ret);
        return s_saw_dt;
    };
    WANT("something else on the page: its own pace", stepped(OTHER, 0) == 0.0166f);
    WANT("the fade-out runs twice as fast", stepped(ACT_OUT, 0) == 0.0332f);
    gt5_loadwait_pass(1); WANT("no beat while it fades", !s_beat);
    stepped(ACT_OUT, 1);
    gt5_loadwait_pass(1); WANT("the page is gone: faster beat", s_beat == 4170 && s_hold == 60);
    s_beat = 0; gt5_loadwait_pass(1); WANT("still waiting: again", s_beat == 4170);
    WANT("the fade-in runs twice as fast", stepped(ACT_IN, 0) == 0.0332f);
    s_beat = 0; gt5_loadwait_pass(1); WANT("the next page is here: no more", !s_beat);
    // A page that comes without a fade-in: the transition's state ends it (0 going, 1 gone, 2 coming, 3 over).
    put(TRANS + 0x20, OTHER); put(TRANS + 0x24, 0); put(TRANS + 0x18, 0); stepped(OTHER, 0); stepped(OTHER, 1);
    gt5_loadwait_pass(1); WANT("no fade-in: faster while the page is gone", s_beat == 4170);
    s_beat = 0; put(TRANS + 0x18, 1); gt5_loadwait_pass(1); WANT("no fade-in: still", s_beat == 4170);
    s_beat = 0; put(TRANS + 0x18, 3); gt5_loadwait_pass(1); WANT("no fade-in: the page is here", !s_beat);
    put(TRANS + 0x18, 0); gt5_loadwait_pass(1); WANT("no fade-in: not again", !s_beat);
    put(TRANS + 0x20, ACT_IN); stepped(ACT_IN, 0); stepped(ACT_IN, 1);
    gt5_loadwait_pass(1); WANT("another change: faster", s_beat == 4170);
    s_beat = 0; put(NAT + toff, OTHER);
    gt5_loadwait_pass(1); WANT("the transition was let go", !s_beat);
    put(NAT + toff, TRANS); put(TRANS + 0x20, ACT_OUT); put(TRANS + 0x24, ACT_IN);
    stepped(ACT_OUT, 1); gt5_loadwait_pass(0); WANT("not with a race running", !s_beat);
    gt5_loadwait_pass(1); WANT("and not after it", !s_beat);
    on("GT5_PAGE_SPEED", 1); WANT("GT5_PAGE_SPEED=1", stepped(ACT_OUT, 0) == 0.0166f);
    put(NAT + toff, 0); WANT("no transition", stepped(ACT_OUT, 0) == 0.0166f);
    s_set.clear(); g_gt5_settings_gen = g_gt5_settings_gen + 1;
}

int main(int argc, char** argv)
{
    if (argc != 2) return 2;                 // gt5_find.cpp looks once per run which release it is
    vm_base = (unsigned char*)calloc(1, 0x02200000);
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
        for (int k = 0; k < N; k++) fake(nat[k], k < CHECKIN ? fake_poll : k == CHECKIN ? fake_checkin : k == EXIT ? fake_exit : fake_none);
        fake(logo[0], fake_logo_step); fake(logo[1], fake_logo_wait);
        for (int i = 0; i < steps; i++) fake(step[i], fake_step);
        s_reg.clear();
        s_on();
        logic(nat, logo, step, steps);
    }
    printf("%s\n", s_bad ? "FAILED" : "ok");
    return s_bad ? 1 : 0;
}
