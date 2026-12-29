#ifndef ANZU_H
#define ANZU_H

#include <stdint.h>
#include "render.h"

/* =========================================================================
   ANZU EMERGENT - the Anzu fight's FIRST STAGE, in the Bird Cage.
   =========================================================================
   >>> TODAY THIS IS A MODEL AND FOUR LOOPING CLIPS, NOTHING ELSE. <<< It stands
   in the middle of the cage playing them in turn forever: solid and hittable
   (THE BODY, below), but no health, no attacks, no encounter. The fight goes on top of it later -
   tools/ADDING_A_3D_ENEMY.txt STEPS 6-8 (solidity, weapons, persistence) and
   then tools/ADDING_A_BOSS_ENCOUNTER.txt. The model half is src/lamashtu.c's,
   whose shape this copies: one block of WORLD vertices rebuilt per frame, no
   GTE matrix loaded or restored.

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
   The middle of the cage, (2400, 2400), on the hay (y=0), FACING SOUTH - at
   the anzu gate, so at the player arriving through it. The mesh faces -Z
   (the head is on the blend's -Y, confirmed by a render), so south is the
   model's own facing and the transform is the identity there.

   The facing is a unit vector (ANZ_FACE_*) and the pose is turned with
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
   ALL FOUR ARE RESIDENT while the player is in the cage, and TODAY THEY PLAY IN
   TURN FOREVER: idle, run, breath, slam (anz_show[] in src/anzu.c - a test of
   the four together, which the encounter replaces). A clip that would not fit
   is refused by read_file's $sp guard and its turn is skipped.
   The rates are what makes them fit: see CLIPS in tools/export_anzu.py. The
   breath and the slam were authored by tools/anim_anzu_breath.py and
   tools/anim_anzu_slam.py (tools/AUTHORING_AN_ANIMATION.txt).

   ---- FOG -------------------------------------------------------------------
   The chapter's fog (src/underworld.h) once per model, off the Manhattan
   distance to its middle - the measure the cage's own faces fog by, so the
   lion fogs into the room with the bars beside it. Not Lamashtu's unfogged
   rule; revisit when the encounter decides how it is first seen.

   ---- MEMORY: ROOM-SCOPED -----------------------------------------------------
   anzus_load_model() from main.c's STATE_LOADING when the destination is the
   Bird Cage, AFTER its texture upload; anzus_free_model() on every OTHER
   transition, with the other bosses' frees, and on the way to the title.

       ANZUEMRG.SMD   440 verts, 434 tris (normals stripped)   ~21 KB
       ANZIDLE.PVA    16 frames, PVA2, 10 fps                 42,252
       ANZRUN.PVA     12 frames, PVA2, 15 fps                 31,692
       ANZBRTH.PVA    15 frames, PVA2, 10 fps                 39,612
       ANZSLAM.PVA    22 frames, PVA2, 10 fps                 58,092
       pose scratch   441 SVECTORs + projected points          7,056
       packets        2 x 434 POLY_FT3 + indices              30,380
   MEASURED 29 Dec 2026 (headless Redux, in through Stairway's gate, twice, the
   addresses identical both times): all four clips in, and the largest block
   left under the stack margin is 36,913 bytes. With the run at all 23 frames
   it was 7,812. EVERY BYTE OF CODE THE FIGHT ADDS COMES OUT OF THAT, so
   re-measure as it grows; the next lever is a clip's rate, not the heap.
   ---- THE SKIN ---------------------------------------------------------------
   textures/anzu/anzu emergent.tim, 128x128 8bpp at x512 y0 (rocks' page),
   CLUT (672,500) - Ninurta's tablet top-right's page AND palette, which the
   cage never draws and the Chamber re-uploads on its own entry. Page start,
   Voff 0: the cage's 128 window wraps it onto itself. Registered through
   texmgr; bird_cage_upload_textures() streams it. -1 = flat fallback.
   ========================================================================= */

#define ANZ_FLOOR_Y            0      /* the hay                               */

/* Where it stands and which way it looks (4.12 unit vector). */
#define ANZ_X               2400
#define ANZ_Z               2400
#define ANZ_FACE_X             0
#define ANZ_FACE_Z         (-4096)     /* south, at the gate                    */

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
/* SLAM: the front paws land here - damage, shake and sound. Nothing reads it
   yet; the encounter will. */
#define ANZ_SLAM_HIT          17

/* Startup: ONE deferred texmgr registration (the skin), header only. */
void anzu_load_assets(void);
/* Room entry (bird_cage_upload_textures): stream the skin. */
void anzu_upload_texture(void);

/* Room entry, after the textures: mesh + every clip. Idempotent. */
void anzus_load_model(void);
/* Every other transition, and the title. Idempotent. */
void anzus_free_model(void);

/* The show back to its first clip and frame (reset_game). */
void anzu_reset(void);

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
/* EVERY weapon's hit lands here. >>> IT DOES NOTHING YET: there is no health
   to take from. <<< The encounter gives it some. */
void anzu_damage(int dmg);
int  anzu_try_hit(void);         /* the crucifaxe; 1 if it landed            */

/* The clip clock. Area-gated: a no-op outside the Bird Cage. */
void anzu_update(void);
/* Area-gated, and a no-op until the model has loaded. */
void anzu_draw(RenderContext *ctx);

#endif
