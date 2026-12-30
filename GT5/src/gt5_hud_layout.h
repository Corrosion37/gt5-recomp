// gt5_hud_layout.h - [hudlay] the race display's pieces as the player has placed them: GT5's own (gt5_hud.cpp moves
// them) and the port's own (gt5_menu_ui.cpp draws them). Themes (GT5_HUD_THEME: a built-in one or a text file in
// GT5\hud) and the player's own changes on top (GT5_HUD_LAYOUT, written by the in-game menu's Race display page).
// Portable: no Windows, no game memory (the unit test builds it alone).
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { GT5_HUDP_GAME = 0, GT5_HUDP_PORT = 1 };

// One piece as placed. Across and down are points of the game's 1920 x 1080 display (on a wider picture the same
// points: 1080 of them from top to bottom); size and opacity are percent.
typedef struct Gt5HudEdit {
    int dx, dy;        // + right, + down
    int size;          // 100 = as the game; 25 .. 300
    int opacity;       // 100 = as the game; 0 .. 100
    int hidden;        // 1 = left out
} Gt5HudEdit;

typedef struct Gt5HudPieceInfo {
    const char* key;          // in theme files and GT5_HUD_LAYOUT
    const char* label;        // English (the menu looks it up in its languages)
    int kind;                 // GT5_HUDP_*
    // GT5's own: the race display's widget it is (a widget the display keeps by name), and up to two widgets of that
    // one's (by name) when the piece is part of it. NULL for the port's pieces.
    const char* widget;
    const char* child[2];
    float ax, ay;             // where it grows from when its size changes: parts of its box (0,0 top left, 1,1 bottom right)
    int x0, y0, x1, y1;       // about where it is at 16:9 with the game's places (points), for the menu's outline; 0 = unknown
} Gt5HudPieceInfo;

#define HUDLAY_PIECES_MAX 32

int gt5_hudlay_count(void);
const Gt5HudPieceInfo* gt5_hudlay_info(int i);
int gt5_hudlay_find(const char* key);                  // -1 = none

uint32_t gt5_hudlay_gen(void);                         // changes whenever what is in force changes
void gt5_hudlay_get(int i, Gt5HudEdit* out);           // what is in force for piece i (the theme, then the player's)
int gt5_hudlay_is_plain(const Gt5HudEdit* e);          // 1 = as the game
int gt5_hudlay_any(int kind);                          // 1 = some piece of this kind is not as the game
int gt5_hudlay_own(int i);                             // 1 = the player changed piece i on top of the theme

void gt5_hudlay_edit(int i, const Gt5HudEdit* e);      // the menu: piece i is now e (GT5_HUD_LAYOUT is written)
void gt5_hudlay_reset(int i);                          // back to the theme's place; i < 0: every piece

// Themes. Built-in ones first (id = a word), then the files in GT5\hud (id = the file's name without .txt).
int gt5_hudlay_theme_count(void);                      // reads the folder again
const char* gt5_hudlay_theme_id(int i);
const char* gt5_hudlay_theme_name(int i);              // what the menu shows (English for the built-in ones)
int gt5_hudlay_theme_current(void);                    // index of GT5_HUD_THEME's, -1 = none ("as the game")
// Writes GT5\hud\<name>.txt from what is in force now, picks it as the theme and clears the player's own changes.
// 0 = done; else a short reason in English.
const char* gt5_hudlay_save_theme(const char* name);
const char* gt5_hudlay_folder(void);                   // "hud"

void gt5_hudlay_hide(const char* key, int on);          // a party game: the game's own piece away for now, whatever the player has placed
void gt5_hudlay_shown(int i, Gt5HudEdit* out);         // gt5_hud.cpp: as gt5_hudlay_get, with that
void gt5_hudlay_start(void);                           // reads the settings and follows them (once, at start)
void gt5_hudlay_listen(void (*fn)(void));               // fn is called after what is in force changed

// Text in and out (the unit test; theme files; GT5_HUD_LAYOUT). set[i] = 1 where the text names piece i.
int gt5_hudlay_parse(const char* text, Gt5HudEdit* edits, unsigned char* set, int n);
int gt5_hudlay_write(const Gt5HudEdit* edits, const unsigned char* set, int n, char* out, int cap);   // one line
int gt5_hudlay_write_file(const Gt5HudEdit* edits, int n, const char* name, char* out, int cap);       // a theme file

#ifdef __cplusplus
}
#endif
