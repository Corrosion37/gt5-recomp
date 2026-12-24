// test_courseroom.cpp - gt5_courseroom.cpp without the game: a race's memory as the game keeps it (a chain of blocks), an old
// track's pieces in it, and a new track that is put together. What is checked: it waits until another thread has let the old
// track go and no longer; it doesn't wait for a track in another memory, for one whose memory was made anew (its words still lie
// there), or where there is room beside it; with no memory it gets no pieces, and a good answer is left as it is. And in front of all
// that: a renderer gets no course as long as one of its three places still holds the track before.
// Build: clang++ -std=c++17 -I../src -I<ps3recomp>/runtime/ppu test_courseroom.cpp ../src/gt5_courseroom.cpp. Exit 0 = all right.
#include <atomic>
#include <chrono>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>
#include <vector>

#include "ppu_context.h"

extern "C" uint8_t* vm_base = nullptr;
extern "C" int gt5_pre_course_build(ppu_context* ctx);
extern "C" int gt5_pre_course_pieces(ppu_context* ctx);
extern "C" int gt5_pre_course_update(ppu_context* ctx);
extern "C" void gt5_hook_course_update(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t r6);
static int s_calls;
extern "C" uint64_t ppu_guest_call(uint32_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t) { s_calls++; return 1; }

// What there is of the game's memory: anything else asked for here would be a read the game's process does not survive.
static std::atomic<int> s_gfx_short{0};
extern "C" int gt5_raceroom_gfx_short(void) { return s_gfx_short; }          // gt5_raceroom.cpp: too little graphics memory beside the old track
extern "C" uint32_t gcm_io_offset_to_ea(uint32_t io) { return io < 0x06000000u ? io + 0x60000000u : 0u; }

namespace {

constexpr uint32_t kBase = 0x60000000u, kSize = 0x06000000u;       // what of the game's memory there is here
int s_bad;

void wr(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
uint32_t rd(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
void check(bool ok, const char* what) { printf("%s  %s\n", ok ? "ok " : "BAD", what); if (!ok) s_bad++; }

// A memory from lo to hi: {lo, .., class, lo, hi, first} at m, and its blocks, each {bytes, in use}.
struct Block { uint32_t size; bool used; };
void memory(uint32_t m, uint32_t lo, uint32_t hi, const std::vector<Block>& blocks)
{
    wr(m, lo); wr(m + 4, 0x6FFC6424u); wr(m + 8, 0x017F4D48u); wr(m + 12, lo); wr(m + 16, hi); wr(m + 20, lo);
    uint32_t at = lo, before = 0;
    for (size_t i = 0; i < blocks.size(); i++) {
        const uint32_t next = i + 1 == blocks.size() ? hi : at + blocks[i].size;
        wr(at, before); wr(at + 4, next);
        wr(at + 8, blocks[i].used ? 0xFFFFFFFFu : 0u); wr(at + 12, blocks[i].used ? 0xFFFFFFFFu : 0u);
        before = at;
        at = next;
    }
}
void pieces(uint32_t mem, uint32_t size, uint32_t want_mem, uint32_t want_size, const char* what)
{
    static ppu_context c;
    memset(&c, 0, sizeof c);
    c.gpr[3] = 0x60100000u; c.gpr[5] = mem; c.gpr[6] = size;
    const int done = gt5_pre_course_pieces(&c);
    check(!done && (uint32_t)c.gpr[5] == want_mem && (uint32_t)c.gpr[6] == want_size, what);
}
double build(uint32_t r3)
{
    static ppu_context c;
    memset(&c, 0, sizeof c);
    c.gpr[3] = r3;
    const auto t0 = std::chrono::steady_clock::now();
    if (gt5_pre_course_build(&c)) s_bad++;
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// One picture, with what the game's function does in it: without a course or with one that isn't ready the track goes, with one it is ordered.
constexpr uint32_t kMe = 0x60006000u, kRing = kMe + 0x10u, kCourse = 0x60000200u, kWith = 0x60000100u;
bool picture(bool ready)
{
    static ppu_context c;
    memset(&c, 0, sizeof c);
    c.gpr[3] = kMe; c.gpr[4] = kWith; c.gpr[5] = kCourse;
    if (gt5_pre_course_update(&c)) s_bad++;
    const uint32_t place = rd(kRing + 0x18u);
    const bool course = (uint32_t)c.gpr[5] != 0;
    if (rd(place) && !(course && ready)) { wr(place, 0); wr(place + 4u, 0); }
    else if (!rd(place) && course && ready) { wr(place, 0x60700000u); wr(place + 4u, 0x60700800u); }
    gt5_hook_course_update(&c, kMe, kWith, kCourse, 0);
    return rd(place) != 0;
}
void turn(uint32_t k) { const uint32_t p = rd(kRing + 0x18u), n = kRing + 8u * k; wr(n, rd(p)); wr(n + 4u, rd(p + 4u)); wr(kRing + 0x18u, n); }
void renderer()
{
    for (uint32_t k = 0; k < 0x40u; k += 4u) wr(kMe + k, 0);
    wr(kRing + 0x18u, kRing);
    check(picture(true), "the first track is begun at once");
    turn(1); check(picture(true), "and stays");
    turn(2); check(picture(true), "and stays");
    turn(0); check(!picture(false) && s_calls >= 0, "the course isn't ready for one picture: it is let go");
    turn(1); check(!picture(true), "ready again, one place still holds it: no new one yet");
    turn(2); check(picture(true), "gone: the new one is begun, with the next picture");
    turn(0); check(picture(true), "and stays");
}

}  // namespace

int main()
{
    std::vector<uint8_t> all((size_t)kSize + 0x20000u);
    vm_base = all.data() - kBase;
    const uint32_t M = 0x60001000u, lo = 0x60200000u, hi = 0x62A10000u;            // 40.06 MB
    const uint32_t course = 0x60002000u, handle = 0x60003000u, other = 0x60004000u, M2 = 0x60005000u;
    wr(course, 0x017BA858u); wr(course + 4, 0x3F800000u); wr(course + 8, 0x7FC00000u); wr(course + 0x10, M);
    wr(handle, course);
    const uint32_t old_size = 0x01FA4000u, pool = lo + 0x7EADF0u;                  // 450 pieces
    const std::vector<Block> full = {{0x70u, false}, {0x7EAD70u, true}, {old_size + 0x10u, true}, {0, false}};
    // the first block and the second make up the way to the old track's pieces
    memory(M, lo, hi, full);
    check(rd(lo + 0x70u + 4u) == pool - 0x10u, "the made-up memory is what it should be");

    check(build(handle) < 0.02, "nothing known yet: no wait");
    wr(other, 0x7FC00000u); wr(other + 4, 0x70000000u); wr(other + 8, 0x65FFFFF0u); wr(other + 12, 0xFFFFFFFFu);
    check(build(other) < 0.02, "numbers that look like addresses with nothing behind them are not followed");
    pieces(pool, old_size, pool, old_size, "an ordinary track's pieces stay as they are");

    {   // the old one goes after a third of a second
        std::thread gone([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(330));
            wr(pool - 8u, 0); wr(pool - 4u, 0);
        });
        const double s = build(handle);
        gone.join();
        printf("     waited %.3f s\n", s);
        check(s > 0.3 && s < 0.6, "the same track again (1.00: r3 -> a pointer): waits until the old one is gone");
    }
    memory(M, lo, hi, full);
    pieces(pool, old_size, pool, old_size, "the next track's pieces");
    {
        std::thread gone([&] { std::this_thread::sleep_for(std::chrono::milliseconds(100)); wr(pool - 8u, 0); wr(pool - 4u, 0); });
        const double s = build(course);
        gone.join();
        check(s > 0.08 && s < 0.4, "the same with r3 -> the object itself (2.xx)");
    }

    memory(M, lo, hi, full);
    pieces(pool, old_size, pool, old_size, "and the next");
    {   // the chain can't be followed for a while: the other thread is changing it
        std::thread gone([&] {
            const uint32_t next = rd(lo + 4u);
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
            wr(lo + 4u, 0);
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
            wr(lo + 4u, next);
            std::this_thread::sleep_for(std::chrono::milliseconds(120));
            wr(pool - 8u, 0); wr(pool - 4u, 0);
        });
        const double s = build(course);
        gone.join();
        printf("     waited %.3f s\n", s);
        check(s > 0.28 && s < 0.7, "a chain that leads nowhere for a while doesn't end the wait");
    }

    memory(M, lo, hi, full);
    pieces(pool, old_size, pool, old_size, "another one");
    wr(M2, 0x64000000u); wr(M2 + 12, 0x64000000u); wr(M2 + 16, 0x64800000u); wr(M2 + 20, 0x64000000u);
    wr(0x64000000u, 0); wr(0x64000004u, 0x64800000u); wr(0x64000008u, 0); wr(0x6400000Cu, 0);
    wr(other + 0x10, M2);
    check(build(other) < 0.02, "a track for another memory: no wait");

    // Made anew: one free block from end to end; the old block's own words stay where they were.
    wr(lo, 0); wr(lo + 4, hi); wr(lo + 8, 0); wr(lo + 12, 0);
    check(rd(pool - 8u) == 0xFFFFFFFFu, "(the old words are still there)");
    check(build(course) < 0.02, "a memory made anew: no wait");

    // Room for as many beside it (a larger plan).
    const uint32_t small = 0x00900000u, at2 = lo + 0x100010u;
    memory(M, lo, hi, {{0x100000u, true}, {small + 0x10u, true}, {0, false}});
    pieces(at2, small, at2, small, "a smaller one");
    check(build(course) < 0.02, "room beside the old one: no wait");
    s_gfx_short = 1;
    {
        std::thread t([] { std::this_thread::sleep_for(std::chrono::milliseconds(300)); s_gfx_short = 0; });
        const double s = build(course);
        t.join();
        check(s > 0.25 && s < 0.6, "room in main memory, none in graphics memory: waits until there is");
    }

    wr(kCourse, 0x60000300u); for (uint32_t k = 0; k < 0x90u; k += 4u) wr(0x60000300u + k, 0x60000400u);
    renderer();
    check(s_calls == 3, "the log line asks the course's three questions again, once");

    pieces(0, 0xFFF90000u, 0, 0, "no memory: no pieces (cap1's own numbers)");
    pieces(0, 0x00480000u, 0, 0, "no memory, a size that looks good: no pieces");
    pieces(0x60200000u, 0xFFF90000u, 0, 0, "a size below nothing: no pieces");
    pieces(0x60200000u, 0, 0x60200000u, 0, "nothing asked for stays as it is");
    printf(s_bad ? "%d BAD\n" : "all right\n", s_bad);
    return s_bad != 0;
}
