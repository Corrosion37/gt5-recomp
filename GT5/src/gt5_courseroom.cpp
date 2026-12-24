// gt5_courseroom.cpp -- a track is loaded again: the new one isn't begun before the old one has left the memory (23 Dec 2026).
//
// The renderer of a race's track (GTRender::AsyncCourseRenderer) is asked once a picture. When the course isn't ready it lets its track
// go; when it is ready and there is no track, it orders one. "Ready" includes the race's mark that it is in the course, which a replay
// takes from what was recorded: at a replay's end it can be off for one picture (seen in a run: "the race in it 0"). The track that was
// let go is still there then: the pictures under way hold it (a ring of three places), and it is taken down a few pictures later. On the
// console reading the course from the disc took seconds, and by then it was. Here the new track was begun beside the old one. That goes
// wrong twice:
//   - A race's memory has one part for the track and everything around it, 40 MB with 12 cars, and a track takes nearly all of it: its
//     files, and the rest as one block of pieces (0x12000 bytes each) that its detailed models are read into while driving. The new track
//     asked for its pieces while the old one still held 31.6 MB. The game takes "the largest free stretch, less what else is needed" for
//     them, unsigned: below nothing that is nearly 4 GB, the memory's answer to that is "none" (0), and nobody looks at the answer. So it
//     wrote the list of its pieces from address 0 on through all of the memory, one word every 0x12000 bytes: programs, descriptors,
//     drawing commands. The game stopped a moment later, somewhere else each time.
//   - The loader for the tracks' textures is there once. The new track starts it, then the old one's end stops it: the new one has none.
//
// The later releases (2.01 on) ask before they order whether the old track is still in use, and leave it for that picture. The same for 1.00:
//
//   course_update  the renderer's question of each picture: no new track is begun as long as one of the three places still holds the one
//                  before. The game asks again with the next picture, nothing waits. 5 s at the most.
//
// Under it, in every release, for whatever comes another way:
//
//   course_build   the track is put together from its files, on the thread that read them: before that, as long as another track's
//                  pieces lie in the same part of the memory and there is no room for as many beside them, it waits, as it would have
//                  for the disc. 20 s at the most.
//   course_pieces  its memory for the pieces, as the game found it: when there is none, there are no pieces, and nothing is written
//
//   GT5_COURSE_WAIT=0   neither of the first two (tests: what a track without its pieces looks like); 1: only course_build's
//
// All by the game's code (src/native/ppu_natives.txt). Log: [course] lines: each time a track is let go, and why; each wait, each lack.
#include <chrono>
#include <mutex>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>

#include "ppu_context.h"

extern "C" uint8_t* vm_base;
extern "C" uint64_t ppu_guest_call(uint32_t opd, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7);
extern "C" uint32_t gcm_io_offset_to_ea(uint32_t io);      // libs/video/cellGcmSys.c: 0 = nothing there
extern "C" int gt5_raceroom_gfx_short(void);               // gt5_raceroom.cpp: no graphics memory for a second track beside the one that is there

namespace {

struct Pieces { uint32_t mem, size; };                // one track's block, as it was handed out
std::mutex s_lock;
Pieces s_known[8];
unsigned s_next;

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, const_cast<const uint8_t*>(vm_base) + ea, 4);
    return __builtin_bswap32(v);
}
bool object(uint32_t ea) { return ea >= 0x10000u && ea < 0xD0000000u && !(ea & 3u); }
// In the game's heap, and there: the heap has 512 MB of addresses and gets its blocks of 1 MB, each shown to the graphics side, when it needs them.
bool in_heap(uint32_t ea) { return ea >= 0x60000000u && ea < 0x80000000u && !(ea & 3u) && gcm_io_offset_to_ea(ea & 0x1FFFFFFFu) == ea; }

// What a walk through the memory's blocks says about another track's pieces: still handed out, and the largest free stretch beside them.
// The memory is a chain of blocks, each with {the block before, the block behind, and two words that are -1 while it is in use} in front of
// it. Only the chain tells: when a race's memory is made anew, the words of the old blocks still lie in it. Another thread may be at work
// in there: a chain that leads nowhere is walked again, and after a few times the block's own words count, so that a wait doesn't end early.
struct Look { bool used; uint32_t free; };
Look look(const Pieces& p, uint32_t lo, uint32_t hi)
{
    for (int tries = 0; tries < 4; tries++) {
        Look l = {false, 0};
        uint32_t at = lo;
        int n = 0;
        for (; n < 200000; n++) {
            const uint32_t next = rd32(at + 4u);
            if (next <= at || next > hi || (next & 3u)) break;
            const bool used = rd32(at + 8u) == 0xFFFFFFFFu && rd32(at + 12u) == 0xFFFFFFFFu;
            if (at == p.mem - 16u) l.used = used && next >= p.mem + p.size;
            if (!used && next - at > l.free) l.free = next - at;
            if (next == hi) return l;
            at = next;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return {rd32(p.mem - 8u) == 0xFFFFFFFFu && rd32(p.mem - 4u) == 0xFFFFFFFFu, 0};
}

// The part of the memory this track is to go into: the track's object starts with pointers to what it uses, and the one to the
// memory leads to {its low end, .., the class, its low end, its high end, its first block = the low end}.
bool memory_of(uint32_t course, uint32_t* lo, uint32_t* hi)
{
    if (!in_heap(course) || !in_heap(course + 0x3Cu)) return false;
    for (uint32_t at = 0; at < 0x40u; at += 4u) {
        const uint32_t m = rd32(course + at);
        if (!in_heap(m) || !in_heap(m + 20u)) continue;       // a number that isn't an address, a NaN say, may point at nothing
        const uint32_t l = rd32(m + 12u), h = rd32(m + 16u);
        if (rd32(m) != l || rd32(m + 20u) != l || !in_heap(l) || h <= l || h - l < 0x400000u || h - l > 0x20000000u) continue;
        *lo = l;
        *hi = h;
        return true;
    }
    return false;
}

// Another track's pieces in there, and no room for as many beside them: their size, 0 = none.
uint32_t others(uint32_t lo, uint32_t hi)
{
    std::lock_guard<std::mutex> hold(s_lock);
    for (Pieces& p : s_known) {
        if (p.mem < lo || p.mem >= hi) continue;      // (an empty one too)
        const Look l = look(p, lo, hi);
        if (!l.used) p.mem = 0;
        else if (l.free < p.size + 0x100000u || gt5_raceroom_gfx_short()) return p.size;
    }
    return 0;
}

}  // namespace

// GT5_COURSE_WAIT: 2 all of it, 1 only where a track is put together, 0 nothing (tests)
static int waits()
{
    static const int how = [] { const char* const e = getenv("GT5_COURSE_WAIT"); return e && *e ? atoi(e) : 2; }();
    return how;
}

// Once a picture (1.00): r3 the renderer, r4 what the picture is drawn with, r5 the course it is to show, 0 = none. The track is in a ring of
// three places {object, who else holds it} at +0x10, with a pointer to the place in use behind them. With no course and no track the game
// does nothing.
namespace {
struct Update {
    uint32_t place;                     // the renderer's place in use, 0: it isn't such a renderer
    bool had;                           // it had its track before this picture
    uint32_t of;                        // the renderer that let its track go, and since when
    unsigned pictures, held;
    std::chrono::steady_clock::time_point since;
};
thread_local Update s_up;
double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now() - s_up.since).count(); }
// One of the course's own answers, as the renderer has just asked for them.
unsigned asked(uint32_t course, uint32_t which)
{
    const uint32_t vt = rd32(course), opd = object(vt) ? rd32(vt + which) : 0;
    return object(opd) ? (unsigned)ppu_guest_call(opd, course, 0, 0, 0, 0, 0, 0, 0) & 0xFFu : 0u;
}
}  // namespace

extern "C" int gt5_pre_course_update(ppu_context* ctx)
{
    const uint32_t me = (uint32_t)ctx->gpr[3], ring = me + 0x10u;
    s_up.place = 0;
    if (waits() < 2 || !in_heap(me) || !in_heap(me + 0x28u)) return 0;
    const uint32_t place = rd32(ring + 0x18u), now = place - ring;
    if (now != 0u && now != 8u && now != 16u) return 0;
    s_up.place = place;
    s_up.had = rd32(place) != 0;
    if (s_up.had || !(uint32_t)ctx->gpr[5]) return 0;
    bool held = false;
    for (uint32_t k = 0; k < 24u; k += 8u) held |= k != now && (rd32(ring + k) || rd32(ring + k + 4u));
    if (!held) return 0;
    if (s_up.of != me) { s_up.of = me; s_up.pictures = s_up.held = 0; s_up.since = std::chrono::steady_clock::now(); }
    if (seconds() < 5.0) { s_up.held++; ctx->gpr[5] = 0; }
    return 0;
}
extern "C" void gt5_hook_course_update(ppu_context*, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    if (!s_up.place) return;
    const uint32_t me = (uint32_t)r3, course = (uint32_t)r5;
    const bool has = rd32(s_up.place) != 0;
    if (s_up.had && !has) {
        s_up.of = me; s_up.pictures = s_up.held = 0; s_up.since = std::chrono::steady_clock::now();
        if (!course) { fprintf(stderr, "[course] the renderer let its track go: no course to show\n"); return; }
        const uint32_t room = rd32((uint32_t)r4 + 8u);
        fprintf(stderr, "[course] the renderer let its track go: the course isn't ready (there %u, read %u, the race in it %u, memory %u)\n",
                asked(course, 0x08u), asked(course, 0x80u), asked(course, 0x84u), object(room) && (rd32(room) || rd32(room + 8u)) ? 1u : 0u);
    } else if (s_up.of == me && has) {
        fprintf(stderr, "[course] it has a track again %u pictures (%.2f s) later%s\n", s_up.pictures + 1u, seconds(),
                s_up.held ? "; the pictures under way still held the one before" : "");
        s_up.of = 0;
    } else if (s_up.of == me) s_up.pictures++;
}

// The track is put together: r3 its object, or a pointer to it (1.00).
extern "C" int gt5_pre_course_build(ppu_context* ctx)
{
    uint32_t lo, hi;
    const uint32_t at = (uint32_t)ctx->gpr[3];
    if (!memory_of(at, &lo, &hi) && !(object(at) && !(at & 3u) && memory_of(rd32(at), &lo, &hi))) {
        static bool said;
        if (!said) { said = true; fprintf(stderr, "[course] the memory a track goes into isn't found from its object (%08X): no waiting for the one before\n", at); }
        return 0;
    }
    const uint32_t old = others(lo, hi);
    if (!old || waits() < 1) return 0;
    const auto t0 = std::chrono::steady_clock::now();
    double s = 0;
    while (others(lo, hi) && s < 20.0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }
    if (s < 20.0) std::this_thread::sleep_for(std::chrono::milliseconds(50));   // its graphics memory goes in the same breath, a moment before or after
    fprintf(stderr, "[course] a track is loaded while the one before still has %.1f MB of its %.1f: %s after %.2f s\n",
            old / 1048576.0, (hi - lo) / 1048576.0, s < 20.0 ? "gone" : "STILL there", s);
    return 0;
}
extern "C" void gt5_hook_course_build(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// Its pieces: r3 where they are kept account of, r5 the memory, r6 its size.
extern "C" int gt5_pre_course_pieces(ppu_context* ctx)
{
    const uint32_t mem = (uint32_t)ctx->gpr[5], size = (uint32_t)ctx->gpr[6];
    if (!size) return 0;
    if (!object(mem) || size > 0x20000000u || mem + size < mem) {
        fprintf(stderr, "[course] no memory for a track's detailed models (asked for %.1f MB, got %08X): it goes on without them\n",
                (int32_t)size / 1048576.0, mem);
        ctx->gpr[5] = 0;
        ctx->gpr[6] = 0;
        return 0;
    }
    std::lock_guard<std::mutex> hold(s_lock);
    s_known[s_next++ % 8u] = Pieces{mem, size};
    return 0;
}
extern "C" void gt5_hook_course_pieces(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
