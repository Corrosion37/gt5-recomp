// gt5_ringwait.cpp -- the car program's wait for room in its output ring, without a busy core.
//
// The game's per-batch geometry program (SPU image w018CAD00) writes what it makes into a ring, one ring for each SPU.
// The drawing thread writes a word in memory (the ring's label) as it gets through it. When the drawing thread is behind,
// the ring is full: the program then reads its timer 2,400 times, reads the label again, and so on until there is room.
// On a PS3 those reads take some 10 us; here one is a question to Windows, so a round takes 60 us or more. On an
// i5-9400F that was a fifth of all the SPU work (JohnnyGusta's log, test build 46), and the program noticed the room up to
// a round late while the drawing thread was already waiting for its next piece.
//
// Here the program's own check runs only once there is room. Before it, this looks at the label, for a few microseconds,
// then sleeps. The drawing thread, right after it wrote a label, looks whether an SPU sleeps for that one and whether it
// now has its room, and wakes it only then: once an eighth of the ring is free, so that it makes several pieces for one
// wake (the rest of the ring is still ahead of the drawing thread). The program's own check decides as before; what is
// worked out here only says when to run it, so a wrong answer costs time, not correctness.
//
// Nothing is lost between looking and sleeping: this side says what it needs, then reads the label; the drawing thread
// writes the label, then reads who sleeps (a full fence between the two on both sides). A sleep ends after 1 ms at the
// latest: for an interrupt, for a stop, and for a label written by anybody else.
//
// GT5_RING_WAIT=0 turns it off. "[ring-wait] ..." says every 30 seconds how often it happened and how the waits ended.
#ifdef _WIN32
#include <windows.h>
#pragma comment(lib, "synchronization.lib")
#else
#include "win32_compat.h"
#endif
#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#define RW_PAUSE() _mm_pause()
#else
#define RW_PAUSE() __asm__ __volatile__("yield")
#endif
#include <atomic>
#include <chrono>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "spu_context.h"

extern "C" uint8_t* vm_base;
extern "C" void (*g_rsx_release_hook)(uint32_t ea, uint32_t value);     // rsx_commands.c: after a label was written
extern "C" int (*g_rsx_release_wanted)(uint32_t ea, uint32_t value);    // rsx_vertex_queue.c: is a label about to be written worth a wake?
extern "C" void rsx_vq_nudge(void);                                     // and those held back until now, please
extern "C" void (*g_spu_ring_wait)(spu_context* ctx, uint32_t label, uint32_t put, uint32_t size, uint32_t base, uint32_t end);
extern "C" int ps3_ab_on(const char* what);                             // sys_ppu_thread.c: PS3_AB_PERIOD tests

namespace {

using Clock = std::chrono::steady_clock;

// One sleeping SPU. `ea` is written last: whoever reads it sees the rest.
struct alignas(64) Sleeper {
    std::atomic<uint32_t> ea{0};       // the label it waits for; 0: nobody
    std::atomic<uint32_t> put{0}, need{0}, wrapped{0}, spare{0};
    std::atomic<int> go{0};
    std::atomic<int> taken{0};
};
const int kSleepers = 16;
Sleeper s_sleeper[kSleepers];
alignas(64) std::atomic<int> s_asleep{0};

// The program's own condition (0x4590 to 0x4614). `need` is where its piece ends, `wrapped` 0 or, when the piece no longer
// fits before the end of the ring, where it ends at the ring's start.
bool room(uint32_t get, uint32_t put, uint32_t need, uint32_t wrapped)
{
    return (get <= put || get > need) && (!wrapped || get > wrapped);
}

// Worth a wake: room, and `spare` bytes more, or nothing left in the ring.
bool plenty(uint32_t get, uint32_t put, uint32_t need, uint32_t wrapped, uint32_t spare)
{
    if (!room(get, put, need, wrapped)) return false;
    return get == put || (wrapped ? get > wrapped + spare : get <= put || get > need + spare);
}

void released(uint32_t ea, uint32_t value)
{
    std::atomic_thread_fence(std::memory_order_seq_cst);
    if (!s_asleep.load(std::memory_order_relaxed)) return;
    for (Sleeper& s : s_sleeper) {
        if (s.ea.load(std::memory_order_acquire) != ea) continue;
        if (!plenty(value, s.put.load(std::memory_order_relaxed), s.need.load(std::memory_order_relaxed), s.wrapped.load(std::memory_order_relaxed),
                    s.spare.load(std::memory_order_relaxed))) continue;
        if (!s.go.exchange(1)) WakeByAddressSingle(&s.go);
    }
}

int wanted(uint32_t ea, uint32_t value)
{
    std::atomic_thread_fence(std::memory_order_seq_cst);
    if (!s_asleep.load(std::memory_order_relaxed)) return 0;
    for (Sleeper& s : s_sleeper)
        if (s.ea.load(std::memory_order_acquire) == ea &&
            plenty(value, s.put.load(std::memory_order_relaxed), s.need.load(std::memory_order_relaxed), s.wrapped.load(std::memory_order_relaxed),
                   s.spare.load(std::memory_order_relaxed))) return 1;
    return 0;
}

std::atomic<uint32_t> s_waits, s_short, s_woken, s_late, s_other;
std::atomic<uint64_t> s_us;
std::atomic<int64_t> s_next;
std::atomic<uint32_t> s_label;          // the last one waited for, for the log

void report(Clock::time_point t0, Clock::time_point t1)
{
    s_us += (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(t1.time_since_epoch()).count();
    int64_t next = s_next.load(std::memory_order_relaxed);
    if (now < next || !s_next.compare_exchange_strong(next, now + 30000) || !next) return;
    const uint32_t n = s_waits.exchange(0), sh = s_short.exchange(0), w = s_woken.exchange(0), l = s_late.exchange(0), o = s_other.exchange(0);
    fprintf(stderr, "[ring-wait] 30 s: the car program waited %u times for room in its ring, %.0f ms in all: %u over at once, %u ended by the drawing thread, "
                    "%u found by the 1 ms look, %u by an interrupt or a stop; label 0x%08X\n", n, (double)s_us.exchange(0) / 1000.0, sh, w, l, o,
                    s_label.load());
}

bool on()                              // asked at the first wait: the settings file may come after this file's start
{
    static const bool v = [] {
        const char* const e = getenv("GT5_RING_WAIT");
        const char* const l = getenv("SPU_LOCKSTEP");                   // the SPUs take turns: none may sleep
        return !(e && *e == '0') && !(l && *l && *l != '0');
    }();
    return v;
}

// put: where the program's next piece goes; size: its bytes; base, end: the ring. All as the program reads them.
void wait_for_room(spu_context* ctx, uint32_t label, uint32_t put, uint32_t size, uint32_t base, uint32_t end)
{
    const std::atomic_ref<uint32_t> word(*(uint32_t*)(vm_base + (label & ~3u)));
    const uint32_t need = put + size, wrapped = need > end ? base + size : 0;
    auto free_now = [&] { return room(__builtin_bswap32(word.load(std::memory_order_acquire)), put, need, wrapped); };
    if (!label || free_now() || !on() || ps3_ab_on("ringwait") == 0) return;
    const Clock::time_point t0 = Clock::now();
    s_waits++;
    s_label.store(label, std::memory_order_relaxed);
    for (int i = 0; i < 64; i++) {
        for (int k = 0; k < 4; k++) RW_PAUSE();
        if (free_now()) { s_short++; report(t0, Clock::now()); return; }
    }
    Sleeper* s = nullptr;
    for (Sleeper& t : s_sleeper) if (!t.taken.load(std::memory_order_relaxed) && !t.taken.exchange(1)) { s = &t; break; }
    if (!s) return;                                                     // more SPUs than places: the program's own loop
    s->go.store(0);
    s->put.store(put); s->need.store(need); s->wrapped.store(wrapped); s->spare.store((end - base) / 8);
    s->ea.store(label & ~3u);
    s_asleep++;
    std::atomic_thread_fence(std::memory_order_seq_cst);
    std::atomic<uint32_t>* how = &s_late;
    while (!free_now()) {
        if (ctx->stop_request || (ctx->int_enable && (ctx->event_status & ctx->event_mask))) { how = &s_other; break; }
        rsx_vq_nudge();
        int zero = 0;
        WaitOnAddress(&s->go, &zero, sizeof zero, 1);
        if (s->go.exchange(0)) how = &s_woken;
    }
    s_asleep--;
    s->ea.store(0);
    s->taken.store(0);
    (*how)++;
    report(t0, Clock::now());
}

const bool s_set = [] {
    g_rsx_release_hook = released;
    g_rsx_release_wanted = wanted;
    g_spu_ring_wait = wait_for_room;
    return true;
}();

}  // namespace
