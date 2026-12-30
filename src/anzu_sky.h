#ifndef ANZU_SKY_H
#define ANZU_SKY_H

#include "render.h"

/* =========================================================================
   THE SKY - the Anzu fight's third and last arena
   =========================================================================
   A box of cloud and NOTHING ELSE: no floor is drawn and no walls, and the player
   walks on air. That is the user's brief. What holds them is the BIRD CAGE'S OWN
   PROXY, the octagon x[0,4800] z[0,4800] with one floor at y=0, read off that room's
   file (its mesh is in there too, in the room arena, and is never drawn: that costs
   no heap, and leaves one copy of the walls to keep right).

   Reached ONE WAY: out of the white the Anzu Enraged's death ends in, by a player
   who carries both Sharur and the Tablet of Destinies (main.c, the CAGED PILLARS
   branch). Without both, that white is the end of the game. Being a room of its own
   is what clears the second stage's memory.

   THE SKYBOX is src/underworld_sky.c's third model: a closed ring, radius 20000,
   centred on the arena, turning like the Chamber of Destiny's stars. Its texture is OURS: clouds, 4bpp as supplied (16 colours),
   at the hay's place, x768 y0 CLUT (80,511).

   NOT SAVED, like Caged Pillars: no save point, no slot in world.c's table.

   A SHOT GOES THROUGH THE WALLS (shoot_over_mask, in the init): only the player is held.

   THE SCENES: src/anzu_boss3.h. THE BOSS: src/anzu_enlightened.h. */

void anzu_sky_load_assets(void);        /* startup */
void anzu_sky_load_geometry(void);      /* room entry: the walls, the skybox */
void anzu_sky_upload_textures(void);
void anzu_sky_init(void);
void anzu_sky_draw(RenderContext *ctx);

#endif
