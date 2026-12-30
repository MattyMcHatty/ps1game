#ifndef ANZU_ENLIGHTENED_H
#define ANZU_ENLIGHTENED_H

#include <stdint.h>
#include "render.h"
#include "cage_mesh.h"
#include "anzu_fx.h"        /* AnzuBody */

/* =========================================================================
   ANZU ENLIGHTENED - the Anzu fight's THIRD STAGE, in the sky (src/anzu_sky.h)
   =========================================================================
   THE BODY (src/anzu_enlightened.c): the model, its clips, where it is. THE FIGHT is
   src/anzu_enlightened_fight.c, what it lights the arena with src/anzu_light.c, and the
   director src/anzu_boss3.c.

   ---- THE FIGHT ----------------------------------------------------------------
   IT HANGS off the north edge of the arena, floating, for 2 s between attacks. The
   arena is a 9 x 9 GRID nobody is shown. Never the same attack twice running:

     LIGHT BEAMS  the staff goes up and white light climbs out of ten squares, one of
                  them the player's. White 1.5 s, then red for 2, then gone in half a
                  second. Standing in it when it is RED costs 25 HP, once an attack.
     GLIDE        it dives to the player's eye level and goes straight down the middle
                  of the arena, north to south, over three lit columns (3, 5, 7), the
                  Light Beams' light and damage. Off the south edge it goes under the
                  arena and up at the east one, floats a moment, and does it again east
                  to west over three rows; then under and home. It hurts nobody by
                  touching them: the light is the attack.
     HOLY FIRE    the staff up and alight, twenty fireballs half a second apart: seven,
                  scattered through the twenty, at the player and the rest anywhere on
                  the arena. 20 HP each.

   IT CAN ONLY BE HURT WHILE IT GLOWS, in the head, the body or the tail:
     - the two raises, from the staff starting up to it starting down (Holy Fire: while
       the staff is alight);
     - the glide, from its first frame to the west edge, under the arena included.
   30 HP, and EVERY HIT TAKES ONE: Sharur's swing and blade too, here and nowhere else.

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

   THE PITCH is put into the pose itself, about the body's middle (build_pose), so
   what is drawn and what is hit agree. Level, it costs nothing.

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

/* ---- The body ------------------------------------------------------------------- */
extern int32_t anl_x, anl_y, anl_z, anl_yaw;    /* its origin, and its facing  */
extern int32_t anl_pitch;                       /* + is nose down              */
#define ANL_MIDDLE   500                    /* what it tips about, above its origin */

void anzu_enlightened_reset(void);          /* in its place, floating         */
void anzu_enlightened_drop(int32_t down);   /* this far below its place       */
#define ANL_HIDDEN 32767                    /* ...or not there at all         */
void anzu_enlightened_glow(int32_t level);  /* white light on it, 0..255      */
void anzu_enlightened_flash(int on);        /* red instead: it has been hit   */
void anzu_enlightened_shake(int32_t by);    /* units, either way              */
void anzu_enlightened_ghost(int on);        /* the light alone, no body in it */

typedef enum { ANL_FLOAT = 0, ANL_GLIDE, ANL_RAISE, ANL_CLIP_COUNT } AnlClip;
#define ANL_FLOAT_LAST     19               /* 0..19 a loop                   */
#define ANL_HOLD            7               /* glide, raise: 0..6 into it ... */
#define ANL_HOLD_LAST      26               /* ... 7..26 the loop             */
/* first..last, backwards when first > last; `ticks` game frames a clip frame. */
void anzu_enlightened_play(int clip, int first, int last, int loop, int ticks);
int  anzu_enlightened_clip_done(void);      /* a once-only one, played out    */
int  anzu_enlightened_float_start(void);    /* on the frame the others start on */
/* Call each frame to have it float: back out of whatever it is in first. */
void anzu_enlightened_settle(void);
void anzu_enlightened_update(void);         /* its clip's clock               */
void anzu_enlightened_staff(int32_t *x, int32_t *y, int32_t *z);    /* its tip */
/* Leaves `view` in the GTE. */
void anzu_enlightened_draw(RenderContext *ctx, const MATRIX *view, const CageLook *look);

/* The parts: head, chest, hips, tail (tools/gen_anzu_enlightened_parts.py). */
#define ANL_PARTS           4
#define ANL_PART_RADII  { 85, 100, 80, 80 }
const AnzuBody *anzu_enlightened_body(void);

/* ---- The fight (src/anzu_enlightened_fight.c) ------------------------------------ */
#define ANL_MAX_HEALTH     30

void anzu_enlightened_fight_reset(void);    /* nothing in the air, full health */
void anzu_enlightened_fight_begin(void);
void anzu_enlightened_fight_update(void);
void anzu_enlightened_fight_draw(RenderContext *ctx);
int  anzu_enlightened_health(void);
int  anzu_enlightened_vulnerable(void);
void anzu_enlightened_damage(void);         /* one, whatever did it           */
/* Its death: every attack gone, upright and floating where it is, but no lower than its
   own place, over `frames`, turning to face (cx, cz). */
void anzu_enlightened_dies(int32_t frames, int32_t cx, int32_t cz);

#endif
