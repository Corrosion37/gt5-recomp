// The [tl] lines (src/gt5_timeline.cpp) and the marks they come from, on their own: two threads do what the SPU job
// manager's converted code does around a job (the runtime's own spu_drain.c, its short way for a plain return in use as in
// the game), one thread waits and draws as the game's and the drawing's do, and the lines have to say so. The marks
// have to be gone afterwards. Linux: check_build.sh. Windows (spu_drain.c compiled as C first):
//   clang-cl /std:c++20 /O2 -mavx2 -I <runtime>/include -I <runtime>/runtime/spu -I <runtime>/runtime/platform
//            test_timeline.cpp ../src/gt5_timeline.cpp spu_drain.obj
#include <atomic>
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>

#include "spu_context.h"
#include "ps3emu/ps3_ftrace.h"
extern "C" {
extern int g_spu_wwsprof_on;
void spu_wwsprof_run_begin(spu_context* ctx, uint32_t wid);
void spu_wwsprof_run_end(spu_context* ctx);
// what spu_drain.c asks of the rest of the runtime: switches, and functions a plain return never needs
int g_spu_dfast = 1, g_spu_dfast_ab = 1, g_spu_dfast_diag = 0;
int g_spu_jcap_on = 0;
volatile int g_yz_lockstep_on = 0;
unsigned g_spu_stack_reset_count = 0;
SPU_THREAD_LOCAL uint32_t g_spu_lk_pc;
SPU_THREAD_LOCAL int g_spu_lk_why;
typedef void (*spu_drain_fn)(spu_context*);
SPU_SV void (*g_spu_direct_dispatch)(spu_context*) = NULL;
static void unexpected(const char* name) { fprintf(stderr, "test: %s was not expected\n", name); abort(); }
void spu_check_stack_reset(spu_context*, spu_drain_fn) { unexpected("spu_check_stack_reset"); }
void spu_dfast_note_drain(spu_context*) { unexpected("spu_dfast_note_drain"); }
void spu_direct_hop(spu_context*) { unexpected("spu_direct_hop"); }
spu_drain_fn spu_dispatch_plain_fn(spu_context*, spu_drain_fn) { unexpected("spu_dispatch_plain_fn"); return NULL; }
void spu_halt(spu_context*) { unexpected("spu_halt"); }
void spu_indirect_branch(spu_context*) { unexpected("spu_indirect_branch"); }
int spu_jcap_active(const spu_context*) { return 0; }
void spu_jcap_drain_leave(spu_context*, uint32_t) {}
void spu_jcap_op_irq(spu_context*, uint32_t) {}
void spu_jmp_no_unwind(void*) { unexpected("spu_jmp_no_unwind"); }
spu_drain_fn spu_lifted_lookup(const spu_context*, uint32_t) { unexpected("spu_lifted_lookup"); return NULL; }
spu_drain_fn spu_lookup(uint32_t, int) { unexpected("spu_lookup"); return NULL; }
void spu_restart_dispatch(spu_context*) { unexpected("spu_restart_dispatch"); }
void spu_wws_irq_enter_direct(spu_context*) { unexpected("spu_wws_irq_enter_direct"); }
void yz_lockstep_tick(spu_context*) { unexpected("yz_lockstep_tick"); }
}
#include "../src/gt5_timeline.h"
extern "C" { volatile uint64_t g_gcm_pass_since; volatile unsigned long g_gcm_drain_tid; }   // cellGcmSys.c

static std::atomic<bool> s_stop{false}, s_bad{false};
static std::atomic<unsigned> s_jobs{0};

static void pause_us(int us)   // awake: a sleep of 1 ms can take 15 on Windows
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::microseconds(us);
    while (std::chrono::steady_clock::now() < end) std::this_thread::yield();
}

static void callee(spu_context* c, uint32_t back) { c->pc = back; }
static void job(spu_context* c, int us) { s_jobs++; pause_us(us); c->pc = 0x3280; }

static void put32(uint8_t* p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

static void worker(int which)   // as the lifted manager: gt5_j75BFE68A_spu_func_000031B0
{
    spu_context* c = (spu_context*)calloc(1, sizeof(spu_context));
    c->ls = (uint8_t*)calloc(1, 0x40000);
    c->policy_mode = 1;
    memcpy(c->ls + 0x15E8, "WWSJ", 4);
    put32(c->ls + 0x327C, 0x35240280u);
    put32(c->ls + 0x13F0, which ? 0x01A14500u : 0x01A13E80u);
    c->resident_code[0].image_id = 100 + which;
    c->resident_code[0].lsa = 0x4000;
    c->resident_code[0].size = 0x8000;
    c->resident_code[0].source_ea = which ? 0x018C3A80u : 0x018CAD00u;
    for (unsigned n = 0; !s_stop; n += 2) {
        if (g_spu_wwsprof_on > 0) spu_wwsprof_run_begin(c, 4);
        for (unsigned i = 0; i < 2; i++) {
            put32(c->ls + 0x1410, n + i + 1);
            c->gpr[5]._u32[0] = 0x4030;
            c->host_depth++; callee(c, 0x3270); spu_drain_call(c, 0x3270); c->host_depth--;
            c->pc = c->gpr[5]._u32[0];
            c->host_depth++; job(c, which ? 3000 : 1000); spu_drain_call(c, 0x3280); c->host_depth--;
            if (c->host_depth) s_bad = true;
        }
        if (g_spu_wwsprof_on > 0) spu_wwsprof_run_end(c);
        pause_us(2000);
    }
}

static void game(void)   // thread 3 of the game: 8 ms of short naps, 4 ms of its own; a drawing pass that ends at a label
{
    while (!s_stop) {
        for (int i = 0; i < 4; i++) {
            const uint64_t t0 = PS3_FT_ON() ? ps3_ft_now() : 0;
            pause_us(2000);
            if (t0) ps3_ft_usleep(3, 0x00B95280u, t0, ps3_ft_now());
        }
        const uint64_t t0 = PS3_FT_ON() ? ps3_ft_now() : 0;
        pause_us(4000);
        if (t0) ps3_ft_span(PS3_FT_DRAIN, 0, 2, 0x40001000u, t0, ps3_ft_now());
        if (t0) ps3_ft_span(PS3_FT_REPORT, 0, 0x1a0, 1, ps3_ft_now(), ps3_ft_now());
    }
}

// The drawing in a second recording: passes of 60 ms, so one runs at each edge, with 15 ms of waiting for the card inside
static void slow_drawing(void)
{
#ifdef _WIN32
    g_gcm_drain_tid = GetCurrentThreadId();
#else
    g_gcm_drain_tid = (unsigned long)syscall(SYS_gettid);
#endif
    while (!s_stop) {
        const uint64_t t0 = ps3_ft_now();
        g_gcm_pass_since = t0;
        pause_us(25000);
        const uint64_t c = ps3_ft_card_t0();
        pause_us(15000);
        ps3_ft_card(PS3_FT_CARD_DONE, c);
        pause_us(20000);
        g_gcm_pass_since = 0;
        if (PS3_FT_ON()) ps3_ft_span(PS3_FT_DRAIN, 0, 2, 0x40001000u, t0, ps3_ft_now());
        pause_us(3000);
    }
}

static long covered(const std::string& s, const char* line)   // hundredths of a ms in the entries of the lines that begin so
{
    long n = 0;
    for (size_t at = 0; (at = s.find(line, at)) != std::string::npos; at++)
        for (size_t i = at; i < s.size() && s[i] != '\n'; i++)
            if (s[i] == '.') n += strtol(&s[i + 1], NULL, 10);
    return n;
}

static std::string record(void)
{
    FILE* f = tmpfile();
    if (!f || !gt5_timeline(3, 41.8, f)) { printf("FAIL: nothing recorded\n"); exit(1); }
    std::string s((size_t)ftell(f), '\0');
    rewind(f);
    s.resize(fread(&s[0], 1, s.size(), f));
    fclose(f);
    return s;
}

static int count(const std::string& s, const char* line, char what)   // entries of a kind in the lines that begin so
{
    int n = 0;
    for (size_t at = 0; (at = s.find(line, at)) != std::string::npos; at++)
        for (size_t i = at + strlen(line); i < s.size() && s[i] != '\n'; i++) n += s[i] == what;
    return n;
}

int main(int argc, char**)
{
    std::thread a(worker, 0), b(worker, 1), g(game);
    pause_us(50000);
    const std::string one = record();
    const int off = g_spu_wwsprof_on;
    const uint32_t n0 = g_ps3_ft.n;
    pause_us(50000);
    const uint32_t n1 = g_ps3_ft.n;
    const std::string two = record();   // a second time: the buffer is used again
    s_stop = true;
    a.join(); b.join(); g.join();
    if (argc > 1) fputs(two.c_str(), stdout);
    int bad = 0;
    auto need = [&](bool ok, const char* what) { if (!ok) { printf("FAIL: %s\n", what); bad++; } };
    for (const std::string& s : {one, two}) {
        need(s.find("[tl] 8") == 0 || s.find("[tl] 9") == 0 || s.find("[tl] 1") == 0, "the first line, with the time");
        need(s.find("=018CAD00") != std::string::npos && s.find("=018C3A80") != std::string::npos && s.find("=01A14500") != std::string::npos && s.find("=01A13E80") != std::string::npos, "both programs and both lists");
        const int j = count(s, "[tl] job0:", ':') + count(s, "[tl] job1:", ':');
        need(j >= 12, "the jobs of both workers");
        need(s.find("[tl] run0:") != std::string::npos && s.find("[tl] run1:") != std::string::npos && s.find("=2") != std::string::npos, "the manager's runs, two jobs each");
        need(count(s, "[tl] walk:", 'p') >= 3, "the drawing's passes, ended at a jump to itself");
        need(count(s, "[tl] report:", ':') >= 3, "the reports");
        need(count(s, "[tl] ppu:", 'u') >= 3 && s.find("u00B95280") != std::string::npos, "the game's thread asleep, and where");
        // a job's time: 1 ms or more, 3 ms or more
        long lo = 1 << 30;
        for (const char* row : {"[tl] job0:", "[tl] job1:"})
            for (size_t at = 0; (at = s.find(row, at)) != std::string::npos; at++)
                for (size_t i = at; i < s.size() && s[i] != '\n'; i++)
                    if (s[i] == '.') { const long t = strtol(&s[i + 1], NULL, 10); if (t < lo) lo = t; }
        need(s.find("=00000000") == std::string::npos, "a job that ran when the recording began is not a job without a program");
        need(lo >= 95 && lo < 1000, "a job's time is the time it ran");
    }
    need(off <= 0, "the marks are off again");
    need(n0 == n1, "nothing is recorded in between");
    need(!s_bad, "the calls go on as before");
    s_stop = false;
    std::thread d(slow_drawing);
    pause_us(20000);
    const std::string three = record();
    s_stop = true;
    d.join();
    if (argc > 1) fputs(three.c_str(), stdout);
    const long all = (long)(atof(three.c_str() + 5) * 100.0), walk = covered(three, "[tl] walk:");
    need(walk >= all - 700 && walk <= all + 5, "passes that run at the recording's edges are in it");
    need(count(three, "[tl] walk:", 'o') == 1 || walk < all - 100, "the pass that still ran is marked");
    need(count(three, "[tl] card:", 'g') >= 1 && covered(three, "[tl] card:") >= 1400, "what the drawing waited for inside a pass");
    need(g_spu_fast.call_depth != 0, "the short way for a plain return is back");
    if (!bad) printf("timeline: ok (%u jobs)\n", s_jobs.load());
    return bad != 0;
}
