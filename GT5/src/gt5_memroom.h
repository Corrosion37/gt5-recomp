// gt5_memroom.h - see gt5_memroom.cpp
#pragma once
#include <stdint.h>
uint32_t gt5_memroom_heap();         // bytes the game's main heap may take
uint32_t gt5_memroom_graphics();     // bytes of graphics memory the game was told of
