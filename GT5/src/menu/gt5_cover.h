// gt5_cover.h - [cover] the picture on the launcher's first page: out of a replay, the pages before and after a race, the demo before
// the title or Photo Mode, a new one every five minutes at most; the game's own 3D picture without its display
// (runtime/libs/video/rsx_cover.h), 1600 wide, as scratch\launcher.jpg.
#pragma once

namespace gt5m {

// Every picture, from gt5_menu.cpp. free: no menu, no question, no free camera. photo: Photo Mode is open.
void cover_frame(bool free, bool photo);

}  // namespace gt5m
