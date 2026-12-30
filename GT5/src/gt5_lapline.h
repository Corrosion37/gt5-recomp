// [laps] gt5_lapline.cpp: the line of every clean lap (GT5_LAP_LINES), for the launcher's lap comparison.
#pragma once
#include <stdint.h>

struct Gt5LapCar {
    float speed, throttle, brake, steer;   // m/s, 0..1, 0..1, -1 left .. +1 right
    int gear;                              // 0 reverse, 1.. forward
    float pos[3];                          // metres, z up; only with `placed`
    int placed;
    uint64_t car;                          // its number in the car database, 0 = not known
};

// One update of the player's car, 60 a second.
struct Gt5LapNow {
    uint32_t lt;                           // this lap's clock, ms
    double dist;                           // metres driven since the line
    int whole;                             // this lap was followed from the line
    int crossed;                           // the line was crossed in this update, or the race began anew
    uint32_t done_ms;                      // with `crossed`: the time of the lap that ended at the line, 0 = the race began anew
    double done_dist;                      // its length
    int done_whole;                        // it was followed from the line to the line
    int final;                             // the race's last lap: the game may take the car away at the line, without another lap
    uint32_t last_ms;                      // the game's own time of the lap before, 0 = none
    int spoiled;                           // not the player's own driving: the autopilot, a replay
    int changed;                           // a car mod or the tyre grip setting is on
    uint64_t course;                       // the track's number, 0 = not known
    Gt5LapCar me;
    int ghosts;                            // cars of a time trial that can't be touched
    Gt5LapCar ghost[2];
};

extern "C" int gt5_lapline_wanted(void);                   // 1 while GT5_LAP_LINES is on
extern "C" void gt5_lapline_start(void);
extern "C" void gt5_lapline_update(const Gt5LapNow* now);  // never two at a time (gt5_telemetry.cpp's lock)
