#ifndef INTRO_H
#define INTRO_H

#include "render.h"

/* Opening sequence: runs between "NEW GAME" on the title screen and the first
   frame of the Delivery Area. See src/intro.c for the timeline. */

/* LoadImage of MANSION.TIM into x[448,512) y128.

   >>> NOT STARTUP-ONLY ANY MORE, AND THAT IS THE POINT OF IT. <<< It used to be
   read once in main()'s init block and never again, which made its VRAM page
   permanently untouchable: nothing could borrow it, because nothing could put
   it back. intro_start() calls this instead, so the still is read on the one
   transition that shows it and the page is an ordinary borrowable slot for the
   rest of the run — the same move zombies_upload_textures() made for the zombie
   pair. src/lumberer.c is what borrows it; tools/VRAM_MAP_CATACOMBS.txt says so.

   Safe to call from the frontend: intro_start() already does a
   sound_bank_select(), which is the same class of drive work, and the Load Game
   path blocks for seconds from the same update_title(). */
void intro_load_assets(void);
void intro_start(void);              /* called the moment New Game is confirmed */
void intro_update(void);
void intro_draw(RenderContext *ctx);
int  intro_finished(void);           /* 1 once, when the sequence is over       */

/* ---- The 5x7 fade-able font ------------------------------------------------
   Shared with src/credits.c, which is the same job (a screenful of text that
   fades on over a flat background) and must not be a second copy of the glyph
   table. Uppercase, digits, ", . @ ' ! ? / ( ) - _", the button codes of
   btn_glyph.h and space; anything else draws as a blank cell.
   `level` is 0-255 and `ot` is the OT bucket the runs are sorted into — the
   caller owns it, because the two screens draw over different things. Lines are
   centred horizontally; intro_text_width is exposed for checking a reworded line
   still fits inside 320px. */
int  intro_text_width(const char *s);
void intro_text_draw(RenderContext *ctx, const char *s, int y, int level, int ot);
/* ...and at a stated left edge and colour, optionally semi-transparent (see
   intro.c). Descent to Hell's lines use it. */
void intro_text_draw_at(RenderContext *ctx, const char *s, int x, int y,
                        uint8_t r, uint8_t g, uint8_t b, int ot, int semi);
/* ...and at a whole multiple of the size, which intro_text_width does not include. */
void intro_text_draw_scaled(RenderContext *ctx, const char *s, int x, int y, int scale,
                            uint8_t r, uint8_t g, uint8_t b, int ot, int semi);

#endif
