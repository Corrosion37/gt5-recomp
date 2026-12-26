// gt5_menufill.h - between gt5_hud.cpp, which finds the drawing of a page and the widgets' fields, and gt5_menufill.cpp,
// which takes the menus out to the edges of a picture wider than 16:9.
#pragma once

#include <stdint.h>

struct ppu_context;

// Where a widget keeps what the script's attributes set (gt5_hud.cpp's Fields), and the flag that cuts what it holds.
struct Gt5MenuFillWidget {
    uint32_t opacity, center, scale;      // floats (center, scale: x then y)
    uint32_t vis_word, vis_bit;           // the visible flag
    uint32_t dirty_word, dirty_bit;       // set after its size or place changed
    uint32_t vchg_word, vchg_bit;         // set after the visible flag changed
    uint32_t cut_word;                    // its top bit: what the widget holds is cut to its box
};

// Called once, when the executable is loaded. draw: the game's drawing of a page. wrap: sends the pages' drawing here.
// missing: what gt5_hud.cpp didn't find in this executable, nullptr = nothing.
void gt5_menufill_start(const Gt5MenuFillWidget* w, void (*draw)(ppu_context*), void (*wrap)(void), const char* missing);

// Draws a page (gpr[3]) with what it holds out at the edges. race: the page of the race display, whose pieces
// gt5_hud.cpp places. False: nothing to do here, the page isn't drawn yet.
bool gt5_menufill_draw(ppu_context* ctx, bool race);
