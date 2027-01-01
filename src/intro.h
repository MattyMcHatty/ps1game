#ifndef INTRO_H
#define INTRO_H

#include "render.h"

/* Opening sequence: the title's flash, voice and fade, between "NEW GAME" and the
   opening video (\FMV\INTRO.STR, played by main.c). See src/intro.c.
   MANSION.TIM, the still the old text opening showed, is no longer on the disc:
   its VRAM page (x[448,512) y128) is an ordinary slot. */
void intro_start(void);              /* called the moment New Game is confirmed */
void intro_update(void);
void intro_draw(RenderContext *ctx);
int  intro_skipped(void);            /* 1: START ended it, so no video either    */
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
