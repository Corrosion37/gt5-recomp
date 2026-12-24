// gt5_moves.cpp -- what moves in a race, step by step, for the renderer (libs/video/rsx_moves.h in the runtime).
//
// GT5's race thread hands a state over 59.94 times a second; the drawing thread shows what lies between the last two. Here the
// same states are handed to the renderer as well, the moment the race thread hands them over and without the drawing thread: each
// camera, each car, each of its wheels, as a rotation and a place. So the renderer can bring a finished picture's draws to another
// moment by itself. Off until somebody asks (rsx_moves_want, or RSX_MOVES=1): one load in each of the places below then.
//
// Where the states are isn't written down here, it is learnt, the same way in every version: the drawing thread gives each thing's
// blended status the addresses of two of its five states, and the exchange object says which two numbers those are. Two such
// pairs that agree give where state 0 is and how far apart they are. (Read on 2.11: a car's at car + 0x790, 0xDF0 apart, wheels
// from +0x110, 0xA0 apart; a camera's at +0x20, 0xF0 apart.) A state is final when it is handed over, and the race thread never
// writes one that may still be read; this runs on that thread, right after the hand-over.
//
// Every state of these classes begins alike (GTEngine's base for things that move): rotation x y z w, place at +0x10, speed at
// +0x20, turning speed at +0x30. A wheel's is about its own x axis only. Whether it means what its name says is checked while
// the car is slow: there the wheel's rotation itself tells how far it has turned. Until that agrees the entry says "not known".
//
// Called from gt5_highfps.cpp, whose wrappers are at all the right places: gt5_moves_step after a hand-over (the race's thread);
// gt5_moves_car, gt5_moves_camera and gt5_moves_end while a picture is made (the drawing thread).
#include <atomic>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gt5_highfps.h"
#include "gt5_moves.h"
#include "rsx_moves.h"

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#define MV_PAUSE() _mm_pause()
#else
#define MV_PAUSE() ((void)0)
#endif

extern "C" unsigned char* vm_base;
extern "C" unsigned long long cellGcm_clock_us(void);
extern "C" unsigned cellGcm_flip_request_count(void);    // cellGcmSys.c

namespace {

const int kThings = 48;                    // 32 cars, the cameras of two players, some room
const double kKeepUs = 100000.0;           // a thing not set up for a picture for this long isn't there any more

uint32_t rd32(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
float rdf(uint32_t ea) { const uint32_t u = rd32(ea); float f; memcpy(&f, &u, 4); return f; }
bool guest_ok(uint32_t ea, uint32_t len) { return ea >= 0x10000u && !(ea & 3) && ea + len > ea && ea + len <= 0xD0000000u; }

struct Thing {
    uint32_t id = 0;                       // 0: this place is free
    uint8_t kind = 0;
    int pairs = 0;                         // different pairs of states that agreed about the two numbers below
    uint32_t zero = 0, apart = 0;          // state 0's address, the distance to the next
    uint32_t last_older = 9, last_newer = 9;
    int32_t wheel[4] = {0, 0, 0, 0};       // a wheel's state in the car's, 0 = not known
    double seen = 0.0;
};

std::atomic_flag s_lock = ATOMIC_FLAG_INIT;
struct Lock {
    Lock() { while (s_lock.test_and_set(std::memory_order_acquire)) MV_PAUSE(); }
    ~Lock() { s_lock.clear(std::memory_order_release); }
};
Thing s_thing[kThings];                    // under the lock
int64_t s_step_of[2][5];                   // under the lock: which step of the record each exchange object's state number is

// The race's thread only.
gt5hf::Jumps s_jumps;
struct Was { uint32_t id = 0; int64_t step = 0; gt5hf::Pose pose; gt5hf::Pose wheel[4]; float spin[4]; } s_was[kThings];
struct Spin { unsigned same = 0, against = 0, other = 0; int sign = 0; } s_spin;
bool s_said;

// The drawing thread only.
double s_a;                                // how far this picture is between its two states, as the game's own statuses say
bool s_a_camera, s_a_known;

// Two states of a thing and their numbers.
void learn(uint32_t id, uint8_t kind, uint32_t older, uint32_t newer, uint32_t n_older, uint32_t n_newer, const int32_t* wheel)
{
    const double now = (double)cellGcm_clock_us();
    Lock lock;
    Thing* t = nullptr;
    Thing* room = nullptr;
    for (Thing& x : s_thing) {
        if (x.id == id && x.kind == kind) { t = &x; break; }
        if (!room && (!x.id || now - x.seen > kKeepUs)) room = &x;
    }
    if (!t) {
        if (!room) return;
        t = room;
        *t = Thing();
        t->id = id;
        t->kind = kind;
    }
    if (now - t->seen > kKeepUs) t->pairs = 0;                       // it may be another one at the old place
    t->seen = now;
    if (older == newer || n_older == n_newer || n_older > 4 || n_newer > 4) return;
    const int64_t d = (int64_t)newer - older, n = (int64_t)n_newer - n_older;
    if (d % n || d / n < 0x40 || d / n > 0x10000) { t->pairs = 0; return; }
    const uint32_t apart = (uint32_t)(d / n), zero = older - n_older * apart;
    if (zero != t->zero || apart != t->apart) { t->pairs = 0; t->zero = zero; t->apart = apart; }
    if (t->pairs && n_older == t->last_older && n_newer == t->last_newer) return;     // the same pair again says nothing new
    t->last_older = n_older;
    t->last_newer = n_newer;
    if (t->pairs < 100) t->pairs++;
    for (int i = 0; i < 4; i++) t->wheel[i] = wheel ? wheel[i] : 0;
}

bool rd_pose(uint32_t ea, gt5hf::Pose* p)
{
    double len = 0.0;
    for (int i = 0; i < 4; i++) { p->q[i] = rdf(ea + 4 * i); len += (double)p->q[i] * p->q[i]; }
    for (int i = 0; i < 3; i++) p->p[i] = rdf(ea + 16 + 4 * i);
    return len > 0.8 && len < 1.25 && fabs(p->p[0]) < 1e6 && fabs(p->p[1]) < 1e6 && fabs(p->p[2]) < 1e6;
}

void put(rsx_move* m, uint32_t id, uint8_t kind, uint8_t part, const gt5hf::Pose& p, bool cut, float spin)
{
    m->id = id;
    m->kind = kind;
    m->part = part;
    m->cut = cut;
    m->zero = 0;
    memcpy(m->q, p.q, sizeof m->q);
    memcpy(m->p, p.p, sizeof m->p);
    m->spin = spin;
}

// How far a wheel turned about its own x axis from one state to the next, against what its speed says.
void look_at_spin(const gt5hf::Pose& a, const gt5hf::Pose& b, double should)
{
    if (s_spin.sign || fabs(should) < 0.1 || fabs(should) > 1.2) return;
    const double qa[4] = {-a.q[0], -a.q[1], -a.q[2], a.q[3]}, qb[4] = {b.q[0], b.q[1], b.q[2], b.q[3]};
    double rel[4];
    rsx_moves_qmul(qa, qb, rel);
    const double s = rel[3] < 0.0 ? -1.0 : 1.0, ratio = 2.0 * atan2(s * rel[0], s * rel[3]) / should;
    if (ratio > 0.8 && ratio < 1.25) s_spin.same++;
    else if (ratio < -0.8 && ratio > -1.25) s_spin.against++;
    else s_spin.other++;
    const unsigned n = s_spin.same + s_spin.against + s_spin.other;
    if (n < 200) return;
    if (s_spin.same > n * 9 / 10) s_spin.sign = 1;
    else if (s_spin.against > n * 9 / 10) s_spin.sign = -1;
    if (s_spin.sign || n >= 20000)
        fprintf(stderr, "[moves] a wheel's turning speed %s (%u the same way, %u against it, %u neither)\n",
                s_spin.sign > 0 ? "is as its rotation says" : s_spin.sign < 0 ? "is the other way round, turned over" : "doesn't fit its rotation: not used",
                s_spin.same, s_spin.against, s_spin.other);
    if (!s_spin.sign) s_spin = Spin();
}

}  // namespace

extern "C" int gt5_moves_on(void) { return rsx_moves_on(); }

// The race's thread has just handed a state over (org: the Organizer; now0, now1: the latest number of its two exchange objects:
// the first counts steps that moved the race, cars follow it; the second every pass, cameras follow it).
extern "C" void gt5_moves_step(uint32_t now0, uint32_t now1, double t_us, double period_us)
{
    if (!rsx_moves_on() || now0 > 4 || now1 > 4) return;
    static Thing here[kThings];
    static rsx_move m[RSX_MOVES_MOST];
    {
        const double now = (double)cellGcm_clock_us();
        Lock lock;
        for (int i = 0; i < kThings; i++) {
            here[i] = s_thing[i];
            if (now - here[i].seen > kKeepUs || here[i].pairs < 2) here[i].id = 0;
        }
    }
    int n = 0, cars = 0;
    static int64_t s_step;                                               // the last step's number in the record
    const int64_t step = s_step + 1;
    static uint32_t s_now0 = 9;
    const bool stands = now0 == s_now0;                                  // a pause: the cars' state is the one from before
    s_now0 = now0;
    for (int kind = RSX_MOVE_CAMERA; kind <= RSX_MOVE_CAR; kind++) for (int i = 0; i < kThings; i++) {
        const Thing& t = here[i];
        if (!t.id || t.kind != kind) continue;
        const uint32_t at = t.zero + t.apart * (kind == RSX_MOVE_CAR ? now0 : now1);
        gt5hf::Pose p;
        if (!guest_ok(at, 0x40) || !rd_pose(at, &p) || n >= RSX_MOVES_MOST) continue;
        Was& w = s_was[i];
        const bool goes_on = w.id == t.id && w.step == step - 1;
        const bool cut = !goes_on || (!(stands && kind == RSX_MOVE_CAR) && s_jumps.jump(t.id, w.pose, p));
        put(&m[n++], t.id, (uint8_t)kind, 0, p, cut, 0.0f);
        if (kind == RSX_MOVE_CAR) {
            cars++;
            for (int k = 0; k < 4 && n < RSX_MOVES_MOST; k++) {
                gt5hf::Pose q;
                const uint32_t wheel = at + (uint32_t)t.wheel[k];
                if (!t.wheel[k] || !guest_ok(wheel, 0x40) || !rd_pose(wheel, &q)) break;
                const float spin = rdf(wheel + 0x30);
                if (!cut && !stands) look_at_spin(w.wheel[k], q, 0.5 * ((double)w.spin[k] + spin) * period_us * 1e-6);
                put(&m[n++], t.id, RSX_MOVE_WHEEL, (uint8_t)k, q, cut, stands ? 0.0f : (float)s_spin.sign * spin);
                w.wheel[k] = q;
                w.spin[k] = spin;
            }
        }
        w.id = t.id;
        w.pose = p;
        w.step = step;
    }
    const int64_t number = s_step = rsx_moves_step(t_us, period_us, m, n);
    {
        Lock lock;
        s_step_of[0][now0] = s_step_of[1][now1] = number;
    }
    if (!s_said && cars) {
        s_said = true;
        for (int i = 0; i < kThings; i++) if (here[i].id && here[i].kind == RSX_MOVE_CAR) {
            fprintf(stderr, "[moves] each step of the race is handed to the renderer: %d things (%d cars; their states 0x%X apart, a wheel at +0x%X)\n",
                    n, cars, here[i].apart, here[i].wheel[0]);
            break;
        }
    }
}

// The drawing thread: a car's blended status has just been set up. older, newer: its two states; wheels: each one's older state.
extern "C" void gt5_moves_car(uint32_t car, uint32_t status, uint32_t n_older, uint32_t n_newer)
{
    if (!rsx_moves_on() || !guest_ok(status, 0x100)) return;
    const uint32_t older = rd32(status + 16), newer = rd32(status + 20);
    int32_t wheel[4];
    for (uint32_t i = 0; i < 4; i++) {
        wheel[i] = (int32_t)(rd32(status + 0x20 + 28 * i + 4) - older);
        // The same place in both states, and inside of one.
        if (wheel[i] <= 0 || wheel[i] > 0x4000 || (int32_t)(rd32(status + 0x20 + 28 * i + 8) - newer) != wheel[i]) wheel[i] = 0;
    }
    learn(car, RSX_MOVE_CAR, older, newer, n_older, n_newer, wheel);
    if (!s_a_camera) { s_a = rdf(status + 28); s_a_known = true; }
}

// ... and a camera's is about to be used.
extern "C" void gt5_moves_camera(uint32_t status, uint32_t n_older, uint32_t n_newer)
{
    if (!rsx_moves_on() || !guest_ok(status, 20)) return;
    learn(status, RSX_MOVE_CAMERA, rd32(status + 4), rd32(status + 8), n_older, n_newer, nullptr);
    s_a = rdf(status + 16);      // rather than a car's: in a pause the cars stand at the end of their last step, the camera goes on
    s_a_camera = s_a_known = true;
}

// A picture is finished on the drawing thread: its flip request comes next. n: the numbers of the two states it was made from.
extern "C" void gt5_moves_end(uint32_t n_older, uint32_t n_newer)
{
    const bool known = s_a_known;
    s_a_camera = s_a_known = false;
    if (!rsx_moves_on() || !known || n_older > 4 || n_newer > 4) return;
    int64_t older, newer;
    {
        Lock lock;
        older = s_step_of[1][n_older];
        newer = s_step_of[1][n_newer];
    }
    if (!older || !newer) return;
    rsx_moves_picture(older, newer, (float)s_a, cellGcm_flip_request_count() + 1u);
}
