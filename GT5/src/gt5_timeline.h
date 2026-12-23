// gt5_timeline.h -- gt5_busy.cpp's question to gt5_timeline.cpp.
#pragma once
#include <stdio.h>
// Records a twelfth of a second of the running game and writes the [tl] lines: which SPU job ran when, when the thread that
// walks the game's drawing worked and what it waited for, and where the game's own thread (thread_id, 0: none) waited.
// False when nothing could be recorded. fps: for the first line.
bool gt5_timeline(unsigned thread_id, double fps, FILE* out);
