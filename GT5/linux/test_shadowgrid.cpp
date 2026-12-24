// test_shadowgrid.cpp - gt5_shadowgrid.h on made-up cameras: a layer fitted as the game does it, put on the grid, then
//   - everything the game's layer covered is still in it;
//   - a point that stands still in the world falls on the same place of a texel in every picture, whatever the camera does;
//   - all layers have the same directions (the game reckons with sizes and places between them);
//   - it finds out by itself whether the matrices start from the world or from the camera;
//   - what doesn't look as it should is left alone.
// Build: clang++ -std=c++17 -I../src test_shadowgrid.cpp. Exit 0 = all right.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "gt5_shadowgrid.h"
typedef gt5_shadow_grid G;
static uint32_t s_r = 7;
static double R(double lo, double hi) { s_r = s_r * 1664525u + 1013904223u; return lo + (hi - lo) * ((s_r >> 8) / 16777216.0); }
static int bad;
#define CHECK(c, ...) do { if (!(c) && bad++ < 20) { printf("line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void as_float(G::mat m) { for (int i = 0; i < 16; i++) m[i] = (float)m[i]; }
static void view_of(const double* eye, double yaw, double pitch, G::mat v)
{
    double f[3] = {sin(yaw) * cos(pitch), sin(pitch), -cos(yaw) * cos(pitch)}, up[3] = {0, 1, 0}, s[3], u[3];
    G::cross(f, up, s); G::unit(s); G::cross(s, f, u);
    for (int i = 0; i < 3; i++) { v[i * 4] = s[i]; v[i * 4 + 1] = u[i]; v[i * 4 + 2] = -f[i]; v[i * 4 + 3] = 0; }
    v[12] = -G::dot(s, eye); v[13] = -G::dot(u, eye); v[14] = G::dot(f, eye); v[15] = 1;
}
// The game's fit: a rectangle around the view from n to f as the light sees it, turned with the camera. kind 0: one matrix from the world;
// 1: one from the camera; 2: the light's view apart, from the world; 3: apart, from the camera.
static void fit(const G::mat view, const double* sun, double n, double f, int kind, G::mat p, G::mat light, G::mat r, int band, int bands)
{
    G::mat vi; G::invert(view, vi);
    double x[3], y[3], z[3] = {-sun[0], -sun[1], -sun[2]}, fwd[3] = {-vi[8], -vi[9], -vi[10]};
    G::cross(z, fwd, x); G::unit(x); G::cross(z, x, y);
    double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
    for (int c = 0; c < 8; c++) {
        const double dist = c & 1 ? f : n, e[3] = {(c & 2 ? 0.577 : -0.577) * dist, (c & 4 ? 0.325 : -0.325) * dist, -dist};
        double w[3]; for (int i = 0; i < 3; i++) w[i] = vi[i] * e[0] + vi[4 + i] * e[1] + vi[8 + i] * e[2] + vi[12 + i];
        const double q[3] = {G::dot(w, x), G::dot(w, y), G::dot(w, z)};
        for (int i = 0; i < 3; i++) { lo[i] = fmin(lo[i], q[i]); hi[i] = fmax(hi[i], q[i]); }
    }
    G::mat l = {x[0], y[0], z[0], 0, x[1], y[1], z[1], 0, x[2], y[2], z[2], 0, 0, 0, 0, 1}, o = {}, tex = {}, a, b;
    for (int i = 0; i < 3; i++) { o[i * 5] = 2 / (hi[i] - lo[i]); o[12 + i] = -(hi[i] + lo[i]) / (hi[i] - lo[i]); }
    o[15] = 1;
    tex[0] = 0.5; tex[12] = 0.5; tex[5] = 0.5 / bands; tex[13] = (band + 0.5) / bands; tex[10] = 0.5; tex[14] = 0.5; tex[15] = 1;
    if (kind & 1) { G::mul(l, vi, a); memcpy(l, a, sizeof l); }
    G::mul(o, l, a);
    memcpy(light, l, sizeof(G::mat));
    memcpy(p, kind & 2 ? o : a, sizeof(G::mat));
    G::mul(tex, a, b); memcpy(r, b, sizeof(G::mat));
    as_float(p); as_float(light); as_float(r);
}
int main()
{
    int put = 0, sizes = 0; double worst = 0, coarser = 0;
    for (int kind = 0; kind < 4; kind++)
        for (int run = 0; run < 12; run++) {
            G g;
            double eye[3] = {R(-3000, 3000), R(0, 300), R(-3000, 3000)}, yaw = R(-3, 3), sun[3] = {R(-1, 1), R(-1.2, -0.3), R(-1, 1)};
            G::unit(sun);
            const double turn = R(-0.02, 0.02), speed = R(0.1, 0.8);
            const double split[4] = {0.5, 12, 40, 160};
            double still[3][16][3]; bool have = false; double was[3][16][2] = {}, size_was[3] = {};
            for (int pic = 0; pic < 900; pic++) {
                yaw += turn * sin(pic * 0.01); eye[0] += sin(yaw) * speed; eye[2] -= cos(yaw) * speed;
                G::mat view, p[3], l[3], r[3], p0[3];
                view_of(eye, yaw, 0.05 * sin(pic * 0.03), view);
                as_float(view);
                for (int k = 0; k < 3; k++) { fit(view, sun, split[k], split[k + 1], kind, p[k], l[k], r[k], k, 3); memcpy(p0[k], p[k], sizeof p0[k]); }
                g.look(p[0], l[0], view);
                bool ok = true;
                for (int k = 0; k < 3; k++) ok &= g.put(k, p[k], l[k], r[k], view, 1024, 682);
                CHECK(ok || pic < 400, "kind %d run %d picture %d: left alone: %s", kind, run, pic, g.why);
                if (!ok) continue;
                put++;
                CHECK(g.space == (kind & 1), "kind %d: taken for the other one", kind);
                for (int k = 0; k < 3; k++) {
                    G::mat a, b, A, b0, A0;
                    G::base(p0[k], l[k], b0); if (kind & 1) G::mul(b0, view, A0); else memcpy(A0, b0, sizeof A0);
                    if (kind & 2) G::mul(p[k], l[k], b); else memcpy(b, p[k], sizeof b);
                    if (kind & 1) G::mul(b, view, A); else memcpy(A, b, sizeof A);
                    // the four corners of the game's layer
                    G::mat inv; G::invert(A0, inv);
                    for (int c = 0; c < 4; c++) {
                        const double q[2] = {c & 1 ? 1.0 : -1.0, c & 2 ? 1.0 : -1.0}; double w[3], s[2];
                        for (int i = 0; i < 3; i++) w[i] = inv[i] * q[0] + inv[4 + i] * q[1] + inv[12 + i];
                        for (int i = 0; i < 2; i++) s[i] = A[i] * w[0] + A[4 + i] * w[1] + A[8 + i] * w[2] + A[12 + i];
                        CHECK(fabs(s[0]) <= 1.0 && fabs(s[1]) <= 1.0, "a corner of the game's layer is outside: %.4f %.4f", s[0], s[1]);
                    }
                    // the place it is read from is the place it is drawn to
                    G::mat bi, t; G::invert(kind & 1 ? b : A, bi); G::mul(r[k], bi, t);
                    CHECK(fabs(t[0] - 0.5) < 1e-3 && fabs(t[5] - 0.5 / 3) < 1e-3 && fabs(t[12] - 0.5) < 1e-3 && fabs(t[13] - (k + 0.5) / 3) < 1e-3 && fabs(t[4]) < 1e-3 && fabs(t[1]) < 1e-3,
                          "read elsewhere than drawn: %.4f %.4f at %.4f %.4f", t[0], t[5], t[12], t[13]);
                    double x0[3], x1[3]; G::row(A0, 0, x0); G::row(A, 0, x1);
                    coarser = fmax(coarser, G::unit(x0) / G::unit(x1));
                    // points that stand still
                    if (!have || g.l[k].size != size_was[k]) {
                        for (int i = 0; i < 16; i++) for (int j = 0; j < 3; j++) still[k][i][j] = eye[j] + R(-20, 20);
                        if (have) sizes++;
                        size_was[k] = g.l[k].size;
                        for (int i = 0; i < 16; i++) was[k][i][0] = -1;
                    }
                    for (int i = 0; i < 16; i++) {
                        const double* w = still[k][i]; double s[2];
                        for (int j = 0; j < 2; j++) s[j] = (A[j] * w[0] + A[4 + j] * w[1] + A[8 + j] * w[2] + A[12 + j]) * 0.5 * (j ? 682 : 1024);
                        for (int j = 0; j < 2; j++) {
                            const double f = s[j] - floor(s[j]);
                            if (was[k][i][0] >= 0) { double e = fabs(f - was[k][i][j]); e = fmin(e, 1 - e); if (fabs(s[j]) < 4000) worst = fmax(worst, e); }
                        }
                        if (was[k][i][0] < 0) for (int j = 0; j < 2; j++) was[k][i][j] = s[j] - floor(s[j]);
                    }
                }
                for (int k = 1; k < 3; k++) { G::mat i0, x; G::invert(r[0], i0); G::mul(r[k], i0, x); CHECK(G::plain(x), "layer %d is turned against the first", k); }
                have = true;
            }
        }
    CHECK(worst < 0.06, "a point that stands still moved by %.3f of a texel", worst);
    {   // what is no straight projection stays
        G g; g.space = 0;
        G::mat p = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0.3, 0, 0, 0, 1}, l = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, r, v, q;
        memcpy(r, p, sizeof r); memcpy(v, l, sizeof v); memcpy(q, p, sizeof q);
        CHECK(!g.put(0, p, l, r, v, 1024, 682) && !memcmp(p, q, sizeof p), "a slanted projection was changed");
        G::mat z = {}; memcpy(q, z, sizeof q); memcpy(r, z, sizeof r);
        CHECK(!g.put(0, z, l, r, v, 1024, 682) && !memcmp(z, q, sizeof z), "an empty matrix was changed");
    }
    printf("%d pictures with three layers, %d changes of size; a point that stands still moved by at most %.3f of a texel; a texel at most %.2f times the game's width: %s\n",
           put, sizes, worst, coarser, bad ? "NOT all right" : "all right");
    return bad != 0;
}
