#ifndef ANZU_PILLARS_H
#define ANZU_PILLARS_H

#include <stdint.h>
#include "render.h"
#include "cage_mesh.h"

/* THE ANZU PILLARS - Caged Pillars' four columns, which rise out of its floor in
   the second stage's opening (src/anzu_boss2.c) and stand for the rest of it.

   ONE MODEL, assets/bosses/Anzu/Anzu Pillar.smx, exported WHERE THE FIRST ONE
   STANDS (the south-west corner): the other three are it moved to the other
   corners, about the arena's middle. Every number here is read off the model at
   load, so a re-export needs nothing but the disc. THE COLLISION is baked from
   the same file, four sides each, by tools/gen_caged_pillars_collision.py - re-
   run that too.

   A pillar on its way up is cut at the floor when it is drawn: nothing of it
   shows below, and its texture does not stretch.

   The mesh (1.7 KB) lives in the room arena's tail: no heap. */

#define ANZU_PILLARS  4         /* SW, SE, NE, NW: the order of the walls     */

void anzu_pillars_load(void);                       /* after room_data_bind   */
void anzu_pillars_set(int i, int32_t rise);         /* 0 = under, 256 = stood */
/* The dust round its foot as it comes up, 0..256. Moves with anzu_fx_clock. */
void anzu_pillars_dust(int i, int32_t level);
void anzu_pillars_where(int i, int32_t *x, int32_t *z);
int32_t anzu_pillars_top(void);                     /* their height, y        */
/* Light on ONE of them, 0..256: the Enraged stands there and can be hurt. */
void anzu_pillars_glow(int i, int32_t level);
/* The player's push-out, ROUND THE CORNERS. The baked walls only push square on:
   past the end of one there is none, and the eye could be put on a corner's very
   edge. After apply_collision_reception(). */
void anzu_pillars_collide(int32_t *px, int32_t *pz);
void anzu_pillars_draw(RenderContext *ctx, const CageLook *look);

#endif
