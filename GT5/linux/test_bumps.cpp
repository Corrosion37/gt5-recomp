// test_bumps.cpp - Stronger bumps (src/gt5_bumps.h) with made-up drives, without the game: a good road, a kerb under one wheel, a wall,
// a gear change, at every strength. Build and run: g++ -std=c++17 -O1 test_bumps.cpp && ./a.out     Exit 0 = all right.
#include "../src/gt5_bumps.h"
#include <stdio.h>
#include <initializer_list>

using namespace gt5bumps;
static int bad, checks;
static void check(bool ok, const char* what) { checks++; bad += !ok; printf("%s %s\n", ok ? "ok   " : "WRONG", what); }

enum What { ROAD, KERB_LEFT, KERB_RIGHT, WALL, GEAR, BRAKES, NO_SPRINGS };
struct Seen { float shake = 0, jolt = 0, travel = 0, speed = 0, lon = 0, lat = 0, pull = 0; int hits = 0; float first = 0; };

// Six seconds, 60 updates a second; it happens after three.
static Seen drive(What w, float strength)
{
    Bumps b;
    In c;
    Seen s;
    float v = 50.0f, last_lon = 0.0f;
    for (int i = 0; i < 360; i++) {
        const float t = i / 60.0f, on = t - 3.0f;
        c = In();
        c.t = 100.0 + t; c.has_vel = true; c.gear = 4; c.throttle = 0.6f;
        c.springs = w != NO_SPRINGS;
        for (int k = 0; k < 4; k++) c.spring[k] = 0.05f * sinf(9.0f * t + k);          // a good road
        float up = 0.02f * sinf(9.0f * t) + 1.5f * sinf(0.5f * t), side = 0.0f;       // and hills
        if (w == BRAKES && on > 0) { v -= 1.6f * 9.81f / 60.0f; if (v < 5) v = 5; }
        if ((w == KERB_LEFT || w == KERB_RIGHT) && on > 0 && on < 0.6f)
            for (int k = w == KERB_LEFT ? 0 : 1; k < 4; k += 2) { c.spring[k] = 0.7f * sinf(95.0f * on + k); c.kerb[k] = true; }
        if (w == NO_SPRINGS && on > 0 && on < 0.6f) up += 0.35f * sinf(60.0f * on);
        if (w == WALL && on > 0) v = 38.0f;                                              // 12 m/s gone at once
        if (w == GEAR && on > 0) c.gear = 5;
        c.vel[0] = side; c.vel[1] = up; c.vel[2] = v; c.speed = v;
        const Out o = b.step(c, strength);
        s.shake = fmaxf(s.shake, o.shake); s.jolt = fmaxf(s.jolt, fabsf(o.jolt)); s.pull += o.jolt / 60.0f;
        for (int k = 0; k < 4; k++) { s.travel = fmaxf(s.travel, fabsf(o.travel[k])); s.speed = fmaxf(s.speed, fabsf(o.speed[k])); }
        if (fabsf(o.lon_g) > fabsf(s.lon)) s.lon = o.lon_g;
        s.lat = fmaxf(s.lat, fabsf(o.lat_g));
        if (fabsf(o.lon_g) > 5.0f && fabsf(last_lon) <= 5.0f) s.hits++;
        last_lon = o.lon_g;
    }
    return s;
}

int main()
{
    static const char* const name[] = { "good road", "kerb left", "kerb right", "wall", "gear", "hard brakes", "bumps, springs unknown" };
    printf("                         strength  vibration  wheel  spring mm  mm/s  g\n");
    for (int w = ROAD; w <= NO_SPRINGS; w++)
        for (float k : { 1.0f, 1.5f, 2.0f, 3.0f }) {
            const Seen s = drive((What)w, k);
            printf("  %-22s %5.0f %%   %5.2f     %5.2f   %6.1f   %5.0f  %5.1f\n", name[w], 100 * k, s.shake, s.jolt, 1000 * s.travel, 1000 * s.speed, s.lon);
        }
    for (int w = ROAD; w <= NO_SPRINGS; w++) {
        const Seen s = drive((What)w, 1.0f);
        if (s.shake != 0 || s.jolt != 0 || s.travel != 0 || s.speed != 0 || s.lon != 0) check(false, "100 %: nothing is added");
    }
    checks++;
    check(drive(ROAD, 3).shake == 0 && drive(ROAD, 3).jolt < 0.01f, "a good road stays quiet at 300 %");
    check(drive(BRAKES, 3).shake == 0 && drive(BRAKES, 3).lon == 0, "hard brakes are no hit");
    check(drive(KERB_LEFT, 1.5f).shake > 0.08f && drive(KERB_LEFT, 3).shake > 2.5f * drive(KERB_LEFT, 1.5f).shake, "a kerb is felt, more with the strength");
    check(drive(KERB_LEFT, 3).jolt > 0.05f && drive(KERB_RIGHT, 3).jolt > 0.05f, "a kerb under one side jerks the rim");
    check(fabsf(drive(KERB_LEFT, 3).pull) < 0.005f && fabsf(drive(WALL, 3).pull) < 0.01f, "and doesn't pull it to one side");
    check(drive(KERB_LEFT, 2).speed > 1.30f && drive(KERB_LEFT, 2).speed < 1.50f, "200 %: a spring moving at 0.7 m/s is told as 1.4");
    check(drive(WALL, 2).lon < -5 && drive(WALL, 2).hits == 1, "a wall is one hit, backwards");
    check(drive(WALL, 3).shake > 0.5f && drive(WALL, 3).jolt <= 0.35f, "strong on the controller, never more than 0.35 of the wheel's force");
    check(drive(GEAR, 2).shake > 0.08f && drive(GEAR, 2).lon == 0, "a gear change is a short knock");
    check(drive(NO_SPRINGS, 2).shake > 0.08f && drive(NO_SPRINGS, 2).jolt == 0, "springs that can't be read: the body's own bounce");
    // a pause, then somewhere else: no hit
    Bumps b; In c; c.has_vel = true; c.t = 1; c.vel[2] = 60; c.speed = 60; b.step(c, 3); c.t = 9; c.vel[2] = 0; c.speed = 0;
    Out o = b.step(c, 3); c.t += 1 / 60.0; o = b.step(c, 3);
    check(o.shake == 0 && o.jolt == 0 && o.lon_g == 0, "after a pause: nothing");
    printf("%d checks, %d wrong\n", checks, bad);
    return bad != 0;
}
