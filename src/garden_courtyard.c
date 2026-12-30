#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <psxpad.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "room_arena.h"
#include "overlay.h"
#include "cull_arena.h"
#include "tim_slots.h"
#include "camera.h"
#include "garden_courtyard.h"
#include "collision.h"
#include "room_data.h"
#include "garden_courtyard_tex_map.h"
#include "btn_glyph.h"
#include "door.h"
#include "texmgr.h"
#include "dresser.h"
#include "garden_stairs.h"    /* garden_stairs_upload_textures */
#include "save_point.h"
#include "zombie.h"
#include "spider.h"
#include "rabisu.h"
#include "rabisu_boss.h"
#include "web.h"
#include "item_pickup.h"
#include "sml_med.h"

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

/* Garden Courtyard: the walled garden at the foot of the Garden Stairs. See
   garden_courtyard.h for the layout. */

static SMD  *garden_courtyard_smd  = NULL;
static void *garden_courtyard_buff = NULL;

/* ---- View distance ---------------------------------------------------------
   One budget, unlike the Garden Stairs' split: there is no cage here to see out
   of, just the one open space. Cull and fog-far are equal, the invariant that
   makes culling invisible — nothing is dropped until the fog has already faded
   it into the background.

   3500 is set from the mesh: the courtyard is 4580 x 4000, so from the middle
   every wall is within ~2300 Manhattan and from a corner the two near walls are
   in range while the far ones fade out. The whole mesh is only 550 prims, so
   drawing all of it would fit the 64KB packet buffer — the budget is chosen for
   how far the garden should READ, not to stay inside it. */
#define GC_CULL_DIST      3500
#define GC_FOG_NEAR        800
#define GC_FOG_FAR        3500

/* Wall standoff, wider than the 195 the interior rooms use, for the same reason
   the Garden Stairs needs it: the perimeter is drawn 1700 tall, so standing
   close to it puts its poly corners far enough off-axis to hit the GTE's
   near-plane clamp and clip. */
#define GC_WALL_RADIUS     260

/* ---- Floor zones -----------------------------------------------------------
   Five zones, one per terrace rectangle, taken straight from the FLOOR list in
   garden_courtyard_mesh_collision.c (its three y=850 entries are one contiguous
   band, so they collapse into a single zone). They do NOT overlap in XZ, so
   apply_height's "a surface above the player is not the one they stand on" rule
   never has to arbitrate and the listing order is free; they are still written
   highest-first (most negative Y first) to match every other room. */
static void gc_flat(int i, int32_t min_x, int32_t max_x,
                    int32_t min_z, int32_t max_z, int32_t y) {
    floor_zones[i].type  = FLOOR_FLAT;
    floor_zones[i].min_x = min_x; floor_zones[i].max_x = max_x;
    floor_zones[i].min_z = min_z; floor_zones[i].max_z = max_z;
    floor_zones[i].y     = y;
}

static void garden_courtyard_floor_zones_init(void) {
    int i = 0;
    /* --- the raised perimeter walk, y=800 --- */
    gc_flat(i++, -2579,  2000, -2000, -1142, 800);   /* south strip, full width */
    gc_flat(i++, -2579, -1722, -1142,  2000, 800);   /* west strip              */
    gc_flat(i++,  1142,  2000, -1142,  2000, 800);   /* east strip (the door)   */
    /* --- the tread down to the lawn, y=850 --- */
    gc_flat(i++, -1722,  1142, -1142,  -857, 850);
    /* --- the sunken lawn, y=900 --- */
    gc_flat(i++, -1722,  1142,  -857,  2000, 900);
    floor_zone_count = i;
}

/* ---- Per-room textures -----------------------------------------------------
   Six of this mesh's seven textures are drawn by the Garden Stairs too, from
   the very same VRAM slots, so for those the room owns NO texture RAM: it
   captures the tpage/clut headers at startup and delegates the entry-time
   LoadImage to garden_stairs_upload_textures(). Registering a second RAM copy
   of each would have been the obvious thing and is the wrong thing — texmgr has
   a hard TEXMGR_MAX and a registration past it fails SILENTLY, breaking that
   texture everywhere (see tools/TEXTURING_NOTES.txt).

   That call also uploads xt_dr_outr, which this mesh does not use. Harmless —
   and now load-bearing: hedge takes that very page, so the uploader has to run
   BEFORE hedge goes up. See garden_courtyard_upload_textures.

   Slots 0-5 are the Garden Stairs' numbering verbatim, gap and all, so the two
   rooms' tex maps stay directly comparable. 6-7 are this room's own:

     0 brick_wall      the perimeter wall (delivery's slot, x768 y0)
     1 chnlnk          the fence panels   (delivery's gravel slot, x640 y0)
     2 xt_dr_cg        the east door      (opn_drwr page, x832 y0)
     3 xt_dr_outr      UNUSED here
     4 gravel_gs       the paved walk     (rusty_fence page, x704 y0)
     5 grss_gs         the lawn           (stn_stl page, x320 y0)
     6 hedge           the north wall     (clsd_drwr page, x384 y0)   OWNED
     7 grdn_gte        the gate in it     (kchn_wl page,   x512 y0)   OWNED

   grss_gs / gravel_gs are the byte-for-byte clones the Garden Stairs introduced
   (tools/retarget_tim.py), needed because this room fills grss's and gravel's
   own pages with brick_wall and chnlnk. Every delivery/outdoor page was
   therefore already spoken for by the time the hedge arrived, so hedge and
   grdn_gte went to the only two full 8bpp pages this room draws nothing from.
   Both were already time-shared, so neither adds a restore obligation:
   kitchen_restore_textures puts kchn_wl back, reception re-uploads the dresser,
   and every consumer of the clsd_drwr page re-uploads on its own room entry.

   All eight sit at Voff 0, so the one 128 texture window set in
   garden_courtyard_draw serves them all. */
#define GARDEN_COURTYARD_TEX_COUNT 8

static uint16_t tex_tpage[GARDEN_COURTYARD_TEX_COUNT];
static uint16_t tex_clut[GARDEN_COURTYARD_TEX_COUNT];

/* The two textures this room OWNS: RAM-resident from startup so the entry-time
   upload is a pure LoadImage with no CD read. Keep this table in step with the
   slot numbering above and with NAME_TO_SLOT in gen_garden_courtyard_tex_map.py. */
#define GARDEN_COURTYARD_NEW_TEX 2
static int new_tex_id[GARDEN_COURTYARD_NEW_TEX];
static const char *new_tex_file[GARDEN_COURTYARD_NEW_TEX] = {
    "\\TEX\\HEDGE.TIM;1",     /* slot 6 */
    "\\TEX\\GRDNGTE.TIM;1",   /* slot 7 */
};

/* ---- THE CULL KEY ----------------------------------------------------------
   >>> THE REJECT PATH WAS TOUCHING THE MESH, AND HALF THIS ROOM'S WALK IS THE
   REJECT PATH. <<< tools/DIAGNOSING_FRAME_RATE.txt STEP 3B calls this "the
   first thing to try in any room with a big mesh"; eight rooms have had it and
   this one had not, because it is one of the older ones. Counted here with the
   section timer and a primitive counter, standing in the fight:

       466 primitives walked every frame
       230 thrown away by the distance cull
         0 thrown away by the behind-the-camera test   <- as in Maze One
       236 submitted

   Each of those 230 still cost a read of the primitive header for its stride,
   a read of its first vertex INDEX, and a chase into the mesh's vertex array
   for the coordinates — three scattered reads with no data cache behind any of
   them, to answer a question about two int16.

   So the key is lifted into the shared cull arena (src/cull_arena.h), built
   once at load: the first vertex's X and Z, plus the stride, so the walk
   advances without reading the header at all. A rejected primitive now costs
   ONE sequential 6-byte read and never touches the mesh.

   >>> IT IS THE SAME TEST, NOT A CHEAPER APPROXIMATION OF IT. <<< The distance
   cull and the behind test both read v0 and nothing else, and v0's x/z is
   exactly what the key stores. Identical output, primitive for primitive,
   whatever the mesh and wherever the camera — this changes what the reject
   path READS, not what it decides, so there is no hole to sweep for.

   NO BOX KEY HERE, and that is a decision rather than an omission: cull_boxes
   exists for the SIDE-PLANE frustum test, and this room does not have one. The
   counter above says the only thing rejecting anything here is distance. If
   this room ever gets the side-plane cull the Greenhouse and the two mazes
   carry, the box comes with it — and it needs that work's offline hole sweep,
   which the key does not. */
#define GcCullKey CullKey
#define gc_keys   cull_keys
static int gc_key_count = 0;

static void gc_build_cull_keys(void) {
    gc_key_count = 0;
    if (!garden_courtyard_smd) return;
    uint8_t *p = (uint8_t *)garden_courtyard_smd->p_prims;
    int i, n = garden_courtyard_smd->n_prims;
    if (n > GARDEN_COURTYARD_PRIM_COUNT) n = GARDEN_COURTYARD_PRIM_COUNT;
    for (i = 0; i < n; i++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        uint16_t     *vi = (uint16_t *)(p + 4);
        SVECTOR      *v0 = &garden_courtyard_smd->p_verts[vi[0]];
        gc_keys[i].x      = v0->vx;
        gc_keys[i].z      = v0->vz;
        gc_keys[i].stride = pt->len;
        gc_keys[i].pad    = 0;
        p += pt->len;
    }
    gc_key_count = n;
}

/* Load this room's geometry into the shared arena. Called on ENTRY, from main's
   STATE_LOADING branch — NOT at startup. The arena holds exactly one room, so
   this overwrites whatever the player just walked out of; that is safe because
   collision and floor heights come from compile-time tables, not from the mesh.
   See src/room_arena.h for the whole rationale. */
void garden_courtyard_load_geometry(void) {
    garden_courtyard_buff = room_arena_load("\\TEX\\GRDNCRTY.SMD;1");
    garden_courtyard_smd  = garden_courtyard_buff ? smdInitData(garden_courtyard_buff) : NULL;
    overlay_load(OVL_RABISU);
    /* ...and the tex map, no-cull bits and walls packed onto the end of
       the same file (src/room_data.h). No block, no room. */
    if (garden_courtyard_smd && !room_data_bind(garden_courtyard_smd->n_prims)) garden_courtyard_smd = NULL;
    /* Immediately after the mesh and nowhere else — the arena's one rule
       (src/cull_arena.h): keys rebuilt without the mesh would describe the
       room that ran last. */
    gc_build_cull_keys();
}

/* Read at STARTUP — the only safe time for CD access — the two textures this
   room owns. Geometry moved to garden_courtyard_load_geometry above, and the
   other six slots are compile-time constants that cost nothing here. */
void garden_courtyard_load_assets(void) {
    /* BANK: every garden room runs this room uploader. Derived, not guessed - py tools/check_tex_banks.py
       walks the uploader call graph and fails the build if this is short. */
    /* ...and UNDERWORLD: Lightnings Edge's south gate draws grdn_gte through
       garden_courtyard_upload_gate() below. */
    texmgr_set_bank(TEXBANK_GARDEN | TEXBANK_RABISU | TEXBANK_WEST_GARDEN |
                    TEXBANK_UNDERWORLD);
    /* Every one of these is uploaded by another module; header only — no
       LoadImage, no second RAM copy. */
    TIM_SLOT(0, BRIKWLL);
    TIM_SLOT(1, CHNLNK);
    TIM_SLOT(2, XTDRCG);
    TIM_SLOT(4, GRAVELGS);
    TIM_SLOT(5, GRSSGS);

    /* This room's own pair: RAM-resident copies for a CD-free re-upload. */
    for (int i = 0; i < GARDEN_COURTYARD_NEW_TEX; i++)
        new_tex_id[i] = texmgr_register(new_tex_file[i]);
    TIM_SLOT(6, HEDGE);
    TIM_SLOT(7, GRDNGTE);
}

/* Upload the streamed textures. Pure LoadImage — no CD access — safe during the
   room transition (the caller DrawSyncs first, as main's STATE_LOADING does).
   Slots 0-5 are the Garden Stairs' set exactly, so its uploader does that job.
   ORDER MATTERS: that call also puts xt_dr_outr on the clsd_drwr page (x384 y0),
   which is where hedge lives — so hedge must go up AFTER it, not before. */
void garden_courtyard_upload_textures(void) {
    garden_stairs_upload_textures();
    for (int i = 0; i < GARDEN_COURTYARD_NEW_TEX; i++)
        texmgr_upload(new_tex_id[i]);
    /* THE RABISU'S SKIN, which is not this room's art but is this room's
       problem: the boss fights here, and the Greenhouse's vine curtain now
       shares its VRAM page (x704 y256). One LoadImage off a RAM copy that
       already exists — see rabisus_restore_texture and
       tools/VRAM_MAP_GARDEN_WEST.txt.

       This call is also reached from INSIDE the Greenhouse, because that room's
       uploader runs the Stables', which runs this one. That is harmless and in
       fact the correct order: the restore happens first and the vines go up over
       it a moment later, exactly as every other time-shared slot in this bank
       behaves. */
    rabisus_restore_texture();
}

/* The gate alone (slot 7, grdn_gte at x512 y0), for a room that draws it and
   none of the rest: Lightnings Edge, in Chapter 4. Pure LoadImage. */
void garden_courtyard_upload_gate(void) {
    texmgr_upload(new_tex_id[1]);
}

/* ---- The east-wall door back to the Garden Stairs --------------------------
   The xt_dr_cg poly spans z[-1429,-857] at x=2000, on the east terrace
   (floor y=800). It is the same door leaf as the one on the Garden Stairs'
   bottom landing at x=-2140, z=1942.

   The player approaches from the -X (room) side, so the sign lies in the YZ
   plane with mirror=1. */
#define GC_DOOR_X               2000
#define GC_DOOR_Z             (-1143)   /* (-1429 + -857) / 2 */
#define GC_TEXT_Y                614    /* eye level on the east terrace */
#define GC_TEXT_RADIUS          1500
#define GC_FADE_NEAR            1000
#define GC_TRIGGER_RADIUS        500

/* ---- The north-wall gate into Fountain Square ------------------------------
   The grdn_gte polys span x[-1437,-580] at z=2000, set into the hedge that
   replaced most of this side's chainlink. Collision wall 9 runs the width of
   the lawn at z=2000 with nz = -4096, so the walkable side is -Z and the player
   approaches from inside the room: the sign lies in the XY plane with mirror=0.

   It stands on the LAWN (floor y=900), a terrace lower than the east door, so
   its sign and its spawn use a different eye height. */
#define GC_NGATE_X            (-1008)   /* (-1437 + -580) / 2 */
#define GC_NGATE_Z              2000
#define GC_NGATE_TEXT_Y          714    /* eye level on the lawn */

/* Standing eye per terrace: the floor surface, less GROUND_FLOOR_Y and the
   40-unit floor standoff apply_height applies. Stated explicitly because this
   room's floors are at POSITIVE y — arriving at the shaft's cam_y would drop
   the player in from well overhead. */
#define GC_EAST_EYE_Y  (800 - GROUND_FLOOR_Y - 40)
#define GC_LAWN_EYE_Y  (900 - GROUND_FLOOR_Y - 40)

/* Circle edge-detect, one per door, seeded by the *_arm()s. Both start "held"
   so a press carried in through the transition doesn't bounce the player
   straight back. */
static int door_circle_prev  = 1;   /* east cage door, east terrace */
static int ngate_circle_prev = 1;   /* north hedge gate, lawn       */

static int circle_held(void) {
    return interact_tapped();
}

/* Shared body: a fresh Circle press with the player inside GC_TRIGGER_RADIUS
   (Manhattan) of the door, facing it. Each door keeps its own edge state so one
   press can never work both. */
static int door_triggered_at(int32_t door_x, int32_t door_z, int *prev) {
    int held = circle_held();
    int just = held && !*prev;
    *prev = held;
    if (!just) return 0;

    int32_t dx = cam_x - door_x;
    int32_t dz = cam_z - door_z;
    int32_t xz = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    return xz < GC_TRIGGER_RADIUS && interact_facing(door_x, door_z);
}

void garden_courtyard_door_arm(void) {
    door_circle_prev = circle_held();
}

int garden_courtyard_door_triggered(void) {
    return door_triggered_at(GC_DOOR_X, GC_DOOR_Z, &door_circle_prev);
}

void garden_courtyard_ngate_arm(void) {
    ngate_circle_prev = circle_held();
}

int garden_courtyard_ngate_triggered(void) {
    return door_triggered_at(GC_NGATE_X, GC_NGATE_Z, &ngate_circle_prev);
}

/* Floating "Press O to enter" sign on the east-wall door. YZ plane:
   door_draw_string_3d centres the reading axis (Z) on world_z after adding 200,
   so pass door_z - 200. Sits just west (x-11) of the wall so it floats in front
   of the door. */
static void door_text(RenderContext *ctx) {
    int32_t dx = cam_x - GC_DOOR_X;
    int32_t dz = cam_z - GC_DOOR_Z;
    int32_t xz = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    if (xz >= GC_TEXT_RADIUS) return;

    int fade = 256;
    if (xz > GC_FADE_NEAR) {
        int range = GC_TEXT_RADIUS - GC_FADE_NEAR;
        int prog  = xz - GC_FADE_NEAR;
        if (prog > range) prog = range;
        fade = 256 - ((prog * 256) / range);
    }

    door_draw_string_3d(ctx, "Press " BTN_CIRCLE " to enter",
                        GC_DOOR_X - 11, GC_TEXT_Y, GC_DOOR_Z - 200,
                        50, 255, 50, fade, 1, TEXT_PLANE_YZ, DOOR_PIXEL_SIZE);
}

/* The same sign on the north gate. XY plane this time: door_draw_string_3d
   centres the reading axis (X) on world_x after adding 200, so pass door_x-200.
   Sits just south (z-11) of the hedge so it floats in front of the gate, and
   mirror=0 because the player reads it from -Z. */
static void ngate_text(RenderContext *ctx) {
    int32_t dx = cam_x - GC_NGATE_X;
    int32_t dz = cam_z - GC_NGATE_Z;
    int32_t xz = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    if (xz >= GC_TEXT_RADIUS) return;

    int fade = 256;
    if (xz > GC_FADE_NEAR) {
        int range = GC_TEXT_RADIUS - GC_FADE_NEAR;
        int prog  = xz - GC_FADE_NEAR;
        if (prog > range) prog = range;
        fade = 256 - ((prog * 256) / range);
    }

    door_draw_string_3d(ctx, "Press " BTN_CIRCLE " to enter",
                        GC_NGATE_X - 200, GC_NGATE_TEXT_Y, GC_NGATE_Z - 11,
                        50, 255, 50, fade, 0, TEXT_PLANE_XY, DOOR_PIXEL_SIZE);
}

/* Arriving from the Garden Stairs: stand on the east terrace west of the x=2000
   wall, clear of this room's GC_WALL_RADIUS push (so the player isn't shoved on
   their first frame), facing -X — the direction of travel through the door,
   looking out across the garden. */
void garden_courtyard_spawn_east(void) {
    cam_x   = GC_DOOR_X - GC_WALL_RADIUS - 25;
    cam_y   = GC_EAST_EYE_Y;
    cam_vy  = 0;
    cam_z   = GC_DOOR_Z;
    cam_rot = 3072;   /* facing -X, into the room */
    garden_courtyard_door_arm();
    garden_courtyard_ngate_arm();
}

/* Arriving back from Fountain Square: stand on the lawn south of the z=2000
   hedge, clear of GC_WALL_RADIUS, facing -Z — the direction of travel through
   the gate, looking down the garden toward the terraces. */
void garden_courtyard_spawn_north(void) {
    cam_x   = GC_NGATE_X;
    cam_y   = GC_LAWN_EYE_Y;
    cam_vy  = 0;
    cam_z   = GC_NGATE_Z - GC_WALL_RADIUS - 25;
    cam_rot = 2048;   /* facing -Z, into the room */
    garden_courtyard_door_arm();
    garden_courtyard_ngate_arm();
}

void garden_courtyard_init(void) {
    room_data_collision(&current_collision_room);
    /* The drawn perimeter tops out at y=-800, far above the proxy walls' y=114;
       state the DRAWN value so ceiling-mounted enemies hang at the height the
       player actually sees (see tools/ADDING_A_ROOM.txt). */
    collision_set_ceiling_y(-800);
    collision_set_wall_radius(GC_WALL_RADIUS);

    /* >>> THE RETAINING LIPS MUST NOT BLOCK SHOTS. <<<
       Four of this room's ten walls are the 100-unit terrace steps down to the
       sunken lawn (the y 800..900 entries). They are real obstacles to the
       PLAYER — that one-way lip is the boss arena's boundary — but they are
       ankle-high, and this room's collision is flagged multi_level = 0, so the
       hitscan's Y gate never runs and they were blocking everything fired
       across them at any height. Standing on either terrace, the player could
       not shoot the boss and the boss's fireballs died on the step: the fight
       only worked from the middle of the lawn, and nothing said why.

       Stated as a HEIGHT RULE rather than a list of wall indices, because the
       wall list is generated and the indices move whenever the proxy mesh is
       re-exported. 150 cleanly separates the four 100-tall steps from the six
       perimeter walls, which are 686 and 786. */
    collision_shoot_over_short_walls(150);

    garden_courtyard_floor_zones_init();

    /* Default arrival: the east cage door. main.c's STATE_LOADING overrides it
       with garden_courtyard_spawn_north() when the player came from Fountain
       Square. Either spawn arms BOTH doors — a Circle held through the
       transition would otherwise fire whichever one the player landed near. */
    garden_courtyard_spawn_east();

    /* Save points and dresser props are global (not room-swapped) and neither is
       area-gated in its collide routine, so reception's instances would block
       the player invisibly if they fell inside this room's bounds — and this
       room's bounds are wide enough to contain both. Clearing is safe:
       reception_init() re-places them on every reception entry. No save point of
       this room's own; the nearest is on the Garden Stairs' top landing. */
    save_points_clear();
    dressers_clear();

    /* Arm the boss encounter. It only PARKS the director — the reveal starts
       itself on the first update that finds a living Rabisu, because the boss
       is not placed until world_enter runs, which is after this. */
    rabisu_boss_enter();
}

static void draw_garden_courtyard_smd(RenderContext *ctx) {
    if (!garden_courtyard_smd) return;

    uint8_t *p = (uint8_t *)garden_courtyard_smd->p_prims;
    int i;

    /* >>> HOISTED OUT OF THE LOOP. <<< isin/icos are SDK function calls and
       cam_rot does not change while a frame is being queued, so calling them
       per primitive was 2 x 526 calls a frame to compute one pair of constants.
       This is half of the pair of changes that dragged Maze One back to 60fps —
       tools/DIAGNOSING_FRAME_RATE.txt STEP 3B ends with "hoisting isin/icos and
       the cull distance out of the loop went in at the same time". This room
       never got either; it is one of the older ones. Behaviour-neutral: the
       same two values, computed once. */
    const int32_t cam_sin = isin(cam_rot);
    const int32_t cam_cos = icos(cam_rot);

    int n_prims = garden_courtyard_smd->n_prims;
    if (gc_key_count < n_prims) n_prims = gc_key_count;  /* no keys: draw nothing */

    for (i = 0; i < n_prims; i++) {
        /* ---- The reject path. ONE sequential read, no mesh access ----------
           gc_keys carries this primitive's first vertex and its stride, so a
           primitive outside the view distance is skipped without touching the
           header or the vertex array at all. Same two tests, same v0, same
           answers — see the note on gc_build_cull_keys. */
        uint8_t stride = gc_keys[i].stride;
        {
            int32_t dx = (int32_t)gc_keys[i].x - cam_x;
            int32_t dz = (int32_t)gc_keys[i].z - cam_z;
            /* Distance cull (Manhattan) at the fog-out distance so culled polys
               are already invisible — see the view-distance note above. */
            if ((dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) > GC_CULL_DIST)
                { p += stride; continue; }
            int32_t fwd = dx * cam_sin + dz * cam_cos;
            if (fwd < -(700 << 12))
                { p += stride; continue; }
        }

        /* SURVIVED THE CULLS: only now is the header read and the vertex array
           addressed. Everything above answered out of gc_keys. */
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        int is_quad = (pt->type >= 2);

        uint16_t *vi = (uint16_t *)(p + 4);
        SVECTOR *v0 = &garden_courtyard_smd->p_verts[vi[0]];
        SVECTOR *v1 = &garden_courtyard_smd->p_verts[vi[1]];
        SVECTOR *v2 = &garden_courtyard_smd->p_verts[vi[2]];

        DVECTOR sv[4];
        int32_t sz[4];
        int32_t otz, nclip;

        gte_ldv3(v0, v1, v2);
        gte_rtpt();
        gte_stsxy3c(sv);

        if (sv[0].vx <= -1023 || sv[0].vx >= 1023 || sv[0].vy <= -1023 || sv[0].vy >= 1023 ||
            sv[1].vx <= -1023 || sv[1].vx >= 1023 || sv[1].vy <= -1023 || sv[1].vy >= 1023 ||
            sv[2].vx <= -1023 || sv[2].vx >= 1023 || sv[2].vy <= -1023 || sv[2].vy >= 1023) {
            p += stride; continue;
        }

        /* Backface cull, except degenerate (triangle-shaped) quads flagged at
           build time in garden_courtyard_nocull — same scheme as the other rooms. */
        int nocull = (i < GARDEN_COURTYARD_PRIM_COUNT) && room_nocull(i);
        if (!pt->nocull && !nocull) {
            gte_nclip();
            gte_stopz(&nclip);
            if (nclip <= 0) { p += stride; continue; }
        }

        gte_stsz4c(sz);
        if (sz[1] == 0 || sz[2] == 0 || sz[3] == 0) { p += stride; continue; }

        SVECTOR *v3    = 0;
        int32_t  v2_sz = sz[3];   /* v2's SZ, before the quad path reuses sz[3] */
        if (is_quad) {
            v3 = &garden_courtyard_smd->p_verts[vi[3]];
            gte_ldv0(v3);
            gte_rtps();
            gte_stsxy(&sv[3]);
            gte_stsz(&sz[3]);
            if (sv[3].vx <= -1023 || sv[3].vx >= 1023 || sv[3].vy <= -1023 || sv[3].vy >= 1023) { p += stride; continue; }
            if (sz[3] == 0) { p += stride; continue; }
            gte_avsz4();
        } else {
            gte_avsz3();
        }

        gte_stotz(&otz);
        /* Horizontal polys sort by their farthest corner, not their average,
           so floors stay behind whatever stands on them (see render.h). */
        if (poly_is_flat_y(v0, v1, v2, v3))
            otz = is_quad ? otz_far4(sz[1], sz[2], v2_sz, sz[3])
                          : otz_far3(sz[1], sz[2], sz[3]);
        if (otz <= 0) { p += stride; continue; }
        otz += 40;
        if (otz >= OT_LENGTH - 1) otz = OT_LENGTH - 2;

        uint8_t *col = p + 16;
        int32_t face_cx = ((int32_t)v0->vx + v2->vx) / 2;
        int32_t face_cz = ((int32_t)v0->vz + v2->vz) / 2;
        int32_t dx = face_cx - cam_x;
        int32_t dz = face_cz - cam_z;
        int32_t dist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
        int32_t fog = dist < GC_FOG_NEAR ? GC_FOG_NEAR : (dist > GC_FOG_FAR ? GC_FOG_FAR : dist);
        int32_t fog_factor = ((GC_FOG_FAR - fog) << 8) / (GC_FOG_FAR - GC_FOG_NEAR);

        uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

        /* Per-prim texture index (SMD prim order matches the tex map). UVs come
           straight from the SMD primitive (offset 20+) and wrap via the 128
           texture window set in garden_courtyard_draw. */
        uint8_t tex_idx = (i < GARDEN_COURTYARD_PRIM_COUNT) ? room_tex_map[i] : 0xFF;
        int     textured = (tex_idx != 0xFF && tex_idx < GARDEN_COURTYARD_TEX_COUNT);
        /* Purple fog, the delivery area's SKY_FOG_* rather than the brown murk
           the interior rooms use — this is the outdoors, and it is the same
           night sky the Garden Stairs looks out on. */
        uint8_t r = (uint8_t)(((int32_t)col[0] * fog_factor + SKY_FOG_R * (256 - fog_factor)) >> 8);
        uint8_t g = (uint8_t)(((int32_t)col[1] * fog_factor + SKY_FOG_G * (256 - fog_factor)) >> 8);
        uint8_t b = (uint8_t)(((int32_t)col[2] * fog_factor + SKY_FOG_B * (256 - fog_factor)) >> 8);

        if (is_quad && textured) {
            if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) { p += stride; continue; }
            uint8_t *uv = p + 20;
            POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
            setPolyFT4(poly);
            setRGB0(poly, r, g, b);
            poly->tpage = tex_tpage[tex_idx];
            poly->clut  = tex_clut[tex_idx];
            poly->u0=uv[0]; poly->v0=uv[1];
            poly->u1=uv[2]; poly->v1=uv[3];
            poly->u2=uv[4]; poly->v2=uv[5];
            poly->u3=uv[6]; poly->v3=uv[7];
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            poly->x3 = sv[3].vx; poly->y3 = sv[3].vy;
            addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
            ctx->next_packet += sizeof(POLY_FT4);
        } else if (is_quad) {
            if (ctx->next_packet + sizeof(POLY_F4) > buf_end) { p += stride; continue; }
            POLY_F4 *poly = (POLY_F4 *)ctx->next_packet;
            setPolyF4(poly);
            setRGB0(poly, r, g, b);
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            poly->x3 = sv[3].vx; poly->y3 = sv[3].vy;
            addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
            ctx->next_packet += sizeof(POLY_F4);
        } else if (textured) {
            if (ctx->next_packet + sizeof(POLY_FT3) > buf_end) { p += stride; continue; }
            uint8_t *uv = p + 20;
            POLY_FT3 *poly = (POLY_FT3 *)ctx->next_packet;
            setPolyFT3(poly);
            setRGB0(poly, r, g, b);
            poly->tpage = tex_tpage[tex_idx];
            poly->clut  = tex_clut[tex_idx];
            poly->u0=uv[0]; poly->v0=uv[1];
            poly->u1=uv[2]; poly->v1=uv[3];
            poly->u2=uv[4]; poly->v2=uv[5];
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
            ctx->next_packet += sizeof(POLY_FT3);
        } else {
            if (ctx->next_packet + sizeof(POLY_F3) > buf_end) { p += stride; continue; }
            POLY_F3 *poly = (POLY_F3 *)ctx->next_packet;
            setPolyF3(poly);
            setRGB0(poly, r, g, b);
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
            ctx->next_packet += sizeof(POLY_F3);
        }

        p += stride;
    }
}

void garden_courtyard_draw(RenderContext *ctx) {
    /* Entities in this room fog with the same near/far as the mesh below. */
    g_fog_near = GC_FOG_NEAR; g_fog_far = GC_FOG_FAR;

    /* Background in the SAME colour the fog saturates to, so a poly that has
       faded out is indistinguishable from the void behind it and the cull never
       shows a seam. Purple here, matching the Garden Stairs and delivery.

       >>> PAINTED BY THE HARDWARE CLEAR, NOT BY A FULL-SCREEN TILE. <<< The draw
       environments already carry isbg=1, so DrawOTagEnv fills the whole
       framebuffer before a single primitive is drawn; the TILE this used to
       queue was a SECOND 77,000-pixel fill every frame, purely to choose the
       colour. That is wrong turn #3 in tools/DIAGNOSING_FRAME_RATE.txt — real
       waste, and free to remove. Maze One took it; this room is one of the
       eighteen that had not. Identical output. */
    render_set_clear_colour(ctx, SKY_FOG_R, SKY_FOG_G, SKY_FOG_B);

    /* 128x128 texture window so per-poly UVs wrap (tile) within each texture's
       page. All of this room's textures sit at page-top (Voff 0), so one window
       serves them (see tools/VRAM_MAP.txt). */
    {
        RECT tw = { 0, 0, 128 >> 3, 128 >> 3 };
        DR_TWIN *twin = (DR_TWIN *)ctx->next_packet;
        setTexWindow(twin, &tw);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_LENGTH - 1], twin);
        ctx->next_packet += sizeof(DR_TWIN);
    }

    /* View matrix via camera_build_view rather than the hand-rolled yaw-only
       block most rooms still use. This room NEEDS the pitch: the boss reveal
       cranes the camera 400 up and tilts it down onto the middle of the garden
       (src/rabisu_boss.c), and a yaw-only matrix drops cam_pitch on the floor
       without a word — the shot would just be a high camera staring level at
       the far wall. With pitch 0, which is every other frame the player spends
       in here, this builds exactly the same matrix the old block did. */
    MATRIX rot_matrix;
    camera_build_view(&rot_matrix);
    gte_SetRotMatrix(&rot_matrix);
    gte_SetTransMatrix(&rot_matrix);

    /* ---- ISOLATION SWITCHES (debug levels 4, 5 and 8; SELECT cycles them) ---
       Added when the boss fight was reported as lagging "the whole time the boss
       is in the level". This room honoured NONE of them before, which meant the
       only available readings were U/D/G with everything on and the level-9 AI
       freeze — enough to split logic from drawing, and nothing more.
       tools/DIAGNOSING_FRAME_RATE.txt STEP 1: add a switch for anything you are
       about to spend an afternoon on; ten lines each, and they are the
       difference between knowing and believing.

       The three-way split this gives, read as D at each level against D at 1:

         4  NO_MESH      the room's own geometry
         5  the BOSS'S ADDITIVE GEOMETRY only — the model still draws
         8  NO_ENTITIES  the boss entirely: model AND additive

       So (1 - 8) is the whole boss, (1 - 5) is its light, and the difference
       between them is its 476-poly model. That distinction is the one that
       matters here, because the two cost different halves of the machine: the
       model is CPU (GTE transforms, so it lands in D with G near zero), while
       the lights are SEMI-TRANSPARENT FILL (so they land in G). Optimising the
       wrong one is wrong turn #1 in that document — 133 hblanks a frame spent
       saving fill nobody was short of.

       >>> LEVEL 5 IS THE A/B SLOT, REPOINTED. <<< DBG_EXP_NO_FRUSTUM is
       documented as "an A/B slot; repoint it at whatever cull is currently on
       trial". This room has no frustum cull on trial, so it is pointed at the
       additive draws instead. Point it somewhere else when this is settled. */
    int exp = DEBUG_EXPERIMENT();

    if (exp != DBG_EXP_NO_MESH) draw_garden_courtyard_smd(ctx);

    /* The Rabisu (this room's boss) is the only enemy placed here, and it is a
       MODEL. Its skin sits at VRAM (704,256) — page-aligned, Voff 0 — so the
       128 window sorted above serves it exactly as it serves this room's own
       art, and it needs no bracket of its own. The window is still handed to
       the sprite renderers so a future SPRITE spawn brackets its Voff>=128
       quad correctly (see tools/TEXTURING_NOTES.txt PART 5). */
    {
        RECT tw = { 0, 0, 128 >> 3, 128 >> 3 };
        zombies_set_texwindow(&tw);
        spiders_set_texwindow(&tw);
    }
    draw_zombies(ctx);
    draw_spiders(ctx);
    if (exp != DBG_EXP_NO_ENTITIES) draw_rabisus(ctx);
    /* Both of these want the PLAIN camera view matrix, which draw_rabisus puts
       back after composing the boss's own — so they must come after it, not
       before. The first is everything the boss's ATTACKS put in the world —
       fireballs, the light beam's charge and burning path, the shockwave — and
       the second is the ENCOUNTER's own: the reveal's lawn lights and the
       death glow.

       Both are ADDITIVE (semi-transparent) and therefore cost FILL rather than
       CPU, so they are the half of the boss that shows up in G. Levels 5 and 8
       both drop them; only 8 also drops the model. */
    if (exp != DBG_EXP_NO_FRUSTUM && exp != DBG_EXP_NO_ENTITIES) {
        rbs_attacks_draw(ctx);
        rabisu_boss_draw(ctx);
    }
    webs_draw(ctx);
    item_pickups_draw(ctx);
    sml_meds_draw(ctx);

    /* No door prompt while the encounter has the arena sealed: offering "Press O
       to enter" on a door that will not answer is worse than offering nothing.
       Both exits, since the north gate is as shut as the east one. */
    if (!rabisu_boss_seals_door()) { door_text(ctx); ngate_text(ctx); }

    /* Screen-space, so last: the two lines of scripture over the reveal. */
    rabisu_boss_draw_overlay(ctx);
}
