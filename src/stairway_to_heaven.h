#ifndef STAIRWAY_TO_HEAVEN_H
#define STAIRWAY_TO_HEAVEN_H

#include <stdint.h>
#include "render.h"

/* =========================================================================
   STAIRWAY TO HEAVEN - Chapter 4's thirteenth room
   =========================================================================
   Behind Heavens Gate's GOLD GATE, which opens once the Ninurta Statue is
   complete (src/ninurta_statue.h).

   THE SHAPE. Modelled in Heavens Gate's own coordinates: the gatehouse's
   flight of stairs, x[1800,3400], rises SOUTH from y=0 at z=2200 (the back of
   the gold gate) to y=-1000 at z=0, and at its head a lawn at y=-1000 runs
   south to z=-2400, fenced with bars. In the south fence stands the ANZU
   GATE, x[2200,3000], y[-2200,-1000], in the plane z=-2400. ONE floor zone,
   the lawn: since the collision re-export of 29 Nov 2026 a wall runs across
   the head of the stairs (z=0), and the stairs are scenery. No lava, no
   enemies; one prop, a save point left of the anzu gate.

   TWO WAYS OUT:
     - THE WAY DOWN, at the head of the stairs (proxy wall z=0, facing -Z):
       "Press O to descend to Hell", Hell in red; back to Heavens Gate, in
       front of its gold gate. Both ways round the transition is
       DOOR_PANEL_HEAVEN - the double gate in the two heavens gate textures,
       both leaves opening inwards slowly - and then the heaven stairs
       (src/stair_anim.h): climbing to white, or descending to red.
     - THE ANZU GATE: "Press O to enter" opens the no-turning-back prompt
       (src/anzu_gate_menu.h). YES plays DOOR_PANEL_ANZU into the BIRD CAGE
       (src/bird_cage.h), the Anzu's arena, one way; NO stays here.

   THE ARRIVAL. One: through the gold gate, on the lawn at the head of the
   stairs, facing south across it (stairway_to_heaven_spawn_gate, the init's
   spawn and where a debug jump lands).

   NO MUSIC, by the user's order (Dec 2026): silent by every route in (main.c's
   Chapter 4 music block).

   Textures: seven, four owned - see stairway_to_heaven.c. Chapter rules (the
   fog, the sky): src/underworld.h. */

void stairway_to_heaven_load_assets(void);     /* startup: four registrations + TIM_SLOTs */
void stairway_to_heaven_load_geometry(void);   /* ROOM ENTRY: mesh + the sky              */
void stairway_to_heaven_upload_textures(void); /* room entry: pure LoadImage              */
/* NARROW, for the Bird Cage: the bars (BARSSTW) and the anzu gate's two
   halves (ANZUGTT, ANZUGTB) - three of the four this room owns. */
void stairway_to_heaven_upload_cage_art(void);
void stairway_to_heaven_init(void);            /* collision, floor, spawn                 */
void stairway_to_heaven_draw(RenderContext *ctx);

/* Seed every trigger's Circle edge state "held", so a press carried in
   through the transition cannot fire on the arrival frame. */
void stairway_to_heaven_doors_arm(void);

/* THE WAY DOWN, back to Heavens Gate: a fresh Circle within reach of the head
   of the stairs and facing it. The edge state is kept current while locked. */
int  stairway_to_heaven_gate_triggered(int lock);

/* THE ANZU GATE: likewise. main.c opens the anzu gate prompt on it. */
int  stairway_to_heaven_anzu_triggered(int lock);

/* Arrival through the gold gate: the lawn at the head of the stairs, facing
   south across it. */
void stairway_to_heaven_spawn_gate(void);

#endif
