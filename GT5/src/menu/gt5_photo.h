// gt5_photo.h - [photo] Photo Mode in the free camera (gt5_photo.cpp) and [campath] the free camera's camera path
// (gt5_camera_path.cpp): what the menu's files call. Menu side only (Windows); the free camera itself is
// GT5/src/gt5_freecam.cpp.
#pragma once
#include <stdint.h>
#include <filesystem>
#include "gt5_photo_dx12.h"

struct gt5_setting_def;

namespace gt5m {

// ---- Photo Mode (gt5_photo.cpp) ----------------------------------------------------------------------------
// A key while the free camera is on and the menu is closed (gt5_menu.cpp's window code): true = Photo Mode took it.
bool photo_key(unsigned vk, bool repeat);
// The screenshot key (F8): true = the photo panel is open and takes the photo instead.
bool photo_take_key();
// The controller, as the menu's feed has it (only while the free camera may have it: menu closed).
void photo_pad(bool usable, unsigned buttons);
// The panel is up: the frame is built for it (gt5_menu.cpp build_frame), and drawn by ui_build_photo().
bool photo_panel_shown();
void ui_build_photo();
// The Camera page's rows (gt5_menu_ui.cpp), shown with the free camera's.
const gt5_setting_def* photo_rows(int* n);
// The renderer's side (gt5_menu_dx12.cpp, once per picture sent to the window): Photo Mode wants this frame;
// what to do with this picture (w x h: the back buffer); a save that couldn't be recorded after all.
bool photo_wanted();
void photo_plan(unsigned w, unsigned h, gt5photogpu::Frame* out);
void photo_save_failed();
void photo_written(const float* rgba, unsigned w, unsigned h, size_t pitch);   // gt5photogpu::Done
void photo_renderer(bool can);   // the renderer can take photos (Direct3D 12 without frame generation)
// [shot] An F8 screenshot was written (on gt5_shot_dx12.cpp's thread): with a crop, a border or a caption chosen,
// a framed copy beside it (rows of blue, green, red bytes).
void photo_shot_framed(const std::filesystem::path& file, const uint8_t* bgr, unsigned w, unsigned h);

// ---- the camera path (gt5_camera_path.cpp) -------------------------------------------------------------------
bool campath_key(unsigned vk, bool repeat, bool shift);   // as photo_key
void campath_frame();                                     // once a frame (gt5_menu.cpp build_frame)
const gt5_setting_def* campath_rows(int* n);              // the Camera page's rows

// ---- from the menu's files, for these two ---------------------------------------------------------------------
const char* menu_text(const char* en, const char* zh);   // gt5_menu_ui.cpp: T(), the menu's language
void rec_switch(bool on);                                // gt5_menu.cpp: the video recorder (F10) on or off
bool rec_is_on();

}  // namespace gt5m
