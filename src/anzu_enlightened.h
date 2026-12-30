#ifndef ANZU_ENLIGHTENED_H
#define ANZU_ENLIGHTENED_H

#include <stdint.h>
#include "render.h"
#include "cage_mesh.h"

/* =========================================================================
   ANZU ENLIGHTENED - the Anzu fight's THIRD STAGE, in the sky (src/anzu_sky.h)
   =========================================================================
   THE BODY: the model, its clips, where it is. The director is src/anzu_boss3.c.

   NO FIGHT YET. It hangs where the opening leaves it, off the north edge of the
   arena, and plays its three clips round and round (anzu_enlightened_perform).
   Nothing it does hurts and nothing can hurt it: src/anzu_fx.c answers "no body"
   in this area.

   ---- THE CLIPS ----------------------------------------------------------------
   Made by tools/anim_anzu_enlightened.py, baked at 15 fps by
   tools/export_anzu_enlightened.py. Glide and raise START ON FRAME 0 OF THE FLOAT,
   so either cuts from the end of its loop, and their lead-ins played backwards are
   the way back to it:
     float  0..19 a loop
     glide  0..6 tips over; 7..26 the hold, a loop
     raise  0..6 the staff goes up; 7..26 the hold, a loop

   THE ASSET: 255 vertices, 550 textured triangles at the Enraged's scale of 400.
   Box over every clip x[-405,435] y[-883,20] z[-380,493]; the origin is the tip of
   its tail. It faces -Z like the others. The few triangles whose back can be seen:
   src/anzu_enlightened_nocull.h (tools/gen_anzu_enraged_nocull.py enlightened).

   MEMORY: ROOM-SCOPED, ~44 KB of model and 75 KB of clips, read in STATE_LOADING
   once the Enraged's have been freed.

   THE SKIN: 8bpp x512 y0 CLUT (672,500), the other two stages' place. */

#define ANL_X            2400
#define ANL_Z            5300       /* 500 past the north edge (4800)         */
#define ANL_Y           (-200)      /* its tail's tip: 2 m up                 */
#define ANL_YAW          2048       /* south, at the player                   */
#define ANL_TOP           883       /* the clips' box, about the origin       */
#define ANL_BOTTOM         20
#define ANL_CULL_RADIUS   660
#define ANL_TICKS           4       /* game frames a clip frame: 15 fps       */

void anzu_enlightened_load_assets(void);    /* startup: the skin's header     */
void anzu_enlightened_upload_texture(void); /* room entry                     */
void anzu_enlightened_load_model(void);     /* STATE_LOADING, after textures  */
void anzu_enlightened_free_model(void);     /* every other transition; title  */

void anzu_enlightened_reset(void);          /* in its place, floating         */
void anzu_enlightened_drop(int32_t down);   /* this far below its place       */
#define ANL_HIDDEN 32767                    /* ...or not there at all         */
void anzu_enlightened_glow(int32_t level);  /* white light on it, 0..255      */
void anzu_enlightened_perform(void);        /* from here on, all three clips  */
void anzu_enlightened_update(void);         /* its clip's clock               */
/* Leaves `view` in the GTE. */
void anzu_enlightened_draw(RenderContext *ctx, const MATRIX *view, const CageLook *look);

#endif
