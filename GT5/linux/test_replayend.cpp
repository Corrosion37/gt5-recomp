// test_replayend.cpp -- gt5_replayend.cpp: a replay whose recording can't be read stands at its last good step, with the
// cars' state as it was then, isn't read any further (the next read could "succeed" with nonsense) and is noted, with the
// step and the length, in every release; the next play is read again, and any other answer of the game's step stays.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#ifdef _WIN32
#include <io.h>
#define dup _dup
#define dup2 _dup2
#define fileno _fileno
#else
#include <unistd.h>
#endif

#include "ppu_context.h"
#include "gt5_find.h"

extern "C" uint8_t* vm_base;
uint8_t* vm_base;
extern "C" int gt5_pre_replay_step(ppu_context* ctx);
extern "C" void gt5_hook_replay_step(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t r6);
extern "C" uint32_t cellGcm_flip_present_count(void) { return 0; }
static int s_rel;
extern "C" int gt5_find_release(void) { return s_rel; }

static void put32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + a, &v, 4); }
static const uint32_t kObj = 0x100000, kRec = 0x20000, kState = 0x30000;
struct F { int rel; uint32_t rec, plays, step, state, state_n; };

static void fill(const F& f, uint8_t v) { memset(vm_base + kObj + f.state, v, f.state_n); }
static bool holds(const F& f, uint8_t v)
{
    const uint8_t* p = vm_base + kObj + f.state;
    for (uint32_t i = 0; i < f.state_n; i++) if (p[i] != v) return false;
    return true;
}

// One step of the game: `answer` is what its own function gives; it writes the cars' state (0xEE when the read fails or
// means nothing), and in the later releases it moves the step past the end itself.
static int s_asked;                    // how often the game's own step ran
static uint64_t step(const F& f, uint32_t answer, uint64_t before, bool moves)
{
    static ppu_context c;
    memset(&c, 0, sizeof c);
    c.gpr[3] = kObj; c.gpr[4] = before;
    if (gt5_pre_replay_step(&c)) return c.gpr[3];
    s_asked++;
    fill(f, answer == 0x41000 ? 0x11 : 0xEE);
    if (moves && !answer) put32(kObj + f.step, 1542 + 100);
    c.gpr[3] = answer;
    gt5_hook_replay_step(&c, kObj, before, 0, 0);
    return c.gpr[3];
}

int main(int argc, char** argv)
{
    static const F k[] = {{GT5_REL_EU100, 0x71C3C, 0x71CEA, 0x71CEC, 0x1D0, 0x713FC}, {GT5_REL_AS100, 0x71C3C, 0x71CEA, 0x71CEC, 0x1D0, 0x713FC},
                          {GT5_REL_AS201, 0x462FC, 0x463AA, 0x463AC, 0x1E0, 0x45288}, {GT5_REL_211, 0x468FC, 0x469AA, 0x469AC, 0x1E0, 0x45888},
                          {GT5_REL_217, 0x468FC, 0x469AA, 0x469AC, 0x1E0, 0x45888}};
    const F& f = k[argc > 1 ? atoi(argv[1]) % 5 : 0];
    s_rel = f.rel;
    vm_base = (uint8_t*)calloc(1, 4u << 20);
    put32(kObj + f.rec, kRec); put32(kRec + 0x248, 1542); put32(kObj + f.step, 154); vm_base[kObj + f.plays] = 1;

    fflush(stderr);
    const int old = dup(fileno(stderr));
    FILE* const out = fopen("test_replayend.log", "w");
    dup2(fileno(out), fileno(stderr));
    const bool none = step(f, 0, 0, false) == 0;                       // no state at all to go on with: left alone
    const bool good = step(f, 0x41000, kState, true) == 0x41000 && holds(f, 0x11);     // a step that was read: its own answer
    const bool lost = step(f, 0, kState, true) == 0x41000 && holds(f, 0x11);           // not read: as after the last good one
    const int asked = s_asked;
    const bool more = step(f, 0x666, kState, true) == 0x41000 && step(f, 0, kState, true) == 0x41000 && s_asked == asked && holds(f, 0x11);
    put32(kObj + f.step, 0);
    fill(f, 0x22);
    const bool next = step(f, 0, kState, true) == kState && s_asked == asked + 1 && holds(f, 0x22);       // the next play is read again;
    put32(kObj + f.step, 0);                                                                              // broken from its first step on
    const bool twice = step(f, 0x41000, kState, true) == 0x41000 && s_asked == asked + 2;
    vm_base[kObj + f.plays] = 0;
    const bool live = step(f, 0, kState, false) == 0 && s_asked == asked + 3 && holds(f, 0xEE);           // no replay: left alone
    fflush(stderr);
    dup2(old, fileno(stderr));
    fclose(out);

    std::string log;
    if (FILE* t = fopen("test_replayend.log", "r")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, t)) > 0) log.append(b, n); fclose(t); }
    remove("test_replayend.log");
    const size_t at = log.find("[replay] the recording can't be read at step 154 of 1542 (");
    const bool said = at != std::string::npos && log.find("[replay]", at + 1) == std::string::npos;
    const bool ok = good && none && lost && more && next && twice && live && said;
    printf("release %d: %s (read %d, nothing before %d, not read %d, no further %d, next play %d, the one after %d, no replay %d, said once %d)\n",
           f.rel, ok ? "OK" : "FAIL", good, none, lost, more, next, twice, live, said);
    if (!said) printf("%s\n", log.c_str());
    return ok ? 0 : 1;
}
