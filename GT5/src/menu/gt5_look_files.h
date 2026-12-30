// gt5_look_files.h - [looks2] the colour look's settings and the files in GT5\looks (gt5_look_files.cpp): the saved
// looks (.txt) and the colour tables (.cube). For gt5_menu.cpp and the menu's rows (gt5_menu_wlook.cpp).
#pragma once

#include <string>
#include <vector>

namespace gt5look {

struct Params;

// Every GT5_LOOK* setting (a saved look's lines instead, while GT5_LOOK_FILE names one) into *out, the colour table
// sent on its way (lut_set) when it changed. True: the picture changes, so the pass is worth running.
// menus: the game shows its menus, so GT5_MENU_STYLE counts (gt5_menustyle.h).
bool read_settings(Params* out, bool menus = false);

// GT5\looks: next to settings.bat (gt5_settings_path), or .\looks.
std::string looks_dir();

// A .cube file (Adobe/Resolve 3D table): n x n x n colours, red fastest. False with *why in plain words.
bool parse_cube(const char* text, size_t len, std::vector<float>* rgb, unsigned* n, std::string* why);

// The files in GT5\looks ending in ext (".txt": names without it; ".cube": whole names), sorted, at most max.
int list_files(const char* ext, char (*names)[64], int max);

}  // namespace gt5look
