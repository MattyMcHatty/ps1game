#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "room_arena.h"
#include "cage_mesh.h"          /* the draw loop, and its cull tables        */
#include "tim_slots.h"
#include "texmgr.h"
#include "camera.h"
#include "collision.h"
#include "room_data.h"
#include "sharurs_trial.h"
#include "sharurs_trial_tex_map.h"
#include "underworld.h"
#include "underworld_sky.h"
#include "hell_hath_no_fury.h"  /* the volcanic paths, a narrow uploader      */
#include "catacombs_entry.h"    /* cobble + the inner door, narrow uploaders  */
#include "descent_to_hell.h"    /* the lava, a narrow uploader                */
#include "save_point.h"
#include "dresser.h"
#include "sconce.h"
#include "oil_dispenser.h"
#include "bars.h"
#include "item_pickup.h"
#include "particles.h"
#include "btn_glyph.h"
#include "door.h"
#include "nessie.h"             /* the north-west lava's monster              */
#include "sharur_tablet.h"      /* the room's tablet, and Ninurta's Arm       */

/* Sharur's Trial - see sharurs_trial.h. The room half is src/hell_hath_no_
   fury.c's, cull keys, radius side cull and all, without its opening drop. */

static SMD  *st_smd  = NULL;
static void *st_buff = NULL;

/* ---- The lava sea ----------------------------------------------------------
   x[-3300,3300] z[-2699,2700] (the collision proxy's bounds), floor at y=0, and
   the sky centred on the middle of it, half way up the ruins. */
#define ST_CX                0
#define ST_CZ                0
#define ST_SKY_Y          (-300)

#define ST_FLOOR_Y           0
#define ST_EYE_Y          (ST_FLOOR_Y - GROUND_FLOOR_Y - 40)
/* The ruins and the doors are the tallest things here and reach y=-600. */
#define ST_CEILING_Y      (-600)

/* ---- THE NORTH-EAST DOOR, back to Hell Hath No Fury ------------------------
   The wd_dr polys in "Sharurs Trial.smx" span (2900,2300)-(3100,2100): centre
   (3000,2200), on the 45-degree rim x+z=5200 (collision wall 38, inward normal
   (-0.707,-0.707)), so the player walks up to it from the south-west.

   THE SIGN is on a free yaw (door_draw_string_3d_yaw), facing the way the
   reader faces - 512, north-east - 11 off the door toward the player.

   THE SPAWN is 250 in along the normal (177 on each axis), clear of the 195
   push radius, facing south-west into the room. */
#define ST_NE_X           3000
#define ST_NE_Z           2200
#define ST_NE_TEXT_X      2992
#define ST_NE_TEXT_Z      2192
#define ST_NE_TEXT_YAW     512
#define ST_NE_SPAWN_X     2823
#define ST_NE_SPAWN_Z     2023
#define ST_NE_SPAWN_ROT   2560

/* ---- THE SOUTH DOOR, to Lava U's north-east door ---------------------------
   The catacomb inner door polys span x[-121,100] at z=-1500: centre (0,-1500),
   standing on the south ledge's edge (collision wall 47, inward normal
   (0,+1)), so the player walks up to it from the north. Lava U calls this its
   "south east" door: it is the eastern of this room's two southern doors.
   Sign facing south (yaw 2048), 11 off toward the player; spawn 250 north,
   facing north. */
#define ST_S_X               0
#define ST_S_Z          (-1500)
#define ST_S_TEXT_X          0
#define ST_S_TEXT_Z     (-1489)
#define ST_S_TEXT_YAW     2048
#define ST_S_SPAWN_X         0
#define ST_S_SPAWN_Z    (-1250)
#define ST_S_SPAWN_ROT       0

/* ---- THE SOUTH-WEST DOOR, to Lava U's north-west door ----------------------
   The wd_dr polys added in the November 2026 re-export lean on the 45-degree
   rim x+z=-5400 (collision wall 44, inward normal (0.707,0.707)), foot
   (-3100,-2300)-(-2900,-2500): centre (-3000,-2400), approached from the
   north-east. Sign facing south-west (yaw 2560); spawn 250 in along the
   normal (177 on each axis), facing north-east. */
#define ST_SW_X          (-3000)
#define ST_SW_Z          (-2400)
#define ST_SW_TEXT_X     (-2992)
#define ST_SW_TEXT_Z     (-2392)
#define ST_SW_TEXT_YAW    2560
#define ST_SW_SPAWN_X    (-2823)
#define ST_SW_SPAWN_Z    (-2223)
#define ST_SW_SPAWN_ROT    512

/* ---- THE NORTH-WEST DOOR, to Hero's Plinth's south-east door ---------------
   The wd_dr polys lean on the 45-degree rim z-x=4800 (collision wall 45,
   inward normal (0.707,-0.707)), foot (-2500,2300)-(-2300,2500): centre
   (-2400,2400), approached from the south-east along the volcanic path.
   Sign facing north-west (yaw 3584), 11 off toward the player; spawn 250 in
   along the normal (177 on each axis), on the path, facing south-east. */
#define ST_NW_X          (-2400)
#define ST_NW_Z            2400
#define ST_NW_TEXT_X     (-2392)
#define ST_NW_TEXT_Z       2392
#define ST_NW_TEXT_YAW    3584
#define ST_NW_SPAWN_X    (-2223)
#define ST_NW_SPAWN_Z      2223
#define ST_NW_SPAWN_ROT   1536

#define ST_DOOR_TEXT_Y    (ST_FLOOR_Y - 200)
#define ST_TEXT_RADIUS    1500
#define ST_FADE_NEAR      1000
#define ST_TRIGGER_RADIUS  500

/* Circle edge-detect, one per door. Seeded "held" by the arm so a press
   carried in through the transition cannot fire on the arrival frame. */
static int ne_circle_prev = 1;
static int s_circle_prev  = 1;
static int sw_circle_prev = 1;
static int nw_circle_prev = 1;

/* ---- THE SOUTH-WEST SECTION ------------------------------------------------
   The south-west door opens into a pocket the rest of the room cannot reach:
   the rock band (500 tall, the eye is at -189) runs stair-stepped from the
   west rim at x=-3300 to x=-370, past the south-east rim wall, and the
   tablet stands against its inside. Looking north-east from the pocket, the
   whole room was queued behind that rock wall and drawn into it - lag from
   exactly those angles (reported Nov 2026).

   ENTERED BY THE SOUTH-WEST DOOR, the room is cut to the pocket: everything
   in it at full chapter fog, and beyond the rocks' outer face only the next
   ST_SECTION_FADE (two 200 floor polys), fading to the fog colour across
   them; past that nothing is queued. Entered by any other door, the room
   is drawn whole - the lag was never seen from that side. The door is the
   switch, not where the player stands, because the pocket is sealed: no walk
   can carry the player out of it without a door (and through one, the spawn
   resets the flag).

   >>> THE CHAPTER FOG ITSELF (src/underworld.h) IS UNTOUCHED: this only
   fogs out what lies beyond the rocks, and only from inside them. <<<

   THE POCKET is the rock band's outer (north-east) face swept down to the
   south rim: a staircase of x-ranges, each taking every z below its step's
   top. From "Sharurs Trial mesh.smx"'s rock walls; re-derive them if the
   rocks move. A primitive's distance beyond it is Chebyshev (the larger of
   the x and z overshoots), measured from its centroid, so "two polys" is two
   200 floor tiles whichever way the step faces. */
#define ST_SECTION_FADE    400
#define ST_SECTION_Z_MIN (-2700)     /* the south rim: nothing lies beyond it */
static const int16_t st_pocket[][3] = {   /* x0, x1, top z */
    { -3300, -2100,  -300 },
    { -2100, -1700,  -500 },
    { -1700, -1500,  -700 },
    { -1500, -1100,  -900 },
    { -1100,  -900, -1300 },
    {  -900,  -370, -1700 },
};
#define ST_POCKET_STEPS ((int)(sizeof st_pocket / sizeof st_pocket[0]))

/* Per primitive, built with the cull keys: 255 inside the pocket, 1..254 the
   fog factor across the fade, 0 beyond it (never queued). */
static uint8_t st_section_fog[SHARURS_TRIAL_PRIM_COUNT];
static int     st_section_on = 0;

static int32_t st_pocket_dist(int32_t x, int32_t z) {
    int32_t best = 0x7FFFFFFF;
    int k;
    for (k = 0; k < ST_POCKET_STEPS; k++) {
        int32_t dx = 0, dz = 0, d;
        if (x < st_pocket[k][0]) dx = st_pocket[k][0] - x;
        else if (x > st_pocket[k][1]) dx = x - st_pocket[k][1];
        if (z > st_pocket[k][2]) dz = z - st_pocket[k][2];
        else if (z < ST_SECTION_Z_MIN) dz = ST_SECTION_Z_MIN - z;
        d = dx > dz ? dx : dz;
        if (d < best) best = d;
    }
    return best;
}

static void st_floor_zones_init(void) {
    floor_zones[0].type  = FLOOR_FLAT;
    floor_zones[0].min_x = -3300;  floor_zones[0].max_x = 3300;
    floor_zones[0].min_z = -2700;  floor_zones[0].max_z = 2700;
    floor_zones[0].y     = ST_FLOOR_Y;
    floor_zone_count = 1;
}

/* ---- Textures --------------------------------------------------------------
   SIX mesh textures, ONE owned:
     0  volcanic             Hell Hath No Fury's, its narrow uploader (x384 y256)
     1  lava                 the Descent's, its narrow uploader (x320 y256). Its
                             UVs run past 128 and wrap in the 128 window.
     2  rocks                OWNED. 4bpp x512 y0, CLUT (960,502): a page start
                             tools/VRAM_MAP_UNDERWORLD.txt calls FREE.
     3  cobblestones         the Catacombs Entry's, its narrow uploader
     4  wd_dr                RESIDENT: the fat door's startup upload at x768
                             y256 - which is also DOOR_PANEL_WOOD's panel, the
                             transition out of this room. Nothing here may
                             take that page.
     5  catacomb inner door  the Catacombs Entry's, its narrow uploader
   The sky's texture is src/underworld_sky.c's business. */
#define ST_TEX_COUNT 6

static uint16_t tex_tpage[ST_TEX_COUNT];
static uint16_t tex_clut[ST_TEX_COUNT];
static int      rocks_tex = -1;

void sharurs_trial_load_assets(void) {
    /* BANK: Chapter 4. Derived, not guessed - py tools/check_tex_banks.py walks
       the uploader call graph and fails the build if this is short. */
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    rocks_tex = texmgr_register("\\TEXUNDW\\ROCKS.TIM;1");
    TIM_SLOT(0, VOLCANIC);
    TIM_SLOT(1, LAVA);
    TIM_SLOT(2, ROCKS);
    TIM_SLOT(3, COBBLE);
    TIM_SLOT(4, WDDR);
    TIM_SLOT(5, CTCMBDR);
}

/* Pure LoadImage from the RAM copies texmgr holds - no CD access, safe during
   the transition (main's STATE_LOADING DrawSyncs first). */
void sharurs_trial_upload_textures(void) {
    hell_hath_no_fury_upload_volcanic();
    descent_to_hell_upload_lava();
    sharurs_trial_upload_rocks();
    catacombs_entry_upload_cobble();
    catacombs_entry_upload_inner_door();
    underworld_sky_upload_textures();
    /* The tablet's two (plain and cracked), x704 y0 and x768 y0 - owned, and
       both every time (src/sharur_tablet.h). */
    sharur_tablet_upload_textures();
}

/* The rocks alone - Lava U's rock island is the same art. */
void sharurs_trial_upload_rocks(void) {
    if (rocks_tex >= 0) texmgr_upload(rocks_tex);
}

/* ---- The south-west section's fog, per primitive -----------------------------
   Off each one's centroid; handed to the draw loop as its caps (src/cage_mesh.h).
   Built on the same call that reloads the mesh it describes, and nowhere else. */
static void st_build_section_fog(void) {
    if (!st_smd) return;
    uint8_t *p = (uint8_t *)st_smd->p_prims;
    int i, n = st_smd->n_prims;
    if (n > SHARURS_TRIAL_PRIM_COUNT) n = SHARURS_TRIAL_PRIM_COUNT;
    for (i = 0; i < n; i++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        uint16_t     *vi = (uint16_t *)(p + 4);
        int nv = (pt->type >= 2) ? 4 : 3;
        int32_t sum_x = 0, sum_z = 0, d, f;
        int k;
        for (k = 0; k < nv; k++) {
            sum_x += st_smd->p_verts[vi[k]].vx;
            sum_z += st_smd->p_verts[vi[k]].vz;
        }
        d = st_pocket_dist(sum_x / nv, sum_z / nv);
        if (d <= 0)                    f = 255;
        else if (d >= ST_SECTION_FADE) f = 0;
        else {
            f = 256 - ((d << 8) / ST_SECTION_FADE);
            if (f > 254) f = 254;
            if (f < 1)   f = 1;
        }
        st_section_fog[i] = (uint8_t)f;
        p += pt->len;
    }
    cage_mesh_set_caps(st_section_fog);
}

void sharurs_trial_load_geometry(void) {
    st_buff = room_arena_load("\\TEXUNDW\\SHARUR.SMD;1");
    st_smd  = st_buff ? smdInitData(st_buff) : NULL;
    /* ...and the tex map, no-cull bits and walls packed onto the end of the
       same file (src/room_data.h). No block, no room. */
    if (st_smd && !room_data_bind(st_smd->n_prims)) st_smd = NULL;
    cage_mesh_bind(st_smd, ST_TEX_COUNT, tex_tpage, tex_clut);
    st_build_section_fog();
    /* The sky: kept across Chapter 4's rooms (a no-op when already held). */
    underworld_sky_load();
}

/* ---- The four doors --------------------------------------------------------*/
void sharurs_trial_doors_arm(void) {
    int held = interact_tapped();
    ne_circle_prev = held;
    s_circle_prev  = held;
    sw_circle_prev = held;
    nw_circle_prev = held;
}

/* The shared body: a fresh Circle within reach of (door_x, door_z) and facing
   it. The edge state is kept up to date even while locked. */
static int st_door_triggered(int32_t door_x, int32_t door_z,
                             int *circle_prev, int lock) {
    int held = interact_tapped();
    int just = held && !*circle_prev;
    int32_t dx, dz;
    *circle_prev = held;
    if (lock || !just) return 0;
    dx = cam_x - door_x;
    dz = cam_z - door_z;
    if ((dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) >= ST_TRIGGER_RADIUS)
        return 0;
    return interact_facing(door_x, door_z);
}

int sharurs_trial_ne_door_triggered(int lock) {
    return st_door_triggered(ST_NE_X, ST_NE_Z, &ne_circle_prev, lock);
}
int sharurs_trial_s_door_triggered(int lock) {
    return st_door_triggered(ST_S_X, ST_S_Z, &s_circle_prev, lock);
}
int sharurs_trial_sw_door_triggered(int lock) {
    return st_door_triggered(ST_SW_X, ST_SW_Z, &sw_circle_prev, lock);
}
int sharurs_trial_nw_door_triggered(int lock) {
    return st_door_triggered(ST_NW_X, ST_NW_Z, &nw_circle_prev, lock);
}

static void st_door_text(RenderContext *ctx, int32_t door_x, int32_t door_z,
                         int32_t text_x, int32_t text_z, int yaw) {
    int32_t dx = cam_x - door_x;
    int32_t dz = cam_z - door_z;
    int32_t xz = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    int fade = 256;

    if (xz >= ST_TEXT_RADIUS) return;
    if (xz > ST_FADE_NEAR) {
        int range = ST_TEXT_RADIUS - ST_FADE_NEAR;
        int prog  = xz - ST_FADE_NEAR;
        if (prog > range) prog = range;
        fade = 256 - ((prog * 256) / range);
    }
    door_draw_string_3d_yaw(ctx, "Press " BTN_CIRCLE " to enter",
                            text_x, ST_DOOR_TEXT_Y, text_z,
                            50, 255, 50, fade, yaw,
                            DOOR_PIXEL_SIZE);
}

static void st_spawn_at(int32_t x, int32_t z, int rot, int section) {
    st_section_on = section;
    cam_x     = x;
    cam_y     = ST_EYE_Y;
    cam_vy    = 0;
    cam_z     = z;
    cam_rot   = rot;
    cam_pitch = 0;
    camera_look_cancel();
    sharurs_trial_doors_arm();
}

void sharurs_trial_spawn_ne(void) {
    st_spawn_at(ST_NE_SPAWN_X, ST_NE_SPAWN_Z, ST_NE_SPAWN_ROT, 0);
}
void sharurs_trial_spawn_s(void) {
    st_spawn_at(ST_S_SPAWN_X, ST_S_SPAWN_Z, ST_S_SPAWN_ROT, 0);
}
/* The one arrival inside the pocket: the section goes on (see above). */
void sharurs_trial_spawn_sw(void) {
    st_spawn_at(ST_SW_SPAWN_X, ST_SW_SPAWN_Z, ST_SW_SPAWN_ROT, 1);
}
void sharurs_trial_spawn_nw(void) {
    st_spawn_at(ST_NW_SPAWN_X, ST_NW_SPAWN_Z, ST_NW_SPAWN_ROT, 0);
}

void sharurs_trial_init(void) {
    room_data_collision(&current_collision_room);
    collision_set_ceiling_y(ST_CEILING_Y);
    st_floor_zones_init();

    /* The default arrival (main.c overrides it per door), and where a debug
       jump lands. */
    sharurs_trial_spawn_ne();

    /* The global prop arrays, as Hell Hath No Fury clears them: its save point
       and tank would otherwise block invisibly inside this room's bounds. The
       clear drops the placement, never OD_TANK_HHNF's oil. */
    save_points_clear();
    dressers_clear();
    sconces_clear();
    oil_dispensers_clear();
    bars_clear();
    reset_particles();

    /* The tablet: whole again (the hit count is per visit), no shot, no
       shards. Whether it is there at all is FLAG_SHARUR_TABLET_BROKEN, read
       live, so a load or a debug grant landing after this needs nothing. */
    sharur_tablet_arm();
}

void sharurs_trial_draw(RenderContext *ctx) {
    int exp = DEBUG_EXPERIMENT();

    /* THE CHAPTER'S FOG, and nothing else's (src/underworld.h). */
    g_fog_near = UW_FOG_NEAR;
    g_fog_far  = DEBUG_CULL_DIST() ? DEBUG_CULL_DIST() : UW_FOG_FAR;

    /* The clear colour, not a full-screen TILE (wrong turn #3). The sky is an
       open ring, so this is what shows above and below it. */
    render_set_clear_colour(ctx, UW_FOG_R, UW_FOG_G, UW_FOG_B);

    /* 128x128 texture window so per-poly UVs wrap within each texture's page.
       All six room textures sit at Voff 0, and so does the sky's. Nessie's
       sheet does NOT (Voff 128), so she brackets herself and is told what to
       restore. */
    RECT tw = { 0, 0, 128 >> 3, 128 >> 3 };
    nessies_set_texwindow(&tw);
    {
        uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
        if (ctx->next_packet + sizeof(DR_TWIN) <= buf_end) {
            DR_TWIN *twin = (DR_TWIN *)ctx->next_packet;
            setTexWindow(twin, &tw);
            addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_LENGTH - 1], twin);
            ctx->next_packet += sizeof(DR_TWIN);
        }
    }

    MATRIX view;
    camera_build_view(&view);
    gte_SetRotMatrix(&view);
    gte_SetTransMatrix(&view);

    if (exp != DBG_EXP_NO_MESH) {
        underworld_sky_draw(ctx, ST_CX, ST_SKY_Y, ST_CZ);
        /* The Anzu arenas' loop (tools/DIAGNOSING_FRAME_RATE.txt STEP 3K), on
           the chapter's fog; and beyond the rocks the south-west section's own
           fade, when the player came in by that door. */
        CageLook look = { UW_FOG_NEAR, UW_FOG_FAR,
                          UW_FOG_R, UW_FOG_G, UW_FOG_B, 256 };
        cage_mesh_use_caps(st_section_on);
        cage_mesh_draw(ctx, &look);
    }

    /* >>> LEVEL 8 IS THE FOUR DOOR SIGNS, THE TABLET (its shards and its
       sign), NINURTA'S ARM once it has shattered, AND NESSIE with her
       fireballs (area-gated inside; src/nessie.h, src/sharur_tablet.h).
       The tablet BEFORE the pickups: its sign leaves the view in the GTE. */
    if (exp != DBG_EXP_NO_ENTITIES) {
        sharur_tablet_draw(ctx);
        item_pickups_draw(ctx);
        draw_nessies(ctx);
        st_door_text(ctx, ST_NE_X, ST_NE_Z, ST_NE_TEXT_X, ST_NE_TEXT_Z,
                     ST_NE_TEXT_YAW);
        st_door_text(ctx, ST_S_X, ST_S_Z, ST_S_TEXT_X, ST_S_TEXT_Z,
                     ST_S_TEXT_YAW);
        st_door_text(ctx, ST_SW_X, ST_SW_Z, ST_SW_TEXT_X, ST_SW_TEXT_Z,
                     ST_SW_TEXT_YAW);
        st_door_text(ctx, ST_NW_X, ST_NW_Z, ST_NW_TEXT_X, ST_NW_TEXT_Z,
                     ST_NW_TEXT_YAW);
    }

    /* The tablet's inscription, over the examine shot. Screen space and
       outside the entity gate: it is a cutscene's content. */
    sharur_tablet_draw_overlay(ctx);
}
