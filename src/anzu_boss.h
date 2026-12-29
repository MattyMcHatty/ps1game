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

   THE END, for now: at 0 HP it is simply removed. No death sequence yet, no
   saved flag, the music plays on, and the cage has no way out - the next part
   of the fight goes here.
   ========================================================================= */

void anzu_boss_reset(void);     /* new game / title                          */
void anzu_boss_enter(void);     /* the cage's init: park; arms on update     */
void anzu_boss_update(void);
int  anzu_boss_cutscene(void);  /* 1 while the camera is the director's      */
void anzu_boss_draw_overlay(RenderContext *ctx);    /* the two lines         */

#endif
