// What a race shows from its newest step only, above 60 pictures a second: the things at the course (cones, boards) and the
// needles and bars of the race display. Cars and cameras GT5 blends between two of its 60 steps itself (gt5_highfps.cpp gives it
// the right fraction); these it takes as the last step left them, so a cone hit by a car goes on in 60 steps a second next to a
// car that moves smoothly, and the needle of the rev counter too.
//
// Both are kept here as each step leaves them, by the step's number in the game's ring of five (the same numbers the cars'
// states have; the game never writes one the drawing holds), and a picture gets them between the same two steps, with the same
// fraction, as the cars.
//
//   Cones and boards  GTRender::AsyncCourseGadgetRenderer: a step writes 32 bytes a thing (rotation, place, model) into one of
//                     three lists; the drawing asks the list for thing i and gets two addresses. While it draws, it gets the
//                     addresses of a blended one. The lists stay as they are: the next step copies from them what didn't move.
//   The race display  GTRaceDisplay's state: three copies, a block a player's window. A step fills one and hands it over
//                     (hook hud_publish, native/ppu_natives.txt); the drawing swaps it for its own copy, and
//                     GTMENU::mRaceDisplayFace reads the floats from there (gt5_hud.cpp calls gt5_stepblend_hud before it).
//                     Blended: revs, speed, the pedals' bars, boost. The rest stays the newest step's.
//
// Not needed here, looked up in the five executables: a wheel's rolling is drawn from the state's angle and its turning speed
// (InterpolatedSuspensionStatus, slot 8), so it turns the right way at any speed; and the factor for a race in slow motion is
// written once, as 1, when the race is set up.
//
// GT5_STEP_BLEND=0 leaves it out. At 60 pictures a second nothing here does anything. Log: [frame-rate].
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <initializer_list>

#include "gt5_find.h"
#include "gt5_highfps.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" uint32_t gt5_highfps_race(void);      // gt5_highfps.cpp: the race's Organizer, 0 = none yet
extern "C" uint32_t gt5_highfps_pair(void);      // ... the exchange object this picture of the race is blended by, 0 at 60
extern "C" void gt5_hud_each_picture(void);      // gt5_hud.cpp: the race display's update goes through its wrapper

struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

// What the search finds (GT5\linux\test_stepblend.cpp).
extern "C" {
struct gt5_stepblend_places {
    uint32_t write, draw, get;     // descriptors: a step's list is written; the things are drawn; thing i of the list
    uint32_t block, next;          // the race display: a player's block, three of them and four bytes to the next player's
};
int gt5_stepblend_find(gt5_stepblend_places* out);
}

namespace {

// The exchange object: the number a step writes, and the pair a picture is drawn between with its fraction.
const uint32_t kWrite = 0x30, kNewer = 0x34, kOlder = 0x38, kList = 0x80, kFraction = 0x90;
// AsyncCourseGadgetRenderer::Impl: three lists (16 bytes each: +4 begin, +8 end), and which one the step took. Its part the
// drawing asks (count, thing i) is 0x9C further on.
const uint32_t kLists = 0xA0, kTook = 0xD4, kThing = 32, kModel = 0x1C;
const int kSteps = 5, kThings = 1024, kCourses = 2, kPlayers = 4;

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
float rdf(uint32_t ea)
{
    const uint32_t u = rd32(ea);
    float f;
    memcpy(&f, &u, 4);
    return f;
}
void wrf(uint32_t ea, float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    wr32(ea, u);
}
bool guest_ok(uint32_t ea, uint32_t size) { return ea >= 0x10000 && ea < 0xE0000000u - size && !(ea & 3); }

void run(void (*fn)(ppu_context*), ppu_context* ctx)
{
    fn(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
}
void (*lifted(uint32_t code))(ppu_context*)
{
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == code) return function_table[i].func;
    return nullptr;
}

// The pair of this picture. false: the newest step is all there is to show.
struct Pair { uint32_t older, newer; float t; };
bool pair(Pair* p)
{
    const uint32_t m = gt5_highfps_pair();
    if (!m) return false;
    p->older = rd32(m + kOlder);
    p->newer = rd32(m + kNewer);
    p->t = rdf(m + kFraction);
    return p->older < (uint32_t)kSteps && p->newer < (uint32_t)kSteps && p->older != p->newer && p->t >= -1.0f && p->t < 1.0f;
}

// ---- cones and boards ----------------------------------------------------------------------------------------------------

struct Things {
    uint32_t n = 0;                          // 0 = this step wrote none
    uint32_t before = ~0u;                   // the step before it, and whether anything moved since
    bool moved = false;
    unsigned char e[kThings][kThing];        // as the game has them
};
struct Course {
    std::atomic<uint32_t> impl{0};
    std::atomic<Things*> steps{nullptr};     // [kSteps]
    uint32_t last = ~0u;                     // the race's thread: the step written last
};
Course s_course[kCourses];
unsigned s_next_course;                      // the race's thread

gt5_stepblend_places s_at;
void (*s_write)(ppu_context*);
void (*s_draw)(ppu_context*);
void (*s_get)(ppu_context*);
std::atomic<bool> s_in{false};

// While a list is drawn (the drawing thread).
struct Now {
    uint32_t part = 0, place = 0;            // whose thing i is asked for, and where a blended one goes; 0 = as the game has them
    const Things* a = nullptr;
    const Things* b = nullptr;
    float t = 0.0f;
};
PPU_THREAD_LOCAL Now* s_now;

// The race's thread: a step has written its list (r3 = the renderer, r4 = the arguments: the exchange object at +0x30).
void write_things(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3], args = (uint32_t)ctx->gpr[4];
    run(s_write, ctx);
    if (!guest_ok(self, 12) || !guest_ok(args, 0x34)) return;
    const uint32_t impl = rd32(self + 8), m = rd32(args + 0x30);
    if (!guest_ok(impl, 0xE0) || !guest_ok(m, 0x98)) return;
    const uint32_t step = rd32(m + kWrite), list = rd32(m + kList);
    if (step >= (uint32_t)kSteps || list > 2) return;
    Course* c = nullptr;
    for (Course& x : s_course) if (x.impl.load(std::memory_order_relaxed) == impl) c = &x;
    if (!c) {
        c = &s_course[s_next_course++ % kCourses];
        c->impl.store(0, std::memory_order_release);
        c->last = ~0u;
        Things* t = c->steps.load(std::memory_order_relaxed);
        if (!t) c->steps.store(t = new Things[kSteps], std::memory_order_relaxed);
        for (int i = 0; i < kSteps; i++) t[i].n = 0;
        c->impl.store(impl, std::memory_order_release);
    }
    Things* const all = c->steps.load(std::memory_order_relaxed);
    Things& now = all[step];
    now.n = 0;
    const uint32_t v = impl + kLists + 16 * list, begin = rd32(v + 4), end = rd32(v + 8);
    if (rd32(impl + kTook) != list || !guest_ok(begin, 0) || end <= begin || (end - begin) % kThing) { c->last = ~0u; return; }   // it wrote none
    uint32_t n = (end - begin) / kThing;
    if (n > (uint32_t)kThings) n = kThings;
    if (!guest_ok(begin, n * kThing)) { c->last = ~0u; return; }
    memcpy(now.e, vm_base + begin, n * kThing);
    now.before = c->last;
    now.moved = c->last != ~0u && c->last != step && all[c->last].n == n && memcmp(all[c->last].e, now.e, n * kThing) != 0;
    now.n = n;
    c->last = step;
}

// The drawing: the list's things, one after the other, for one pass (r3 = the part of it that draws).
void draw_things(ppu_context* ctx)
{
    const uint32_t impl = (uint32_t)ctx->gpr[3];
    const Course* c = nullptr;
    for (const Course& x : s_course) if (impl && x.impl.load(std::memory_order_acquire) == impl) c = &x;
    Pair p;
    if (!c || !pair(&p)) { run(s_draw, ctx); return; }
    const Things* const all = c->steps.load(std::memory_order_relaxed);
    const Things &a = all[p.older], &b = all[p.newer];
    if (!b.n || a.n != b.n || b.before != p.older || !b.moved) { run(s_draw, ctx); return; }   // nothing moves: as it is
    // Room for one thing in a stack frame of our own, above what the function may use of its caller's frame.
    const uint64_t sp = ctx->gpr[1];
    const uint32_t frame = (uint32_t)sp - 0xA0;
    wr32(frame, 0);
    wr32(frame + 4, (uint32_t)sp);
    Now now;
    now.part = impl + 0x9C;
    now.place = frame + 0x70;
    now.a = &a;
    now.b = &b;
    now.t = p.t;
    Now* const outer = s_now;
    s_now = &now;
    ctx->gpr[1] = frame;
    run(s_draw, ctx);
    ctx->gpr[1] = sp;
    s_now = outer;
}

float be_f(const unsigned char* p)
{
    uint32_t u;
    memcpy(&u, p, 4);
    u = __builtin_bswap32(u);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

// Thing i (r4) of the list, its answer at r5: the model, and the addresses of its rotation (+4) and place (+8).
void get_thing(ppu_context* ctx)
{
    const uint32_t part = (uint32_t)ctx->gpr[3], i = (uint32_t)ctx->gpr[4], out = (uint32_t)ctx->gpr[5];
    run(s_get, ctx);
    const Now* const w = s_now;
    if (!w || part != w->part || i >= w->b->n || !guest_ok(out, 16)) return;
    const unsigned char *a = w->a->e[i], *b = w->b->e[i];
    if (memcmp(a, b, kThing) == 0 || memcmp(a + kModel, b + kModel, 2) != 0) return;
    gt5hf::Pose x, y;
    double far2 = 0.0;
    for (int k = 0; k < 4; k++) { x.q[k] = be_f(a + 4 * k); y.q[k] = be_f(b + 4 * k); }
    for (int k = 0; k < 3; k++) {
        x.p[k] = be_f(a + 16 + 4 * k);
        y.p[k] = be_f(b + 16 + 4 * k);
        far2 += ((double)y.p[k] - x.p[k]) * ((double)y.p[k] - x.p[k]);
    }
    if (!(far2 < 5.0 * 5.0)) return;               // put back in its place: nothing in between
    const gt5hf::Pose r = gt5hf::between(x, y, w->t);
    memcpy(vm_base + w->place, b, kThing);
    for (int k = 0; k < 4; k++) wrf(w->place + 4 * k, r.q[k]);
    for (int k = 0; k < 3; k++) wrf(w->place + 16 + 4 * k, r.p[k]);
    wr32(out + 4, w->place);
    wr32(out + 8, w->place + 16);
}

// ---- the race display ----------------------------------------------------------------------------------------------------

const uint32_t kField[] = {0x08, 0x14, 0x1C, 0x20, 0x24, 0x2C};    // revs, speed, throttle, brake, handbrake, boost
const int kFields = (int)(sizeof kField / sizeof *kField);
struct Dials { uint32_t state = 0; int players = 0; float v[kPlayers][kFields]; };
Dials s_dials[kSteps];

uint32_t block(uint32_t state, int copy, int player) { return state + 0x44 + (uint32_t)copy * s_at.block + (uint32_t)player * s_at.next; }

}  // namespace

// The race's thread: the state is about to be handed over (r3 = it; +1 which copy was written, +3 how many players' windows).
extern "C" int gt5_pre_hud_publish(ppu_context* ctx)
{
    const uint32_t state = (uint32_t)ctx->gpr[3], org = gt5_highfps_race();
    if (!s_in.load(std::memory_order_relaxed) || !s_at.block || !org || !guest_ok(state, 0x2000)) return 0;
    const uint32_t step = rd32(org + 0xA8 + kWrite);
    const int copy = (signed char)vm_base[state + 1], players = (signed char)vm_base[state + 3];
    if (step >= (uint32_t)kSteps || copy < 0 || copy > 2) return 0;
    Dials& d = s_dials[step];
    d.state = state;
    d.players = players < 0 ? 0 : players > kPlayers ? kPlayers : players;
    for (int p = 0; p < d.players; p++)
        for (int f = 0; f < kFields; f++) d.v[p][f] = rdf(block(state, copy, p) + kField[f]);
    return 0;
}

extern "C" void gt5_hook_hud_publish(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}    // nothing to do after it

// The drawing thread: the race display is about to be brought up to date from this state (its own copy: +0).
extern "C" void gt5_stepblend_hud(uint32_t state)
{
    Pair p;
    if (!s_in.load(std::memory_order_relaxed) || !s_at.block || !pair(&p) || !guest_ok(state, 0x2000)) return;
    const Dials &a = s_dials[p.older], &b = s_dials[p.newer];
    if (a.state != state || b.state != state || a.players != b.players) return;
    const int copy = (signed char)vm_base[state];
    if (copy < 0 || copy > 2) return;
    const float t = p.t > 0.0f ? p.t : 0.0f;
    for (int k = 0; k < b.players; k++)
        for (int f = 0; f < kFields; f++) {
            const float v = a.v[k][f] + (b.v[k][f] - a.v[k][f]) * t;
            if (v - v == 0.0f) wrf(block(state, copy, k) + kField[f], v);    // (a number)
        }
}

// ---- start ---------------------------------------------------------------------------------------------------------------

// Reads the executable only. Bit 0: the things at the course, bit 1: the race display's blocks.
extern "C" int gt5_stepblend_find(gt5_stepblend_places* out)
{
    gt5_stepblend_places p;
    memset(&p, 0, sizeof p);
    int found = 0;
    auto uses = [](uint32_t opd) {
        const gt5_find_segs* s = gt5_find_segments();
        int n = 0;
        for (uint32_t a = opd ? gt5_find_word(opd, s->data_lo, s->data_hi) : 0; a; a = gt5_find_word(opd, a + 4, s->data_hi)) n++;
        return n;
    };
    const uint32_t outer = gt5_find_vtable("N8GTRender25AsyncCourseGadgetRendererE");
    const uint32_t impl = gt5_find_vtable("N8GTRender25AsyncCourseGadgetRenderer4ImplE");
    // "thing i": the same 23 instructions in every version, with every offset used here; one descriptor, one class.
    static const uint32_t kGet[] = {0x3863FF64, 0x48000004, 0x812300D8, 0x7C6B1B78, 0x54842834, 0x55292036, 0x38000000, 0x392900A0,
                                    0x38600001, 0x7D2907B4, 0x7D6B4A14, 0x814B0004, 0x7D4A2214, 0x79490020, 0x390A0010, 0xA169001C,
                                    0x9005000C, 0xB1650000, 0xB0050002, 0x91050008, 0x91450004, 0x4E800020};
    uint32_t mask[22], at[2] = {0, 0};
    for (uint32_t& m : mask) m = ~0u;
    if (outer && impl && gt5_find_pattern_all(kGet, mask, 22, at, 2) == 1) {
        // the descriptors: of the function that draws (the part's first), of the one that writes (the outer class', slot 7)
        p.draw = gt5_find_slot_opd(impl, 0);
        p.write = gt5_find_slot_opd(outer, 7);
        const gt5_find_segs* s = gt5_find_segments();
        for (uint32_t a = gt5_find_word(at[0], s->data_lo, s->data_hi); a && !p.get; a = gt5_find_word(at[0], a + 4, s->data_hi))
            if (uses(a) == 1) p.get = a;
        // The writer: takes the exchange object from +0x30 of its arguments, and the ring at +0xD0.
        const uint32_t c = gt5_find_opd_code(p.write);
        bool args = false, ring = false, own = false;
        for (uint32_t k = 0; c && k < 72; k++) {
            const uint32_t w = gt5_find_rd32(c + 4 * k);
            args |= (w & 0xFC00FFFFu) == 0x80000030u;
            ring |= (w & 0xFC00FFFFu) == 0x380000D0u;
            own |= (w & 0xFC00FFFFu) == 0x80000008u || (w & 0xFC00FFFFu) == 0x84000008u;
        }
        if (args && ring && own && p.get && uses(p.write) == 1 && uses(p.draw) == 2 && gt5_find_opd_code(p.draw)) found |= 1;
    }
    if (!(found & 1)) p.write = p.draw = p.get = 0;
    // The race display: "player r4's block" in the copy the drawing reads (+0) and in the one a step writes (+1):
    // mulli r4,r4,NEXT ... lbz of the copy's number ... addi r3,r3,0x44 / clrldi / blr, both with the same NEXT = 3 * BLOCK + 4.
    const gt5_find_segs* s = gt5_find_segments();
    uint32_t next[2] = {0, 0};
    int n[2] = {0, 0};
    for (uint32_t a = s->code_lo; a + 72 < s->code_hi; a += 4) {
        const uint32_t w = gt5_find_rd32(a);
        if (w >> 16 != 0x1C84u) continue;
        int which = -1;
        for (uint32_t k = 1; k < 16; k++) {
            const uint32_t x = gt5_find_rd32(a + 4 * k);
            if (x == 0x4E800020u) break;
            if ((x & 0xFC1FFFFEu) == 0x88090000u) which = (int)(x & 1u);
            if (x == 0x38630044u && gt5_find_rd32(a + 4 * k + 4) == 0x78630020u && gt5_find_rd32(a + 4 * k + 8) == 0x4E800020u && which >= 0) {
                n[which]++;
                next[which] = w & 0xFFFFu;
            }
        }
    }
    if (n[0] == 1 && n[1] == 1 && next[0] == next[1] && next[0] % 3 == 1 && next[0] > 0x300 && next[0] < 0x1000) {
        p.next = next[0];
        p.block = (next[0] - 4) / 3;
        found |= 2;
    }
    *out = p;
    return found;
}

// Called by gt5_highfps.cpp when pictures above 60 are put in for the first time.
extern "C" void gt5_stepblend_start(void)
{
    static bool done;
    if (done) return;
    done = true;
    const char* e = getenv("GT5_STEP_BLEND");
    if (e && *e == '0') {
        fprintf(stderr, "[frame-rate] cones, boards and the race display's needles stay at the race's 60 steps (GT5_STEP_BLEND=0)\n");
        return;
    }
    int found = gt5_stepblend_find(&s_at);
    if (found & 1) {
        s_write = lifted(gt5_find_opd_code(s_at.write));
        s_draw = lifted(gt5_find_opd_code(s_at.draw));
        s_get = lifted(gt5_find_opd_code(s_at.get));
        if (s_write && s_draw && s_get) {
            ppu_register_function(s_at.write, write_things);
            ppu_register_function(s_at.draw, draw_things);
            ppu_register_function(s_at.get, get_thing);
            for (const uint32_t o : {s_at.get, s_at.draw, s_at.write}) wr32(o, o);
        } else found &= ~1;
    }
    s_in.store(true, std::memory_order_release);
    if (found & 2) gt5_hud_each_picture();
    fprintf(stderr, "[frame-rate] between the race's steps as well: cones and boards %s, the race display's needles %s\n",
            found & 1 ? "yes" : "no (not as expected in this game version)", found & 2 ? "yes" : "no (not as expected in this game version)");
}
