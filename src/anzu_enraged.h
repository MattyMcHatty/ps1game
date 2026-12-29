#ifndef ANZU_ENRAGED_H
#define ANZU_ENRAGED_H

#include <stdint.h>
#include "render.h"
#include "cage_mesh.h"

/* =========================================================================
   ANZU ENRAGED - the Anzu fight's SECOND STAGE, in Caged Pillars
   =========================================================================
   >>> THE BODY AND ITS CLIPS, SO FAR. <<< It hovers in the middle of the arena,
   beating its wings while it arrives (src/anzu_boss2.c) and, from the moment the
   player has control, playing all three clips round and round
   (anzu_enraged_perform). NO attacks, NO health, NOT solid and NOT hittable: the
   fight is the next piece of work.

   ---- THE CLIPS --------------------------------------------------------------
   Made by tools/anim_anzu_enraged.py, baked at 15 fps. The dive and the
   outstretched START ON FRAME 0 OF THE IDLE, so either can cut from it, and their
   lead-ins played backwards are the way back to it:
     idle  0..13 one wingbeat, a loop. ITS BOB IS IN THE CLIP: none is added here.
     dive  0..10 wings up behind, straightened, body over; 11..18 the glide, a loop
     out   0..6  draws in and throws itself open; 7..18 the hold, a loop
   PVA3: a vertex is one 32-bit word (pack32 in tools/export_anzu_enraged.py),
   113 KB for the three where PVA2 was 169 of the 175 there was.

   THE ASSET. tools/export_anzu_enraged.py bakes "Anzu Enraged.blend" at
   ENRAGED_SCALE 400 (the one number that resizes it): 556 vertices, 567
   textured triangles, box over every clip x[-637,640] y[-948,96] z[-313,507],
   the origin where the feet stood (they hang below it in the air), facing -Z like the Emergent, so the same yaw rule places it. It
   hangs in the air: ANR_HOVER is that origin's height.

   TWO-SIDED WHERE IT IS OPEN. The wings and the tail are single sheets. The
   triangles whose back can be seen, in any clip, are listed in src/anzu_enraged_nocull.h
   (tools/gen_anzu_enraged_nocull.py); the others keep their backface cull.

   THE DRAW is src/anzu_model.c, the Emergent's too.

   MEMORY: ROOM-SCOPED. anzu_enraged_load_model() from main.c's STATE_LOADING
   when the destination is Caged Pillars; the Emergent's 226 KB was freed at the
   top of that transition. One block, ~54 KB: packets, pose (which the clips
   unpack into) and bind pose; the mesh file is not kept. Then the clips, 113 KB.
   What that leaves is in tools/CAGED_PILLARS_CHECKLIST.txt, measured.

   THE SKIN: 8bpp x512 y0 CLUT (672,500), the Emergent's own place: the two are
   never in one room. Its palette carries the STP bit, for the additive half of
   the fade. */

#define ANR_X            2400
#define ANR_Z            2400
#define ANR_YAW          2048       /* south, at the player's start           */
#define ANR_HOVER       (-250)      /* its origin: this far off the floor     */
#define ANR_TOP           948       /* the clips' box, about the origin       */
#define ANR_BOTTOM         96
#define ANR_CULL_RADIUS   652
#define ANR_TICKS           4       /* game frames a clip frame: 15 fps       */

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
/* 0: the idle, for as long as it lasts. 1: every clip in turn, for ever, from the
   next time the idle comes round. */
void anzu_enraged_perform(int on);
/* Leaves `view` in the GTE. */
void anzu_enraged_draw(RenderContext *ctx, const MATRIX *view, const CageLook *look);

#endif
