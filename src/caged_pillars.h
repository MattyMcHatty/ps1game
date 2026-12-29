#ifndef CAGED_PILLARS_H
#define CAGED_PILLARS_H

#include <stdint.h>
#include "render.h"

/* =========================================================================
   CAGED PILLARS - the Anzu fight's second arena
   =========================================================================
   The Bird Cage's octagon again, x[0,4800] z[0,4800], in volcanic rock, with
   four pillars that rise out of its floor. Reached ONE WAY: out of the black
   the Anzu Emergent's death ends in (src/anzu_boss.h), by a silent transition -
   no door, no loading screen. Being a room of its own is what clears the first
   stage's memory: main.c frees that body and its clips at the top of the
   transition, before anything of this one is read.

   THE WALLS are the Bird Cage's own eight and four round each pillar, written
   by tools/gen_caged_pillars_collision.py. This room has no proxy mesh.

   NO SKY, AND A PURPLE FOG: the user's brief ("the same purple as the garden
   rooms", SKY_FOG_*). The chapter's one other exception is the Chamber of
   Destiny; src/underworld.h.

   NOT SAVED: no save point, no slot in world.c's room table (area_untracked),
   so existing saves are untouched.

   THE SCENE, the camera, the light and the fog: src/anzu_boss2.h. THE PILLARS:
   src/anzu_pillars.h. THE BOSS: src/anzu_enraged.h. The music and the sound
   bank are the Bird Cage's. */

void caged_pillars_load_assets(void);     /* startup */
void caged_pillars_load_geometry(void);   /* room entry: the arena, the pillar */
void caged_pillars_upload_textures(void);
void caged_pillars_init(void);
void caged_pillars_draw(RenderContext *ctx);

#endif
