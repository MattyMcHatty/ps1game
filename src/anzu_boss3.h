#ifndef ANZU_BOSS3_H
#define ANZU_BOSS3_H

#include <psxgte.h>
#include "render.h"

/* =========================================================================
   THE ANZU ENCOUNTER, PART THREE - the director of the sky (src/anzu_sky.h)
   =========================================================================
   THE OPENING (a cutscene: no control, no HUD), from the room's first frame, which
   is white: the second stage's death ended in white and the load ran behind it.
     HIGH    the white clears on the arena from above and behind; 4 s in all
     RISE    straight on, north: the Anzu Enlightened comes up from below the
             picture, all white, and the light goes out of it as it climbs
     CLOSE   at half way, close up: from its tail up to its head while it goes on
             rising, then with its head until it stops, the last of the light gone
     CUTS    half a second each: the staff's tip, its right wing, the halo
     LINES   from in front and above, all of it in the picture: four lines, each as
             long as SFX_ENL_SPEECH, which plays on the first and third
     OUT     3 s back to the player, where the other two fights start
   Then the player has control, and it is src/anzu_enlightened_fight.c's.

   THE DEATH, a cutscene again, when its last hit point goes:
     PAN     the music stops; the camera goes to it, wherever it was, on the player's
             side of it, and it comes upright, floating
     PAUSE   a second; then LINES, three, SFX_ENL_SPEECH on the first and third
     SPIN    the Tablet of Destinies comes past the camera from behind and circles it,
             green light behind it, faster and faster to two turns a second. The camera
             goes round with it, to one. SFX_TWINKLE1 as it appears, 2 at half speed, 3
             at full
     BURN    at full speed: it shakes and turns white, then fades away, twice as long as
             any other boss, SFX_EXPLODE twice over
     CLOSE   the camera stops, and the Tablet comes tumbling up to it
     END     main.c starts the sign-off screen (src/trial_end.h) over that picture

   SFX_SNARE on every jump cut. THE MUSIC is the room's: main.c starts it as the
   load ends, and it plays on through the fight.
   ========================================================================= */

void anzu_boss3_reset(void);        /* new game / title                       */
void anzu_boss3_enter(void);        /* the room's init, AFTER its spawn       */
void anzu_boss3_update(void);
int  anzu_boss3_cutscene(void);
int  anzu_boss3_finished(void);     /* the end of the game                    */
void anzu_boss3_draw(RenderContext *ctx);   /* the attacks, the Tablet */
void anzu_boss3_draw_overlay(RenderContext *ctx);

#endif
