// test_framerate.cpp - gt5_framerate.cpp without the game: the search on real executables given as arguments, and
// what the beat does to the number. Build: clang++ -std=c++17 -I../src test_framerate.cpp ../src/gt5_framerate.cpp
// ../src/gt5_find.cpp; run: test_framerate <EBOOT.elf> [more...]. Exit 0 = all found and all steps right.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

extern "C" {
unsigned char* vm_base;
static void (*s_on)(void);
static void (*s_beat)(void);
static int s_keep;
volatile unsigned g_gt5_settings_gen = 1;
void ps3_on_loaded(void (*fn)(void)) { s_on = fn; }
int gt5_setting_is(const char*, const char*) { return s_keep; }
unsigned long long cellPad_now_ms(void) { return 0; }
void rsx_frame_rate_set_switch(int*) {}
void rsx_frame_rate_set_beat(void (*fn)(void)) { s_beat = fn; }
uint32_t gt5_framerate_find_app(void);
}

static uint32_t be(const unsigned char* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void put(uint32_t ea, uint32_t v)
{
    for (int i = 0; i < 4; i++) vm_base[ea + i] = (unsigned char)(v >> (24 - 8 * i));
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
    s_keep = 1; g_gt5_settings_gen = g_gt5_settings_gen + 1;
    put(app + 0x1C, 2); s_beat(); want("GT5_GAME_30FPS=1 keeps 30", 2);
    s_keep = 0; g_gt5_settings_gen = g_gt5_settings_gen + 1; s_beat(); want("and lets go again", 1);
    printf("  %s\n", bad ? "FAILED" : "ok");
    return bad ? 1 : 0;
}
