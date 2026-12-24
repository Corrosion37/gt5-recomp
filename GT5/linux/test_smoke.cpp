// test_smoke.cpp - gt5_smoke.cpp without the game, on real executables: is the smoke's draw call and the track's number
// found, are the numbers around it the ones the comment there says, and what does the draw call see at each step.
// Build: clang++ -std=c++17 -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_smoke.cpp ../src/gt5_find.cpp
// test_function_table.o (test_function_table.c, as C); run: test_smoke EBOOT.elf, one process for each file. Exit 0 = all right.
#include "../src/gt5_smoke.cpp"

#include <map>
#include <stdlib.h>
#include <string>
#include <vector>

extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
void test_function_table_add(uint64_t addr, void (*func)(void*));   // test_function_table.c
static std::map<uint64_t, void (*)(ppu_context*)> s_fn;
void ppu_register_function(uint64_t at, void (*fn)(ppu_context*)) { s_fn[at] = fn; }
static std::string s_full;
volatile unsigned g_gt5_settings_gen = 1;
int gt5_setting_is(const char*, const char* v) { return s_full == v; }
static void (*s_on)(void);
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
}

static int s_bad;
static float s_seen;                        // what the game's draw call saw last
static void check(const char* what, bool ok, const float& got)
{
    if (!ok) s_bad++;
    printf("  %s %s (%.6g)\n", ok ? "ok   " : "WRONG", what, (double)got);
}
static float rdf(uint32_t ea) { const uint32_t u = rd32(ea); float f; memcpy(&f, &u, 4); return f; }
static void wrf(uint32_t ea, float f) { uint32_t u; memcpy(&u, &f, 4); wr32(ea, u); }
static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static const uint32_t kSelf = 0x02000000, kPart = 0x02000100, kManager = 0x02000200, kSmoke = 0x02001000;
static uint64_t s_this;
static bool s_tail;
static void after(void*) { s_seen = rdf(kSmoke + s_at.number); }
static void game_draw(ppu_context* ctx)       // stands in for the game's draw call: which number is there
{
    s_this = ctx->gpr[3];
    if (s_tail) { g_trampoline_fn = after; return; }   // the rest of it as a tail call
    s_seen = rdf(kSmoke + s_at.number);
}
static float draw(uint32_t opd, uint32_t self)
{
    static ppu_context ctx;
    ctx.gpr[3] = self;
    s_seen = -1;
    const auto f = s_fn.find(rd32(opd));       // as an indirect call does: the function at the descriptor's first word
    if (f != s_fn.end()) f->second(&ctx);
    return s_seen;
}

int main(int argc, char** argv)
{
    vm_base = (unsigned char*)calloc(1, 0x02100000);
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f) { printf("test_smoke EBOOT.elf\n"); return 1; }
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
    for (uint32_t ea = 0x01600000; ea < 0x01C00000; ea += 4)
        if (rd32(ea) >= 0x10000 && rd32(ea) < 0x01300000 && !(rd32(ea) & 3) && rd32(ea + 4) >= 0x01600000 && rd32(ea + 4) < 0x02000000)
            test_function_table_add(rd32(ea), (void (*)(void*))game_draw);
    const gt5_smoke_places p = gt5_smoke_find();
    printf("draw call %08X -> %08X, forwarding function %08X -> %08X, the track's number at +0x%X, added at %08X\n", p.draw_opd,
           rd32(p.draw_opd), p.forward_opd, rd32(p.forward_opd), p.number, p.sum);
    check("found", p.draw_opd && p.forward_opd && p.number, p.number);
    if (!p.number) { printf("FAILED\n"); return 1; }
    // The two numbers the comment names, once each in the executable, and the table of picture sizes.
    int full = 0, base = 0, sizes = 0;
    for (uint32_t ea = 0x10000; ea < 0x01C00000; ea += 4) {
        full += rd32(ea) == 0x49A8C000u;       // 1280 * 1080
        base += rd32(ea) == 0x49070000u;       // 552960
        sizes += rd32(ea) == 0x05000438u && rd32(ea + 4) == 0x02800168u && rd32(ea + 8) == 0x02000120u &&
                 rd32(ea + 12) == 0x018000D8u && rd32(ea + 16) == 0x01000090u;
    }
    check("1280x1080 and 552960 each once, the five sizes once", full == 1 && base == 1 && sizes == 1, full + base + sizes);

    // The limits the game works out from the first one, and what they allow in texels: the most a frame can cost.
    static const int size[4][2] = {{640, 360}, {512, 288}, {384, 216}, {256, 144}};
    static const float want[4][3] = {{2.4f, 3.75f, 6.667f}, {4.8f, 7.5f, 13.333f}, {7.2f, 11.25f, 20.0f}, {9.6f, 15.0f, 26.667f}};
    for (int s = 0; s <= gt5_smoke_steps; s++) {
        const float first = 0.8f + gt5_smoke_extra(s);
        float l[3];
        bool ok = true;
        for (int k = 0; k < 3; k++) { l[k] = gt5_smoke_limit(first, size[k][0], size[k][1]); ok &= fabsf(l[k] - want[s][k]) < 0.01f; }
        printf("  step %d: up to %.1f screens in the picture itself, %.2f / %.2f / %.2f in the first three pictures: %.0f thousand texels\n",
               s, first, l[0], l[1], l[2], l[0] * 640 * 360 / 1000);
        check("the limits of the smaller pictures", ok, l[0]);
    }
    check("at the last step no more than four times the game's texels", gt5_smoke_limit(0.8f + gt5_smoke_extra(3), 640, 360) <= 4.001f * gt5_smoke_limit(0.8f, 640, 360), 4);

    const uint32_t was = rd32(p.draw_opd);
    s_on();
    check("both descriptors lead to the wrapper", s_fn.count(rd32(p.draw_opd)) && s_fn.count(rd32(p.forward_opd)) && rd32(p.draw_opd) != was, 2);
    wr32(kSelf + 8, kPart);
    wr32(kPart + 0x10, kManager);
    wr32(kManager + 0xC, kSmoke);
    wrf(kSmoke + p.number, 0.25f);             // a track with a number of its own
    check("step 0: the game's", draw(p.draw_opd, kSelf) == 0.25f, s_seen);
    check("the driver can act", gt5_smoke_step(1) == 1, 1);
    check("step 1: 0.4 screens more", draw(p.draw_opd, kSelf) == 0.25f + 0.4f, s_seen);
    check("put back after it", rdf(kSmoke + p.number) == 0.25f, rdf(kSmoke + p.number));
    gt5_smoke_step(3);
    const float last = 0.25f + 0.4f * 3.0f;
    check("step 3 through the forwarding function: 1.2", draw(p.forward_opd, kSelf + 4) == last, s_seen);
    check("put back after it", rdf(kSmoke + p.number) == 0.25f, rdf(kSmoke + p.number));
    s_tail = true;
    check("a tail call sees it too", draw(p.draw_opd, kSelf) == last && rdf(kSmoke + p.number) == 0.25f, s_seen);
    s_tail = false;
    s_full = "0";
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    check("GT5_SMOKE_FULL=0: the game's", draw(p.draw_opd, kSelf) == 0.25f, s_seen);
    s_full = "1";
    g_gt5_settings_gen = g_gt5_settings_gen + 1;
    gt5_smoke_step(0);
    check("GT5_SMOKE_FULL=1: at every step", draw(p.draw_opd, kSelf) == last, s_seen);
    wrf(kSmoke + p.number, 5000.0f);
    check("a number that can't be the track's: left alone", draw(p.draw_opd, kSelf) == 5000.0f, s_seen);
    wr32(kPart + 0x10, 0);
    check("no particles on this screen: only the call", draw(p.draw_opd, kSelf) == 5000.0f && s_this == kSelf, s_seen);
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad ? 1 : 0;
}
