// gt5_memroom.cpp - the sizes of the game's two big memories (23 Dec 2026).
//
// The console had 256 MB of main memory and 256 MB of graphics memory, and the game shares out all of it: in an ordinary
// race with 12 cars 182 MB of its heap were taken and 244 of the 256 MB for graphics. When the heap is full the game waits
// for memory without an end, a freeze without a word; when graphics memory is full it goes on with address 0.
//
// THE HEAP. The game has a second, larger size of its own built in: 488 MB instead of 256, taken when the console says that it
// has more than 213 MB for games (the port always does) and a word in the executable's data is above 256 MB. So one word is
// changed before the game's code runs, and everything else is the game's own doing. Its blocks of 1 MB are made and shown to the
// graphics side when they are first needed, at the same distance from the heap's start in both places; so the graphics side
// has to accept offsets up to 488 MB (cellGcmSetIoRoom).
//
// GRAPHICS MEMORY. The game asks how much there is and hands out exactly that. It lies from 0xC0000000 on; the threads'
// stacks, which followed at 256 MB, lie elsewhere now (runtime/memory/vm_pages.h).
//
// One thing in the game doesn't go by that answer: its graphics start-up writes a fixed 256 MB beside it, and fills its table
// "address -> what the graphics side calls it" for that much. An address behind them had no entry and came out as -1: the names
// in a race's list of drivers were drawn from nowhere, a white box. The hook mem_config (src/native/ppu_natives.txt) puts the
// real size there before the table is filled. Without the hook in the build the game keeps its own 256 MB.
//
// And one that doesn't go by the heap's larger size: where an SPU job is to write a model's drawing commands, the game first puts
// jumps that lead to themselves, so that the graphics side waits there until the job is done. It works out their place from the
// system's table and takes no block of 1 MB above number 255: then it wrote none, and the graphics side would have run what lay
// there from before. The hook mem_jumps hands in the right place. Without it in the build the heap stays at 256 MB too.
//
// Neither costs memory of the PC by itself: only what the game writes to is there.
//
//   GT5_HEAP_ROOM=0      the game's own 256 MB
//   GT5_GRAPHICS_MB=N    256..512; not set: 504 (8 stay free in front of the next region of addresses); 0: the game's own 256
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>

#include "gt5_find.h"
#include "gt5_memroom.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void cellGcmSetIoRoom(uint32_t bytes);         // libs/video/cellGcmSys.h
extern "C" void cellGcmSetLocalSize(uint32_t bytes);
extern "C" uint32_t gcm_io_offset_to_ea(uint32_t io);     // 0: nothing there
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp

namespace {

constexpr uint32_t kOwn = 0x10000000u, kLarge = 0x1E800000u;       // 256 MB; 488 MB (0xF3FF pages of 8 KB and one)
uint32_t s_heap = kOwn, s_graphics = kOwn;

// The word: 0x10000000, one that differs, then (2.xx: after a 0) 0x01234567, 0x89ABCDEF, 0x4000.
uint32_t heap_word()
{
    const gt5_find_segs* const seg = gt5_find_segments();
    uint32_t at = 0;
    int n = 0;
    for (uint32_t a = seg->data_lo; (a = gt5_find_word(kOwn, a, seg->data_hi)) != 0; a += 4)
        for (uint32_t k = 8; k <= 12; k += 4)
            if (gt5_find_rd32(a + k) == 0x01234567u && gt5_find_rd32(a + k + 4) == 0x89ABCDEFu && gt5_find_rd32(a + k + 8) == 0x4000u) { at = a; n++; }
    uint32_t refs[4];
    return n == 1 && gt5_find_refs(at, refs, 4) >= 1 ? at : 0;
}

void set_sizes()
{
    const char* e = getenv("GT5_HEAP_ROOM");
    if (!(e && *e == '0')) {
        const uint32_t at = gt5_ppu_hook_in_build("mem_jumps", nullptr, nullptr) ? heap_word() : 0;
        if (at) {
            const unsigned char v[4] = {(unsigned char)(kLarge >> 24), (unsigned char)(kLarge >> 16), 0, 0};
            memcpy(vm_base + at, v, 4);
            s_heap = kLarge;
            cellGcmSetIoRoom(512u << 20);
        } else
            fprintf(stderr, "[memory] the heap's size isn't as expected in this executable: the game's own\n");
    }
    e = getenv("GT5_GRAPHICS_MB");
    int mb = e && *e ? atoi(e) : 504;
    if (mb > 256 && !gt5_ppu_hook_in_build("mem_config", nullptr, nullptr)) {
        fprintf(stderr, "[memory] the game's graphics start-up isn't as expected in this executable: its own 256 MB of graphics memory\n");
        mb = 0;
    }
    if (mb > 0) {
        mb = mb < 256 ? 256 : mb > 512 ? 512 : mb;
        s_graphics = (uint32_t)mb << 20;
        cellGcmSetLocalSize(s_graphics);
    }
    fprintf(stderr, "[memory] room for the game: %u MB of main memory, %u MB of graphics memory (a console: 256 and 256)\n", s_heap >> 20, s_graphics >> 20);
}

const int s_registered = (ps3_on_loaded(set_sizes), 0);

uint32_t rd32(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }

// What the game notes of the graphics side: {graphics memory's address, the fixed size, the size it was told, ..}. Its graphics
// start-up has the place in r31, from its table of addresses (lwz r31,d(r2)), and in all versions these three instructions once:
// lis r0,0x1000 / stw r9,16(r31) / stw r0,4(r31).
uint32_t config_place(uint32_t toc)
{
    static const uint32_t code[3] = {0x3C001000u, 0x913F0010u, 0x901F0004u}, mask[3] = {~0u, ~0u, ~0u};
    uint32_t at = 0;
    if (gt5_find_pattern_all(code, mask, 3, &at, 1) != 1) return 0;
    for (uint32_t a = at - 4; a > at - 0xC0; a -= 4) {
        const uint32_t w = gt5_find_rd32(a);
        if (w >> 16 != 0x83E2u) continue;
        const uint32_t ea = gt5_find_rd32(toc + (uint32_t)(int32_t)(int16_t)w);
        return ea >= 0x10000u && ea < 0x10000000u && !(ea & 3u) ? ea : 0;
    }
    return 0;
}

}  // namespace

// The game's graphics start-up is done, its table isn't filled yet.
extern "C" void gt5_hook_mem_config(ppu_context* ctx, uint64_t, uint64_t, uint64_t, uint64_t)
{
    const uint32_t at = config_place((uint32_t)ctx->gpr[2]), told = at ? rd32(at + 8) : 0;
    if (at && rd32(at + 4) == kOwn && told > kOwn && told <= 512u << 20) {
        const uint32_t v = __builtin_bswap32(told);
        memcpy(vm_base + at + 4, &v, 4);
        fprintf(stderr, "[memory] the game's address table takes in all %u MB of graphics memory (its own number: 256)\n", told >> 20);
    } else if (s_graphics != kOwn)
        fprintf(stderr, "[memory] the size of the game's address table was not found (%08X: %u of %u MB): pictures behind 256 MB will be white\n",
                at, at ? rd32(at + 4) >> 20 : 0, s_graphics >> 20);
}

uint32_t gt5_memroom_heap() { return s_heap; }
uint32_t gt5_memroom_graphics() { return s_graphics; }

// r3 the commands' writer {.., +8 where it stands}, r4 words, r5 the offset the first jump leads to, -1: the game found none. It lies
// r29 words behind r30, where the writer stands (the same registers in all versions: this function has one caller).
extern "C" int gt5_pre_mem_jumps(ppu_context* ctx)
{
    if (__builtin_expect((uint32_t)ctx->gpr[5] != 0xFFFFFFFFu, 1)) return 0;
    const uint32_t from = (uint32_t)ctx->gpr[30], to = from + ((uint32_t)ctx->gpr[29] << 2), off = to & 0x1FFFFFFFu;
    static std::atomic<unsigned> high{0}, lost{0};
    if (rd32((uint32_t)ctx->gpr[3] + 8) != from || (to & 3u) || gcm_io_offset_to_ea(off) != to) {
        if (lost.fetch_add(1, std::memory_order_relaxed) < 8)
            fprintf(stderr, "[memory] a model's commands lie at %08X, where the graphics side sees nothing: no waiting jumps\n", to);
        return 0;
    }
    ctx->gpr[5] = off;
    const unsigned n = high.fetch_add(1, std::memory_order_relaxed) + 1;
    unsigned p = 1;
    while (p < n && p <= 100000000u) p *= 10;
    if (p == n) fprintf(stderr, "[memory] a model's commands lie above 256 MB of main memory (%08X): %u so far, their waiting jumps lead there\n", to, n);
    return 0;
}
extern "C" void gt5_hook_mem_jumps(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
