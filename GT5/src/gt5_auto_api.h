// gt5_auto_api.h - gt5_auto.cpp for gt5_extradetail.cpp, all on the refresh thread.
#pragma once
#include <stdint.h>

// At every vertical blank. 0 when nothing there is on Automatic.
int gt5_auto_beat(void);
// Once a second: what that second showed. race: a race or a replay was on the screen all of it. of60, full: the pictures shown, 1 = 60 a
// second, 1 = the rate that is asked for. card and thread: the shares of the second they worked, below 0 = not known; pool: how full the
// memory for drawing commands got.
void gt5_auto_second(bool race, float of60, float full, float card, float thread, float pool);
// How far out the detailed models go, times the game's distance. Changes while a track loads, or when the player changes a setting.
float gt5_auto_distance(void);
// The descriptor of the function that starts a track's loading in the loaded executable, 0 if not found.
uint32_t gt5_auto_find(void);
