// The camera's changes shown while the race is paused (src/gt5_paused_view.h), with made-up cameras.
//   clang++ -std=c++17 -I GT5/src GT5/linux/test_paused_view.cpp && ./a.out
#include <stdio.h>
#include <string.h>

#include "gt5_paused_view.h"

static int s_bad;
static void check(bool ok, const char* what) { printf("%s %s\n", ok ? "PASS" : "FAIL", what); s_bad += !ok; }

// The view of an eye at p that looks along yaw and pitch (radians): the inverse of (right, up, back, position).
static void view_of(const double p[3], double yaw, double pitch, float m[16], float back[3])
{
    const double b[3] = {sin(yaw) * cos(pitch), -sin(pitch), cos(yaw) * cos(pitch)}, r[3] = {cos(yaw), 0, -sin(yaw)};
    const double u[3] = {b[1] * r[2] - b[2] * r[1], b[2] * r[0] - b[0] * r[2], b[0] * r[1] - b[1] * r[0]};
    const double* const ax[3] = {r, u, b};
    memset(m, 0, 16 * sizeof(float));
    m[15] = 1;
    for (int j = 0; j < 3; j++) {
        double t = 0;
        for (int i = 0; i < 3; i++) { m[4 * i + j] = (float)ax[j][i]; t += p[i] * ax[j][i]; }
        m[12 + j] = (float)-t;
    }
    for (int i = 0; i < 3; i++) back[i] = (float)b[i];
}
static void eye_of(const float m[16], double e[3])
{
    for (int i = 0; i < 3; i++) e[i] = -((double)m[12] * m[4 * i] + (double)m[13] * m[4 * i + 1] + (double)m[14] * m[4 * i + 2]);
}
static double fov_of(const float m[16]) { return 2.0 * atan(1.0 / fabs(m[5])) * gt5_paused_view::kDeg; }
static void proj_of(double fovy, float m[16])
{
    memset(m, 0, 16 * sizeof(float));
    m[5] = (float)(1.0 / tan(fovy / 2 / gt5_paused_view::kDeg));
    m[0] = m[5] * 9 / 16; m[10] = -1; m[11] = -1; m[14] = -0.2f;
}

int main()
{
    gt5_paused_view v;
    const double p[3] = {120.0, 7.0, -340.0};
    float m[16], was[16];
    view_of(p, 0.7, 0.1, m, v.behind);              // 0.1: it looks down a little
    for (int i = 0; i < 3; i++) v.eye[i] = (float)p[i];
    v.chase = true; v.back = 3.0f; v.up = 1.0f; v.fovy = 60; v.extra = 10;
    memcpy(was, m, sizeof m);
    check(!v.view(m, 1, 1) && !memcmp(m, was, sizeof m), "nothing changed: the game's view");
    check(v.view(m, 1.5f, 1), "further back");
    double e[3];
    eye_of(m, e);
    const double dx = e[0] - p[0], dz = e[2] - p[2];
    check(fabs(sqrt(dx * dx + dz * dz) - 1.5) < 0.01 && fabs(e[1] - p[1]) < 0.01, "by half of the car's 3 m, level");
    check(dx * sin(0.7) + dz * cos(0.7) > 1.49, "away from the car");
    check(!memcmp(m, was, 12 * sizeof(float)), "and it looks where it did");
    memcpy(m, was, sizeof m);
    v.view(m, 1, 0.5f);
    eye_of(m, e);
    check(fabs(e[1] - 6.5) < 0.01 && fabs(e[0] - p[0]) < 0.01, "lower");

    float b[3];
    const double q[3] = {120.0, 7.0, -330.0};
    view_of(q, 0.7, 0.1, m, b);
    check(!v.view(m, 1.5f, 1), "another place: another camera");
    view_of(p, 0.7 + 3.14159, 0, m, b);
    check(!v.view(m, 1.5f, 1), "a mirror's view: not touched");
    v.chase = false;
    memcpy(m, was, sizeof m);
    check(!v.view(m, 1.5f, 1), "not the view behind the car");

    proj_of(60, m);
    memcpy(was, m, sizeof m);
    check(!v.projection(m, 10) && !memcmp(m, was, sizeof m), "the same field of view: the game's projection");
    check(v.projection(m, 25) && fabs(fov_of(m) - 75) < 0.01, "15 degrees more");
    check(fabs(m[0] / m[5] - 9.0 / 16) < 1e-5 && m[14] == was[14], "the picture's shape and depth stay");
    memcpy(m, was, sizeof m);
    check(v.projection(m, 0) && fabs(fov_of(m) - 50) < 0.01, "back to the game's own");
    proj_of(30, m);
    check(!v.projection(m, 25), "a mirror's projection: not touched");
    printf("%s\n", s_bad ? "FAILED" : "ok");
    return s_bad != 0;
}
