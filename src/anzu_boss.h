#ifndef ANZU_BOSS_H
#define ANZU_BOSS_H

#include "render.h"

/* =========================================================================
   THE ANZU ENCOUNTER, PART ONE - the director. The body and the fight are
   src/anzu.h.
   =========================================================================
   THE OPENING (a cutscene: no control, no HUD), from the first frame in the
   Bird Cage. The camera pans from the gate to the far end and looks down on the
   Anzu Emergent in its poise; the bosses' music starts as it arrives. It rises
   (the poise clip backwards), rears and slams, and stands idling through its
   two lines, SFX_DMNSPEAK on each. The camera goes back to the player and the
   fight starts.

   THE DEATH (a cutscene again), from the blow that takes its last health. The
   music stops, it freezes as it is and the camera goes to it; it goes red,
   shaking and lit from inside, to SFX_EXPLODE, and fades to nothing. The arena
   goes out round it as it does - bars, floor, sky and clear colour to black,
   and then not drawn. The black is held, and main.c loads CAGED PILLARS
   (src/caged_pillars.h) behind it, which frees everything this stage held.
   If the player died on the same frame, they died: no death scene.
   ========================================================================= */

void anzu_boss_reset(void);     /* new game / title                          */
void anzu_boss_enter(void);     /* the cage's init: park; arms on update     */
void anzu_boss_update(void);
int  anzu_boss_cutscene(void);  /* 1 while the camera is the director's      */
int  anzu_boss_leaving(void);   /* 1 once it is dead and the screen is black */
int32_t anzu_boss_room_light(void);     /* 256, and to 0 round the death     */
void anzu_boss_draw_overlay(RenderContext *ctx);    /* the two lines         */
/* What the Anzu says, over its dark strip: one line, or two (b may be NULL). The
   second stage's too (src/anzu_boss2.c). 40 characters a line at most. */
void anzu_speech(RenderContext *ctx, const char *a, const char *b);

#endif
