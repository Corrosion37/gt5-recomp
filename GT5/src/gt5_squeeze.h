// gt5_squeeze.h -- Windows runs the whole game on two processors and lets the others sleep; see gt5_squeeze.cpp.
#pragma once
#include <stdint.h>
#include "gt5_owncore.h"

// gt5_threadstats.cpp: the game's threads, once a period; and once a second.
void gt5_squeeze_threads(const gt5_owncore_thread* threads, int n);
void gt5_squeeze_second(void);
// This thread has its processors from here: gt5_owncore.cpp leaves it alone.
bool gt5_squeeze_holds(unsigned long tid);
// Threads are spread out for a while: the on/off trial of gt5_owncore.cpp waits for the end. Not once it is for good.
bool gt5_squeeze_active(void);
// Job threads are tied to one of these processors: no trial of giving them to the drawing thread alone.
bool gt5_squeeze_uses(uint64_t cpus);

// The rest is plain arithmetic, apart for linux/test_squeeze.cpp.
// busy: % of each processor the game may use, over a second; game: % of a core the threads used that run there; top: the most
// one of them used. Returns how many processors the game was squeezed onto, 0 = it wasn't.
int gt5_squeeze_rule(const double* busy, int processors, double game, double top, double fps);
// The same, by what Windows says: `parked` of n are asleep while the game has work for more than are awake. It sees the start of a
// race there 10 s before the rule above, which wants the awake ones full. Returns how many are awake, 0 = nothing to do.
int gt5_squeeze_asleep(int parked, int n, double game, double top, double fps);
// Was it worth it? 3 s after the threads were spread out for the reason above.
bool gt5_squeeze_helped(double fps_before, double fps);
struct gt5_squeeze_state { int on, left, times, seen, again; };
// A second ended. again: pick the threads anew. Returns whether the job threads are to be spread out during the next one.
int gt5_squeeze_step(gt5_squeeze_state* s, int squeezed);
// Which processors the k-th busiest job thread gets (0 = as before): the ones of a core that was idle, the fastest kind first,
// one thread for each processor.
uint64_t gt5_squeeze_place(const gt5_owncore_cpu* cpus, const double* busy, int n, int k);
