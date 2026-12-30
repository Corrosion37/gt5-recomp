// gt5_drivers.cpp -- the pose of a driver nobody sees, ten times a second instead of in every picture.
//
// GT5 works out the pose of every car's driver (head, arms, hands on the wheel) in every picture: a job of 0.13 to 0.19 ms a
// car (computeBrain; players' logs, 2.11, 12 and 16 cars) and, before it, some fifty questions to the car on the thread that
// draws. The figure itself is drawn only where it is large enough and in the picture, a mirror, a reflection or a shadow: each
// pass tests that with the car's place in this picture before anything of the figure is touched.
//
// The pose is only there for the drawing: the job writes to memory of the figure's own, which nothing but its drawing reads.
// So a figure that no pass has let through its test for two seconds gets a new pose ten times a second. Left out is the whole
// call, as if the car had no driver to move in this picture.
//
// A pose is 65 matrices in the world's coordinates, so an old one stands behind its car. When a pass lets a figure through,
// the matrices it is about to use are moved along first, as one rigid whole: from where the driver's body was when they were
// made to where it is in this picture. Both come from the driver's status that the job itself works from: a rotation and a
// place, blended between two steps of the race as the car's own are. So a figure is always there and always in its car; what
// can be old, by a tenth of a second and for one picture, is how its head and hands are held. (Where the job of the last pose
// still runs, the game draws the one before it, where the car was a picture ago: that one is moved along too.)
//
// A figure whose place in memory isn't the one written down here would never be found when it is drawn, and would count as
// unseen in full view. So the places are checked against the game's own code at the start, and one that is drawn from elsewhere
// in an object of ours, or with a pose that isn't one of its two, ends the leaving out for good; the log says so.
//
// The status is read, not asked: InterpolatedCarDriverStatus, by its class name, the same layout in all five versions. With
// another kind of status, or one that doesn't hold together (the head must keep its place against the body), every pose is
// worked out as before. The matrices the job makes are looked at too: if they don't keep their place against that body,
// nothing is left out any more, and the log says so.
//
//   GT5_DRIVER_SKIP=0   every driver's pose in every picture, as before
//
// The log says after 10,000 poses, and ever more rarely after that, how many were worked out and how far a figure was from
// where moving it along would have put it.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>
#include <chrono>

#include "ppu_context.h"
#include "gt5_find.h"

extern "C" uint8_t* vm_base;
extern "C" int ps3_ab_on(const char* what);           // sys_ppu_thread.c: PS3_AB_PERIOD tests
extern "C" void gt5_highfps_driver(uint32_t status);  // gt5_highfps.cpp: two states that are not one movement [highfps]
#ifdef GT5_DRIVERS_TEST
extern "C" double gt5_drivers_test_now(void);         // the test's own clock
#endif

namespace {

constexpr double kEvery = 0.1;                        // seconds between the poses of a driver nobody sees
constexpr double kSeen = 2.0;                         // seconds a driver counts as seen after the last drawing
constexpr int kBones = 65;                            // matrices of a pose, in every version (its last use tests against 0x40)

bool on()
{
    static const bool v = [] {
        const char* const e = getenv("GT5_DRIVER_SKIP");
        const bool y = !(e && *e == '0');
        if (!y) fprintf(stderr, "[drivers] off (GT5_DRIVER_SKIP=0)\n");
        return y;
    }();
    return v;
}

double now()
{
#ifdef GT5_DRIVERS_TEST
    return gt5_drivers_test_now();
#else
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
#endif
}

uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + a, &v, 4); }
float rdf(uint32_t a) { const uint32_t u = rd32(a); float f; memcpy(&f, &u, 4); return f; }
void wrf(uint32_t a, double v) { const float f = (float)v; uint32_t u; memcpy(&u, &f, 4); wr32(a, u); }
bool in_ram(uint32_t a, uint32_t n) { return a >= 0x10000u && a < 0xD0000000u && n <= 0xD0000000u - a; }

std::atomic<bool> s_loose{false};                     // something isn't as it should be: nothing is left out any more
void all_from_now(const char* why)
{
    if (!s_loose.exchange(true)) fprintf(stderr, "[drivers] %s: every pose in every picture from now on\n", why);
}

// Where things are in a CarDriverRenderObj. +0x14, +0x18: which of its two buffers each person's newest pose is in, -1 = none
// yet. Its two people are at +0x20 and +0x20 + step; `poses`: the two buffers' addresses in a person, 8 apart; `driving`:
// which of the two the first status is for (it isn't always the first: left and right hand drive).
// pose: the game's function for a pose, whose loop over the two people says step and driving itself; looked at once.
struct Layout { int release; uint32_t step, poses, driving, pose, words; };
const Layout* layout()
{
    static const Layout kAll[] = {
        {GT5_REL_EU100, 0x4620, 0x30CC, 0x8E64, 0x002C52E0, 240}, {GT5_REL_AS100, 0x4620, 0x30CC, 0x8E64, 0x002C52E4, 240},
        {GT5_REL_AS201, 0x2AF0, 0x159C, 0x5804, 0x0031E1FC, 232},
        {GT5_REL_211, 0x2B70, 0x1614, 0x5904, 0x00276E94, 208}, {GT5_REL_217, 0x2B70, 0x1614, 0x5904, 0x00276FF4, 208},
        {GT5_REL_JP211, 0x2B70, 0x1614, 0x5904, 0x00276E94 - GT5_JP211_BACK, 208}};
    static const Layout* const l = [] () -> const Layout* {
        const int release = gt5_find_release();
        for (const Layout& x : kAll) {
            if (x.release != release) continue;
            int steps = 0, others = 0, driving = 0;
            for (uint32_t i = 0; i < x.words; i++) {
                const uint32_t w = rd32(x.pose + 4 * i), at = w & 0xFFFFu;
                if (w >> 26 == 14 && (w >> 21 & 31) == (w >> 16 & 31) && at > 0x1000 && at < 0x8000) (at == x.step ? steps : others)++;   // addi r, r, n
                if (w >> 16 == 0x8010u || w >> 16 == 0x8009u) driving += at == (x.driving & 0xFFFFu);                                    // lwz r0, n(r16 or r9)
            }
            if (steps >= 3 && !others && driving == 1) return &x;
        }
        fprintf(stderr, "[drivers] not as expected in this game version: every pose in every picture, as before\n");
        return nullptr;
    }();
    return l;
}
uint32_t status_vt()
{
    static const uint32_t v = [] { const uint32_t t = gt5_find_vtable("N8GTEngine27InterpolatedCarDriverStatusE"); return t ? t + 8 : 0; }();
    return v;
}

// ---- where a body is ------------------------------------------------------------------------------------------------------

struct Place {
    double r[9], p[3];                                // columns: the body's own axes in the world; where it stands
    double head[3];                                   // the first point of its status (what the passes test), seen from it
};

// From the status a car's driver has in this picture: at +0x18 what the pose is made from: the older state's address at +4,
// the newer's at +8, how far it is from one to the other at +0x10. A state: rotation x y z w, place, then the points.
bool blended(uint32_t status) { return status && status_vt() && in_ram(status, 0x30) && rd32(status) == status_vt(); }
bool place_of(uint32_t status, Place* o)
{
    if (!blended(status)) return false;
    const uint32_t a = rd32(status + 0x1C), b = rd32(status + 0x20);
    const double t = rdf(status + 0x28);
    if (!in_ram(a, 0x28) || !in_ram(b, 0x28) || !(t >= -1.5 && t <= 1.5)) return false;
    double q[4], dot = 0.0, len = 0.0, head[3], d2 = 0.0;
    for (int i = 0; i < 4; i++) dot += (double)rdf(a + 4 * i) * rdf(b + 4 * i);
    for (int i = 0; i < 4; i++) { q[i] = (1.0 - t) * rdf(a + 4 * i) + (dot < 0.0 ? -t : t) * rdf(b + 4 * i); len += q[i] * q[i]; }
    if (!(len > 0.8 && len < 1.25)) return false;
    for (int i = 0; i < 4; i++) q[i] /= sqrt(len);
    for (int i = 0; i < 3; i++) {
        o->p[i] = (1.0 - t) * rdf(a + 0x10 + 4 * i) + t * rdf(b + 0x10 + 4 * i);
        head[i] = (1.0 - t) * rdf(a + 0x1C + 4 * i) + t * rdf(b + 0x1C + 4 * i) - o->p[i];
        d2 += head[i] * head[i];
    }
    if (!(d2 < 25.0)) return false;                   // (also a number that isn't one)
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    const double m[9] = {1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w),
                         2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w),
                         2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)};
    memcpy(o->r, m, sizeof m);
    for (int i = 0; i < 3; i++) o->head[i] = m[3 * i] * head[0] + m[3 * i + 1] * head[1] + m[3 * i + 2] * head[2];
    return true;
}
bool same_body(const Place& a, const Place& b)        // the head keeps its place in the car, or this isn't what it is taken for
{
    double d = 0.0;
    for (int i = 0; i < 3; i++) d += (a.head[i] - b.head[i]) * (a.head[i] - b.head[i]);
    return d < 0.2 * 0.2;
}

// A pose's matrices: four columns of four floats, the fourth the place. From `from` to `to`, as a rigid whole.
void move(uint32_t pose, const Place& from, const Place& to)
{
    double r[9], d[3];                                // r = to.r * transposed(from.r), columns
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++)
        r[3 * c + k] = to.r[k] * from.r[c] + to.r[3 + k] * from.r[3 + c] + to.r[6 + k] * from.r[6 + c];
    for (int b = 0; b < kBones; b++) for (int c = 0; c < 4; c++) {
        const uint32_t at = pose + 64u * (uint32_t)b + 16u * (uint32_t)c;
        double v[3] = {rdf(at), rdf(at + 4), rdf(at + 8)};
        if (c == 3) for (int k = 0; k < 3; k++) v[k] -= from.p[k];
        for (int k = 0; k < 3; k++) d[k] = r[k] * v[0] + r[3 + k] * v[1] + r[6 + k] * v[2] + (c == 3 ? to.p[k] : 0.0);
        for (int k = 0; k < 3; k++) wrf(at + 4 * (uint32_t)k, d[k]);
    }
}

// ---- the figures ------------------------------------------------------------------------------------------------------------

struct Pose { bool known = false; Place at; };        // where the body was when this buffer's pose was made (or moved to since)
struct Figure {
    std::atomic<uint32_t> obj{0};                     // the game's CarDriverRenderObj
    std::atomic<double> seen{0.0}, called{0.0};       // the last drawing, the last call for its pose
    double posed = 0.0;                               // the last pose worked out
    uint32_t who = 0;                                 // which of its two people had somebody to follow then, and which drives
    bool here_known = false;
    Place here;                                       // where the body is in this picture
    Pose pose[2][2];                                  // of the first and the second person, in each one's two buffers
    bool root_known[2] = {false, false};
    double root[2][3], root_t[2] = {0.0, 0.0};        // where the pose's first matrix was, seen from the body
};
constexpr uint32_t N = 64, kProbe = 16;
Figure s_fig[N];
std::atomic<uint64_t> s_calls{0}, s_posed{0}, s_say{10000}, s_moved{0};
uint64_t s_checked, s_bad;                            // the drawing thread's own
double s_worst;

uint32_t place(uint32_t obj) { return (obj >> 4) * 2654435761u >> 26; }

Figure* find(uint32_t obj)
{
    for (uint32_t k = 0, h = place(obj); k < kProbe; k++) {
        Figure& f = s_fig[(h + k) & (N - 1)];
        if (f.obj.load(std::memory_order_acquire) == obj) return &f;
    }
    return nullptr;
}

void forget(Figure& f)
{
    f.here_known = false;
    for (auto& p : f.pose) p[0].known = p[1].known = false;
    f.root_known[0] = f.root_known[1] = false;
}

Figure* take(uint32_t obj, double t)                  // a place for a new one: free, or not called for in five seconds
{
    for (uint32_t k = 0, h = place(obj); k < kProbe; k++) {
        Figure& f = s_fig[(h + k) & (N - 1)];
        uint32_t was = f.obj.load(std::memory_order_acquire);
        if ((was == 0 || t - f.called.load(std::memory_order_relaxed) > 5.0) && f.obj.compare_exchange_strong(was, obj)) {
            f.seen.store(t, std::memory_order_relaxed);
            f.called.store(t, std::memory_order_relaxed);
            f.who = ~0u;
            forget(f);
            return &f;
        }
    }
    return nullptr;
}

int newest(uint32_t obj, int person) { return (int)rd32(obj + 0x14 + 4 * (uint32_t)person); }

bool leave_out(uint32_t obj, uint32_t first, uint32_t second)
{
    const Layout* const l = layout();
    if (!l || !in_ram(obj, 0xA000)) return false;
    const double t = now();
    Figure* f = find(obj);
    if (!f && !(f = take(obj, t))) return false;
    const bool stopped = t - f->called.load(std::memory_order_relaxed) > 1.0;   // a loading screen, a pause: seen, to be safe
    f->called.store(t, std::memory_order_relaxed);
    if (stopped) f->seen.store(t, std::memory_order_relaxed);
    const int n[2] = {newest(obj, 0), newest(obj, 1)};
    const uint32_t who = (first ? 1u : 0u) | (second ? 2u : 0u) | rd32(obj + l->driving) << 2;
    if (who != f->who || (n[0] < 0 && n[1] < 0)) forget(*f);                     // somebody else, or a new figure at an old place
    const uint32_t from = first ? first : second;
    f->here_known = place_of(from, &f->here);
    bool can = f->here_known && who == f->who && !s_loose.load(std::memory_order_relaxed);
    for (int i = 0; i < 2 && can; i++) {
        const bool followed = i == (int)(rd32(obj + l->driving) & 1u) ? first != 0 : second != 0;
        if (followed && (n[i] < 0 || n[i] > 1 || !f->pose[i][n[i]].known || !same_body(f->pose[i][n[i]].at, f->here))) can = false;
    }
    const double unseen = t - f->seen.load(std::memory_order_relaxed), gone = t - f->posed;
    // The places in the table make the times differ, so that sixteen cars don't all come in the same picture.
    const double every = kEvery - 0.0005 * (double)(f - s_fig);
    const bool out = can && unseen > kSeen && gone >= 0.0 && gone < every && ps3_ab_on("drivers") != 0;
    if (!out) { f->who = who; f->posed = t; }
    return out;
}

// The pose before the one that has just been asked for is finished (the game waited for it): where is its first matrix, seen
// from the body it was made for? It has to stay there from one pose to the next, a movement of the driver's own apart.
void look(Figure& f, const Layout& l, uint32_t obj, int i, int n)
{
    const Pose& p = f.pose[i][n ^ 1];
    const uint32_t at = rd32(obj + 0x20 + (i ? l.step : 0) + l.poses + 8u * (uint32_t)(n ^ 1));
    const double t = f.called.load(std::memory_order_relaxed);
    if (!p.known || !in_ram(at, 64 * kBones)) { f.root_known[i] = false; return; }
    double v[3], r[3], d = 0.0;
    for (int k = 0; k < 3; k++) v[k] = rdf(at + 48 + 4 * (uint32_t)k) - p.at.p[k];
    for (int k = 0; k < 3; k++) r[k] = p.at.r[3 * k] * v[0] + p.at.r[3 * k + 1] * v[1] + p.at.r[3 * k + 2] * v[2];
    if (f.root_known[i] && t - f.root_t[i] < 0.25) {
        for (int k = 0; k < 3; k++) d += (r[k] - f.root[i][k]) * (r[k] - f.root[i][k]);
        d = sqrt(d);
        s_checked++;
        if (!(d < 0.35)) s_bad++;
        else if (d > s_worst) s_worst = d;
        if (s_bad >= 20 && s_bad * 50 > s_checked) all_from_now("the figures don't keep their place in the cars");
    }
    for (int k = 0; k < 3; k++) f.root[i][k] = r[k];
    f.root_known[i] = true;
    f.root_t[i] = t;
}

}  // namespace

// "The driver's pose for this picture": r3 -> CarDriverRenderObj, r4, r5 what the one who drives and the other one do, either
// may be missing (src/native/ppu_natives.txt, wrap:driver_pose). Once a picture for every car with a driver.
extern "C" int gt5_pre_driver_pose(ppu_context* ctx)
{
    const uint32_t first = (uint32_t)ctx->gpr[4], second = (uint32_t)ctx->gpr[5];
    if (blended(first)) gt5_highfps_driver(first + 0x18);
    if (blended(second)) gt5_highfps_driver(second + 0x18);
    if (!on()) return 0;
    const bool out = leave_out((uint32_t)ctx->gpr[3], first, second);
    const uint64_t n = s_calls.fetch_add(1, std::memory_order_relaxed) + 1;
    const uint64_t p = s_posed.fetch_add(out ? 0u : 1u, std::memory_order_relaxed) + (out ? 0u : 1u);
    if (n >= s_say.load(std::memory_order_relaxed)) {
        s_say.store(n * 10u, std::memory_order_relaxed);
        fprintf(stderr, "[drivers] %llu of %llu driver poses were worked out, the others were of drivers nobody saw (GT5_DRIVER_SKIP=0: all); "
                        "%llu old ones were moved along with their cars; from pose to pose a figure keeps its place in the car to %.1f cm\n",
                (unsigned long long)p, (unsigned long long)n, (unsigned long long)s_moved.load(std::memory_order_relaxed), s_worst * 100.0);
    }
    if (out) ctx->gpr[3] = 1;                         // what the function answers
    return out;
}
// It has run: each person who had somebody to follow has a new pose under way, in the buffer that is the newest now.
extern "C" void gt5_hook_driver_pose(ppu_context*, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    const uint32_t obj = (uint32_t)r3;
    const Layout* const l = layout();
    if (!on() || !l || !in_ram(obj, 0xA000)) return;
    Figure* const f = find(obj);
    if (!f) return;
    for (int i = 0; i < 2; i++) {
        const int n = newest(obj, i);
        const bool followed = i == (int)(rd32(obj + l->driving) & 1u) ? (uint32_t)r4 != 0 : (uint32_t)r5 != 0;
        if (!followed || n < 0 || n > 1) continue;
        look(*f, *l, obj, i, n);
        f->pose[i][n].known = f->here_known;
        f->pose[i][n].at = f->here;
    }
}

// "The place of a person that is about to be drawn" (wrap:driver_place): GTPilot::SkinModel asks for it in every pass, straight
// after its tests for the size and the picture's edges. r3 -> the person, r7's low half the pose it is about to use: brought
// to where the car is, if it isn't there.
extern "C" int gt5_pre_driver_place(ppu_context* ctx)
{
    const Layout* const l = on() ? layout() : nullptr;
    const uint32_t m = (uint32_t)ctx->gpr[3], pose = (uint32_t)ctx->gpr[7];
    if (!l || m < 0x20000u) return 0;
    int i = 0;
    Figure* f = find(m - 0x20u);
    if (!f && (f = find(m - 0x20u - l->step)) != nullptr) i = 1;
    if (!f) {
        // Somebody else, or one of ours where none is expected: such a figure would count as unseen while it is drawn.
        for (const Figure& x : s_fig) {
            const uint32_t obj = x.obj.load(std::memory_order_acquire);
            if (obj && m > obj && m - obj < 0x9000u && now() - x.called.load(std::memory_order_relaxed) < 1.0)
                all_from_now("a figure is drawn from a place where none is expected");
        }
        return 0;
    }
    f->seen.store(now(), std::memory_order_relaxed);
    const uint32_t n = pose == rd32(m + l->poses) ? 0u : pose == rd32(m + l->poses + 8) ? 1u : 2u;
    if (n > 1) { all_from_now("a figure is drawn with a pose that isn't one of its two"); return 0; }
    Pose& p = f->pose[i][n];
    if (!f->here_known || !p.known || !in_ram(pose, 64 * kBones)) return 0;
    if (!memcmp(p.at.r, f->here.r, sizeof p.at.r) && !memcmp(p.at.p, f->here.p, sizeof p.at.p)) return 0;
    move(pose, p.at, f->here);
    p.at = f->here;
    s_moved.fetch_add(1, std::memory_order_relaxed);
    return 0;
}
extern "C" void gt5_hook_driver_place(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
