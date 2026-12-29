#ifndef ANZU_ENRAGED_H
#define ANZU_ENRAGED_H

#include <stdint.h>
#include "render.h"
#include "cage_mesh.h"
#include "anzu_fx.h"        /* AnzuBody */

/* =========================================================================
   ANZU ENRAGED - the Anzu fight's SECOND STAGE, in Caged Pillars
   =========================================================================
   THE BODY (src/anzu_enraged.c): the model, its clips, where it is. THE FIGHT
   (src/anzu_enraged_fight.c) flies it. The director is src/anzu_boss2.c.

   ---- THE FIGHT ----------------------------------------------------------------
   IT FLIES THE RING, inside the pillars, its chest level with their tops, counter-
   clockwise from above; the first thing it does is come over the player's head.
   Each time round it has picked a pillar at random. Once it has been RIGHT ROUND it
   lands on that one in an arc, turns to the player, waits a second, and:

     BEAMS     throws itself open, charges for 0.75 s (the golem takes 1.5) and
               fires five across 100 degrees, the middle one at where the player
               was half a second before. They rake out over the floor to two
               thirds of the arena and hold there. 25 HP, at most once a second.
     DIVE      a coin after every set of beams; heads, and somewhere in the next
               lap it swoops up, and dives through where the player was, on fire.
               20 HP and thrown aside. A pillar in the way puts it off.
     SHOCKWAVE after every third set of beams, at once: down to the middle, just
               off the floor, spinning, open, on fire; at the fire's height a wave
               goes out to two thirds of the way to the walls. 20 HP, and the player
               is carried all the way back to the wall.

   IT CAN ONLY BE HURT, and only in the HEAD or the BODY:
     - on the pillar, from the first frame it opens until it takes off. The pillar
       is lit for as long;
     - while it is on fire, in the dive and in the middle.
   At any other time a weapon passes through it. 20 HP in swing units, nothing it
   is weak to; Sharur does what it does to everything (src/anzu.h).

   SOLID the same three parts, when they are at the player's height: it can be
   walked under in the ring. Nothing but the dive hurts to touch.

   ---- THE CLIPS --------------------------------------------------------------
   Made by tools/anim_anzu_enraged.py, baked at 15 fps. The dive and the
   outstretched START ON FRAME 0 OF THE IDLE, so either can cut from it, and their
   lead-ins played backwards are the way back to it:
     idle  0..13 one wingbeat, a loop. ITS BOB IS IN THE CLIP: none is added here.
     dive  0..10 wings up behind, straightened, body over; 11..18 the glide, a loop
     out   0..6  draws in and throws itself open; 7..18 the hold, a loop
   PVA3: a vertex is one 32-bit word (pack32 in tools/export_anzu.py),
   113 KB for the three where PVA2 was 169 of the 175 there was.

   THE ASSET. tools/export_anzu_enraged.py bakes "Anzu Enraged.blend" at
   ENRAGED_SCALE 400 (the one number that resizes it): 556 vertices, 567
   textured triangles, box over every clip x[-637,640] y[-948,96] z[-313,507],
   the origin where the feet stood (they hang below it in the air), facing -Z like the Emergent, so the same yaw rule places it. It
   hangs in the air: ANR_HOVER is that origin's height as it arrives.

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

#define ANR_X            2400       /* the middle of the arena                */
#define ANR_Z            2400
#define ANR_YAW          2048       /* south, at the player's start           */
#define ANR_HOVER       (-250)      /* its origin: this far off the floor     */
#define ANR_TOP           948       /* the clips' box, about the origin       */
#define ANR_BOTTOM         96
#define ANR_CHEST         400       /* the chest's middle above the origin    */
#define ANR_CULL_RADIUS   652
#define ANR_TICKS           4       /* game frames a clip frame: 15 fps       */
#define ANR_MIN_CLEAR      64       /* of 256: the fog never hides it all     */

/* The parts: head, chest, hips (tools/gen_anzu_enraged_hit_parts.py). */
#define ANR_PARTS           3
#define ANR_PART_RADII  { 85, 100, 70 }

#define ANR_MAX_HEALTH     20

void anzu_enraged_load_assets(void);        /* startup: the skin's header     */
void anzu_enraged_upload_texture(void);     /* room entry                     */
void anzu_enraged_load_model(void);         /* STATE_LOADING, after textures  */
void anzu_enraged_free_model(void);         /* every other transition; title  */

/* ---- The body ------------------------------------------------------------------- */
extern int32_t anr_x, anr_y, anr_z, anr_yaw;    /* its origin, and its facing  */

void anzu_enraged_reset(void);              /* in its place, not there yet    */
/* 0 nothing; up to 256 a red light growing in its shape; up to 512 the body
   itself, solid, from red to its own colours. */
#define ANR_SHOWN  512
void anzu_enraged_show(int32_t level);
void anzu_enraged_flash(int on);            /* red: it has been hit           */
void anzu_enraged_glow(int32_t r, int32_t g, int32_t b);    /* light on top   */
void anzu_enraged_update(void);             /* its clip's clock               */
/* Leaves `view` in the GTE. */
void anzu_enraged_draw(RenderContext *ctx, const MATRIX *view, const CageLook *look);

typedef enum { ANR_CLIP_IDLE = 0, ANR_CLIP_DIVE, ANR_CLIP_OUT, ANR_CLIP_COUNT } AnrClip;
#define ANR_IDLE_LAST      13       /* 0..13 a loop                           */
#define ANR_DIVE_HOLD      11       /* 0..10 into it, 11..18 the loop         */
#define ANR_DIVE_LAST      18
#define ANR_OUT_HOLD        7       /* 0..6 into it, 7..18 the loop           */
#define ANR_OUT_LAST       18
/* first..last, backwards when first > last. */
void anzu_enraged_play(int clip, int first, int last, int loop);
int  anzu_enraged_clip(void);
int  anzu_enraged_frame(void);
int  anzu_enraged_clip_done(void);          /* a once-only one, played out    */
/* Call each frame to have it outstretched: into the hold once whatever is playing
   is done (play that back to its frame 0 first). 1 once it is held. */
int  anzu_enraged_open(void);
int32_t anzu_enraged_feet(void);            /* its lowest foot, from the origin */

/* ---- The fight (src/anzu_enraged_fight.c) ---------------------------------------- */
void anzu_enraged_fight_reset(void);        /* nothing in the air, full health */
void anzu_enraged_fight_begin(void);        /* it's yours                      */
void anzu_enraged_fight_update(void);
void anzu_enraged_fight_draw(RenderContext *ctx, const MATRIX *view);
int  anzu_enraged_health(void);
int  anzu_enraged_vulnerable(void);
int  anzu_enraged_ghost(void);              /* 1: it does not push just now    */
void anzu_enraged_damage(int dmg);          /* src/anzu_fx.c's                 */
const AnzuBody *anzu_enraged_body(void);
/* Its death: every attack gone, and it goes on opening itself. If it was low or
   near the walls it is taken clear of them, over `frames`, turning to face (cx, cz);
   on a pillar it stays there. The place it will be is given back. */
void anzu_enraged_dies(int32_t frames);
void anzu_enraged_death_place(int32_t *x, int32_t *y, int32_t *z);
void anzu_enraged_death_face(int32_t cx, int32_t cz);

#endif
