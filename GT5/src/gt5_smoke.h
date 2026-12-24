// gt5_smoke.h - how much tyre smoke is drawn straight into the picture (gt5_smoke.cpp): its steps and its finder, for
// gt5_extradetail.cpp and linux/test_smoke.cpp.
#pragma once
#include <stdint.h>

static const int gt5_smoke_steps = 3;
// What is added to the game's 0.8 screens at each step of extra detail: 1.2, 1.6 and 2 screens. Not more: the limits of the
// smaller pictures go up with it six times as fast (gt5_smoke_limit).
static inline float gt5_smoke_extra(int step) { return step <= 0 ? 0.0f : 0.4f * (float)(step < gt5_smoke_steps ? step : gt5_smoke_steps); }
// The game's own sum: up to how many screens of smoke a picture of w x h is used, when up to `first` go into the picture.
static inline float gt5_smoke_limit(float first, int w, int h) { return (first * 1280.0f * 1080.0f - 552960.0f) / (float)(w * h); }

struct gt5_smoke_places {
    uint32_t draw_opd;      // the function descriptor of the particles' draw call; 0 = not found
    uint32_t forward_opd;   // the one of the function that leads to it from the class's second vtable
    uint32_t number;        // where in the smoke object the track's number is
    uint32_t sum;           // the instruction that adds the constant to it (for the test)
};
gt5_smoke_places gt5_smoke_find(void);
extern "C" int gt5_smoke_step(int step);
