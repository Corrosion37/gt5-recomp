// gt5_cmdpool.h - the memory for a picture's drawing commands (gt5_cmdpool.cpp). Both from the refresh thread.
#pragma once

void gt5_cmdpool_beat();      // at every vblank beat
float gt5_cmdpool_share();    // the most of the pool a picture of the last second used, 1 = all; below 0: not known
