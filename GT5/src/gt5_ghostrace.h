// gt5_ghostrace.h - "Race the ghosts" (GT5_GHOST_RACE): up to seven ghost laps at once on the track the player drives. gt5_ghostrace.cpp
// reads the laps and knows where each car is; menu/gt5_ghostrace_ui.cpp draws them.
#pragma once
#include <stdint.h>

#include "gt5_ghostlap.h"

struct Gt5GhostCar {
    char name[64];                 // UTF-8
    char car[64];
    int number;                    // 0..6: its place in the list of laps, for its colour
    uint32_t time_ms;              // its lap time
    int there;                     // 1: on the track at this moment (p, q); 0: its lap is over
    int gap_known;
    double gap_s;                  // + the player is behind it, at the place where the player is
    float p[3], q[4];
};

struct Gt5GhostPicture {
    int cars;
    Gt5GhostCar car[gt5ghost::kMost];
    gt5ghost::Camera camera;       // .ok: the picture's own camera is known
    float me[3];                   // the player's car
    double lap_ms;
};

extern "C" {
void gt5_ghostrace_start(void);                                        // gt5_telemetry_start: reads the setting and follows it
int gt5_ghostrace_wanted(void);                                        // 1: switched on; any thread, one load
void gt5_ghostrace_camera(uint32_t self, int is_view, const float m[16]);   // gt5_freecam.cpp: the race view's view or projection, as drawn
void gt5_ghostrace_car(double now_s, double lap_ms, int lap, uint64_t course, const float p[3]);   // gt5_telemetry.cpp: each step of the player's car
int gt5_ghostrace_read(Gt5GhostPicture* out);                          // the window's thread: for the picture that is shown now; 0: nothing to show
int gt5_ghostrace_beyond_latin(void);                                  // 1: a name has letters outside the menu's own font
}
