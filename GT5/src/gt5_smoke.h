// gt5_smoke.h - tyre smoke at the picture's own resolution (gt5_smoke.cpp): its steps and its finder, for
// gt5_extradetail.cpp and linux/test_smoke.cpp.
#pragma once
#include <stdint.h>

static const int gt5_smoke_steps = 3;
// What is added to the game's 0.8 screens at each step of extra detail: 2.4, 4 and 8 screens.
static inline float gt5_smoke_extra(int step) { return step <= 0 ? 0.0f : step == 1 ? 1.6f : step == 2 ? 3.2f : 7.2f; }

struct gt5_smoke_places {
    uint32_t draw_opd;      // the function descriptor of the particles' draw call; 0 = not found
    uint32_t forward_opd;   // the one of the function that leads to it from the class's second vtable
    uint32_t number;        // where in the smoke object the track's number is
    uint32_t sum;           // the instruction that adds the constant to it (for the test)
};
gt5_smoke_places gt5_smoke_find(void);
extern "C" int gt5_smoke_step(int step);
