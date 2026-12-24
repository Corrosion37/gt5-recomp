// gt5_moves.h - what moves in a race, step by step, for the renderer: gt5_highfps.cpp calls these at its wrappers' places.
#pragma once
#include <stdint.h>
extern "C" {
int gt5_moves_on(void);
void gt5_moves_step(uint32_t now0, uint32_t now1, double t_us, double period_us);                     // the race's thread
void gt5_moves_car(uint32_t car, uint32_t status, uint32_t n_older, uint32_t n_newer);                // the drawing thread
void gt5_moves_camera(uint32_t status, uint32_t n_older, uint32_t n_newer);
void gt5_moves_end(uint32_t n_older, uint32_t n_newer);
}
