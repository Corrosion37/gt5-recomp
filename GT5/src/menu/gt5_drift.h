// gt5_drift.h - [drift] the drift display's arithmetic (GT5_HUD_DRIFT, drawn by gt5_drift_ui.cpp): the angle between
// where the player's car points and where it goes, and the port's own drift points. No game reading and no drawing
// here, so tools\drift_test.cpp checks it on its own. Job wlook, item 42 of the 17 Dec list.
//
// The points are the port's own, not the game's Drift Trial score (which this display does not read):
//   - a drift runs while the car moves at 30 km/h or more with an angle of 10 degrees or more;
//   - each second of it is worth angle (degrees) x speed (km/h) / 10 points (30 degrees at 80 km/h: 240 a second);
//   - every time the drift goes over to the other side within a run, all that follows counts a quarter more, up to three
//     times as much (x1.25, x1.5 .. x3);
//   - one drift into the next is one run while the car is out of a drift for less than a second; then the run is
//     banked: it is the last run, and the best run if it beats it;
//   - a spin (more than 100 degrees at 30 km/h or more) loses the run: nothing is banked.
#pragma once

#include <math.h>

namespace gt5drift {

const float kMinSpeed = 30.0f / 3.6f;   // m/s
const float kMinAngle = 10.0f;          // degrees
const float kSpinAngle = 100.0f;        // degrees
const double kLink = 1.0;               // seconds out of a drift that still belong to the run
const int kChainMax = 8;                // changes of side that count

// The drift angle in degrees, -180..180: + = the car moves to the right of where it points. v: the car's velocity
// over the ground (world x, y), f and r: its front and its right (unit, level, the same frame). 0 below 1 m/s.
inline float angle_deg(const float v[2], const float f[2], const float r[2])
{
    const float along = v[0] * f[0] + v[1] * f[1], side = v[0] * r[0] + v[1] * r[1];
    if (along * along + side * side < 1.0f) return 0.0f;
    return atan2f(side, along) * (180.0f / 3.14159265f);
}

struct Score {
    float run = 0.0f;          // points of the run going on (0: none)
    float last = 0.0f;         // the last run banked
    float best = 0.0f;         // the best run banked on this track (gt5_drift_ui.cpp keeps it from one day to the next)
    int chain = 0;             // how often this run changed sides
    int side = 0;              // the side of the drift now: -1, 1; 0 none in this run yet
    int banked = 0;            // counts the runs banked
    bool record = false;       // the last one banked beat the best
    bool drifting = false;     // in a drift right now
    bool spun = false;         // the last run ended in a spin (shown until the next drift)
    double out_since = -1.0;   // when the car came out of the drift (-1: in one, or no run)
};

inline float times(const Score& s) { return 1.0f + 0.25f * (float)(s.chain < kChainMax ? s.chain : kChainMax); }

// One step: the angle in degrees (-180..180), speed in m/s, dt seconds since the last step, now in seconds.
inline void step(Score& s, float angle, float speed, float dt, double now)
{
    const float abs_angle = fabsf(angle);
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.25f) dt = 0.25f;               // a pause or a hitch is not drifting time
    const bool fast = speed >= kMinSpeed;
    if (fast && abs_angle > kSpinAngle) {     // a spin: the run is lost
        if (s.run > 0.0f) s.spun = true;
        s.run = 0.0f;
        s.drifting = false;
        s.out_since = -1.0;
        s.chain = s.side = 0;
        return;
    }
    if (fast && abs_angle >= kMinAngle) {
        const int side = angle < 0.0f ? -1 : 1;
        if (s.run <= 0.0f) s.chain = 0;
        else if (s.side && side != s.side) s.chain++;
        s.side = side;
        s.drifting = true;
        s.spun = false;
        s.out_since = -1.0;
        s.run += abs_angle * (speed * 3.6f) / 10.0f * dt * times(s);
        return;
    }
    s.drifting = false;
    if (s.run <= 0.0f) return;
    if (s.out_since < 0.0) s.out_since = now;
    if (now - s.out_since >= kLink) {         // out for long enough: the run is banked
        s.last = s.run;
        s.record = s.run > s.best;
        if (s.record) s.best = s.run;
        s.banked++;
        s.run = 0.0f;
        s.out_since = -1.0;
        s.chain = s.side = 0;
    }
}

}  // namespace gt5drift
