// test_framerate.cpp - gt5_framerate.cpp without the game: the search on a real executable given as argument, what the
// beat does to the number, and the wrappers of the script native and of the race's draw step, called through their
// descriptors; that the draw step is the function that writes the number is read from its code. Build: clang++ -std=c++17
// -I../src -I<runtime>/runtime/ppu test_framerate.cpp ../src/gt5_framerate.cpp ../src/gt5_find.cpp; run: test_framerate
// <EBOOT.elf>. Exit 0 = all found and all steps right.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

#include "ppu_context.h"

extern "C" {
unsigned char* vm_base;
static void (*s_on)(void);
static void (*s_beat)(void);
static int s_keep;
volatile unsigned g_gt5_settings_gen = 1;
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
int gt5_setting_is(const char*, const char*) { return s_keep; }
unsigned long long cellPad_now_ms(void) { static unsigned long long t = 5000; return t += 16; }
void rsx_frame_rate_set_switch(int*) {}
void rsx_frame_rate_set_beat(void (*fn)(void)) { s_beat = fn; }
void gt5_highfps_beat(void) {}
static int s_script_at, s_script_calls;                    // the script's setter is running, by gt5_framerate.cpp's word
void gt5_highfps_interval(int before) { s_script_at = before; s_script_calls++; }
uint32_t gt5_framerate_find_app(void);
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
}

// The lifted code's table: whatever code the native's descriptor names, and the race's draw step.
struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };
static uint32_t s_app_at, s_script = 2;
static int s_calls, s_tail;
static void tail(void*) { s_tail++; }
static void native(ppu_context*)                           // what the game's native does: the script's number goes in
{
    s_calls++;
    if (!s_script_at) s_script_calls = -1000;              // it must see the game's own number (gt5_highfps_interval)
    const unsigned char v[4] = {0, 0, 0, (unsigned char)s_script};
    memcpy(vm_base + s_app_at + 0x1C, v, 4);
    g_trampoline_fn = tail;
}
static uint32_t s_race = 2;
static int s_draws;
static void draw(ppu_context*)                             // the race's draw step: its own number goes in, every picture
{
    s_draws++;
    const unsigned char v[4] = {0, 0, 0, (unsigned char)s_race};
    memcpy(vm_base + s_app_at + 0x1C, v, 4);
}
static struct { uint64_t at; void (*fn)(ppu_context*); } s_regs[4];
static int s_nreg;
extern "C" {
extern gt5_func_entry function_table[];
extern const uint64_t function_table_count;
gt5_func_entry function_table[2] = {{0, native, "native"}, {0, draw, "draw step"}};
const uint64_t function_table_count = 2;
void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*)) { if (s_nreg < 4) s_regs[s_nreg++] = {addr, fn}; }
}

static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void put(uint32_t ea, uint32_t v)
{
    for (int i = 0; i < 4; i++) vm_base[ea + i] = (unsigned char)(v >> (24 - 8 * i));
}

// Does this function, or one it calls (at most `depth` calls down), write 1 or 2 to +0x1C of the application?
static bool writes_it(uint32_t code, int depth)
{
    for (uint32_t a = code; a < code + 0x1000; a += 4) {
        const uint32_t w = be(vm_base + a);
        if (w >> 26 == 36 && (w & 0xFFFF) == 0x1C && (w >> 16 & 31) != 1) {
            bool one = false, two = false;
            for (uint32_t b = a - 40; b < a; b += 4) {
                const uint32_t v = be(vm_base + b), li = 0x38000000u | (w & 0x03E00000u);
                one |= v == (li | 1u);
                two |= v == (li | 2u);
            }
            if (one && two) return true;
        }
        if (w >> 26 == 18 && (w & 3) == 1 && depth) {
            const int32_t s = (int32_t)(w << 6) >> 6 & ~3;
            if (a + s > 0x10000 && a + s < 0x01400000 && writes_it(a + s, depth - 1)) return true;
        }
        if (w == 0x4E800020) break;
    }
    return false;
}

int main(int argc, char** argv)
{
    int bad = 0;
    if (argc < 2) return 2;
    std::vector<unsigned char> d;
    FILE* f = fopen(argv[1], "rb");
    if (!f) { printf("%s: can't open\n", argv[1]); return 2; }
    fseek(f, 0, SEEK_END);
    d.resize((size_t)ftell(f));
    fseek(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 2;
    fclose(f);
    vm_base = (unsigned char*)calloc(1, 0x02100000);
    const uint32_t ph = be(&d[0x24]);
    const int n = d[0x39];
    for (int i = 0; i < n; i++) {
        const unsigned char* p = &d[ph + 0x38 * i];
        const uint32_t off = be(p + 12), va = be(p + 20), fs = be(p + 36);
        if (be(p) == 1 && fs && va + fs <= 0x02000000) memcpy(vm_base + va, &d[off], fs);
    }
    // The script native: mflr / cmpwi cr7,r4,0 / bl / stdu r1,-160, two words, and a load of 0x1C(r31), whatever the version.
    uint32_t code = 0, opd = 0;
    int natives = 0;
    for (uint32_t a = 0x10000; a < 0x01400000; a += 4)
        if (be(vm_base + a) == 0x7C0802A6 && be(vm_base + a + 4) == 0x2F840000 && be(vm_base + a + 12) == 0xF821FF61 &&
            (be(vm_base + a + 24) & 0xFC1FFFFFu) == 0x801F001Cu) { code = a - 4; natives++; }
    for (uint32_t a = 0x01400000; a < 0x02000000; a += 4) if (code && be(vm_base + a) == code) opd = a;
    function_table[0].addr = code;
    // The Organizer's vtable: {0, type name's object, functions...}; slot 0x30.
    static const char kName[] = "N11GTFramework9Organizer4ImplE";
    uint32_t draw_code = 0, draw_opd = 0;
    int organizers = 0;
    for (uint32_t a = 0x01000000; a < 0x02000000; a++)
        if (!memcmp(vm_base + a, kName, sizeof kName))
            for (uint32_t t = 0x01400000; t < 0x02000000; t += 4) if (be(vm_base + t) == a)
                for (uint32_t v = 0x01400000; v < 0x02000000; v += 4)
                    if (be(vm_base + v) == t - 4 && !be(vm_base + v - 4) && be(vm_base + v + 4) >= 0x01000000) {
                        draw_opd = be(vm_base + v + 4 + 0x30);
                        draw_code = be(vm_base + draw_opd);
                        organizers++;
                    }
    function_table[1].addr = draw_code;
    if (organizers != 1 || !writes_it(draw_code, 2)) { printf("  WRONG: %d Organizers, draw step %08X\n", organizers, draw_code); bad++; }
    s_on();
    const uint32_t g = gt5_framerate_find_app();
    printf("%s: the application's global %08X\n", argv[1], g);
    if (!g || !s_beat) { printf("  NOT FOUND\n"); return 1; }
    const uint32_t app = 0x02000100;
    auto want = [&](const char* what, uint32_t v) {
        const uint32_t got = be(vm_base + app + 0x1C);
        if (got != v) { printf("  WRONG %s: %u, not %u\n", what, got, v); bad++; }
    };
    s_beat();                                              // no application yet: nothing touched
    put(g, app);
    put(app + 0x1C, 1); s_beat(); want("60 stays", 1);
    put(app + 0x1C, 2); s_beat(); want("30 becomes 60", 1);
    put(app + 0x1C, 3); s_beat(); want("20 becomes 60", 1);
    put(app + 0x1C, 0); s_beat(); want("0 is left alone", 0);
    put(app + 0x1C, 0x3F800000); s_beat(); want("not a count: left alone", 0x3F800000);
    // The script asks for 30 in every picture: 60 is there as soon as the native returns, no beat needed.
    printf("  the script native %08X, its descriptor %08X\n", code, opd);
    printf("  the race's draw step %08X, its descriptor %08X\n", draw_code, draw_opd);
    void (*s_reg)(ppu_context*) = nullptr, (*s_step)(ppu_context*) = nullptr;
    for (int i = 0; i < s_nreg; i++) { if (s_regs[i].at == opd) s_reg = s_regs[i].fn; if (s_regs[i].at == draw_opd) s_step = s_regs[i].fn; }
    if (natives != 1 || !opd || !s_reg || be(vm_base + opd) != opd) { printf("  WRONG: the native isn't wrapped\n"); return 1; }
    if (!draw_opd || !s_step || be(vm_base + draw_opd) != draw_opd || s_nreg != 2) { printf("  WRONG: the draw step isn't wrapped\n"); return 1; }
    s_app_at = app;
    ppu_context ctx;
    memset(&ctx, 0, sizeof ctx);
    for (int i = 0; i < 100; i++) { s_reg(&ctx); want("30 from the script becomes 60 at once", 1); if (i % 3 == 0) s_beat(); }
    s_script = 1; s_reg(&ctx); want("60 from the script stays", 1);
    s_script = 0; s_reg(&ctx); want("0 from the script is left alone", 0);
    s_script = 2;
    // The race asks for 30 in every picture, long before the next beat: the number the pacer reads next is 1.
    for (int i = 0; i < 100; i++) { s_step(&ctx); want("30 from the race becomes 60 at once", 1); if (i % 2) s_beat(); }
    s_race = 1; s_step(&ctx); want("60 from the race stays", 1);
    s_race = 2;
    if (s_draws != 101) { printf("  WRONG: %d draw steps\n", s_draws); bad++; }
    if (s_calls != 102 || s_tail != 102 || g_trampoline_fn) { printf("  WRONG: %d calls, %d tails\n", s_calls, s_tail); bad++; }
    if (s_script_calls != 204 || s_script_at) { printf("  WRONG: the frame pacer isn't told of the script (%d)\n", s_script_calls); bad++; }
    s_keep = 1; g_gt5_settings_gen = g_gt5_settings_gen + 1; s_beat();
    s_reg(&ctx); want("GT5_GAME_30FPS=1: the script's 30 stays", 2);
    put(app + 0x1C, 1); s_step(&ctx); want("GT5_GAME_30FPS=1: the race's 30 stays", 2);
    put(app + 0x1C, 2); s_beat(); want("GT5_GAME_30FPS=1 keeps 30", 2);
    s_keep = 0; g_gt5_settings_gen = g_gt5_settings_gen + 1; s_beat(); want("and lets go again", 1);
    printf("  %s\n", bad ? "FAILED" : "ok");
    return bad ? 1 : 0;
}
