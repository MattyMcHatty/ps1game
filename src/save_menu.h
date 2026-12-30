#ifndef SAVE_MENU_H
#define SAVE_MENU_H

#include "render.h"

/* The memory-card save flow, opened by pressing Circle next to a save point.
   Visually mirrors the pause menu (dimmed backdrop + bordered panel). It walks
   the player through: pick a card slot -> pick "new" or an existing save to
   overwrite -> confirm -> write -> result, then returns to the game. */

void save_menu_open(void);              /* enter the flow (seeds button edges) */

/* The same flow for the END CREDITS (src/credits.c), which have already reset the
   game: it writes that brand new game as SAVE_TITLE_NEW_GAME_PLUS, and closing it
   sets save_menu_closed() instead of going back to a room. A save that fails goes
   back to the card choice, so a missing card does not cost the player the prize. */
void save_menu_open_new_game_plus(void);
int  save_menu_closed(void);
/* 1 while the Atomic Rounds window is up. The crosshair is drawn in front of every
   menu and would sit in the middle of this one. */
int  save_menu_converting(void);
void save_menu_update(void);            /* per-frame input + the deferred write */
void save_menu_draw(RenderContext *ctx);

#endif
