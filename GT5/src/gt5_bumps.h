// gt5_bumps.h - Stronger bumps (GT5_BUMPS=150, 200, 300; 100 = the game as it is): what bumps, kerbs, gear changes and hits add to the
// telemetry (shakers, motion seats), the vibration of the controller and the steering wheel's force. No game in here, so a small test can
// drive it (GT5/linux/test_bumps.cpp). gt5_telemetry.cpp feeds it with every update of the player's car.
//
//   springs     how fast each wheel's spring moves, from the game's own numbers (read_corners); where they can't be read, the body's own
//               movement up and down for all four. The telemetry gets them times the strength.
//   hit         the car's speed or direction changes faster than tyres can do it (5 g)
//   the pad     the more the strength, the more is added to the level the game sends: on a good road nothing
//   the wheel   one front wheel's spring moving against the other's jerks the rim; a hit and a gear change give a short shake. All of it
//               swings to both sides, so it never pulls the rim one way.
#pragma once
#include <math.h>
#include <string.h>

namespace gt5bumps {

struct In {
    double t = 0.0;                                   // seconds, a steady clock
    float speed = 0.0f, vel[3] = {0, 0, 0};           // m/s, the game's frame, [1] is up
    bool has_vel = false;
    float lat_g = 0.0f, throttle = 0.0f;
    int gear = 0;
    bool springs = false;                             // the next ones are known: front left, front right, rear left, rear right
    float spring[4] = {0, 0, 0, 0};                   // m/s, longer = positive
    float grip[4] = {1, 1, 1, 1};                     // the surface: 1 tarmac
    bool kerb[4] = {false, false, false, false};
};

struct Out {
    float travel[4] = {0, 0, 0, 0}, speed[4] = {0, 0, 0, 0};   // the springs for the telemetry: metres from rest, m/s
    float lon_g = 0.0f, lat_g = 0.0f;                 // a hit's, on top of the car's own
    float shake = 0.0f;                               // 0..1, on top of the vibration
    float jolt = 0.0f;                                // -1..1 of the wheel's force, on top of the steering
};

inline float clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

class Bumps {
public:
    // strength: 1 = nothing is added.
    Out step(const In& c, float strength)
    {
        Out o;
        const double gap = c.t - t_;
        const bool next = have_ && gap > 0.0 && gap <= 0.2;
        const float dt = next ? (float)gap : 0.0f;
        const float more = clamp(strength - 1.0f, 0.0f, 2.0f);
        if (!next) { const float side = side_sum_; *this = Bumps(); side_sum_ = side; }

        // The body up and down without the hills (gt5_telemetry.cpp, body_bounce).
        if (next && c.has_vel && fabsf(c.vel[1] - vel_[1]) <= 8.0f) {
            const float keep = 0.1f / (0.1f + dt), once = keep * (once_ + c.vel[1] - vel_[1]);
            fast_ = keep * (fast_ + once - once_);
            once_ = once;
        } else once_ = fast_ = 0.0f;

        // Hits: tyres and brakes change the speed along the road by some 3 g at most.
        if (next && c.has_vel) {
            const float dx = c.vel[0] - vel_[0], dz = c.vel[2] - vel_[2], dv = sqrtf(dx * dx + dz * dz);
            const float was = sqrtf(vel_[0] * vel_[0] + vel_[2] * vel_[2]), per = 1.0f / ((dt > 1.0f / 60.0f ? dt : 1.0f / 60.0f) * 9.80665f);
            const float g = dv * per, side = was > 3.0f ? (vel_[0] * dz - vel_[2] * dx) / was : 0.0f;
            const float along = was > 0.5f ? (vel_[0] * dx + vel_[2] * dz) / was : 0.0f;
            if (g < 4.0f && fabsf(c.lat_g) > 0.3f && fabsf(side) > 0.02f)       // a corner tells which side the game's frame calls right
                side_sum_ = clamp(side_sum_ + ((side > 0.0f) == (c.lat_g > 0.0f) ? 1.0f : -1.0f), -60.0f, 60.0f);
            wait_ -= dt;
            if (g > 5.0f && dv < 40.0f && wait_ <= 0.0f) {
                hit_ = 0.40f + 0.60f * clamp((g - 5.0f) / 20.0f, 0.0f, 1.0f);
                const float sign = fabsf(side_sum_) < 20.0f ? 0.0f : side_sum_ > 0.0f ? 1.0f : -1.0f;
                hit_lat_ = clamp(side * per * sign, -12.0f, 12.0f);
                hit_lon_ = clamp(along * per, -12.0f, 12.0f);
                hit_side_ = hit_lat_ < 0.0f ? -1.0f : 1.0f;
                hit_t_ = 0.0f;
                wait_ = 0.15f;                          // one, not one per update while it scrapes on
            }
        }
        if (next && c.gear != gear_ && c.speed > 2.0f) { shift_ = 0.30f + 0.35f * clamp(c.throttle, 0.0f, 1.0f); shift_t_ = 0.0f; }

        // The springs.
        const float moving = clamp((c.speed - 1.0f) / 9.0f, 0.0f, 1.0f);
        float road = 0.0f, rough = 0.0f, v[4];
        for (int i = 0; i < 4; i++) {
            v[i] = c.springs ? clamp(c.spring[i], -6.0f, 6.0f) : fast_;
            travel_[i] = (travel_[i] + v[i] * dt) * (0.25f / (0.25f + dt));
            const float f = clamp(c.springs ? (fabsf(v[i]) - 0.13f) / 0.90f : (fabsf(v[i]) - 0.055f) / 0.50f, 0.0f, 1.0f);
            const float feel = moving * (c.springs ? powf(f, 0.65f) : f * sqrtf(f));
            if (feel > road) road = feel;
            const float r = !c.springs ? 0.0f : moving * (c.grip[i] < 0.9f ? 0.45f : c.kerb[i] ? 0.22f : 0.0f);
            if (r > rough) rough = r;
        }

        if (more > 0.0f && next) {
            const float hit = hit_ * expf(-hit_t_ / 0.08f), shift = shift_ * expf(-shift_t_ / 0.035f);
            // A hit throws the car up and down on its springs, a gear change tips it: front and rear against each other.
            const float up = 0.030f * hit * sinf(6.2831853f * 8.0f * hit_t_), tip = 0.008f * shift * sinf(6.2831853f * 10.0f * shift_t_);
            for (int i = 0; i < 4; i++) {
                const float kick = up + (i < 2 ? tip : -tip);
                o.travel[i] = clamp(strength * (travel_[i] + kick), -0.25f, 0.25f);
                o.speed[i] = clamp(strength * (v[i] + (kick - kick_[i]) / dt), -6.0f, 6.0f);
                kick_[i] = kick;
            }
            const float fade = expf(-hit_t_ / 0.08f);
            o.lon_g = strength * hit_lon_ * fade;
            o.lat_g = strength * hit_lat_ * fade;
            o.shake = clamp(more * (0.35f * (road > rough ? road : rough) + 0.45f * hit + 0.30f * shift), 0.0f, 1.0f);
            float jerk = 0.5f * (v[1] - v[0]) * moving;
            jerk = !c.springs || fabsf(jerk) < 0.05f ? 0.0f : clamp(jerk - (jerk > 0.0f ? 0.05f : -0.05f), -1.0f, 1.0f);
            const float thud = hit_side_ * hit * sinf(6.2831853f * 12.0f * hit_t_), knock = 0.4f * shift * sinf(6.2831853f * 15.0f * shift_t_);
            o.jolt = clamp(0.20f * more * (jerk + thud + knock), -0.35f, 0.35f);
        }
        hit_t_ += dt; shift_t_ += dt;
        if (hit_t_ > 0.6f) hit_ = hit_lon_ = hit_lat_ = 0.0f;
        if (shift_t_ > 0.3f) shift_ = 0.0f;
        t_ = c.t; have_ = true; gear_ = c.gear;
        memcpy(vel_, c.vel, sizeof vel_);
        return o;
    }

private:
    double t_ = 0.0;
    bool have_ = false;
    int gear_ = 0;
    float vel_[3] = {0, 0, 0}, once_ = 0.0f, fast_ = 0.0f;
    float travel_[4] = {0, 0, 0, 0}, kick_[4] = {0, 0, 0, 0};
    float hit_ = 0.0f, hit_t_ = 0.0f, hit_lon_ = 0.0f, hit_lat_ = 0.0f, hit_side_ = 1.0f, wait_ = 0.0f;
    float shift_ = 0.0f, shift_t_ = 0.0f, side_sum_ = 0.0f;
};

}  // namespace gt5bumps
