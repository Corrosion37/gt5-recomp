// gt5_unpack.cpp - the game's packed files and textures, unpacked by the PC at once.
//
// The game unpacks (deflate) in two places, as a PS3 had to:
//   - the course's textures and models, while a track loads and while driving: one thread reads, a second hands each piece to one SPU
//     and waits for it, one piece after the other. The SPU's program is the slow part: translated for the PC it makes 20 to 35 MB a
//     second, what is here 250 to 700. A track's 1128 pieces (48 MB packed, 94 unpacked) took 4.9 s that way on a slow core, 4.5 of
//     them the program itself and the rest the thread's naps of 0.52 ms; here 0.22 s. The call that fills in the job and sends it off is
//     wrapped here (unpack_start): the piece is unpacked at once instead, the job's word says done, and the thread goes on.
//     More threads would save up to 0.16 s of those 0.22 a load; not worth a second order of things (24 Dec 2026).
//   - everything else (cars, pages, scripts): its own translated routine on whichever thread has read the file (unpack_file).
// Both are the same bytes: deflate has one answer, and the game's own two unpackers gave it for every piece of two tracks and 430 other
// files (wip_v0102/deck1221/def/load: the SPU's program run on the processor). A stream this doesn't take goes the game's own way, as
// does everything with GT5_UNPACK=0. Where the functions are: src/native/ppu_natives.txt. Test: linux/test_unpack.cpp.
//
// Log: [unpack] after each batch (a load): pieces, bytes, and the time it took.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <memory>

#include "gt5_inflate.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" int gt5_setting_is(const char* key, const char* value);

namespace {

constexpr uint32_t kMark = 0xFFF7EEC5u;           // the packed files' first word, then minus their size, both little-endian; then the stream

uint32_t rd(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
uint32_t le(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
// The game's own memory and the card's; never the runtime's or an SPU's.
bool room(uint32_t ea, uint64_t n) { return n && ((ea >= 0x60000000u && ea + n <= 0x90000000u) || (ea >= 0xC0000000u && ea + n <= 0xE0000000u) || (ea >= 0x10000u && ea + n <= 0x20000000u)); }

double now_s() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct {
    std::atomic<unsigned> pieces{0}, refused{0};
    std::atomic<unsigned long long> in{0}, out{0}, us{0};
    std::atomic<double> last{0.0};
} s;
void batch(double t)                              // the one before is over: a line about it
{
    const double before = s.last.exchange(t);
    if (t - before < 2.0 || s.pieces.load() < 100) return;
    const unsigned n = s.pieces.exchange(0), no = s.refused.exchange(0);
    const double in = (double)s.in.exchange(0) / 1048576.0, out = (double)s.out.exchange(0) / 1048576.0, sec = (double)s.us.exchange(0) * 1e-6;
    static std::atomic<int> said{0};
    if (said++ < 40)
        fprintf(stderr, "[unpack] %u files and textures, %.1f MB into %.1f, took %.2f s of the loading threads (%.0f MB a second)%s\n", n, in, out, sec, sec > 0.0 ? out / sec : 0.0,
                no ? "; some went the game's own way" : "");
}

bool on() { static const bool v = !gt5_setting_is("GT5_UNPACK", "0"); return v; }

// src: n bytes at most. size: the room there is, 0 = as much as the header says. A header's size has to come out exactly; without one the
// stream's own end is the proof. False: nothing is known about dst then.
bool unpack(uint32_t src, uint64_t n, uint32_t dst, uint64_t size, bool header)
{
    if (!on() || !vm_base || !room(src, n)) return false;
    const uint8_t* p = vm_base + src;
    if (header) {
        if (n < 9 || le(p) != kMark) return false;       // (the game's routine knows gzip files too)
        const int32_t minus = (int32_t)le(p + 4);
        if (minus >= 0 || (size && size != (uint64_t)-(int64_t)minus)) return false;
        size = (uint64_t)-(int64_t)minus;
        p += 8;
        n -= 8;
    }
    if (!size || !room(dst, size)) return false;
    static thread_local std::unique_ptr<gt5_inflate> t;
    if (!t) t.reset(new gt5_inflate);
    const double t0 = now_s();
    batch(t0);
    size_t used = 0;
    const long long made = t->run(p, (size_t)n, vm_base + dst, (size_t)size, &used);
    if (made < 0 || (header && made != (long long)size)) { s.refused++; return false; }
    s.pieces++;
    s.in += used;
    s.out += (unsigned long long)made;
    const double t1 = now_s();
    s.us += (unsigned long long)((t1 - t0) * 1e6);
    s.last.store(t1);
    return true;
}

// r3 the job (its block is at block_at behind the pointer at +4, and at +4 of that stands where its word is: 0xFFFDFAAC while it runs),
// r4 where to, r5 the room there (-1: not said), r6 the packed bytes, r7 how many, r8 1: with the header.
int start(ppu_context* ctx, uint32_t block_at)
{
    const uint32_t obj = (uint32_t)ctx->gpr[3];
    if (!on() || !vm_base || !obj) return 0;
    const uint32_t job = rd(obj + 4), block = job ? rd(job + block_at) : 0, word = block ? rd(block + 4) : 0;
    const uint32_t dst = (uint32_t)ctx->gpr[4], size = (uint32_t)ctx->gpr[5], src = (uint32_t)ctx->gpr[6], n = (uint32_t)ctx->gpr[7];
    const bool header = (ctx->gpr[8] & 0xFF) != 0;
    if (n > 96 * 1024) return 0;                  // the discs' largest is 64 KB; above 96 KB the two came out different in 4 made-up pieces (2.01)
    if (!word || (int32_t)n <= 0 || (!header && (int32_t)size <= 0) || !unpack(src, n, dst, (int32_t)size > 0 ? size : 0, header)) return 0;
    const uint32_t done = __builtin_bswap32(1u);  // what the job writes there when it has unpacked everything
    std::atomic_thread_fence(std::memory_order_release);
    memcpy(vm_base + word, &done, 4);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    ctx->gpr[3] = 1;                              // started
    return 1;
}

}  // namespace

// 1.00 and 2.01; 2.11 and 2.17.
extern "C" int gt5_pre_unpack_start(ppu_context* ctx) { return start(ctx, 0); }
extern "C" void gt5_hook_unpack_start(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
extern "C" int gt5_pre_unpack_start_2(ppu_context* ctx) { return start(ctx, 0x100); }
extern "C" void gt5_hook_unpack_start_2(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
// r3 the routine's own notes (nothing but its first word is looked at when it is let go), r4 where to, r5 the packed bytes, r6 1 = with the
// header. How many packed bytes there are it doesn't say: they end by themselves.
extern "C" int gt5_pre_unpack_file(ppu_context* ctx)
{
    const uint32_t dst = (uint32_t)ctx->gpr[4], src = (uint32_t)ctx->gpr[5];
    if (!(ctx->gpr[6] & 0xFF) || !room(src, 9)) return 0;
    const uint64_t end = src < 0x20000000u ? 0x20000000u : src < 0x90000000u ? 0x90000000u : 0xE0000000u;
    const int32_t minus = (int32_t)le(vm_base + src + 4);
    const uint64_t most = minus < 0 ? (uint64_t)-(int64_t)minus * 9 / 8 + 4096 : 0;      // a stream never gets larger than that
    return unpack(src, end - src < most ? end - src : most, dst, 0, true) ? 1 : 0;
}
extern "C" void gt5_hook_unpack_file(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
