// gt5_showcar.h - the car on show in the menus: its engine and its lamps (gt5_showcar.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>
struct ppu_context;
#ifdef __cplusplus
extern "C" {
#endif
int gt5_showcar_wanted(void);                                                        // GT5_REVS=1, and this executable has what it needs
int gt5_showcar_found(void);                                                         // the F1 menu: it can be switched on
int gt5_showcar_start(uint32_t opacity, uint32_t vis_word, uint32_t vis_bit);        // gt5_hud.cpp, once: a widget's fields
void gt5_showcar_page(struct ppu_context* ctx, uint32_t page);                       // gt5_hud.cpp: a menu page is drawn
void gt5_showcar_path_seen(const char* path);                                        // gt5_modfiles.cpp: a path the game looks up
// gt5_modfiles.cpp: a file of the game's volume, whole, through the game's own load function (a mod's file where one replaces it).
// ctx: the thread of the game's this is called on. got() once with what was loaded; 0: no such file, or not on this release.
int gt5_modfiles_fetch(struct ppu_context* ctx, const char* path, void (*got)(void* to, const unsigned char* p, size_t n), void* to);
#ifdef __cplusplus
}
#endif
