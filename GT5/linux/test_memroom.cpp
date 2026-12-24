// test_memroom.cpp - the sizes of the game's memories (src/gt5_memroom.cpp) without the game, on a real executable.
// Build: clang++ -std=c++17 -I../src -I<runtime>/runtime/ppu -I<runtime>/include test_memroom.cpp ../src/gt5_memroom.cpp ../src/gt5_find.cpp
// run: test_memroom EBOOT.elf [own|bad]  (own: GT5_HEAP_ROOM=0 GT5_GRAPHICS_MB=0 are set; bad: the word's neighbour is damaged
// first, so nothing may be changed). Exit 0 = all right.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "../src/gt5_find.h"
#include "../src/gt5_memroom.h"

extern "C" { unsigned char* vm_base; }
static void (*s_fn)(void);
static uint32_t s_io, s_local;
extern "C" void ps3_on_loaded(void (*fn)(void)) { s_fn = fn; }
extern "C" void cellGcmSetIoRoom(uint32_t b) { s_io = b; }
extern "C" void cellGcmSetLocalSize(uint32_t b) { s_local = b; }
extern "C" int gt5_ppu_hook_in_build(const char*, unsigned*, int*) { return 1; }
extern "C" uint32_t gcm_io_offset_to_ea(uint32_t) { return 0; }

static int s_bad;
static void check(const char* what, bool ok) { printf("%-66s %s\n", what, ok ? "ok" : "WRONG"); if (!ok) s_bad++; }
static uint64_t be(const unsigned char* p, int n) { uint64_t v = 0; while (n--) v = v << 8 | *p++; return v; }

int main(int argc, char** argv)
{
    FILE* f = argc > 1 ? fopen(argv[1], "rb") : nullptr;
    if (!f) { printf("test_memroom EBOOT.elf [own|bad]\n"); return 1; }
    std::vector<unsigned char> d;
    fseek(f, 0, SEEK_END); d.resize((size_t)ftell(f)); fseek(f, 0, SEEK_SET);
    if (fread(d.data(), 1, d.size(), f) != d.size()) return 1;
    fclose(f);
    const bool own = argc > 2 && !strcmp(argv[2], "own"), bad = argc > 2 && !strcmp(argv[2], "bad");
    vm_base = (unsigned char*)calloc(1, 0x02000000);
    const uint64_t ph = be(&d[0x20], 8);
    for (uint64_t i = 0, n = be(&d[0x38], 2); i < n; i++) {
        const unsigned char* p = &d[ph + i * be(&d[0x36], 2)];
        const uint64_t off = be(p + 8, 8), va = be(p + 16, 8), sz = be(p + 32, 8);
        if (be(p, 4) == 1 && va + sz <= 0x02000000) memcpy(vm_base + va, &d[off], sz);
    }
    // every place where the pattern of the three fixed words stands
    const gt5_find_segs* s = gt5_find_segments();
    uint32_t at = 0; int n = 0;
    for (uint32_t a = s->data_lo; (a = gt5_find_word(0x01234567u, a, s->data_hi)) != 0; a += 4)
        if (gt5_find_rd32(a + 4) == 0x89ABCDEFu && gt5_find_rd32(a + 8) == 0x4000u) for (uint32_t k = 8; k <= 12; k += 4) if (gt5_find_rd32(a - k) == 0x10000000u) { at = a - k; n++; }
    check("the heap's size stands once in this executable", n == 1);
    if (bad && at) vm_base[at + 9] ^= 1, vm_base[at + 13] ^= 1;
    std::vector<unsigned char> before(vm_base, vm_base + 0x02000000);
    s_fn();
    int changed = 0; uint32_t where = 0;
    for (uint32_t a = 0; a < 0x02000000; a += 4) if (memcmp(vm_base + a, &before[a], 4)) { changed++; where = a; }
    if (own || bad) {
        check("nothing changed", changed == 0);
        check("the heap: 256 MB, no larger window", gt5_memroom_heap() == 0x10000000u && s_io == 0);
        check(own ? "graphics memory: nothing said" : "graphics memory: still 504 MB", own ? s_local == 0 && gt5_memroom_graphics() == 0x10000000u : s_local == 504u << 20);
    } else {
        check("one word changed, the heap's size", changed == 1 && where == at);
        check("it is above 256 MB, so the game takes its larger size", gt5_find_rd32(at) == 0x1E800000u && gt5_memroom_heap() == 0x1E800000u);
        check("offsets up to 512 MB asked for", s_io == 512u << 20);
        check("graphics memory: 504 MB", s_local == 504u << 20 && gt5_memroom_graphics() == 504u << 20);
    }
    // what the game does with the word (its start-up function, read from its code): lis 0x0D50 .. cmplw, lis 0x1000 .. cmplw, and the
    // two pairs of numbers: 0xF3FF pages and 0x1E8 blocks, or 0x7FFF and 0x100
    int big = 0;
    for (uint32_t a = s->code_lo; a + 4 <= s->code_hi; a += 4) {
        const uint32_t w = gt5_find_rd32(a);
        if ((w & 0xFC1FFFFFu) != 0x6000F3FFu) continue;            // ori rX,rX,0xF3FF
        bool b1e8 = false, b100 = false, b7fff = false;
        for (uint32_t k = a - 120; k < a + 120; k += 4) {
            const uint32_t x = gt5_find_rd32(k);
            if (x >> 26 != 14 || (x >> 16 & 31)) continue;
            b1e8 |= (x & 0xFFFFu) == 0x1E8u; b100 |= (x & 0xFFFFu) == 0x100u; b7fff |= (x & 0xFFFFu) == 0x7FFFu;
        }
        big += b1e8 && b100 && b7fff;
    }
    check("the game's start-up code has both sizes: 256 MB and 488", big == 1);
    printf("%s\n", s_bad ? "FAILED" : "all ok");
    return s_bad != 0;
}
