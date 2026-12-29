#ifndef ANZU_H
#define ANZU_H

#include <stdint.h>
#include "render.h"
#include "anzu_fx.h"        /* AnzuBody */

/* =========================================================================
   ANZU EMERGENT - the Anzu fight's FIRST STAGE, in the Bird Cage.
   =========================================================================
   THE BODY AND ITS FIGHT: the model, its clips, how it moves, its three
   attacks, its health. The opening scene that hands it over is src/anzu_boss.c
   (tools/ADDING_A_BOSS_ENCOUNTER.txt's split). The model half is src/
   lamashtu.c's: one block of WORLD vertices rebuilt when the pose or the place
   changes, no GTE matrix loaded or restored.

   ---- THE FIGHT -------------------------------------------------------------
   IT CIRCLES the cage at ANZ_RING_RADIUS, counter-clockwise seen from above.
   Every 2 to 4 seconds it STOPS, idles for one, turning to the player, and
   does one of three things (never the same one twice running), then circles on:

     RUSH      1.5x its running speed in a straight line at where the player was
               as it set off, through there and on to the bars. Fire gathers
               round its head from nothing, full at half way. 25 HP, once, and
               thrown clear to the side.
     SLAM      the rear and slam; on the landing frame a wave goes out from its
               paws to ANZ_WAVE_RADIUS, half the cage across. 10 HP and pushed
               back. The rear is 1.7 s of warning on top of the second's idle.
     FIREBALLS down into the poise, then six at 0.25 s apart across a 120
               degree arc. 20 HP each; a ball dies on the player or the bars.

   RUN INTO WHILE IT CIRCLES: 10 HP and knocked toward the middle. Standing
   still (idling, slamming, poised) it is only solid.

   >>> ITS HEALTH IS 20, IN SWING UNITS. <<< The axe, any round and the lantern's
   second do 1. SHARUR's swing does 2 and its thrown blade 4 (SHR_DAMAGE and
   SHR_BLADE_DAMAGE, what they do to every enemy) - which IS the brief's "2x
   weak to the melee, 4x to the projectile": ten swings or five blades. There
   is no second multiplier on top.

   ---- THE ASSET, AND WHAT MESHY GAVE US -----------------------------------
   "blender models/Underworld/Anzu Emergent.blend": a 440-vertex mesh
   `geometry_0` skinned to a 37-bone rig, two actions - dog_idle (49 frames
   at 30 fps, a true loop) and cat_run (23 frames). BAKE IT HEADLESS through
   tools/export_anzu.py, never the Blender UI: that script fixes the scale,
   the shading and the loop frame, all three of which were wrong for us as
   exported (its docstring says how). Then smxlink -tp textures\anzu.
   >>> IT IS SPLIT AT EVERY UV SEAM <<< (440 vertices, 219 positions), so
   check its winding with  py tools/check_model_winding.py --weld <the .smd>
   - without --weld that tool calls a correct Meshy mesh inside-out.

   ---- SIZE -------------------------------------------------------------------
   Baked at ANZU_SCALE 700 (tools/export_anzu.py), not the usual 100: as
   exported the lion was ~1 m long. Now ~6.7 m nose to tail, ~4 m to the top
   of the mane, ~2.3 m across. ONE number in that script resizes it; re-bake
   and re-copy the extents below.

   ---- WHERE IT STANDS, WHICH WAY IT FACES ------------------------------------
   The opening finds it at the cage's far end (ANZ_START_*), on the hay (y=0),
   FACING SOUTH - at the anzu gate, so at the player arriving through it. The
   mesh faces -Z (the head is on the blend's -Y, confirmed by a render), so
   south is the model's own facing and the transform is the identity there.

   The facing is a yaw in cam_rot's convention, and the pose is turned with
   Lamashtu's swap-and-negate (src/lamashtu.h), generalised: with f the facing,
       world x = x - (local_x * f.z + local_z * f.x) >> 12
       world z = z + (local_x * f.x - local_z * f.z) >> 12
       world y = ANZ_FLOOR_Y + ANZ_FOOT_OFF + local_y
   which puts local -Z on f, for any f, not just the quarter turns.

   ---- THE FLOOR: THE ORIGIN IS ITS MIDDLE ----------------------------------
   Meshy's origin is the middle of the body, not the feet: the lowest vertex
   of the idle, over every frame, is local y=+205. ANZ_FOOT_OFF cancels it, in
   exactly one place (the pose build), so the paws sit on the hay.

   ---- THE CLIPS --------------------------------------------------------------
   ALL FOUR ARE RESIDENT while the player is in the cage. A clip that would not
   fit is refused by read_file's $sp guard: the lion then slides about in its
   bind pose, but every clock still runs and the fight still works.
   The rates are what makes them fit: see CLIPS in tools/export_anzu.py. The
   breath and the slam were authored by tools/anim_anzu_breath.py and
   tools/anim_anzu_slam.py (tools/AUTHORING_AN_ANIMATION.txt).

   ---- FOG -------------------------------------------------------------------
   The chapter's fog (src/underworld.h) once per model, off the Manhattan
   distance to its middle - the measure the cage's own faces fog by, so the
   lion fogs into the room with the bars beside it. Not Lamashtu's unfogged
   rule: right across the cage it is lost in the red, and comes out of it.

   ---- MEMORY: ROOM-SCOPED -----------------------------------------------------
   anzus_load_model() from main.c's STATE_LOADING when the destination is the
   Bird Cage, AFTER its texture upload; anzus_free_model() on every OTHER
   transition, with the other bosses' frees, and on the way to the title.

       ANZUEMRG.SMD   440 verts, 434 tris: NOT KEPT (src/anzu_model.h)
       ANZIDLE.PVA    16 frames, PVA3, 10 fps                 28,180
       ANZRUN.PVA     12 frames, PVA3, 15 fps                 21,140
       ANZBRTH.PVA    15 frames, PVA3, 10 fps                 26,420
       ANZSLAM.PVA    22 frames, PVA3, 10 fps                 38,740
       the model      packets, pose, bind pose, one block     40,956
   MEASURED 29 Dec 2026, with both stages built (headless Redux, force-booted):
   all four clips in, and the largest block left under the stack margin is
   ~40 KB (PVA3 bought it: the Enraged's fight had taken all
   there was). ALL CODE ADDED TO THE GAME COMES OUT OF THAT: below 0 the last clip,
   the slam, is refused and it slides about instead. Re-measure as the game
   grows; the first lever is a clip's rate, not the heap. The SECOND STAGE does not come out
   of that: it is another room (src/caged_pillars.h), and all of this is freed
   on the way into it.

   ---- THE SKIN ---------------------------------------------------------------
   textures/anzu/anzu emergent.tim, 128x128 8bpp at x512 y0 (rocks' page),
   CLUT (672,500) - Ninurta's tablet top-right's page AND palette, which the
   cage never draws and the Chamber re-uploads on its own entry. Page start,
   Voff 0: the cage's 128 window wraps it onto itself. Registered through
   texmgr; bird_cage_upload_textures() streams it. -1 = flat fallback.
   ========================================================================= */

#define ANZ_FLOOR_Y            0      /* the hay                               */

/* The middle of the cage: what it circles. */
#define ANZ_X               2400
#define ANZ_Z               2400

/* Where the opening finds it: the far end, facing the gate, its tail clear of
   the bars. */
#define ANZ_START_X         2400
#define ANZ_START_Z         3800
#define ANZ_START_YAW       2048

/* ---- Moving, in units and 4096ths of a turn a frame ------------------------------
   24 is what the run clip's planted feet do (measured off the bake: 12 to 22 a
   frame). The player walks at 12 and sprints at 20. The ring keeps the
   half-length plus a little off the bars, so it can turn on the spot inside. */
#define ANZ_RUN_SPEED         24      /* a lap in 8.3 s                        */
#define ANZ_RUSH_SPEED        36      /* 1.5x                                  */
#define ANZ_RING_RADIUS     1900
#define ANZ_RING_PULL          8      /* 45 degrees of lean 512 off the ring   */
#define ANZ_TURN_RUN          48
#define ANZ_TURN_IDLE         48      /* half a turn in 0.7 s of the 1 s idle  */
#define ANZ_TURN_RUSH        128
#define ANZ_CIRCLE_MIN       120      /* 2 s                                   */
#define ANZ_CIRCLE_MAX       240      /* 4 s                                   */
#define ANZ_STOP_FRAMES       60      /* 1 s                                   */

/* ---- Being hit by it ------------------------------------------------------------ */
#define ANZ_TOUCH_DAMAGE      10
#define ANZ_TOUCH_KNOCK      130      /* first frame's; ~4x that in all        */
#define ANZ_TOUCH_AGAIN       60      /* before a touch can hurt again         */
#define ANZ_GHOST_FRAMES      40      /* the push-out off, so a knock through
                                         the body is not pushed back out       */
#define ANZ_PLAYER_WALL      195      /* the room's own standoff off the bars.
                                         Every knock is kept UNDER it, or one
                                         frame could cross them                */
#define ANZ_RUSH_DAMAGE       25
#define ANZ_RUSH_KNOCK       150
#define ANZ_RUSH_CLEAR        60      /* nose to bars where a rush ends        */
#define ANZ_RUSH_MIN         400      /* no room for a shorter one: it slams   */
#define ANZ_FIRE_FADE         12      /* the head's fire going out, a frame    */

/* The wave. */
#define ANZ_WAVE_DAMAGE       10
#define ANZ_WAVE_KNOCK       150
#define ANZ_WAVE_AHEAD       250      /* the front paws                        */
#define ANZ_WAVE_START       150
#define ANZ_WAVE_RADIUS     2400      /* half the 4800 cage                    */
#define ANZ_WAVE_FRAMES       60      /* 1 s: twice a sprint                   */
#define ANZ_WAVE_BAND        260
#define ANZ_WAVE_HIT_BAND    200
#define ANZ_WAVE_WALL_H      200
#define ANZ_WAVE_SEGS         36

/* The fireballs. */
#define ANZ_FB_COUNT           6
#define ANZ_FB_DAMAGE         20
#define ANZ_FB_GAP            15      /* 0.25 s                                */
#define ANZ_FB_STEP          273      /* 24 degrees: five of them are 120      */
#define ANZ_FB_SPEED          45
#define ANZ_FB_LIFE          150      /* the cage is 107 frames across         */
#define ANZ_FB_MOUTH         110      /* ahead of the head's middle            */
#define ANZ_FB_AIM_DROP       70      /* the Rabisu's: chest, not eye          */
#define ANZ_FB_HIT_RADIUS    130
#define ANZ_FB_CORE           55      /* the drawn ball: its hot middle ...    */
#define ANZ_FB_EDGE          115      /* ... and its flames                    */

#define ANZ_MAX_HEALTH        20
#define ANZ_FLASH_FRAMES       8
#define ANZ_BAR_FRAMES       120      /* the health bar, after a hit: every
                                         boss's 2 s (RBS_BAR_TIMER_MAX)        */
#define ANZ_BAR_CLEAR         60      /* above the top of the head             */
#define ANZ_BAR_TOP            8      /* px: up close it stops here            */

/* ---- Extents over EVERY frame of ALL FOUR clips (tools/export_anzu.py's union
   boxes, model frame, -Y up): x[-146,179] y[-380,206] z[-436,461]. The slam
   sets the top (reared up), the run both ends. */
#define ANZ_FOOT_OFF        (-205)    /* -(lowest vertex): paws on the floor  */
#define ANZ_HEIGHT           586
#define ANZ_HALF_LEN         461      /* along the facing                     */
/* ---- THE BODY: SOLID AND SHOOTABLE, THE RABISU'S WAY ---------------------------
   (29 Dec 2026. One box round the widest pose was tried first and was wrong: 79%
   of what could be shot was empty air.) The Rabisu's two shapes, a round
   push-out and a target trimmed INSIDE the silhouette (RBS_BODY_RADIUS and
   RBS_HIT_* in src/rabisu.h), but four of each along the spine, because a lion
   is three times as long as it is wide: HEAD (with the mane), CHEST, BELLY, RUMP.
     - They are read off THIS FRAME'S POSE, so they rear and crouch with it.
     - A target is the part's own rectangle as seen from the camera, drawn in by
       ANZ_HIT_INSET each side. Measured over every clip from twelve angles:
       6-8% of it is air.
     - A SHOT THROUGH THE LEGS OR THE TAIL DOES NOTHING. The tail is a fifth
       part that is solid only, or the player stands inside its flame.
   Which vertices make a part: tools/gen_anzu_hit_parts.py. */
#define ANZ_PARTS              4      /* what a weapon can hit                 */
#define ANZ_SOLID_PARTS        5      /* ...and the tail, for the push-out     */
#define ANZ_HIT_INSET         20      /* 256ths of the rectangle, each side     */
/* The push-out: each part's radius, and the Rabisu's standoff on top. */
#define ANZ_PART_RADII  { 90, 92, 70, 72, 60 }
#define ANZ_COLLIDE_RADIUS    75
#define ANZ_PUSH_MARGIN       30

/* The whole-body side cull's radius about (ANZ_X, ANZ_Z): the half-length
   plus headroom for the run clip's stride. Too small pops the Anzu out at the
   screen edge; too big only costs a turn's worth of wasted draws. */
#define ANZ_CULL_RADIUS      480

typedef enum {
    ANZ_CLIP_IDLE = 0,                /* dog_idle, 16 frames at 10 fps         */
    ANZ_CLIP_RUN,                     /* cat_run, 12 frames at 15 fps          */
    ANZ_CLIP_BREATH,                  /* breath_poise, 15 frames at 10 fps     */
    ANZ_CLIP_SLAM,                    /* rear_slam, 22 frames at 10 fps        */
    ANZ_CLIP_COUNT
} AnzuClip;

/* Game frames per clip frame, per clip: 60 / the rate it was baked at. */
#define ANZ_IDLE_TICKS         6
#define ANZ_RUN_TICKS          4
#define ANZ_BREATH_TICKS       6
#define ANZ_SLAM_TICKS         6

/* Landmarks, as CLIP frames (blend frame f is clip frame (f - 2) / 3).
   BREATH: 0..4 drop into the crouch ONCE, then 5..14 loop for the wind-up. */
#define ANZ_BREATH_HOLD        5
/* SLAM: the front paws land here - the wave and the thud. */
#define ANZ_SLAM_HIT          17

/* Startup: ONE deferred texmgr registration (the skin), header only. */
void anzu_load_assets(void);
/* Room entry (bird_cage_upload_textures): stream the skin. */
void anzu_upload_texture(void);

/* Room entry, after the textures: mesh + every clip. Idempotent. */
void anzus_load_model(void);
/* Every other transition, and the title. Idempotent. */
void anzus_free_model(void);

/* The reader both stages load through (src/anzu_enraged.c): exact-size malloc,
   NULL rather than a read over the stack. Between a begin and an end, in
   STATE_LOADING only. */
void  anzu_read_begin(void);
void *anzu_read_file(const char *name);
void  anzu_read_end(void);

/* Full health, no attack in the air, and posed for the opening (reset_game, and
   the director on every arrival). */
void anzu_reset(void);

/* ---- THESE FIVE ANSWER FOR BOTH STAGES (src/anzu_fx.c), by the arena the player is
   in, so a weapon asks once. The Enraged says no whenever it cannot be hurt. ---- */
/* Part i's target as the camera sees it: centre, half-extents, and `front`, how
   far its near side stands toward the camera from that centre. 0 when the Anzu
   is not here (another area, or the model did not load). */
typedef struct { int32_t x, cy, z, hw, hh, front; } AnzuPart;
int  anzu_part(int i, AnzuPart *p);
/* The nearest part in a weapon's field (weapon_aim_in_box's arguments), moved
   to its near side so the impact lands on the hide. ONE part a shot, whatever
   the field covers: a Scattershot must not hit four times. 0 if none. */
int  anzu_aim_part(int32_t fx, int32_t fz, int32_t rx, int32_t ry,
                   int32_t range, AnzuPart *out);
/* The player's push-out, from apply_collision_reception. */
void anzu_collide(int32_t *px, int32_t *pz, int32_t radius);
/* EVERY weapon's hit lands here, in swing units (THE FIGHT, above). */
void anzu_damage(int dmg);
int  anzu_try_hit(void);         /* the crucifaxe; 1 if it landed            */

/* This stage's half of them. */
const AnzuBody *anzu_body(void);
void anzu_emergent_damage(int dmg);
#define ANZU_HEAD_ROOM  40       /* the player's head, above the eye          */

/* Clips, AI, attacks. Area-gated: a no-op outside the Bird Cage. */
void anzu_update(void);
/* Area-gated, and a no-op until the model has loaded. */
void anzu_draw(RenderContext *ctx, const MATRIX *view);   /* leaves `view` loaded */

/* ---- The director's API (src/anzu_boss.c) -------------------------------------- */
int  anzu_model_loaded(void);
void anzu_play_poise(void);      /* the crouch, held on a loop                */
void anzu_play_rise(void);       /* ... and up out of it, once                */
void anzu_play_slam(void);       /* once                                      */
void anzu_play_idle(void);       /* on a loop                                 */
int  anzu_clip_done(void);       /* the last once-only clip has played out    */
int  anzu_slam_landed(void);     /* 1 from the slam's landing frame on        */
void anzu_fight_begin(void);     /* it's yours: full health, start circling   */
int  anzu_health(void);
/* ---- Its death (the director's too): frozen where the blow landed, every
   attack gone with it, then red, shaking and lit from inside, then black. ---- */
void anzu_death_begin(void);
/* burn 0..256 reddens it, fade 256..0 takes it to black, shake is in units,
   glow 0..256 is the light pouring out of its body. */
void anzu_death_look(int32_t burn, int32_t fade, int32_t shake, int32_t glow);
/* The room's light, 256..0: the fog on the body goes dark with it. */
void anzu_set_room_light(int32_t light);
void anzu_where(int32_t *x, int32_t *z, int32_t *yaw);

#endif
