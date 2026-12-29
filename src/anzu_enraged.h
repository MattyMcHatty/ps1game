#ifndef ANZU_ENRAGED_H
#define ANZU_ENRAGED_H

#include <stdint.h>
#include "render.h"
#include "cage_mesh.h"

/* =========================================================================
   ANZU ENRAGED - the Anzu fight's SECOND STAGE, in Caged Pillars
   =========================================================================
   >>> THE BODY ONLY, SO FAR. <<< It hovers in the middle of the arena in its
   bind pose, bobbing. NO clips, NO attacks, NO health, NOT solid and NOT
   hittable: the animations and the fight are the next piece of work. How it
   arrives is src/anzu_boss2.c's.

   THE ASSET. tools/export_anzu_enraged.py bakes "Anzu Enraged.blend" at
   ENRAGED_SCALE 400 (the one number that resizes it): 556 vertices, 567
   textured triangles, box x[-518,518] y[-760,0] z[-260,260], the origin at
   the feet, facing -Z like the Emergent, so the same yaw rule places it. It
   hangs in the air: ANR_HOVER is its feet's height.

   TWO-SIDED WHERE IT IS OPEN. The wings and the tail are single sheets. The 54
   triangles whose back can be seen are listed in src/anzu_enraged_nocull.h
   (tools/gen_anzu_enraged_nocull.py); the other 513 keep their backface cull.

   THE DRAW is src/anzu_model.c, the Emergent's too.

   MEMORY: ROOM-SCOPED. anzu_enraged_load_model() from main.c's STATE_LOADING
   when the destination is Caged Pillars; the Emergent's 226 KB was freed at the
   top of that transition. One block, ~54 KB: packets, pose (which the clips will
   unpack into) and bind pose; the mesh file is not kept. What that leaves for
   clips is in tools/CAGED_PILLARS_CHECKLIST.txt, measured.

   THE SKIN: 8bpp x512 y0 CLUT (672,500), the Emergent's own place: the two are
   never in one room. Its palette carries the STP bit, for the additive half of
   the fade. */

#define ANR_X            2400
#define ANR_Z            2400
#define ANR_YAW          2048       /* south, at the player's start           */
#define ANR_HOVER       (-250)      /* its feet: this far off the floor       */
#define ANR_BOB            20
#define ANR_BOB_RATE       34       /* 4096ths a frame: 2 s up and down       */
#define ANR_HEIGHT        760
#define ANR_CULL_RADIUS   600

void anzu_enraged_load_assets(void);        /* startup: the skin's header     */
void anzu_enraged_upload_texture(void);     /* room entry                     */
void anzu_enraged_load_model(void);         /* STATE_LOADING, after textures  */
void anzu_enraged_free_model(void);         /* every other transition; title  */

void anzu_enraged_reset(void);              /* in its place, not there yet    */
/* 0 nothing; up to 256 a red light growing in its shape; up to 512 the body
   itself, solid, from red to its own colours. */
#define ANR_SHOWN  512
void anzu_enraged_show(int32_t level);
void anzu_enraged_update(void);
/* Leaves `view` in the GTE. */
void anzu_enraged_draw(RenderContext *ctx, const MATRIX *view, const CageLook *look);

#endif
