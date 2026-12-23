// gt5_purecall.cpp -- a method of an object that is only half there.
//
// While an object is made or destroyed, a method that only the finished object has leads to one function of the game's C++
// library, which ends the game ("pure virtual method called"). LeshaSche's game (Europe 2.11 with the Master Mod, 22 Dec
// 2026) ended that way after an hour and a half: the sound driver, once a frame, finished a sound whose effect another of
// the game's threads was just destroying. The console's threads never meet there; on a PC with 36 processors they can.
//
// The object has nothing to do at that moment, so here such a call does nothing: it is noted in the log (the object, its
// table of methods, who called) and the game goes on. A game that asks for ever in a tight loop is ended after all, with the
// game's own message. GT5_PURE_CALL=0: always the game's own way.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>
#include <chrono>

#include "ppu_context.h"

extern "C" uint8_t* vm_base;

namespace {

const int kASecond = 10000;        // more than this many in one second: a loop that waits for an answer

bool ok(uint32_t ea) { return !(ea & 3u) && ea >= 0x00010000u && ea < 0xE0000000u; }
uint32_t rd(uint32_t ea)
{
    uint32_t v = 0;
    if (ok(ea)) memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

std::atomic<unsigned> s_calls{0};
std::atomic<long long> s_second{-1};
std::atomic<int> s_in_second{0};

}  // namespace

// wrap:pure_call in src/native/ppu_natives.txt: 1 = done, 0 = the game's own function, which ends the game.
extern "C" int gt5_pre_pure_call(ppu_context* ctx)
{
    static const bool off = [] { const char* const e = getenv("GT5_PURE_CALL"); return e && *e == '0'; }();
    const long long now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (s_second.exchange(now) != now) s_in_second = 0;
    const bool loop = ++s_in_second > kASecond;
    const unsigned n = ++s_calls;
    if (n <= 8 || n % 1000 == 0 || loop || off) {
        const uint32_t object = (uint32_t)ctx->gpr[3];
        char from[200];
        int at = snprintf(from, sizeof from, "%08X", (uint32_t)ctx->lr);
        uint32_t sp = (uint32_t)ctx->gpr[1];
        for (int i = 0; i < 12 && ok(sp); i++) {
            const uint32_t up = rd(sp + 4);
            if (up <= sp || !ok(up)) break;
            const uint32_t lr = rd(up + 0x14);
            if (lr) at += snprintf(from + at, sizeof from - (size_t)at, " %08X", lr);
            sp = up;
        }
        fprintf(stderr, "[pure-call] a method of an object that is not whole (number %u): object %08X, its methods %08X; called from %s: %s\n",
                n, object, rd(object), from, off ? "the game ends (GT5_PURE_CALL=0)" : loop ? "again and again, the game ends" : "left out, the game goes on");
        fflush(stderr);
    }
    if (off || loop) return 0;
    ctx->gpr[3] = 0;
    return 1;
}
extern "C" void gt5_hook_pure_call(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
