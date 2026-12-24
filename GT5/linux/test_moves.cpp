// test_moves.cpp - The record of what moves in a race (gt5_moves.cpp, ps3recomp's rsx_moves.h and .c) without the game: the real
// wrappers of gt5_highfps.cpp, found in an executable of the game, around stand-ins for its functions (test_highfps.cpp's), a
// made-up race of 16 cars with wheels and two cameras, and a reader that does what the renderer will: it takes a finished
// picture's corners to another moment with the record alone. Checked against where everything really was then.
// Build (from GT5/linux, ps3recomp beside GT5): clang -std=c17 -O2 -c ../../ps3recomp/libs/video/rsx_moves.c -o rsx_moves.o &&
//   clang++ -std=c++20 -O2 -pthread -I../src -I../../ps3recomp/runtime/ppu -I../../ps3recomp/include -I../../ps3recomp/libs/video
//   test_moves.cpp ../src/gt5_moves.cpp ../src/gt5_highfps.cpp ../src/gt5_find.cpp rsx_moves.o -o test_moves
// Run: test_moves <EBOOT.elf> [against|wrong], once for each release: against = the wheels' speeds have the other sign than their
//   rotation, wrong = they have nothing to do with it. Exit 0 = everything right.
#define GT5_TEST_MOVES
#define main test_highfps_main
#include "test_highfps.cpp"
#undef main
#include "gt5_moves.h"
#include "rsx_moves.h"

static unsigned s_flips = 7;
extern "C" unsigned cellGcm_flip_request_count(void) { return s_flips; }

typedef rsx_moves_pose P7;
static const int CARS = 16, CAMS = 2;
static const uint32_t CAR0 = 0x02200000, CAR_SIZE = 0x8000, CAM0 = 0x02190000, CAM_SIZE = 0x800;
static uint32_t s_apart, s_first;                  // of a car's states, in its object
static double s_spin_sign = 1.0;                   // what the game's speed of a wheel is against its rotation; 0 = nothing to do with it
static int s_cut_car = -1, s_cut_step = -1;        // this car is put back on the track in this step

static void euler(double x, double y, double z, double q[4])
{
    const double a[4] = {sin(x / 2), 0, 0, cos(x / 2)}, b[4] = {0, sin(y / 2), 0, cos(y / 2)}, c[4] = {0, 0, sin(z / 2), cos(z / 2)};
    double t[4];
    rsx_moves_qmul(b, c, t);
    rsx_moves_qmul(t, a, q);                       // turned about x first
}
static double car_speed(int i) { return i == 3 ? 0.0 : i == 4 ? 4.0 : 25.0 + i * 5.0; }     // metres a second: standing, creeping, up to 360 km/h
// Where a car is at a time in steps of the race: along a bend, on a hill.
static P7 car_at(int i, double step)
{
    const double t = step / 59.94, v = car_speed(i), turn = v > 1 ? 0.25 + 0.03 * i : 0.0, h = turn * t;
    P7 p;
    euler(0.03 * sin(t + i), h, 0.05 * sin(1.7 * t), p.q);
    p.p[0] = turn > 0 ? 300.0 * i + v / turn * (1.0 - cos(h)) : 40.0 * i;
    p.p[2] = turn > 0 ? -v / turn * sin(h) : 5.0;
    p.p[1] = 20.0 + 2.0 * sin(0.3 * t + i);
    if (i == s_cut_car && step > s_cut_step - 0.5) { p.p[0] += 35.0; p.p[2] -= 12.0; }
    return p;
}
static P7 on(const P7& a, const double q[4], double x, double y, double z)      // something fixed to a thing
{
    double m[16];
    P7 o;
    rsx_moves_matrix(&a, m);
    for (int r = 0; r < 3; r++) o.p[r] = m[r] * x + m[4 + r] * y + m[8 + r] * z + m[12 + r];
    rsx_moves_qmul(a.q, q, o.q);
    return o;
}
static double spin_of(int i) { return -car_speed(i) / 0.33; }                  // radians a second: up to 5 a step
static P7 wheel_at(int i, int k, double step)
{
    double q[4];
    euler(spin_of(i) * step / 59.94 + k, k < 2 ? 0.3 * sin(step * 0.02) : 0.0, 0.02, q);
    return on(car_at(i, step), q, k & 1 ? 0.8 : -0.8, 0.3, k < 2 ? -1.3 : 1.3);
}
static P7 cam_at(int c, double step)               // behind car 9, and one that turns on the spot
{
    double q[4];
    euler(-0.1, c ? step * 0.02 : 0.1 * sin(step * 0.03), 0.0, q);
    if (!c) return on(car_at(9, step), q, 0.0, 1.6, 5.0);
    P7 p = {{q[0], q[1], q[2], q[3]}, {500.0, 40.0, -30.0}};
    return p;
}

static void put_state(uint32_t ea, const P7& p, double w)
{
    const double s = rnd(0, 1) < 0.5 ? -1.0 : 1.0;                             // the same rotation, written either way
    for (int i = 0; i < 4; i++) wf(ea + 4 * i, s * p.q[i]);
    for (int i = 0; i < 3; i++) wf(ea + 16 + 4 * i, p.p[i]);
    wf(ea + 0x30, w); wf(ea + 0x34, 0); wf(ea + 0x38, 0);
}
static uint32_t car_obj(int i) { return CAR0 + CAR_SIZE * i; }
static uint32_t car_state(int i, uint32_t n) { return car_obj(i) + s_first + s_apart * n; }
static uint32_t cam_state(int c, uint32_t n) { return CAM0 + CAM_SIZE * c + 0x20 + 0xF0 * n; }
static bool s_moving;                              // the last pass moved the race
static int s_passes, s_pass_of[5], s_moved;        // passes of the race's thread; which one each state number of a camera is
static void many_step(ppu_context* c)
{
    const uint32_t o = (uint32_t)c->gpr[3];
    s_passes++;
    s_moving = !s_paused;
    if (s_moving) {
        const uint32_t w = rd(o + MET[0] + 0x30);
        s_step_n++;
        s_moved = s_step_n;
        for (int i = 0; i < CARS; i++) {
            put_state(car_state(i, w), car_at(i, s_step_n), 99.0);
            for (int k = 0; k < 4; k++)
                put_state(car_state(i, w) + 0x110 + 0xA0 * k, wheel_at(i, k, s_step_n), s_spin_sign != 0.0 ? s_spin_sign * spin_of(i) : rnd(-60, 60));
        }
        s_state_step[w] = s_step_n;
        meter_publish(o + MET[0]);
    }
    const uint32_t w = rd(o + MET[1] + 0x30);
    for (int k = 0; k < CAMS; k++) put_state(cam_state(k, w), cam_at(k, s_passes), 0.0);
    s_pass_of[w] = s_passes;
    meter_publish(o + MET[1]);
}
static void many_car(ppu_context* c)
{
    const int i = (int)((c->gpr[3] - CAR0) / CAR_SIZE);
    const uint32_t st = car_obj(i) + s_p.car_status, r = ORG + MET[0] + 0x30, n = rd(r + 4), o = rd(r + 8);
    const double a = rf(ORG + MET[0] + 0x90);
    wr(st + 0x10, car_state(i, o)); wr(st + 0x14, car_state(i, n)); wf(st + 0x18, 1.0 - a); wf(st + 0x1C, a);
    for (int k = 0; k < 4; k++) {
        wr(st + 0x20 + 28 * k + 4, car_state(i, o) + 0x110 + 0xA0 * k); wr(st + 0x20 + 28 * k + 8, car_state(i, n) + 0x110 + 0xA0 * k);
        wr(st + 0x90 + 20 * k + 4, car_state(i, o) + 0x390 + 0x40 * k); wr(st + 0x90 + 20 * k + 8, car_state(i, n) + 0x390 + 0x40 * k);
    }
}
static uint32_t cam_status(int c) { return CAM0 + CAM_SIZE * c + 0x4D0; }
static void ask_camera(int c)
{
    const uint32_t st = cam_status(c), r = ORG + MET[1] + 0x30, n = rd(r + 4), o = rd(r + 8);
    const double a = rf(ORG + MET[1] + 0x90);
    wr(st, s_p.camera_vt); wr(st + 4, cam_state(c, o)); wr(st + 8, cam_state(c, n)); wf(st + 12, 1.0 - a); wf(st + 16, a);
    gt5_highfps_camera(st);
}

// ---- what a reader makes of it ------------------------------------------------------------------------------------------

static double off(const P7& a, const P7& b) { double d = 0; for (int i = 0; i < 3; i++) d += (a.p[i] - b.p[i]) * (a.p[i] - b.p[i]); return sqrt(d); }
static double turned(const P7& a, const P7& b)
{
    double d = 0;
    for (int i = 0; i < 4; i++) d += a.q[i] * b.q[i];
    return 2.0 * acos(std::min(1.0, fabs(d))) * 180.0 / 3.14159265358979;
}
static const rsx_move* find(const rsx_moves_step_rec& s, uint32_t id, int kind, int part = 0)
{
    for (int i = 0; i < s.n; i++) if (s.m[i].id == id && s.m[i].kind == kind && s.m[i].part == part) return &s.m[i];
    return nullptr;
}
struct Worst { double car = 0, car_turn = 0, wheel_turn = 0, cam = 0, cam_turn = 0, pixel = 0, plain_pixel = 0; long n = 0, wheels = 0, corners = 0; };

static void projection(double p[16]) { memset(p, 0, 16 * sizeof *p); p[0] = 1.3; p[5] = 2.3; p[10] = -1.0002; p[11] = -1.0; p[14] = -0.4; }
static void view_of(const P7& c, double v[16]) { double m[16]; rsx_moves_matrix(&c, m); rsx_moves_unmove(m, v); }
static bool project(const double pvm[16], const double c[3], double clip[4])
{
    for (int r = 0; r < 4; r++) clip[r] = pvm[r] * c[0] + pvm[4 + r] * c[1] + pvm[8 + r] * c[2] + pvm[12 + r];
    return clip[3] > 0.5 && fabs(clip[0]) < clip[3] && fabs(clip[1]) < clip[3];
}

struct Drawn { bool is = false; double step, pass; P7 cam, car[CARS]; int64_t number = 0; };   // the last picture, as the game drew it
static Drawn s_drawn;

// Between two of the game's pictures, at `now`: the newest two steps, and the picture's things moved there.
static void between(Worst& w, double now)
{
    static rsx_moves_step_rec y, x, py, px;
    rsx_moves_picture_rec pic;
    if (!rsx_moves_step_get(0, &y) || !rsx_moves_step_get(y.number - 1, &x) || !s_drawn.is) return;
    const double a = rsx_moves_moment(&y, now, 500.0);
    const int cars = (int)std::count_if(y.m, y.m + y.n, [](const rsx_move& m) { return m.kind == RSX_MOVE_CAR; });
    if (cars < CARS) return;                                                     // it is still learning
    const double step = s_moved - 1 + (s_moving ? a : 1.0), pass = s_passes - 1 + a;
    P7 at[CARS], cam;
    for (int i = 0; i < CARS; i++) {
        const rsx_move *m0 = find(x, car_obj(i), RSX_MOVE_CAR), *m1 = find(y, car_obj(i), RSX_MOVE_CAR);
        if (m1 && !m0 && m1->cut) return;                                    // it has just appeared
        CHECK(m0 && m1, "car %d isn't in a step", i);
        if (!m0 || !m1) return;
        rsx_moves_between(m0, m1, a, y.period_us, &at[i]);
        const P7 is = car_at(i, i == s_cut_car && s_moved == s_cut_step ? s_moved : step);
        CHECK(m1->cut == (i == s_cut_car && s_moved == s_cut_step && s_moving), "car %d, step %d: cut %d", i, s_moved, m1->cut);
        w.car = std::max(w.car, off(at[i], is)); w.car_turn = std::max(w.car_turn, turned(at[i], is)); w.n++;
        for (int k = 0; k < 4; k++) {
            const rsx_move *w0 = find(x, car_obj(i), RSX_MOVE_WHEEL, k), *w1 = find(y, car_obj(i), RSX_MOVE_WHEEL, k);
            CHECK(w0 && w1, "a wheel isn't in a step");
            if (!w0 || !w1) return;
            if (s_spin_sign == 0.0) { CHECK(w1->spin == 0.0f, "a speed that isn't one was used"); continue; }
            if (w1->spin == 0.0f && car_speed(i) > 0 && s_moving) continue;                  // not known yet
            P7 r;
            rsx_moves_between(w0, w1, a, y.period_us, &r);
            const P7 real = wheel_at(i, k, i == s_cut_car && s_moved == s_cut_step ? s_moved : step);
            w.wheel_turn = std::max(w.wheel_turn, turned(r, real)); w.car = std::max(w.car, off(r, real)); w.wheels++;
        }
    }
    const rsx_move *c0 = find(x, cam_status(0), RSX_MOVE_CAMERA), *c1 = find(y, cam_status(0), RSX_MOVE_CAMERA);
    CHECK(c0 && c1, "the camera isn't in a step");
    if (!c0 || !c1) return;
    rsx_moves_between(c0, c1, a, y.period_us, &cam);
    w.cam = std::max(w.cam, off(cam, cam_at(0, pass))); w.cam_turn = std::max(w.cam_turn, turned(cam, cam_at(0, pass)));
    // The finished picture's corners, brought here: by the record alone, against the real thing. Main view, and a mirror on car 9.
    if (!rsx_moves_picture_get(0, &pic) || pic.number != s_drawn.number || !rsx_moves_step_get(pic.newer, &py) || !rsx_moves_step_get(pic.older, &px)) return;
    auto was = [&](uint32_t id, int kind, P7* o) { const rsx_move *m0 = find(px, id, kind), *m1 = find(py, id, kind); if (!m0 || !m1) return false; rsx_moves_between(m0, m1, pic.a, py.period_us, o); return true; };
    double proj[16], v[16], pv0[16], pv1[16], m[16], pvm[16];
    projection(proj);
    P7 cam_was, own_was;
    if (!was(cam_status(0), RSX_MOVE_CAMERA, &cam_was) || !was(car_obj(9), RSX_MOVE_CAR, &own_was)) return;
    const double back[4] = {0, 1, 0, 0};
    for (int mirror = 0; mirror < 2; mirror++) {
        view_of(mirror ? on(s_drawn.car[9], back, 0, 1.1, 0) : s_drawn.cam, v); rsx_moves_mul(proj, v, pv0);
        view_of(mirror ? on(car_at(9, step), back, 0, 1.1, 0) : cam_at(0, pass), v); rsx_moves_mul(proj, v, pv1);
        for (int i = -1; i < CARS; i++) {                                         // -1: what stands still
            if (i == s_cut_car && i >= 0) continue;
            P7 car_was;
            float d[16];
            if (i >= 0 && !was(car_obj(i), RSX_MOVE_CAR, &car_was)) return;
            CHECK(rsx_moves_clip(pv0, mirror ? &own_was : &cam_was, mirror ? &at[9] : &cam, i < 0 ? nullptr : &car_was, i < 0 ? nullptr : &at[i], d), "no matrix");
            for (int k = 0; k < 12; k++) {
                const P7& near_to = s_drawn.car[i < 0 ? k % CARS : i];
                const double c[3] = {i < 0 ? near_to.p[0] + rnd(-60, 60) : rnd(-2, 2), i < 0 ? near_to.p[1] + rnd(-2, 8) : rnd(0, 1.3), i < 0 ? near_to.p[2] + rnd(-60, 60) : rnd(-2, 2)};
                double was_clip[4], is_clip[4], to[4];
                P7 nothing = {{0, 0, 0, 1}, {0, 0, 0}}, there = i < 0 ? nothing : car_at(i, step);
                rsx_moves_matrix(i < 0 ? &nothing : &s_drawn.car[i], m); rsx_moves_mul(pv0, m, pvm);
                if (!project(pvm, c, was_clip)) continue;
                rsx_moves_matrix(&there, m); rsx_moves_mul(pv1, m, pvm);
                if (!project(pvm, c, is_clip)) continue;
                for (int r = 0; r < 4; r++) to[r] = d[r] * (float)was_clip[0] + d[4 + r] * (float)was_clip[1] + d[8 + r] * (float)was_clip[2] + d[12 + r] * (float)was_clip[3];
                const double x1 = 1920 * (to[0] / to[3] - is_clip[0] / is_clip[3]), y1 = 1080 * (to[1] / to[3] - is_clip[1] / is_clip[3]);
                const double x0 = 1920 * (was_clip[0] / was_clip[3] - is_clip[0] / is_clip[3]), y0 = 1080 * (was_clip[1] / was_clip[3] - is_clip[1] / is_clip[3]);
                const double near_by = std::min(1.0, is_clip[3] / 3.0);              // a corner half a metre away is as far off as one at 3 m, seen larger
                w.pixel = std::max(w.pixel, near_by * sqrt(x1 * x1 + y1 * y1)); w.plain_pixel = std::max(w.plain_pixel, sqrt(x0 * x0 + y0 * y0)); w.corners++;
            }
        }
    }
}

static int64_t s_last_picture;
static Worst many_race(World& w, int n, double draw_lo, double draw_hi, double every_us, const std::function<void(int)>& each = nullptr)
{
    Worst worst;
    double next = 0;
    bool in = false;
    s_drawn = Drawn();
    s_time = [&] {
        w.run();
        if (every_us > 0 && !in && !w.busy && (double)s_now >= next) { in = true; next = (double)s_now + every_us; between(worst, (double)s_now); in = false; }
    };
    unsigned last = w.vblanks;
    auto pass = [&](double us) { const uint64_t t = s_now + (uint64_t)us; while (s_now < t) { s_now++; s_time(); } };
    for (int i = 0; i < n; i++) {
        if (each) each(i);
        const uint32_t interval = rd(APP + 0x1C);
        const bool always = vm_base[APP + 0x19] != 0;
        const unsigned until = always && w.vblanks >= last + interval ? w.vblanks + 1 : last + interval;
        while ((int)(until - w.vblanks) > 0) { s_now++; s_time(); }
        last = w.vblanks;
        pass(rnd(100, 900));
        call(s_p.take, ORG);
        if (!s_want) {                               // up to 60 the fraction is the game's own: some small number
            const double a = floor(rnd(0, 0.2) * 64) / 64;
            for (uint32_t m : MET) wf(ORG + m + 0x90, a);
        }
        for (int k = 0; k < CARS; k++) call(s_p.car, car_obj(k));
        for (int k = 0; k < CAMS; k++) ask_camera(k);
        // what this picture shows
        Drawn d;
        const double a0 = rf(ORG + MET[0] + 0x90), a1 = rf(ORG + MET[1] + 0x90);
        const int o0 = s_state_step[rd(ORG + MET[0] + 0x38)], n0 = s_state_step[rd(ORG + MET[0] + 0x34)], o1 = s_pass_of[rd(ORG + MET[1] + 0x38)], n1 = s_pass_of[rd(ORG + MET[1] + 0x34)];
        d.step = o0 + (n0 - o0) * a0; d.pass = o1 + (n1 - o1) * a1;
        d.cam = cam_at(0, d.pass);
        for (int k = 0; k < CARS; k++) d.car[k] = car_at(k, d.step);
        pass(rnd(draw_lo, draw_hi));
        call(s_p.end, ORG);
        s_flips++;
        rsx_moves_picture_rec p;
        if (rsx_moves_picture_get(0, &p) && p.number != s_last_picture) {
            s_last_picture = p.number;
            CHECK(p.flip == s_flips, "picture %lld: flip %u, it is %u", (long long)p.number, p.flip, s_flips);
            CHECK(i < 10 || (fabs(p.a - a1) < 1e-6 && p.newer - p.older == n1 - o1), "picture %lld: %f from %lld to %lld", (long long)p.number, p.a, (long long)p.older, (long long)p.newer);
            d.is = n0 - o0 == 1;
            d.number = p.number;
            s_drawn = d;
        }
    }
    s_time = nullptr;
    return worst;
}

static void show(const char* what, const Worst& w, double most = 1.5)
{
    printf("  %-44s %ld places of cars, %ld of wheels, %ld corners: car %.1f mm, %.3f deg; wheel %.2f deg; camera %.1f mm, %.3f deg; a corner %.2f points of 3840x2160 off (left alone: %.0f)\n",
           what, w.n, w.wheels, w.corners, w.car * 1e3, w.car_turn, w.wheel_turn, w.cam * 1e3, w.cam_turn, w.pixel, w.plain_pixel);
    CHECK(w.n > 1000 && (s_spin_sign == 0.0 || w.wheels > 1000) && w.corners > 1000 && w.plain_pixel > 20, "%s: the test itself", what);
    CHECK(w.car < 0.012 && w.car_turn < 0.02 && w.wheel_turn < 0.5 && w.cam < 0.012 && w.cam_turn < 0.02, "%s: places", what);
    CHECK(w.pixel < most, "%s: a corner %.2f points off", what, w.pixel);
}

static void torn()                                    // one thread hands in, two read as fast as they can
{
    std::atomic<bool> stop{false};
    std::atomic<long> got{0}, bad{0};
    auto reader = [&] {
        static thread_local rsx_moves_step_rec r;
        while (!stop) for (int back = 0; back < 3; back++) {
            rsx_moves_step_rec newest;
            if (!rsx_moves_step_get(0, &newest) || !rsx_moves_step_get(newest.number - back, &r)) continue;
            bool ok = r.t_us == (double)r.number && r.n == 100;
            for (int i = 0; ok && i < r.n; i++) ok = r.m[i].id == (uint32_t)r.number && r.m[i].spin == (float)(r.number & 0xFFFF) && r.m[i].p[2] == r.m[0].p[0];
            if (!ok) bad++;
            got++;
        }
    };
    std::thread a(reader), b(reader);
    static rsx_move m[100];
    const auto t0 = std::chrono::steady_clock::now();
    long n = 0;
    rsx_moves_step_rec last;
    int64_t number = rsx_moves_step_get(0, &last) ? last.number : 0;
    // (the entries before these are the race's: the readers begin once all are of the new kind)
    while (std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(400)) {
        number++;
        for (auto& x : m) { x.id = (uint32_t)number; x.spin = (float)(number & 0xFFFF); x.p[0] = x.p[2] = (float)(number & 0xFFFFF); }
        CHECK(rsx_moves_step((double)number, P, m, 100) == number, "its number");
        n++;
    }
    stop = true;
    a.join(); b.join();
    printf("  %ld steps handed in, %ld read by two threads meanwhile, %ld torn\n", n, (long)got, (long)bad);
    CHECK(got > 1000 && bad < 20, "%ld torn entries", (long)bad);     // (the race's last ones, read at the very start)
}

int main(int argc, char** argv)
{
    if (argc < 2) return 2;
    vm_base = (unsigned char*)calloc(1, 0x02400000);
    const std::string mode = argc > 2 ? argv[2] : "";
    s_spin_sign = mode == "against" ? -1.0 : mode == "wrong" ? 0.0 : 1.0;
    executable(argv[1]);
    if (s_bad) return 1;
    s_apart = 0xDF0;                                  // as on 2.11; the states end where the blended status begins
    s_first = s_p.car_status - 5 * s_apart;
    s_world = [](int n) { return pose(speed_x(n)); };
    const uint32_t opds[4] = {s_p.step, s_p.take, s_p.end, s_p.car};
    void (*const fakes[4])(ppu_context*) = {many_step, fake_take, fake_end, many_car};
    uint32_t code[4];
    for (int i = 0; i < 4; i++) { code[i] = rd(opds[i]); function_table[i].addr = code[i]; function_table[i].func = fakes[i]; }
    for (int i = 4; i < 7; i++) { function_table[i].addr = rd(s_screens[i - 4]); function_table[i].func = fake_screen; }
    s_want = 0;
    rsx_moves_want(0);
    s_loaded_fn();
    auto start = [] { reset_game(); s_passes = s_moved = 0; for (int& i : s_pass_of) i = 0; s_cut_car = s_cut_step = -1; };

    // Off: nothing of the game is touched and nothing is kept.
    start();
    { World w; many_race(w, 60, 5000, 6000, 4000); }
    rsx_moves_step_rec r;
    for (int i = 0; i < 4; i++) CHECK(rd(opds[i]) == code[i], "place %d is touched while it is off", i);
    CHECK(!rsx_moves_step_get(0, &r), "steps are kept while it is off");

    // The renderer asks for it, the game stays at 60: from the next beat on.
    rsx_moves_want(1);
    start();
    { World w; show("the game at 60, 240 looks a second", many_race(w, 900, 6000, 11000, 4100)); }
    for (int i = 0; i < 4; i++) CHECK(rd(opds[i]) == opds[i], "place %d isn't wrapped", i);
    start();
    { World w; w.lag = [](int) { return rnd(40, 400); }; show("the game at 40, 240 looks a second", many_race(w, 700, 18000, 29000, 4100)); }
    s_want = 144000;
    s_changed("GT5_SPEED", "", "144", nullptr);
    start();
    { World w; show("the game at 144, 360 looks a second", many_race(w, 1500, 2500, 5000, 2700)); }
    // A car is put back on the track.
    start();
    s_cut_car = 6; s_cut_step = 400;
    { World w; show("a car put back on the track", many_race(w, 1500, 2500, 5000, 2700)); }
    // The race stands still, the camera doesn't (a pause with the free camera), and it goes on.
    start();
    { World w; show("a pause", many_race(w, 1800, 2500, 5000, 2700, [](int i) { s_paused = i > 700 && i < 1200; }), 6.0); }
    // (6: a picture that starts in the millisecond after the pause's first pass shows the cars a few hundredths of a step before their
    // last place, and the record has only the last place: one picture, a car at 300 km/h 5 cm off.)
    s_paused = false;
    torn();
    if (s_bad) printf("%d of %d WRONG\n", s_bad, s_checks);
    else printf("ok, %d checks\n", s_checks);
    return s_bad != 0;
}
