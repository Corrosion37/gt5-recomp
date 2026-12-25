// PS3_COCKPIT_STEADY (1 low, 2 medium, 3 high): bumps, kerbs and hits move the car around the driver's eye instead of the eye with
// the car (Jaquarous-Brown, GitHub discussion 213). gt5_cockpit.cpp runs it on the cockpit view's matrix after the game's own.
//
// The view keeps the car's direction left and right at once: a lag there would make the car harder to place. The nose going up and
// down, the lean and the eye's height each lose their quick part: d = (d + change) * exp(-dt / T) is a high-pass filter, so a hill, a
// banked turn or a long braking comes through after about T, and a bump mostly doesn't. The quick part taken out never passes a
// limit, so the dashboard stays where the driver looks. The height's change is measured against the slope of the road so far, over
// the distance driven and not over time: a picture that comes late would otherwise look like a bump on every hill.
#pragma once
#include <math.h>
#include <string.h>

struct SteadyView {
    bool live = false;
    float pitch = 0, roll = 0;             // of the last picture, radians
    float x = 0, y = 0, z = 0;             // the eye then, metres
    float slope = 0;                       // metres up a metre driven, smoothed
    float dp = 0, dr = 0, dy = 0;          // the quick parts
};

struct SteadyAmount { float seconds, turn, height; };   // T, the most it takes out: radians, metres

inline SteadyAmount steady_amount(int level)
{
    static const SteadyAmount k[4] = {{0, 0, 0}, {0.12f, 0.026f, 0.015f}, {0.25f, 0.052f, 0.030f}, {0.50f, 0.105f, 0.050f}};
    return k[level < 0 ? 0 : level > 3 ? 3 : level];
}

// Never past `most`, and straight through while it is small.
inline float steady_soft(float d, float most) { return most * tanhf(d / most); }
inline float steady_keep(float d, float most) { return d > 3.0f * most ? 3.0f * most : d < -3.0f * most ? -3.0f * most : d; }

// r: right, up, back, position (world, y up; metres). dt: seconds since the last call for this view. False: left as it was.
inline bool steady_step(SteadyView& s, float r[4][3], float dt, const SteadyAmount& a)
{
    const float* b = r[2];
    const float flat = sqrtf(b[0] * b[0] + b[2] * b[2]);
    if (!(a.seconds > 0.0f) || !(dt >= 0.0f) || !(flat > 0.5f)) { s.live = false; return false; }   // off, or the car on its nose
    const float hx = -b[0] / flat, hz = -b[2] / flat;              // forward, level
    const float right0[3] = {-hz, 0.0f, hx};                       // world up x back, level
    const float up0[3] = {b[1] * right0[2], b[2] * right0[0] - b[0] * right0[2], -b[1] * right0[0]};   // back x right0
    const float pitch = atan2f(-b[1], flat);
    const float along = r[0][0] * right0[0] + r[0][2] * right0[2];
    const float roll = atan2f(r[0][0] * up0[0] + r[0][1] * up0[1] + r[0][2] * up0[2], along);
    if (!(fabsf(roll) < 1.0f)) { s.live = false; return false; }   // on its side or its roof
    const float mx = r[3][0] - s.x, my = r[3][1] - s.y, mz = r[3][2] - s.z, ds = sqrtf(mx * mx + mz * mz);
    if (!s.live || dt > 0.25f || ds > 12.0f || fabsf(my) > 2.0f) { // the first picture, a pause, another place
        s = SteadyView();
        s.live = true;
    } else {
        const float keep = expf(-dt / a.seconds);
        s.dp = steady_keep((s.dp + pitch - s.pitch) * keep, a.turn);
        s.dr = steady_keep((s.dr + roll - s.roll) * keep, a.turn);
        s.dy = steady_keep((s.dy + my - s.slope * ds) * keep, a.height);
        if (ds > 0.02f) s.slope += (my / ds - s.slope) * (1.0f - keep);
    }
    s.pitch = pitch; s.roll = roll; s.x = r[3][0]; s.y = r[3][1]; s.z = r[3][2];

    const float p = pitch - steady_soft(s.dp, a.turn), q = roll - steady_soft(s.dr, a.turn);
    const float cp = cosf(p), sp = sinf(p), cq = cosf(q), sq = sinf(q);
    const float back[3] = {-cp * hx, -sp, -cp * hz};
    const float up1[3] = {back[1] * right0[2], back[2] * right0[0] - back[0] * right0[2], -back[1] * right0[0]};
    for (int i = 0; i < 3; i++) {
        r[0][i] = right0[i] * cq + up1[i] * sq;
        r[1][i] = up1[i] * cq - right0[i] * sq;
        r[2][i] = back[i];
    }
    r[3][1] -= steady_soft(s.dy, a.height);
    return true;
}
