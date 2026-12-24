// test_cmdpool.cpp - the memory for a picture's drawing commands (src/gt5_cmdpool.cpp) without the game, on a real
// executable given as argument: is the size found and changed, once and nothing else; are two pools as the game sets them up
// found and measured; is the place of a job that was given up released, and nothing where the parameters aren't as known.
// Build: clang++ -std=c++17 -I../src -I<runtime>/runtime/spu -I<runtime>/include test_cmdpool.cpp ../src/gt5_cmdpool.cpp
// ../src/gt5_find.cpp; run: test_cmdpool EBOOT.elf [MB], one process for each (MB: GT5_CMD_POOL_MB). Exit 0 = all right.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "../src/gt5_cmdpool.h"
#include "spu_context.h"

extern "C" {
unsigned char* vm_base;
void (*g_spu_job_give_up_hook)(spu_context*, uint32_t);
}
static void (*s_loaded)(void);
extern "C" void ps3_on_loaded(void (*fn)(void)) { s_loaded = fn; }

// The game's heap: 0x60000000 on, here from 32 MB of vm_base on, and only where a pool can be.
static const uint32_t kPool[2] = {0x01B00000u, 0x01B10000u};
extern "C" uint32_t gcm_io_offset_to_ea(uint32_t io) { return io >= 0x01A00000u && io < 0x02000000u ? io : 0; }

static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void put(unsigned char* p, uint32_t v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }
static uint32_t rd32(uint32_t ea) { return be(vm_base + ea); }
static void wr32(uint32_t ea, uint32_t v) { put(vm_base + ea, v); }

static int s_bad;
static void check(const char* what, bool ok, double v)
{
    if (!ok) s_bad++;
    printf("%s %s (%g)\n", ok ? "ok  " : "FAIL", what, v);
}

int main(int argc, char** argv)
{
    vm_base = (unsigned char*)calloc(1, 0x08000000);
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f) { printf("test_cmdpool EBOOT.elf [MB]\n"); return 1; }
    std::vector<unsigned char> d;
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 1;
    fclose(f);
    const uint32_t ph = be(&d[0x24]);
    for (int i = 0; i < d[0x39]; i++) {
        const unsigned char* p = &d[ph + 0x38 * i];
        const uint32_t off = be(p + 12), va = be(p + 20), fs = be(p + 36);
        if (be(p) == 1 && fs && va + fs <= 0x02000000) memcpy(vm_base + va, &d[off], fs);
    }
    std::vector<unsigned char> was(vm_base, vm_base + 0x02000000);
    const int mb = argc > 2 ? atoi(argv[2]) : -1;
    if (argc > 2) {
#ifdef _WIN32
        _putenv_s("GT5_CMD_POOL_MB", argv[2]);
#else
        setenv("GT5_CMD_POOL_MB", argv[2], 1);
#endif
    }
    const uint32_t size = mb < 0 ? 24u << 20 : mb == 0 ? 0x008E0000u : (uint32_t)(mb < 10 ? 10 : mb > 48 ? 48 : mb) << 20;
    s_loaded();
    int words = 0;
    uint32_t at = 0;
    for (uint32_t ea = 0; ea < 0x02000000; ea += 4)
        if (memcmp(&was[ea], vm_base + ea, 4)) { words++; at = ea; }
    printf("the size at %08X: %08X -> %08X\n", at, at ? be(&was[at]) : 0, at ? rd32(at) : 0);
    if (mb) check("one word changed, the game's 9,088 KB before", words == 1 && be(&was[at]) == 0x008E0000u && rd32(at) == size, words);
    else check("0: nothing changed", words == 0, words);

    check("no pools yet: not known", (gt5_cmdpool_beat(), gt5_cmdpool_share()) < 0, gt5_cmdpool_share());
    for (int k = 0; k < 2; k++) {                       // as the game sets them up: {low, high, pool, offset, size}
        const uint32_t p = kPool[k];
        wr32(p, p + 0x80); wr32(p + 4, p + size); wr32(p + 8, p); wr32(p + 12, p + 0x20000000u); wr32(p + 16, size);
    }
    for (int i = 0; i < 180; i++) gt5_cmdpool_beat();
    check("two pools found, nearly nothing used", gt5_cmdpool_share() >= 0 && gt5_cmdpool_share() < 0.001f, gt5_cmdpool_share());
    wr32(kPool[1], kPool[1] + 0x100000); wr32(kPool[1] + 4, kPool[1] + size - 0x300000);
    gt5_cmdpool_beat();
    wr32(kPool[1], kPool[1] + 0x80); wr32(kPool[1] + 4, kPool[1] + size);      // the next picture starts
    for (int i = 0; i < 60; i++) gt5_cmdpool_beat();
    float most = 0;
    // (the second it fell into has just ended or is the one before: look at both ends)
    most = gt5_cmdpool_share();
    for (int i = 0; i < 60; i++) gt5_cmdpool_beat();
    check("4 MB seen for a moment, gone in the next second", fabs(most * size - 0x400000) < 64 && gt5_cmdpool_share() < 0.001f, most * size / 1048576.0);

    // A job that was given up: its parameters at LS 0x39BCC, as in the recordings.
    static spu_context ctx;
    ctx.ls = ctx.ls_store;
    const uint32_t place = kPool[0] + 0x4DC;
    wr32(kPool[0], kPool[0] + 0x1000);
    wr32(place, 0x20000000u | place);
    wr32(place + 4, 0x12345678);
    put(ctx.ls + 0x39BCC, kPool[0]);
    ctx.stop_code = 1;                                  // the emergency stop
    g_spu_job_give_up_hook(&ctx, 0x4030);
    check("no place among the parameters: nothing written", rd32(place) == (0x20000000u | place), 0);
    put(ctx.ls + 0x39BCC + 16, kPool[0] + 0x2000);
    g_spu_job_give_up_hook(&ctx, 0x4030);
    check("a place beyond what is in use: nothing written", rd32(kPool[0] + 0x2000) == 0 && rd32(place) == (0x20000000u | place), 0);
    put(ctx.ls + 0x39BCC + 16, place);
    g_spu_job_give_up_hook(&ctx, 0x4030);
    check("its place is released, the next word stays", rd32(place) == 0 && rd32(place + 4) == 0x12345678, rd32(place));
    ctx.stop_code = 0;                                  // given up for another reason
    const uint32_t jump = 0x20000000u | (place + 0x800);
    wr32(place, jump);
    g_spu_job_give_up_hook(&ctx, 0x4030);
    check("another job on the lane: the finished model's jump stays", rd32(place) == jump, 0);
    wr32(place, 0x20000000u | place);
    g_spu_job_give_up_hook(&ctx, 0x4030);
    check("but a place that still waits is released", rd32(place) == 0, 0);
    ctx.stop_code = 1;
    wr32(place, jump);
    g_spu_job_give_up_hook(&ctx, 0x4030);
    check("the emergency stop: released, whatever was left there", rd32(place) == 0, 0);
    printf(s_bad ? "FAILED\n" : "all right\n");
    return s_bad != 0;
}
