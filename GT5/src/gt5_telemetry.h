// gt5_telemetry.h - the player's car as gt5_telemetry.cpp reads it from the game, for the UDP output there and
// for the in-game menu's pedal display and lap time difference (gt5_menu_ui.cpp).
#pragma once

#include <stdint.h>

enum {
    GT5T_CAR = 1u << 0,          // rpm, speed, gear, pedals, steering wheel, boost, oil, lateral G
    GT5T_VELOCITY = 1u << 1,     // vel[] (agrees with speed)
    GT5T_FUEL = 1u << 2,         // fuel, fuel_capacity (the car uses fuel in this race)
    GT5T_REDLINE = 1u << 3,      // rpm_redline
    GT5T_LAP = 1u << 4,          // lap, lap_time_ms, last_lap_ms, best_lap_ms, finished, total_time_ms
    GT5T_POSITION = 1u << 5,     // position, cars
    GT5T_LAPS_TOTAL = 1u << 6,   // laps_total
    GT5T_DELTA = 1u << 7,        // delta_s: a whole lap of this drive is there to compare with
    GT5T_DISTANCE = 1u << 8,     // lap_distance_m: this lap was followed from its start
    GT5T_WHEELS = 1u << 9,       // slip_brake, slip_drive, wheel_ms
    GT5T_TYRES = 1u << 10,       // tyre_left, tyre_heat (read while the phone dashboard is on)
};

typedef struct Gt5CarState {
    uint32_t seq;              // +1 per published update
    uint32_t valid;            // GT5T_* bits; a field whose bit is clear is zero
    double host_time;          // seconds, steady clock, when it was read

    // engine / drivetrain (GT5T_CAR)
    float rpm;                 // engine speed from its angular velocity
    float rpm_tacho;           // what the car's own rev counter shows (follows rpm with a lag)
    int32_t gear;              // 0 = reverse, 1.. = forward gears (the game's own byte)
    float speed_ms;            // metres per second
    float throttle;            // 0..1, the pedal
    float accel;               // 0..1, the accelerator after the game's own processing
    float brake;               // 0..1
    float handbrake;           // 0..1
    float steering_wheel;      // the cockpit steering wheel's angle as the game keeps it
    float steer;               // -1 left .. +1 right: the angle over the largest seen in this drive (see steer_sure)
    int32_t steer_sure;        // 1 = left and right were told apart from the controller (gt5_telemetry_steer_hint)
    float boost;               // as the dashboard's boost gauge reads it
    float oil_pressure;        // as the dashboard's oil gauge reads it
    float lat_g;               // sideways acceleration as the dashboard reads it
    float lon_g;               // forward acceleration in g, worked out here from the speed
    float rpm_redline;         // GT5T_REDLINE: the rpm the shift light compares with
    int32_t shift_light;       // 1 = the game's shift indicator is on

    float slip_brake;          // GT5T_WHEELS: how much slower than the road the slowest wheel turns, in parts of the
    float slip_drive;          // road's speed (taken as 15 m/s or more); how much faster the fastest one turns

    float vel[3];              // GT5T_VELOCITY: m/s in the game's frame
    float fuel;                // GT5T_FUEL
    float fuel_capacity;

    // race (GT5T_LAP / GT5T_POSITION / GT5T_LAPS_TOTAL)
    int32_t lap;               // current lap, 1-based (0 before the car first crosses the line)
    int32_t laps_total;        // 0 = not a lap race / unknown
    int32_t position;          // 1-based
    int32_t cars;              // entries in the race
    uint32_t lap_time_ms;      // running time of the current lap
    uint32_t last_lap_ms;      // 0 = none yet
    uint32_t best_lap_ms;      // 0 = none yet
    uint32_t total_time_ms;    // the race time once finished, else 0
    int32_t finished;          // 1 = this car has finished
    int32_t entry_index;       // the player's entry in the race status

    // [finish4] the lap record's own fields behind lap and total_time_ms (GT5T_LAP), for the finish at the line
    int32_t lap_word;          // the record's lap word
    int32_t lap_over;          // its override (lap = override if set; 1.00: a word, 2.x: a short)
    int32_t lap_max;           // 2.x: the short lap is the larger of lap_word and this; 1.00: 0
    uint32_t total_any_ms;     // the total time field whether or not the finished flag is set (0 = none)

    // worked out here while driving
    float lap_distance_m;      // GT5T_DISTANCE: metres driven in this lap (the speed added up)
    float total_distance_m;    // metres driven since this car was first seen
    float delta_s;             // GT5T_DELTA: this lap's time minus the reference lap's at the same distance
    uint32_t ref_lap_ms;       // the reference lap's time (the best whole lap of this drive), 0 = none

    float wheel_ms[4];         // [wheels] GT5T_WHEELS: how fast each tyre turns, as m/s at its tread (front left, front
                               // right, rear left, rear right; the sign of the road's speed under it)
    float tyre_left[4];        // [dash] GT5T_TYRES: what is left of each tyre, 1 new .. 0 worn, as the race display's bars
    float tyre_heat[4];        // its warmth as the race display colours it: up to 80 cold, 120 just right, 150 too hot
} Gt5CarState;

#ifdef __cplusplus
extern "C" {
#endif
void gt5_telemetry_start(void);                  // once, when the game is loaded (gt5_cockpit.cpp's start-up hook)
int gt5_telemetry_found(void);                   // 1: the car's data can be read in this executable
void gt5_telemetry_frame(void);                  // once a picture, on the window's thread
int gt5_car_state_fresh(void);                   // 1: the player is driving right now (cheap; any thread)
int gt5_car_state_read(Gt5CarState* out);        // 0: not driving, or nothing asked for the data
void gt5_telemetry_steer_hint(float right);      // the controller's steering right now, -1 left .. +1 right
int gt5_lap_record_words(uint32_t* out, int n, int* clock_word);   // [finish5] the player's lap record, n words max
#ifdef __cplusplus
}
#endif

// ---- [radar] the other cars around the player's (GT5_HUD_RADAR; drawn by gt5_menu_ui.cpp) ----------------------
#define GT5_RADAR_MAX 32

typedef struct Gt5RadarCar {
    float ahead, right;            // metres from the middle of the player's car: + ahead of it, + to its right
    float dir_ahead, dir_right;    // which way that car points, a unit vector in the same frame (0,1 = as the player)
    float dist;                    // metres, sqrt(ahead^2 + right^2)
} Gt5RadarCar;

typedef struct Gt5Radar {
    int32_t count;                 // cars in car[], nearest first (within the range asked for, the player's own left out)
    int32_t others;                // other cars read in this update, any distance
    double host_time;              // seconds, steady clock, when it was read
    Gt5RadarCar car[GT5_RADAR_MAX];
} Gt5Radar;

#ifdef __cplusplus
extern "C" {
#endif
int gt5_radar_found(void);                           // 1: the cars' positions can be read in this executable
int gt5_radar_read(Gt5Radar* out, float range_m);    // 0: not driving, the radar is off, or no race's car list yet
#ifdef __cplusplus
}
#endif

// [rig-world] The same poses in the world, for the test rig's driver (gt5_rigstate.cpp, GT5_RIG=1): every other car
// with a good pose (no range or level filter), with its race entry, and the player's own. Read with the radar.
typedef struct Gt5RadarWorldCar {
    float pos[3];                  // world position, metres (z up)
    int32_t entry;                 // its entry in the race's car list (the same car all race)
} Gt5RadarWorldCar;
typedef struct Gt5RadarWorld {
    int32_t count;                 // cars in car[] (the player's own left out)
    uint32_t seq;                  // Gt5CarState.seq of the player's update they were read at
    double host_time;              // seconds, steady clock
    float me[3];                   // the player's car: world position
    float fwd[2], right[2];        // its front and its right, level unit vectors (the radar's, its checks included)
    Gt5RadarWorldCar car[GT5_RADAR_MAX];
} Gt5RadarWorld;
#ifdef __cplusplus
extern "C" {
#endif
int gt5_radar_world(Gt5RadarWorld* out);             // 0: as gt5_radar_read (no staleness check: see host_time)
#ifdef __cplusplus
}
#endif
// ---- [/radar] ---------------------------------------------------------------------------------------------------

// ---- [engineer] the race as the engineer sees it (gt5_spotter.cpp): the cars next in the running order and how worn the tyres are ----
#define GT5_RACE_VIEW_MAX 64
typedef struct Gt5RaceViewCar {
    int32_t ok;                    // its place is known
    float pos[3];                  // world position, metres (z up)
    int32_t lap;                   // as Gt5CarState.lap
    uint32_t lap_ms, last_ms;
} Gt5RaceViewCar;
typedef struct Gt5RaceView {
    double host_time;              // seconds, steady clock
    int32_t cars, me;              // entries in car[], the player's
    int32_t ahead, behind;         // the entries before and after the player's in the running order; -1: none (or only ghosts)
    int32_t wear_ok;               // this race wears tyres
    float wear[4];                 // front left, front right, rear left, rear right: 0 new .. 1 worn out
    Gt5RaceViewCar car[GT5_RACE_VIEW_MAX];
} Gt5RaceView;
#ifdef __cplusplus
extern "C" {
#endif
int gt5_race_view_read(Gt5RaceView* out);            // 0: not driving, nobody asked, or no race data here
#ifdef __cplusplus
}
#endif
