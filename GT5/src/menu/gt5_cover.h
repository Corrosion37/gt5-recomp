// gt5_cover.h - [cover] the picture on the launcher's first page: once a session, out of a replay, the demo before the title or
// Photo Mode, the game's own 3D picture without its display (runtime/libs/video/rsx_cover.h), 1600 wide, as scratch\launcher.jpg.
#pragma once

namespace gt5m {

// Every picture, from gt5_menu.cpp. free: no menu, no question, no free camera. photo: Photo Mode is open.
void cover_frame(bool free, bool photo);

}  // namespace gt5m
