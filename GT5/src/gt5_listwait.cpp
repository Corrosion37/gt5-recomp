// gt5_listwait.cpp -- the game's wait for its SPU job list, without a busy thread.
//
// Each frame the game's main thread waits until the SPUs are through with the frame's job list. It asks "is list <n>
// finished?" and sleeps 100 us until it is (Europe 2.11: 0x00B95248 around 0x00B99444, sys_timer_usleep(100)). In a slow
// race that is 13 to 15 of 24 ms (JohnnyGusta's log, test build 43). Windows cannot sleep for 100 us (its shortest sleep is
// some 500), so sys_timer_usleep keeps the processor busy until the time is up: about 0.6 of a core for nothing.
//
// Here the first such sleep after a "not finished" lasts until the SPUs have finished the list. They write their progress
// into one memory line, and every SPU write to a line the port watches reaches spu_coh_wake_watches (spu_coherency.c).
//
// The list object (r3 -> one word: the header's address h; r4 = n, 0 to 3), as the game's function reads it:
//   h + 0x30 + 4n    where the list's entries are, 8 bytes each; an entry whose halfword at +2 is 0 is the end
//   h + 0x40 + 16n   eight halfwords: the entry the list started at, then how far each of seven SPUs is
// Finished: every SPU is at the end or past it. The game decides that itself again after each sleep; what is read here only
// says when to wake it, so a wrong answer costs time, not correctness.
//
// Nothing is lost between looking and sleeping: this side sets `armed`, then reads the progress; an SPU writes its progress,
// then reads `armed` (a full fence between the two on both sides). A sleep ends after 2 ms at the latest, as a safety net.
//
// GT5_LIST_WAIT=0 turns it off. The log says after 2,000 waits how they ended.
#ifdef _WIN32
#include <windows.h>
#else
#include "win32_compat.h"
#endif
#include <atomic>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ppu_context.h"
#include "spu_coherency.h"

extern "C" uint8_t* vm_base;
extern "C" int (*g_sys_usleep_wait)(uint64_t usec);   // runtime/syscalls/sys_timer.h
extern "C" int ps3_ab_on(const char* what);           // sys_ppu_thread.c: PS3_AB_PERIOD tests

namespace {

uint32_t be16(uint32_t a) { return __builtin_bswap16(__atomic_load_n((const uint16_t*)(vm_base + a), __ATOMIC_RELAXED)); }
uint32_t be32(uint32_t a) { return __builtin_bswap32(__atomic_load_n((const uint32_t*)(vm_base + a), __ATOMIC_RELAXED)); }

// One per list line the game has waited for. They stay for the rest of the run: the lists stay where they are.
struct Line {
    spu_coh_watch watch;
    std::atomic<uint32_t> line{0};
    std::atomic<uint32_t> armed{0};    // where the progress of the list somebody waits for is; 0: nobody
    std::atomic<uint32_t> end{0};
    HANDLE done = NULL;
    std::atomic<int> busy{0};          // one waiter a line; a second one sleeps as before
};
const int kLines = 6;
Line s_line[kLines];
std::atomic<int> s_lines{0};
std::atomic<int> s_making{0};

struct Asked { uint32_t at, end; };    // the last "not finished" this thread got
thread_local Asked t_asked;

bool finished(uint32_t at, uint32_t end)
{
    for (uint32_t i = 1; i < 8; i++) if (be16(at + 2 * i) < end) return false;
    return true;
}

// An SPU has written to the line; it holds the line's lock.
void written(void* p)
{
    Line* const l = (Line*)p;
    const uint32_t at = l->armed.load(std::memory_order_seq_cst);
    if (!at || !finished(at, l->end.load(std::memory_order_relaxed))) return;
    if (l->armed.exchange(0)) SetEvent(l->done);
}

Line* line_of(uint32_t at)
{
    const uint32_t line = at & ~127u;
    const int n = s_lines.load(std::memory_order_acquire);
    for (int i = 0; i < n; i++) if (s_line[i].line.load(std::memory_order_relaxed) == line) return &s_line[i];
    if (n >= kLines || s_making.exchange(1)) return NULL;
    Line* l = NULL;
    if (s_lines.load(std::memory_order_acquire) == n) {
        l = &s_line[n];
        l->done = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (l->done) {
            l->line.store(line, std::memory_order_relaxed);
            spu_lockline_lock();
            spu_coh_watch_add(&l->watch, line, written, l);
            spu_lockline_unlock();
            s_lines.store(n + 1, std::memory_order_release);
        } else l = NULL;
    }
    s_making.store(0);
    return l;
}

// late: the list was finished when the time limit ended the wait, so no write of the SPUs' had said so. That should never
// happen; if it does again and again, the thread sleeps as before.
void count(bool by_spu, bool late)
{
    static std::atomic<unsigned> n{0}, spu{0}, bad{0};
    const unsigned s = spu.fetch_add(by_spu, std::memory_order_relaxed) + by_spu, b = bad.fetch_add(late, std::memory_order_relaxed) + late;
    if (late && b >= 16 && b > s / 8) {
        g_sys_usleep_wait = NULL;
        fprintf(stderr, "[list-wait] off again: %u waits outlasted the SPUs (%u were ended by them)\n", b, s);
    }
    if (n.fetch_add(1, std::memory_order_relaxed) + 1 == 2000)
        fprintf(stderr, "[list-wait] the first 2000 waits for the SPU job list: %u ended by the SPUs, %u by the time limit (%u of them late)\n",
                s, 2000 - s, b);
}

// sys_timer_usleep for less than a millisecond: 1 when the wait is over, 0 to sleep as before.
int wait_for_list(uint64_t)
{
    const Asked a = t_asked;
    if (!a.at) return 0;
    t_asked.at = 0;
    if (ps3_ab_on("listwait") == 0) return 0;
    Line* const l = line_of(a.at);
    if (!l || l->busy.exchange(1)) return 0;
    l->end.store(a.end, std::memory_order_relaxed);
    l->armed.store(a.at, std::memory_order_seq_cst);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    const bool ready = finished(a.at, a.end);
    const bool woken = !ready && WaitForSingleObject(l->done, 2) == WAIT_OBJECT_0;
    const bool late = !ready && !woken && finished(a.at, a.end) && l->armed.load();
    if (!woken && !l->armed.exchange(0)) WaitForSingleObject(l->done, 1);   // an SPU is just waking this thread: that signal is not for the next wait
    l->busy.store(0);
    count(ready || woken, late);
    return 1;
}

bool on()
{
    static const bool v = [] {
        const char* const e = getenv("GT5_LIST_WAIT");
        const bool y = !(e && *e == '0');
        if (y) g_sys_usleep_wait = wait_for_list;
        fprintf(stderr, y ? "[list-wait] on: the game's wait for its SPU job list sleeps until the SPUs are done (GT5_LIST_WAIT=0: polls as before)\n"
                          : "[list-wait] off (GT5_LIST_WAIT=0)\n");
        return y;
    }();
    return v;
}

}  // namespace

// "Is list r4 of r3 finished?" (src/native/ppu_natives.txt, hook:list_finished)
extern "C" void gt5_hook_list_finished(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t, uint64_t)
{
    t_asked.at = 0;
    if ((uint8_t)ctx->gpr[3] || !on()) return;
    const uint32_t n = (uint32_t)r4, h = n < 4 ? be32((uint32_t)r3) : 0;
    if (!h || (h & 15)) return;
    const uint32_t at = h + 0x40 + 16 * n, entries = be32(h + 0x30 + 4 * n);
    uint32_t end = be16(at), i = 0;
    while (i < 4096 && be16(entries + 8 * (end + i) + 2)) i++;
    if (i == 4096) return;
    t_asked.at = at;
    t_asked.end = end + i;
}
