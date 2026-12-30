// gt5_menustyle.h - [menustyle] other colours for the game's menus (GT5_MENU_STYLE): a colour table for the look's pass
// (gt5_look_dx12.h) that is in use while the game shows its menus. No race, replay or start grid is drawn with it.
#pragma once

#include <string>
#include <vector>

namespace gt5look {

// The style's number: 0 = none (the game's own colours, or a name that isn't one), 1 bright, 2 night, 3 classic.
int style_of(const char* name);

// One colour of the finished picture (0..1 each) as the style shows it.
void style_colour(int style, const float in[3], float out[3]);

// The style as a colour table of n x n x n colours, red fastest. own, own_n, own_mix: the table the player has chosen
// (none: nullptr, 0), which the picture goes through first.
void style_table(int style, const float* own, unsigned own_n, float own_mix, std::vector<float>* rgb, unsigned* n);

// Does the game show its menus? view_age_ms: since a race's camera drew the last time, below 0 = it never did.
bool style_menus(long long view_age_ms);

}  // namespace gt5look
