// gt5_trees.cpp - trees farther away in the mirrors and in the road's reflection while this PC has time to spare.
//
// GT5 draws the trees beside a track out to a distance of the track's own for each picture they are in (the game's
// defaults, which its tracks can change): 1000 m in the view, 100 m in the mirrors, 100 m in the cars' paint, 250 m in a
// road that mirrors its surroundings. Behind the car the trees so end a hundred metres back. That is a PS3's time, not a
// look: in the view the same trees stand ten times as far.
//
// Here the mirrors' and the road's distance are raised around the one call that draws the trees and put back after it.
// How far is gt5_extradetail.cpp's to say: the mirrors 2, 3 and 4 times as far at its three steps, the road's reflection
// half as much more, never farther than the view's own; the game's distances at none (a PC that is busy, lost frames).
//
// The memory behind it. Every group of trees writes its corners into one memory for the frame.
//   2.01, 2.11, 2.17: it is as large as all the groups each picture can ever see from one place, added up, whatever their
//     distance; the trees' SPU job takes its part with an atomic add and leaves a group out that would end past the end
//     (2.11 "billboard" job 0x01534E80 + 0x3758, + 0x898 and the brz at + 0x29CC; 2.01 0x017A9900 + 0x9E8, + 0x2764).
//     The number of groups a picture may draw is the largest number of them seen from one place, too.
//   1.00: the processor takes the parts and checks each against what is left; a mirror may take an eighth of it, in the
//     order of the groups and not the nearest first. With farther trees and no more room, near ones could go missing. So
//     the mirrors' part is made larger, by what the other pictures leave over (gt5_trees.h). When a group still finds no
//     room the distance goes back a step for the rest of the race, and when the view itself runs short, to the game's own.
//     No picture draws more than 128 groups.
// Each group also takes less than 1 KB of the frame's work memory, which nobody checks: with less than 256 KB of that
// free the distances stay the game's.
//
// PS3_MIRROR_TREES=100: as the game does it. 200, 300, 400: that many percent of the track's distance in the mirrors at
// all times. Not set: as above. A track without trees in its mirrors stays without them: that is a switch of the track's
// ([trees] in the log says which pictures had trees).
//
// Found by structure in every release (linux/test_trees.cpp): the first function of GTCourse::RenderSHBoard, the function
// it leads to, the table that function picks its distance with. Anything not as expected: nothing is changed.
#include <atomic>
#include <initializer_list>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gt5_find.h"
#include "gt5_trees.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" volatile unsigned g_gt5_settings_gen;
struct gt5_func_entry { uint64_t addr; void (*func)(ppu_context*); const char* name; };   // generated/ppu_recomp_table.cpp
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

// 1.00's own words in the trees' object.
enum { kSetA = 0x04, kSetB = 0x18, kHalf = 0x68, kSize = 0x6C, kLeft = 0x74, kAsked = 0x7C, kHalved = 0x80 };
const uint32_t kWorkMemory = 256 * 1024;

gt5_trees_places s_at;
void (*s_draw)(ppu_context*);
std::atomic<int> s_step{0};
gt5_trees_room s_room;                       // the render thread's alone, as everything below

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}
void wr32(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}
float rdf(uint32_t ea) { const uint32_t u = rd32(ea); float f; memcpy(&f, &u, 4); return f; }
uint32_t bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
bool heap(uint32_t ea) { return ea >= 0x10000 && ea < 0xF0000000u && !(ea & 3); }

// The mirrors' factor: the setting's, or the step's.
float factor(int* step)
{
    static unsigned gen = ~0u;
    static float fixed;                      // 0: by the step
    if (gen != g_gt5_settings_gen) {
        gen = g_gt5_settings_gen;
        const double v = gt5_setting_float("PS3_MIRROR_TREES", 0.0);
        fixed = v >= 100.0 ? (float)fmin(v / 100.0, 4.0) : v > 0.0 ? 1.0f : 0.0f;
    }
    *step = fixed > 0.0f ? (int)ceilf(fixed - 1.0f) : s_step.load(std::memory_order_relaxed);
    return fixed > 0.0f ? fixed : gt5_trees_mirror(*step);
}

uint32_t work_memory()
{
    const uint32_t m = rd32(s_at.memory);
    if (!heap(m)) return 0;
    const uint32_t end = rd32(m), at = rd32(m + 4);   // it is taken from the top down
    return at > end ? at - end : 0;
}

void run(ppu_context* ctx)
{
    s_draw(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}

// What this race's trees were like, once when it has run for ten seconds, and when the distance changes.
struct { uint32_t self; unsigned draws, pass[5]; bool said; float mirror; int lines; } s_say;

void say(uint32_t self, uint32_t pass, float mirror)
{
    if (s_say.self != self) { const int n = s_say.lines; s_say = {}; s_say.lines = n; s_say.self = self; s_say.mirror = 1.0f; }
    s_say.pass[pass]++;
    s_say.draws++;
    if (s_say.lines >= 40) return;
    if (!s_say.said && s_say.pass[0] >= 600) {
        s_say.said = true;
        s_say.lines++;
        fprintf(stderr, "[trees] this track's trees: %.0f m in the view, %.0f m in the mirrors, %.0f m in the paint, %.0f m in the road's"
                        " reflection; drawn %u / %u / %u / %u times", rdf(self + s_at.view), rdf(self + s_at.mirror), rdf(self + s_at.env),
                rdf(self + s_at.road), s_say.pass[0], s_say.pass[2] + s_say.pass[3], s_say.pass[1], s_say.pass[4]);
        if (s_at.shares)
            fprintf(stderr, "; memory %u KB a frame, asked for at most: view and paint %lld, mirrors %lld, road %lld KB", rd32(self + kSize) / 2048,
                    (long long)s_room.most[0] / 1024, (long long)s_room.most[1] / 1024, (long long)s_room.most[2] / 1024);
        fprintf(stderr, "; work memory free %u KB\n", work_memory() / 1024);
    }
    if ((pass == 2 || pass == 3) && mirror != s_say.mirror) {
        s_say.lines++;
        fprintf(stderr, "[trees] trees in the mirrors to %.0f m (was %.0f)\n", rdf(self + s_at.mirror) * mirror, rdf(self + s_at.mirror) * s_say.mirror);
        s_say.mirror = mirror;
    }
}

void wrap_draw(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3], view = (uint32_t)ctx->gpr[4];
    const uint32_t data = heap(view) ? rd32(view) : 0, pass = heap(data) ? rd32(data + s_at.pass) : 5;
    if (!heap(self) || pass > 4) return run(ctx);
    const int who = pass == 2 || pass == 3 ? gt5_trees_room::kMirror : pass == 4 ? gt5_trees_room::kRoad : gt5_trees_room::kOther;
    const uint32_t far_at = self + (who == gt5_trees_room::kRoad ? s_at.road : s_at.mirror);
    if (s_at.shares) s_room.at(self, rd32(self + kHalf));

    int step = 0;
    float more = 1.0f;
    if (who != gt5_trees_room::kOther) {
        more = factor(&step);
        if (s_at.shares && step >= s_room.top) { step = s_room.top - 1; more = fminf(more, gt5_trees_mirror(step)); }
        if (more > 1.0f && work_memory() < kWorkMemory) more = 1.0f;
    }
    const uint32_t left = s_at.shares ? rd32(self + kLeft) : 0, asked = s_at.shares ? rd32(self + kAsked) : 0;
    int64_t give = 0;
    uint32_t lent = 0;
    if (more > 1.0f && s_at.shares) {
        const int share = (who == gt5_trees_room::kMirror ? 8 : 1) * (vm_base[self + kHalved] ? 2 : 1);
        const int sets = vm_base[self + kSetA] && vm_base[self + kSetB] ? 2 : 1;
        give = (int32_t)left > 0 && left < 0x04000000 ? s_room.give(who, left, share, sets) : 0;
        if (give > 0) lent = (uint32_t)(give * share);   // the game's own division makes `give` of it
        else more = 1.0f;
    }
    uint32_t old = 0, now = 0;
    if (more > 1.0f) {
        const float own = rdf(far_at), most = rdf(self + s_at.view);
        const float f = fminf(own * (who == gt5_trees_room::kRoad ? gt5_trees_road(more) : more), most);
        if (own >= 1.0f && own < 100000.0f && f > own) {
            old = bits(own);
            now = bits(f);
            wr32(far_at, now);
        } else {
            more = 1.0f;
            lent = 0;
        }
    }
    if (lent) wr32(self + kLeft, lent);
    say(self, pass, more);                   // before the call: afterwards the race may be over
    run(ctx);
    if (now && rd32(far_at) == now) wr32(far_at, old);
    if (!s_at.shares) return;
    const uint32_t used = (lent ? lent : left) - rd32(self + kLeft), wanted = rd32(self + kAsked) - asked;
    if (lent) wr32(self + kLeft, left - used);
    s_room.now[who] += wanted;
    static bool raised;                      // in this frame
    static uint32_t raised_half;
    if (raised_half != s_room.half) { raised_half = s_room.half; raised = false; }
    if (now) raised = true;
    if (used == wanted) return;              // every group found its place
    const int was = s_room.top;
    if (now && step < was) s_room.top = step > 1 ? step : 1;
    else if (!pass && raised) s_room.top = 1;
    if (s_room.top != was && s_say.lines < 40) {
        s_say.lines++;
        fprintf(stderr, "[trees] no room for all trees of the %s (%u of %u KB): at most %.0fx the mirrors' distance in this race\n",
                now ? "mirrors" : "view", used / 1024, wanted / 1024, gt5_trees_mirror(s_room.top - 1));
    }
}

void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

void loaded()
{
    s_at = gt5_trees_find();
    if (s_at.opd) s_draw = lifted(gt5_find_rd32(s_at.opd));
    if (!s_draw) {
        fprintf(stderr, "[trees] the trees' draw call isn't as known in this executable: drawn as the game does it\n");
        return;
    }
    ppu_register_function(s_at.opd, wrap_draw);   // the descriptor's own address stands in for its function from here on
    wr32(s_at.opd, s_at.opd);
}

const int s_loaded = (ps3_on_loaded(loaded), 0);

uint32_t branch_to(uint32_t ea)              // where a `b` or `bl` at ea goes
{
    return ea + (uint32_t)((int32_t)(gt5_find_rd32(ea) << 6) >> 6 & ~3);
}

}  // namespace

// gt5_extradetail.cpp: the step it is at. Returns 0 when this executable's trees aren't as known.
extern "C" int gt5_trees_step(int step)
{
    s_step.store(step, std::memory_order_relaxed);
    return s_draw != nullptr;
}

gt5_trees_places gt5_trees_find(void)
{
    gt5_trees_places p = {};
    const auto word = gt5_find_rd32;
    const uint32_t vt = gt5_find_vtable("N8GTCourse13RenderSHBoardE");
    const uint32_t opd = vt ? gt5_find_slot_opd(vt, 0) : 0, first = gt5_find_opd_code(opd);
    if (!first) return p;
    const uint32_t only = gt5_find_word(opd, 0x10000, 0x02000000);   // only this class uses it
    if (!only || gt5_find_word(opd, only + 4, 0x02000000)) return p;
    // It goes on to the drawing: with two calls on 1.00 (one for each set of trees), with one jump on the others.
    uint32_t draw = 0;
    for (uint32_t ea = first; ea < first + 0x48 && !draw; ea += 4)
        if ((word(ea) & 0xFC000002u) == 0x48000000u) draw = branch_to(ea);
    if (!gt5_find_in_code(draw)) return p;
    // cmplwi cr7,rX,4 and a jump by a table right behind the bctr: which picture is drawn.
    uint32_t table = 0, test = 0;
    for (uint32_t ea = draw; ea < draw + 0x300 && !table; ea += 4) {
        if ((word(ea) & 0xFFE0FFFFu) == 0x2B800004u) test = ea;
        if (word(ea) == 0x4E800420u) table = ea + 4;
    }
    if (!table || !test) return p;
    uint32_t to[5];
    for (int i = 0; i < 5; i++) {
        to[i] = table + word(table + 4 * i);
        if (to[i] < table + 20 || to[i] > table + 0x200) return p;
    }
    if (to[2] != to[3] || to[1] == to[2] || to[4] == to[2]) return p;   // both mirrors one way
    // The number that is tested comes from a getter: lwz r9,0(r3); lwz r3,N(r9); extsw r3,r3; blr.
    uint32_t got = test - 4;
    if (((word(test) >> 16) & 31) != 3) {
        const uint32_t move = 0x7C601B78u | ((word(test) >> 16) & 31) << 16;   // mr rX,r3
        while (got > draw && word(got) != move) got -= 4;
    }
    while (got > draw && (word(got) & 0xFC000003u) != 0x48000001u) got -= 4;
    const uint32_t getter = got > draw ? gt5_find_call_target(got) : 0;
    if (!getter || word(getter) != 0x81230000u || (word(getter + 4) & 0xFFFF0000u) != 0x80690000u ||
        word(getter + 8) != 0x7C6307B4u || word(getter + 12) != 0x4E800020u) return p;
    p.pass = word(getter + 4) & 0xFFFFu;
    // Each way loads its distance from the trees' object, the four next to each other.
    uint32_t base = 0, at[5] = {};
    for (int i : {2, 4, 1, 0}) {
        for (uint32_t ea = to[i]; ea < to[i] + 0x40 && !at[i]; ea += 4) {
            const uint32_t w = word(ea);
            if ((w & 0xFC000000u) != 0xC0000000u || (base && ((w >> 16) & 31) != base)) continue;   // lfs fX,N(rY)
            base = (w >> 16) & 31;
            at[i] = w & 0xFFFFu;
        }
    }
    const uint32_t m = at[2];
    if (m < 0x40 || m > 0x60 || (m & 3) || at[4] != m + 4 || at[1] != m - 4 || at[0] != m - 8) return p;
    // 1.00: srawi r21,r21,3; addze r21,r21; lfs f13,0x4C(r30) ...: an eighth of what 0x74(r30) says is left, halved again
    // when 0x80(r30) is set. Each group: 0x70 forward, 0x74 down by what it took; the sum of all goes to 0x7C.
    static const uint32_t eighth[11] = {0x881E0080, 0x7EB51E70, 0x7EB50194, 0xC1BE004C, 0x2F800000, 0x839E0030,
                                        0xEFED0372, 0x3A600000, 0x3BE00001, 0x419E001C, 0xC0021BB4};
    static const uint32_t took[11] = {0x801E0070, 0x7EA3A850, 0x813E0074, 0x3A100001, 0x81610148, 0x7C030214,
                                      0x7D234850, 0x396BFFFF, 0x3A520004, 0x91610148, 0x93E10140};
    static const uint32_t sum[4] = {0x801E007C, 0xE8610150, 0x7C110214, 0x901E007C};
    static const uint32_t all[11] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    int same = 0;
    for (int i = 0; i < 11; i++) same += word(to[2] + 4 * i) == eighth[i];
    if (same == 11) {
        const uint32_t t = gt5_find_pattern(took, all, 11, draw), s = gt5_find_pattern(sum, all, 4, draw);
        if (!t || t > draw + 0x600 || !s || s > draw + 0x600 || m != 0x4C) return p;
        p.shares = true;
    } else {
        // The others: lwz rM,N(rY) before the table, and in the loop lwz r0,N(rY); cmpw cr7,r0,rI; blt or ble: no more
        // groups than the object says.
        bool limit = false;
        for (uint32_t ea = test - 0x40; ea < table && !limit; ea += 4) {
            const uint32_t w = word(ea);
            if ((w & 0xFC1F0000u) != (0x80000000u | base << 16) || (w & 0xFFFFu) < 0x60 || (w & 0xFFFFu) > 0x90) continue;
            for (uint32_t k = table; k < draw + 0xC00 && !limit; k += 4) {
                const uint32_t l = word(k);
                limit = (l & 0xFC00FFFFu) == (0x80000000u | (w & 0xFFFFu)) && (word(k + 4) & 0xFFE007FFu) == 0x7F800000u &&
                        ((word(k + 4) >> 16) & 31) == ((l >> 21) & 31) && ((word(k + 8) & 0xFFFF0003u) == 0x419C0000u ||
                         (word(k + 8) & 0xFFFF0003u) == 0x409D0000u);
            }
        }
        for (uint32_t k = to[2]; k < to[2] + 0x30; k += 4)
            if ((word(k) & 0xFC00FFFFu) == 0x7C001E70u) return p;    // srawi rX,rY,3: shares after all
        if (!limit) return p;
    }
    // The frame's work memory: the first call behind the table with li r4,16 before it takes some, from the memory whose
    // address is in the word lwz r3,N(r9) reads.
    uint32_t take = 0, toc = gt5_find_opd_toc(opd);
    for (uint32_t ea = table; ea < draw + 0x500 && !take; ea += 4)
        if (word(ea) == 0x38800010u)
            for (uint32_t k = ea + 4; k < ea + 20 && !take; k += 4)
                if ((word(k) & 0xFC000003u) == 0x48000001u) take = branch_to(k);
    if (!take) return p;
    if (word(take) == 0xF8410028u) {         // through a TOC-switching stub
        toc += (word(take + 4) << 16) + (uint32_t)(int32_t)(int16_t)word(take + 8);
        take = branch_to(take + 12);
    }
    uint32_t r9 = 0;
    if ((word(take) & 0xFFFF0000u) == 0x3D200000u) r9 = word(take) << 16;
    else if ((word(take) & 0xFFFF0000u) == 0x81220000u) r9 = word(toc + (uint32_t)(int32_t)(int16_t)word(take));
    if (!r9) return p;
    for (uint32_t ea = take + 4; ea < take + 0x20; ea += 4)
        if ((word(ea) & 0xFFFF0000u) == 0x80690000u) {
            const uint32_t inner = gt5_find_call_target(ea + 4);
            // Its function looks at a second memory at +0x18 first, then takes from this one: the way of both is
            // rldicl r0,r9,32,32; cmplw cr7,r3,r0; bge: the address must stay above the upper word.
            bool second = false;
            for (uint32_t k = inner; inner && k < inner + 0x30; k += 4) second |= word(k) == 0xE8030018u;
            if (second) p.memory = r9 + (uint32_t)(int32_t)(int16_t)word(ea);
            break;
        }
    if (p.memory < 0x01000000 || p.memory >= 0x02000000) return p;
    p.view = at[0];
    p.env = at[1];
    p.mirror = m;
    p.road = at[4];
    p.draw = draw;
    p.opd = opd;
    return p;
}
