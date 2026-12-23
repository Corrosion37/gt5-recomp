// gt5_owncore.h -- a processor core of its own for the thread that draws ("rsx walker"); see gt5_owncore.cpp.
#pragma once
#include <stdint.h>

struct gt5_owncore_thread {
    unsigned long tid;
    const char* kind;     // as in the [threads] line
    double used;          // % of a core in the period
    bool sound;           // the sound's job thread ("spurs jc"): it stays where the runtime put it
};
// gt5_threadstats.cpp, once a period: every thread of the game, how much of a core the drawing thread used (100 = one),
// how long the period was.
void gt5_owncore_period(const gt5_owncore_thread* threads, int n, double walker_used, double seconds);

// The rest is plain arithmetic, apart for linux/test_owncore.cpp.
struct gt5_owncore_cpu {
    int id;               // logical processor
    int core;             // the physical core it belongs to
    int cls;              // higher = a faster kind of core
    int pref;             // higher = the system's preferred core
    unsigned l3_kb;       // the last cache it shares
};
// The logical processors of the core to give away (bit = id), 0 = none: at least four fast cores with two logical
// processors each. *fast_cores = how many such cores there are.
uint64_t gt5_owncore_pick(const gt5_owncore_cpu* cpus, int n, int* fast_cores);

// On and off by turns in slow scenes, off on, on off, off on, ...: a pair's difference in frame rate counts once.
struct gt5_owncore_measure {
    int preset;           // what applies while nothing is known, and when no difference shows
    int on;               // now
    int second;           // the pair's second period is running
    int pairs, done;
    double first_fps, sum, sum2, fps[2];
};
void gt5_owncore_begin(gt5_owncore_measure* m, int preset);
// A period with the state m->on ended. Returns the state of the next one.
int gt5_owncore_step(gt5_owncore_measure* m, double fps, double walker_used);
// Mean difference (0.05 = 5 % more frames with it) and its standard error.
void gt5_owncore_result(const gt5_owncore_measure* m, double* mean, double* error);
