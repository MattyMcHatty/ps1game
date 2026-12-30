#ifndef ANZU_BOSS2_H
#define ANZU_BOSS2_H

#include <stdint.h>
#include "cage_mesh.h"

/* =========================================================================
   THE ANZU ENCOUNTER, PART TWO - the director of Caged Pillars
   =========================================================================
   THE OPENING (a cutscene: no control, no HUD), from the room's first frame,
   which is black: the first stage's death ended in black and the load ran behind
   it. Its own music starts in that black; the arena fades up out of it over
   four seconds, the clear colour to the garden's purple (SKY_FOG_*) with it.
   The first pillar rises (each rumbles for as long as it does, in
   grey dust round its foot that settles once it stands); the camera cuts to the middle and turns through the
   other three corners without stopping, over eight seconds, each of those
   pillars starting as it comes into view; it draws back and looks down
   at the middle, and the Anzu Enraged comes up out of red light there, in the
   air. Then back to the player where the fight will start.

   >>> THE LOAD COMES BEFORE THE MUSIC, NOT UNDER IT. <<< The track is CD audio
   and the drive cannot play it and read files at once (cdaudio_suspend). So
   the read is done in the black in silence, then the track starts, then the
   black is held a moment longer (B2_T_BLACK).

   THE FOG. During the scene it is pushed far out, so the whole arena is in
   the shot. As the camera returns it comes in to the chapter's distances
   (UW_FOG_NEAR/FAR), which is what the Bird Cage plays at.

   IT SPEAKS before the camera goes back: two lines, SFX_DMNSPEAK on each, over the
   first stage's dark strip (anzu_speech).

   THE FIGHT is src/anzu_enraged_fight.c's (src/anzu_enraged.h). The arena has no way
   out.

   THE DEATH (a cutscene again), from the blow that takes its last health. The music
   stops and the camera goes to it and stays; it opens itself and pulses red, faster
   and faster, until it is one red light; that turns white, and so does the screen.
   The white is held, and main.c takes it from there: to the third stage if the player
   carries Sharur and the Tablet of Destinies (src/anzu_sky.h), or else to the sign-off
   screen (src/trial_end.h).
   If the player died on the same frame, they died.
   ========================================================================= */

void anzu_boss2_reset(void);        /* new game / title                       */
void anzu_boss2_enter(void);        /* the room's init, AFTER its spawn       */
void anzu_boss2_update(void);
int  anzu_boss2_cutscene(void);
int  anzu_boss2_opening(void);      /* ...and it is the first of the two      */
int  anzu_boss2_finished(void);     /* it is dead and the screen is white     */
void anzu_boss2_draw_overlay(RenderContext *ctx);
/* The whole screen toward white, 0..255: the third stage's opening too. */
void anzu_white(RenderContext *ctx, int32_t level);
void anzu_boss2_look(CageLook *l);  /* the room's fog and light, this frame   */

#endif
