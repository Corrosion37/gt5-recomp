// gt5_guestcopy.cpp -- the game's own memcpy.
//
// The game copies memory with a loop of 8-byte stores (its C library's memcpy, the same 369 instructions in every release).
// A store to a line an SPU has once reserved cannot be a plain store here: it takes the line's lock, tells whoever
// reserved it, and lets go again. The game keeps a snapshot of its graphics state (7 KB) for each part of its drawing
// commands, in memory whose lines were nearly all reserved at some time, so one snapshot took 896 such steps: in a race about
// a quarter of what the main thread did on a 7600X3D and on an i5-9400F (JohnnyGusta's logs, test build 46), after the
// drawing thread has finished and before the SPUs can start on the next picture.
//
// Here such a line is written in one step: 56 for a snapshot. Everything else is copied by the PC's own memcpy. The bytes and
// the result are the same; a copy onto itself, special addresses and the diagnostics that watch single stores go to the
// game's own loop. GT5_GUEST_COPY=0: always the game's own loop.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ppu_context.h"
#include "spu_coh_bitmap.h"
#include "spu_coherency.h"

extern "C" uint8_t* vm_base;
extern "C" int g_resv_store_active;                    // ppu_loader.cpp: PPU_RESV_STORE, a test setting
extern "C" void spu_coh_ppu_after(uint32_t addr);
extern "C" void spu_coh_notify_write_ppu(uint32_t addr);

namespace {

const uint32_t kLow = 0x00010000u, kHigh = 0xE0000000u;   // below: the null pages; above: the SPUs' windows

bool on()
{
    static const bool v = [] { const char* const e = getenv("GT5_GUEST_COPY"); return !(e && *e == '0'); }();
    return v;
}

unsigned flags_of(uint32_t to, uint32_t n)             // of the pages of [to, to + n)
{
    unsigned f = 0;
    for (uint32_t p = to >> PPU_ST_PAGE_SHIFT, last = (to + n - 1) >> PPU_ST_PAGE_SHIFT; p <= last; p++)
        f |= __atomic_load_n(&g_ppu_st_page[p], __ATOMIC_ACQUIRE);
    return f;
}

void tell(uint32_t ea) { spu_coh_notify_write_ppu(ea); }

// Up to 64 lines, some of them reserved at some time.
void copy_lines(uint32_t to, uint32_t from, uint32_t n)
{
    const uint32_t end = to + n;
    uint64_t was = 0;
    int i = 0;
    for (uint32_t a = to; a < end; i++) {
        uint32_t next = (a & ~127u) + 128u;
        if (next > end) next = end;
        if (spu_coh_line_reserved(a)) {
            was |= 1ull << i;
            spu_lockline_lock_line(a);
            memcpy(vm_base + a, vm_base + (from + (a - to)), next - a);
            tell(a);
            spu_lockline_unlock_line(a);
            spu_coh_ppu_after(a);
        } else {
            memcpy(vm_base + a, vm_base + (from + (a - to)), next - a);
        }
        a = next;
    }
    // A line that an SPU reserved for the first time while it was copied: the game's loop would have told it at its next store.
    i = 0;
    for (uint32_t a = to; a < end; a = (a & ~127u) + 128u, i++)
        if (!(was >> i & 1) && spu_coh_line_reserved(a)) {
            spu_lockline_lock_line(a);
            tell(a);
            spu_lockline_unlock_line(a);
            spu_coh_ppu_after(a);
        }
}

}  // namespace

// wrap:guest_memcpy in src/native/ppu_natives.txt: 1 = done, 0 = the game's own loop.
extern "C" int gt5_pre_guest_memcpy(ppu_context* ctx)
{
    const uint32_t to = (uint32_t)ctx->gpr[3], from = (uint32_t)ctx->gpr[4];
    const uint64_t n64 = ctx->gpr[5];
    if (n64 - 1 >= 0x10000000u) return 0;              // nothing, or more than any copy of the game's
    const uint32_t n = (uint32_t)n64;
    if (to < kLow || from < kLow || to > kHigh - n || from > kHigh - n) return 0;
    if (to - from < n || from - to < n) return 0;      // onto itself: what comes out depends on the order
    if (g_resv_store_active > 0 || !on()) return 0;
    const unsigned f = flags_of(to, n);
    if (f & ~PPU_ST_PAGE_COH) return 0;
    if (!f) {
        memcpy(vm_base + to, vm_base + from, n);
        if (flags_of(to, n)) {                         // a page's first reserved line, just now
            for (uint32_t a = to; a < to + n; a = (a & ~127u) + 128u)
                if (spu_coh_line_reserved(a)) {
                    spu_lockline_lock_line(a);
                    tell(a);
                    spu_lockline_unlock_line(a);
                    spu_coh_ppu_after(a);
                }
        }
    } else {
        for (uint32_t done = 0; done < n;) {
            uint32_t part = ((to + done) & ~127u) + 64u * 128u - (to + done);
            if (part > n - done) part = n - done;
            copy_lines(to + done, from + done, part);
            done += part;
        }
    }
    ctx->gpr[3] = to;
    return 1;
}
extern "C" void gt5_hook_guest_memcpy(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
