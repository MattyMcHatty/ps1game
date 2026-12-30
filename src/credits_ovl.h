#ifndef CREDITS_OVL_H
#define CREDITS_OVL_H

#include <stdint.h>
#include "render.h"

/* THE CREDITS' OVERLAY: src/credits_ovl.c, between it and src/credits.c only. It is
   linked to run in the room arena (ldscripts/game.ld) and is not in RAM until
   credits_start() reads it, so ONLY credits.c may call these. */
void credits_ovl_start(int with_tablet, int since);   /* since: a VSync(-1)     */
void credits_ovl_palettes(void);                      /* once the TIMs are in   */
void credits_ovl_update(void);
void credits_ovl_draw(RenderContext *ctx);

/* Its first and last words. The tag is where this build's program ends, so a file
   from another build does not pass for this one's. */
extern uint8_t _end[];
#define CREDITS_OVL_TAG ((uint32_t)_end)
extern const uint32_t credits_ovl_head, credits_ovl_tail;

/* Shared, and always in RAM (credits.c). */
enum { CR_OFF, CR_FADE, CR_WAIT, CR_SCROLL, CR_HOLD, CR_OUT, CR_PAGE, CR_CARD, CR_DONE };
enum { T_LOGO_A, T_LOGO_B, T_ER, T_ATOMIC, T_COUNT };
extern int     credits_state;
extern int32_t credits_t;
extern int     credits_tex[T_COUNT];

#endif
