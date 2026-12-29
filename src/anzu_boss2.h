#ifndef ANZU_BOSS2_H
#define ANZU_BOSS2_H

#include <stdint.h>
#include "cage_mesh.h"

/* =========================================================================
   THE ANZU ENCOUNTER, PART TWO - the director of Caged Pillars
   =========================================================================
   THE OPENING (a cutscene: no control, no HUD), from the room's first frame,
   which is black: the first stage's death ended in black and the load ran behind
   it. The bosses' music starts in that black; the arena fades up out of it over
   four seconds, the clear colour to the garden's purple (SKY_FOG_*) with it.
   The first pillar rises; the camera cuts to the middle and turns through the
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

   THE FIGHT: nothing yet. The state after the opening is free play with the
   Anzu Enraged hovering in the middle, and the arena has no way out.
   ========================================================================= */

void anzu_boss2_reset(void);        /* new game / title                       */
void anzu_boss2_enter(void);        /* the room's init, AFTER its spawn       */
void anzu_boss2_update(void);
int  anzu_boss2_cutscene(void);
void anzu_boss2_look(CageLook *l);  /* the room's fog and light, this frame   */

#endif
