#ifndef ANZU_H
#define ANZU_H

#include <stdint.h>
#include "render.h"

/* =========================================================================
   ANZU EMERGENT - the Anzu fight's FIRST STAGE, in the Bird Cage.
   =========================================================================
   >>> TODAY THIS IS A MODEL AND A LOOPING CLIP, NOTHING ELSE. <<< It stands
   in the middle of the cage playing one animation forever: no health, no
   attacks, no collision, no encounter. The fight goes on top of it later -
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

   ---- THE CLIP ---------------------------------------------------------------
   ANZ_LOOP_CLIP plays, looped, from the room's first frame. Change it to
   ANZ_CLIP_RUN to see the run - both are on the disc. >>> ONLY THAT ONE CLIP
   IS READ <<< (anzus_load_model): reading both would be ~150 KB at the door,
   the biggest boss load in the game, for a room that plays one of them.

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
       ANZIDLE.PVA    24 frames, PVA2, 15 fps                 63,372
       ANZRUN.PVA     23 frames, PVA2, 30 fps  (on the disc)  60,732
       pose scratch   440 SVECTORs                             3,520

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

/* ---- Extents over EVERY frame of the idle (tools/export_anzu.py's union box,
   model frame, -Y up): x[-106,122] y[-201,205] z[-323,347]. The run's are
   x[-146,111] y[-218,203] z[-436,461]. */
#define ANZ_FOOT_OFF        (-205)    /* -(lowest vertex): paws on the floor  */
#define ANZ_HEIGHT           406
#define ANZ_HALF_LEN         347      /* along the facing                     */
/* The whole-body side cull's radius about (ANZ_X, ANZ_Z): the half-length
   plus headroom for the run clip's stride. Too small pops the Anzu out at the
   screen edge; too big only costs a turn's worth of wasted draws. */
#define ANZ_CULL_RADIUS      480

typedef enum {
    ANZ_CLIP_IDLE = 0,                /* dog_idle, 24 frames at 15 fps         */
    ANZ_CLIP_RUN,                     /* cat_run, 23 frames at 30 fps          */
    ANZ_CLIP_COUNT
} AnzuClip;

/* The one clip that is read and looped. */
#define ANZ_LOOP_CLIP   ANZ_CLIP_IDLE

/* Game frames per clip frame, per clip: 60 / the rate it was baked at. */
#define ANZ_IDLE_TICKS         4      /* step 2 of 30 fps = 15                */
#define ANZ_RUN_TICKS          2      /* step 1 of 30 fps = 30                */

/* Startup: ONE deferred texmgr registration (the skin), header only. */
void anzu_load_assets(void);
/* Room entry (bird_cage_upload_textures): stream the skin. */
void anzu_upload_texture(void);

/* Room entry, after the textures: mesh + ANZ_LOOP_CLIP. Idempotent. */
void anzus_load_model(void);
/* Every other transition, and the title. Idempotent. */
void anzus_free_model(void);

/* The clip back to its first frame (reset_game). */
void anzu_reset(void);

/* The clip clock. Area-gated: a no-op outside the Bird Cage. */
void anzu_update(void);
/* Area-gated, and a no-op until the model has loaded. */
void anzu_draw(RenderContext *ctx);

#endif
