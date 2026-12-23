// The game's memcpy (src/gt5_guestcopy.cpp) without the game, with the runtime's real reservation code (spu_coherency.c):
// the same bytes and result as a plain copy whatever lines are reserved, nothing outside touched, a held reservation is
// ended, a line is never seen half written under its lock, and the cases it leaves to the game's own loop. Run by
// check_build.sh; builds on Windows too. With GUESTCOPY_LIFT=<file> (the converted memcpy of a copy of the game) that one is
// the reference, and the time both take is printed.
#include <atomic>
#include <chrono>
#include <random>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>
#include <vector>
#ifdef GUESTCOPY_LIFT
#include "ppu_recomp.h"
#else
#include "ppu_context.h"
#endif
#include "spu_coh_bitmap.h"
#include "spu_context.h"
#include "spu_coherency.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif

extern "C" {
uint8_t* vm_base;
int g_resv_store_active = 0;
int gt5_pre_guest_memcpy(ppu_context* ctx);
void spu_coh_reserve(spu_context* ctx, uint32_t ea);
void spu_coh_notify_write_ppu(uint32_t ea);
void spu_coh_ppu_after(uint32_t ea);
void ppu_resv_break_line(uint64_t) {}
void spu_ch_wake(spu_context*) {}
}

#ifdef GUESTCOPY_LIFT
template <class T> static void st(uint64_t a64, T v)
{
    const uint32_t a = (uint32_t)a64;
    if (spu_coh_line_reserved(a)) {
        spu_lockline_lock_span(a, sizeof v);
        memcpy(vm_base + a, &v, sizeof v);
        spu_coh_notify_write_ppu(a);
        spu_lockline_unlock_span(a, sizeof v);
        spu_coh_ppu_after(a);
    } else memcpy(vm_base + a, &v, sizeof v);
}
#define vm_read8(a) (vm_base[(uint32_t)(a)])
static uint32_t rd32(uint64_t a) { uint32_t v; memcpy(&v, vm_base + (uint32_t)a, 4); return __builtin_bswap32(v); }
static uint64_t rd64(uint64_t a) { uint64_t v; memcpy(&v, vm_base + (uint32_t)a, 8); return __builtin_bswap64(v); }
static uint16_t rd16(uint64_t a) { uint16_t v; memcpy(&v, vm_base + (uint32_t)a, 2); return __builtin_bswap16(v); }
#define vm_read16(a) rd16(a)
#define vm_read32(a) rd32(a)
#define vm_read64(a) rd64(a)
#define vm_write8(a, v) st<uint8_t>((a), (uint8_t)(v))
#define vm_write16(a, v) st<uint16_t>((a), __builtin_bswap16((uint16_t)(v)))
#define vm_write32(a, v) st<uint32_t>((a), __builtin_bswap32((uint32_t)(v)))
#define vm_write64(a, v) st<uint64_t>((a), __builtin_bswap64((uint64_t)(v)))
#undef PPU_MM_SNAP
#define PPU_MM_SNAP
#include GUESTCOPY_LIFT
static void reference(ppu_context* c) { func_00BCD4AC(c); }
#else
static void reference(ppu_context* c)
{
    memcpy(vm_base + (uint32_t)c->gpr[3], vm_base + (uint32_t)c->gpr[4], (size_t)c->gpr[5]);
    c->gpr[3] = (uint32_t)c->gpr[3];
}
#endif

static int s_bad;
static void check(bool ok, const char* what) { if (!ok && ++s_bad <= 10) printf("FAIL %s\n", what); }
static ppu_context* s_ctx;
static int call(uint64_t to, uint64_t from, uint64_t n)
{
    s_ctx->gpr[3] = to; s_ctx->gpr[4] = from; s_ctx->gpr[5] = n;
    return gt5_pre_guest_memcpy(s_ctx);
}

int main()
{
#ifdef _WIN32
    vm_base = (uint8_t*)VirtualAlloc(NULL, 0x10000000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
    vm_base = (uint8_t*)mmap(NULL, 0x10000000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
#endif
    s_ctx = (ppu_context*)calloc(1, sizeof *s_ctx);
    std::mt19937 rng(11);
    const uint32_t A = 0x01000000, S = 0x02000000, R = 0x03000000, kArea = 0x8000;   // target, source, the reference's target
    for (uint32_t i = 0; i < kArea * 2; i++) vm_base[S + i] = (uint8_t)rng();
    for (uint32_t l = 0; l < kArea; l += 128)            // the first quarter has no reserved line, then more and more
        if (rng() % 4 < l / (kArea / 4)) { spu_coh_reserve(NULL, A + l); spu_coh_reserve(NULL, R + l); }

    unsigned copies = 0;
    for (int k = 0; k < 60000; k++) {
        const uint32_t n = 1 + (k % 3 ? rng() % 300 : rng() % 0x3000), at = rng() % (kArea - n), from = rng() % kArea;
        if (k % 500 == 0) { memset(vm_base + A, k, kArea); memset(vm_base + R, k, kArea); }
        check(call(0xFFFFFFFF00000000ull * (k & 1) + A + at, S + from, n) == 1, "a plain copy is done here");
        check(s_ctx->gpr[3] == A + at, "the result");
        ppu_context c2 = *s_ctx;
        c2.gpr[3] = R + at; c2.gpr[4] = S + from; c2.gpr[5] = n;
        reference(&c2);
        check(c2.gpr[3] == R + at, "the reference's result");
        const uint32_t lo = at < 256 ? 0 : at - 256, hi = at + n + 256 > kArea ? kArea : at + n + 256;
        if (memcmp(vm_base + A + lo, vm_base + R + lo, hi - lo) != 0) check(false, "the bytes");
        copies++;
    }
    check(memcmp(vm_base + A, vm_base + R, kArea) == 0, "the bytes, all of them");

    // What it leaves to the game's own loop
    check(call(A, S, 0) == 0 && call(A, A + 64, 128) == 0 && call(A + 64, A, 128) == 0 && call(A, A, 8) == 0, "nothing, or onto itself");
    check(call(0x100, S, 64) == 0 && call(A, 0xFFF0, 64) == 0 && call(0xDFFFFFF0u, S, 64) == 0 && call(A, 0xF0000000u, 64) == 0, "special addresses");
    g_resv_store_active = 1; check(call(A, S, 64) == 0, "PPU_RESV_STORE"); g_resv_store_active = 0;
    ppu_st_page_all(PPU_ST_PAGE_WATCH, 1); check(call(A, S, 64) == 0, "a watch on single stores"); ppu_st_page_all(PPU_ST_PAGE_WATCH, 0);
    check(call(A, S, 64) == 1, "and again");

    // A held reservation ends, one beside the copy stays
    spu_context* const spu = (spu_context*)calloc(1, sizeof(spu_context));
    for (int k = 0; k < 2000; k++) {
        const uint32_t line = A + 128u * (rng() % (kArea / 128)), n = 1 + rng() % 2000, at = A + rng() % (kArea - n);
        spu_lockline_lock_line(line);
        spu->resv_valid = 1; spu->resv_ea = line; spu->event_status = 0;
        spu_coh_reserve(spu, line);
        spu_lockline_unlock_line(line);
        check(call(at, S, n) == 1, "a copy beside a reservation");
        const bool hit = at < line + 128 && at + n > line;
        check((spu->resv_valid == 0) == hit && ((spu->event_status & 0x400u) != 0) == hit, "the reservation");
    }

    // Under its lock a reserved line is whole
    std::atomic<bool> done{false};
    std::atomic<unsigned> looks{0}, halves{0};
    std::vector<std::thread> t;
    const uint32_t W = 0x04000000;
    for (uint32_t l = 0; l < 0x1C00; l += 128) spu_coh_reserve(NULL, W + l);
    for (int k = 0; k < 3; k++) t.emplace_back([&, k] {
        std::mt19937 r(50u + (unsigned)k);
        while (!done) {
            const uint32_t l = W + 128u * (r() % 56);
            uint8_t b[128];
            spu_lockline_lock_line(l);
            memcpy(b, vm_base + l, 128);
            spu_lockline_unlock_line(l);
            for (int i = 1; i < 128; i++) if (b[i] != b[0]) { halves++; break; }
            looks++;
        }
    });
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(400);
    for (int k = 0; std::chrono::steady_clock::now() < until; k++) {
        memset(vm_base + S, k, 0x1C00);
        call(W, S, 0x1C00);
    }
    done = true;
    for (std::thread& x : t) x.join();
    check(halves == 0 && looks > 100, "whole lines");

    // The graphics state snapshot, 7 KB onto reserved lines
    double ns[2];
    for (int which = 0; which < 2; which++) {
        const auto t0 = std::chrono::steady_clock::now();
        for (int k = 0; k < 2000; k++) {
            if (which) { call(W, S, 0x1C00); continue; }
            s_ctx->gpr[3] = W; s_ctx->gpr[4] = S; s_ctx->gpr[5] = 0x1C00;
            reference(s_ctx);
        }
        ns[which] = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / 2000;
    }
    printf("test_guestcopy: %s; %u copies, %u looks at whole lines; 7 KB onto reserved lines %.1f us"
#ifdef GUESTCOPY_LIFT
           ", with the game's own loop %.1f us"
#endif
           "\n", s_bad ? "FAILED" : "ok", copies, looks.load(), ns[1] / 1000, ns[0] / 1000);
    return s_bad != 0;
}
