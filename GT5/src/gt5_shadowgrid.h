// gt5_shadowgrid.h - the layers of the sun's shadow map on a grid that stays where it is in the world. The arithmetic alone, for
// gt5_envshadow.cpp ([grid], PS3_SHADOW_STEADY) and linux/test_shadowgrid.cpp.
//
// The game fits each layer to what the camera sees, as tightly as it can, anew for every picture: the map turns, moves and changes
// its size with the camera. The edge of a shadow that stands still falls on other texels in every picture, and crawls: a point on an
// edge changes by 6 % a picture on average at High quality while driving through a bend, one in ten by 15 % (reckoned for a view of 60
// degrees, 120 pictures a second). A finer map makes it less, not better.
//
// Here a layer keeps its directions (two fixed ones across the light), its size in steps (a circle around the game's rectangle, so that
// turning doesn't change it), and its middle lies on whole texels. Then a shadow that stands still is the same texels in every picture.
// The price: the square around that circle is larger than the game's rectangle, so a texel is about 1.4 times as wide and 1.6 times as
// long. High and Ultra have that to spare, Standard doesn't, so there the game's fit stays.
//
// Everything is checked against what it has to look like; anything else is left as the game made it.
#pragma once

#include <math.h>
#include <string.h>

struct gt5_shadow_grid {
    enum { kLayers = 8 };
    typedef double mat[16];                        // as the game has them: columns one behind the other
    struct layer { bool have; double size, at[3]; };   // half its side in metres; a point of its grid in the world
    layer l[kLayers] = {};
    int axis = 0;                                  // the world's axis the grid's first direction follows
    int space = -1;                                // what the layers' matrices start from: 0 the world, 1 the camera; -1 not known yet
    int votes[2] = {};
    bool seen = false;
    double z0[2][3] = {}, view0[3] = {};
    const char* why = "";                          // why a layer was left alone

    static double dot(const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
    static double unit(double* a) { const double n = sqrt(dot(a, a)); if (n > 0.0) for (int i = 0; i < 3; i++) a[i] /= n; return n; }
    static void cross(const double* a, const double* b, double* c)
    {
        c[0] = a[1] * b[2] - a[2] * b[1]; c[1] = a[2] * b[0] - a[0] * b[2]; c[2] = a[0] * b[1] - a[1] * b[0];
    }
    static void row(const mat m, int r, double* v) { v[0] = m[r]; v[1] = m[4 + r]; v[2] = m[8 + r]; }
    static void mul(const mat a, const mat b, mat c)   // c = a b; c is neither of them
    {
        for (int j = 0; j < 4; j++)
            for (int i = 0; i < 4; i++) { double s = 0.0; for (int k = 0; k < 4; k++) s += a[k * 4 + i] * b[j * 4 + k]; c[j * 4 + i] = s; }
    }
    static bool invert(const mat m, mat out)
    {
        double a[4][8];
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { a[i][j] = m[j * 4 + i]; a[i][4 + j] = i == j; }
        for (int c = 0; c < 4; c++) {
            int p = c;
            for (int i = c + 1; i < 4; i++) if (fabs(a[i][c]) > fabs(a[p][c])) p = i;
            if (!(fabs(a[p][c]) > 1e-14)) return false;
            if (p != c) for (int j = 0; j < 8; j++) { const double t = a[c][j]; a[c][j] = a[p][j]; a[p][j] = t; }
            const double d = 1.0 / a[c][c];
            for (int j = 0; j < 8; j++) a[c][j] *= d;
            for (int i = 0; i < 4; i++) { if (i == c) continue; const double f = a[i][c]; for (int j = 0; j < 8; j++) a[i][j] -= f * a[c][j]; }
        }
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) out[j * 4 + i] = a[i][4 + j];
        return true;
    }
    static bool affine(const mat m) { return fabs(m[3]) < 1e-5 && fabs(m[7]) < 1e-5 && fabs(m[11]) < 1e-5 && fabs(m[15] - 1.0) < 1e-4; }
    // Only a size and a place for each direction.
    static bool plain(const mat m)
    {
        double on = 0.0, off = 0.0;
        for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) (i == j ? on : off) = fmax(i == j ? on : off, fabs(m[j * 4 + i]));
        return affine(m) && off < 2e-3 * on && fabs(m[0]) > 1e-9 && fabs(m[5]) > 1e-9 && fabs(m[10]) > 1e-9;
    }
    // From the matrices' start to a layer's picture: its projection, or that times the light's view where the projection alone doesn't turn.
    static void base(const mat p, const mat light, mat b)
    {
        if (plain(p)) mul(p, light, b); else memcpy(b, p, sizeof(mat));
    }

    // Once a picture, with the first layer: where the matrices start. The light stands still while the camera turns, so of the two readings
    // the one whose light direction stays is right. Six answers in a row decide.
    void look(const mat p, const mat light, const mat view)
    {
        if (space >= 0) return;
        mat b, bv;
        base(p, light, b);
        mul(b, view, bv);
        double z[2][3], v[3];
        row(b, 2, z[0]); row(bv, 2, z[1]); row(view, 2, v);
        if (!(unit(z[0]) > 0.0) || !(unit(z[1]) > 0.0) || !(unit(v) > 0.0)) return;
        if (seen) {
            const double turned = acos(fmin(1.0, dot(v, view0)));
            if (turned < 0.004) return;            // a quarter of a degree: wait until there is something to tell
            const double w = acos(fmin(1.0, dot(z[0], z0[0]))), c = acos(fmin(1.0, dot(z[1], z0[1])));
            if (turned < 0.2 && (w < 0.1 * c || c < 0.1 * w)) {      // not across a change of the camera
                const int k = c < w;
                votes[k]++; votes[!k] = 0;
                if (votes[k] >= 6) space = k;
            }
        }
        seen = true;
        memcpy(z0, z, sizeof z0); memcpy(view0, v, sizeof view0);
    }

    // Layer k: p its projection, r the matrix that finds a place in it, both changed; light its view; view the camera's; w x h its texels.
    // False: left alone, and why.
    bool put(int k, mat p, const mat light, mat r, const mat view, int w, int h)
    {
        why = "not known yet where its matrices start";
        if (space < 0 || k < 0 || k >= kLayers || w < 16 || h < 16) return false;
        mat b, a, bi, t, x, y;
        base(p, light, b);
        if (space) mul(b, view, a); else memcpy(a, b, sizeof a);
        why = "its projection isn't a straight one";
        if (!affine(a) || !invert(b, bi)) return false;
        double ux[3], uy[3], az[3], d[3];
        row(a, 0, ux); row(a, 1, uy); row(a, 2, az);
        const double hx = 1.0 / unit(ux), hy = 1.0 / unit(uy);
        unit(az);
        cross(ux, uy, d);
        why = "its directions aren't square to each other";
        if (!(fabs(dot(ux, uy)) < 2e-3) || !(fabs(dot(az, d)) > 0.999)) return false;
        why = "its size makes no sense";
        if (!(hx > 0.2 && hx < 5000.0 && hy > 0.2 && hy < 5000.0)) return false;
        // from the layer's picture to where it is read: sizes and places alone, whichever of the readings gives that
        mul(r, bi, t);
        if (!plain(t)) { mul(view, bi, x); mul(r, x, t); }
        if (!plain(t)) { mat vi; if (!invert(view, vi)) return false; mul(vi, bi, x); mul(r, x, t); }
        why = "its two matrices don't belong together";
        if (!plain(t)) return false;

        // the grid's directions
        if (fabs(d[axis]) > 0.95) axis = fabs(d[0]) < fabs(d[2]) ? 0 : 2;
        double e1[3], e2[3];
        for (int i = 0; i < 3; i++) e1[i] = (i == axis) - d[axis] * d[i];
        unit(e1);
        cross(d, e1, e2);
        // its size: a step of a twelfth more or less, taken back only when much less is needed
        layer& g = l[k];
        const double edge = 1.0 - 2.0 / (w < h ? w : h), need = sqrt(hx * hx + hy * hy) / edge;
        double c[3];
        for (int i = 0; i < 3; i++) c[i] = -a[12] * hx * ux[i] - a[13] * hy * uy[i];
        if (!g.have || need > g.size || need < 0.8 * g.size) {
            g.size = exp2(ceil(log2(need) * 8.0) / 8.0);
            memcpy(g.at, c, sizeof g.at);
            g.have = true;
        }
        const double tu = 2.0 * g.size / w, tv = 2.0 * g.size / h, cu = dot(c, e1), cv = dot(c, e2), ou = dot(g.at, e1), ov = dot(g.at, e2);
        const double su = ou + floor((cu - ou) / tu + 0.5) * tu, sv = ov + floor((cv - ov) / tv + 0.5) * tv;
        if (fabs(su - ou) + fabs(sv - ov) > 400.0)           // the grid is held near the camera: a sun that moves turns it about that point
            for (int i = 0; i < 3; i++) g.at[i] = e1[i] * su + e2[i] * sv;
        // from the game's picture of the layer to this one
        mat m = {}, ti;
        m[0] = dot(ux, e1) * hx / g.size; m[4] = dot(uy, e1) * hy / g.size; m[12] = (cu - su) / g.size;
        m[1] = dot(ux, e2) * hx / g.size; m[5] = dot(uy, e2) * hy / g.size; m[13] = (cv - sv) / g.size;
        m[10] = m[15] = 1.0;
        if (!invert(t, ti)) return false;
        mul(m, p, x); memcpy(p, x, sizeof x);
        mul(ti, r, x); mul(m, x, y); mul(t, y, r);
        why = "";
        return true;
    }
    void forget() { for (layer& g : l) g.have = false; }
};
