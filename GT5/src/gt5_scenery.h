// gt5_scenery.h - see gt5_scenery.cpp
#pragma once
#include <stdint.h>
#include "ppu_context.h"
typedef struct gt5_scenery_state { uint32_t store, all, most, gone, again, ahead, late, longest_ms; } gt5_scenery_state;
void gt5_scenery_numbers(gt5_scenery_state* o);
void gt5_scenery_clock(int64_t (*us)());                                       // tests: another clock
uint32_t gt5_scenery_need(const ppu_context* ctx, uint32_t return_address);    // bytes for all pieces of the track being put together; 0: not known
uint32_t gt5_scenery_tex_need(const ppu_context* ctx, uint32_t main_question); // the same for its textures; the address behind the question for main memory
void gt5_scenery_tex_numbers(uint32_t* gone, uint32_t* kept, uint32_t* again);
uint32_t gt5_scenery_tex_places();                                             // the most places a store of textures had beyond its own 1024
