#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "room_arena.h"
#include "overlay.h"
#include "tim_slots.h"
#include "texmgr.h"
#include "camera.h"
#include "collision.h"
#include "room_data.h"
#include "bird_cage.h"
#include "cage_mesh.h"         /* the cage's draw loop, shared with Caged Pillars */
#include "underworld.h"
#include "underworld_sky.h"
#include "anzu_skins.h"
#include "stairway_to_heaven.h" /* the bars and the gate, a narrow uploader */
#include "save_point.h"
#include "dresser.h"
#include "sconce.h"
#include "oil_dispenser.h"
#include "bars.h"
#include "item_pickup.h"
#include "particles.h"
#include "anzu.h"              /* the Anzu Emergent */
#include "anzu_boss.h"         /* ...and its opening */

/* Bird Cage - see bird_cage.h. The room half is src/stairway_to_heaven.c's
   (itself Heavens Gate's, Lightnings Edge's and Hell Hath No Fury's): cull
   keys, radius side cull and all, copied verbatim. */

static SMD  *bc_smd  = NULL;
static void *bc_buff = NULL;

/* ---- The room --------------------------------------------------------------
   An OCTAGON of bars, x[0,4800] z[0,4800] (the corners cut at 800), the hay
   floor at y=0 and the bars up to y=-1600. The proxy is the same octagon:
   eight walls, every one the full height, and ONE floor. The sky is centred
   on the middle of the drawn mesh, half way up. */
#define BC_CX             2400
#define BC_CZ             2400
#define BC_SKY_Y         (-800)

#define BC_FLOOR_Y           0       /* the hay                         */
/* Above everything drawn (the bars' tops, -1600) and every proxy wall. */
#define BC_CEILING_Y     (-1601)

/* ---- THE ARRIVAL, through the anzu gate -------------------------------------
   The gate's two halves stand in the plane z=0, x[2000,2800], from the hay
   (y=0) up to y=-1200, in the proxy's south wall (wall 3, facing +Z, into the
   cage). It is the way in and NOT a way out - "from here on out there will
   be no turning back" - so it has no trigger and no sign. THE SPAWN is 300 in
   from it ((2400,300)), clear of the 195 push radius, facing north (0) into
   the cage, the gate at the player's back. */
#define BC_GATE_SPAWN_X     2400
#define BC_GATE_SPAWN_Z      300
#define BC_GATE_SPAWN_ROT      0
#define BC_EYE_Y(floor)    ((floor) - GROUND_FLOOR_Y - 40)

/* ---- THE FLOOR ------------------------------------------------------------------
   One zone, THE HAY, flat at y=0 over the whole proxy bounds. The octagon's
   walls keep the player out of its cut corners. No lava texture in the mesh,
   so no ROOMS line in tools/gen_lava_floors.py (Stairway to Heaven's
   reasoning, the chapter's rule 5). */
static void bc_floor_zones_init(void) {
    floor_zones[0].type  = FLOOR_FLAT;
    floor_zones[0].min_x = 0;  floor_zones[0].max_x = 4800;
    floor_zones[0].min_z = 0;  floor_zones[0].max_z = 4800;
    floor_zones[0].y     = BC_FLOOR_Y;
    floor_zone_count = 1;
}

/* ---- Textures --------------------------------------------------------------
   FOUR mesh textures, ONE owned:
     0  hay               OWNED, HAY.TIM 4bpp x768 y0 CLUT (80,511) - the
                          user's art as supplied, 16 colours. grss's page AND
                          its CLUT (the greenhouse/hedge trick, ADDING_A_ROOM
                          3c): this room draws no grss, and every room that
                          does re-uploads it on entry. tools/VRAM_MAP_UNDERWORLD.txt.
     1  bars_128          Stairway to Heaven's BARSSTW (4bpp x384 y256),
     2  anzu gate top     ...its ANZUGTT (8bpp x896 y256),
     3  anzu gate bottom  ...and its ANZUGTB (8bpp x320 y256), all three
                          through stairway_to_heaven_upload_cage_art().
   The sky's texture is src/underworld_sky.c's business. */
#define BC_TEX_COUNT 4

static uint16_t tex_tpage[BC_TEX_COUNT];
static uint16_t tex_clut[BC_TEX_COUNT];

static int hay_tex_id = -1;

void bird_cage_load_assets(void) {
    /* BANK: drawn here alone. Derived, not guessed - py
       tools/check_tex_banks.py. */
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    hay_tex_id = texmgr_register("\\TEXUNDW\\HAY.TIM;1");

    TIM_SLOT(0, HAY);
    TIM_SLOT(1, BARSSTW);
    TIM_SLOT(2, ANZUGTT);
    TIM_SLOT(3, ANZUGTB);
}

/* Pure LoadImage, inside main's STATE_LOADING (which DrawSyncs first). */
void bird_cage_upload_textures(void) {
    texmgr_upload(hay_tex_id);
    stairway_to_heaven_upload_cage_art();   /* the bars and the gate's halves */
    underworld_sky_upload_textures();
    anzu_upload_texture();                  /* its skin, on rocks' page (anzu.h) */
}

void bird_cage_load_geometry(void) {
    bc_buff = room_arena_load("\\TEXUNDW\\BIRDCAGE.SMD;1");
    bc_smd  = bc_buff ? smdInitData(bc_buff) : NULL;
    overlay_load(OVL_ANZU1);       /* the boss (src/overlay.h) */
    /* ...and the tex map, no-cull bits and walls packed onto the end of the
       same file (src/room_data.h). No block, no room. */
    if (bc_smd && !room_data_bind(bc_smd->n_prims)) bc_smd = NULL;
    cage_mesh_bind(bc_smd, BC_TEX_COUNT, tex_tpage, tex_clut);
    /* The sky: kept across Chapter 4's rooms (a no-op when already held). */
    underworld_sky_load();
}

void bird_cage_spawn_gate(void) {
    cam_x     = BC_GATE_SPAWN_X;
    cam_y     = BC_EYE_Y(BC_FLOOR_Y);
    cam_vy    = 0;
    cam_z     = BC_GATE_SPAWN_Z;
    cam_rot   = BC_GATE_SPAWN_ROT;
    cam_pitch = 0;
    camera_look_cancel();
}

void bird_cage_init(void) {
    room_data_collision(&current_collision_room);
    collision_set_ceiling_y(BC_CEILING_Y);
    bc_floor_zones_init();

    /* The one arrival, and where a debug jump lands: just inside the gate. */
    bird_cage_spawn_gate();

    /* The global prop arrays, as every Chapter 4 room clears them: Stairway
       to Heaven's save point (x3800 z-2200 is outside this room, but Hell
       Hath No Fury's tank and the rest are cleared on principle) would
       otherwise block invisibly. No save point in here - a sealed arena is
       only sealed if a save/reload is not an exit (src/asag_arena.h). */
    save_points_clear();
    dressers_clear();
    sconces_clear();
    oil_dispensers_clear();
    bars_clear();
    reset_particles();

    anzu_boss_enter();      /* parked; its first update arms the opening */
}

void bird_cage_draw(RenderContext *ctx) {
    int exp = DEBUG_EXPERIMENT();

    /* THE CHAPTER'S FOG, and nothing else's (src/underworld.h). */
    g_fog_near = UW_FOG_NEAR;
    g_fog_far  = DEBUG_CULL_DIST() ? DEBUG_CULL_DIST() : UW_FOG_FAR;

    /* THE ROOM GOES OUT ROUND ITS BOSS'S DEATH (src/anzu_boss.c): the mesh, the
       sky and the clear colour behind them all fade to black together, and at
       0 none of it is drawn. 256 the rest of the time. */
    int32_t  light = anzu_boss_room_light();
    CageLook look  = { UW_FOG_NEAR, UW_FOG_FAR, UW_FOG_R, UW_FOG_G, UW_FOG_B,
                       (int16_t)light };

    /* The clear colour, not a full-screen TILE (wrong turn #3). */
    render_set_clear_colour(ctx, (UW_FOG_R * light) >> 8, (UW_FOG_G * light) >> 8,
                            (UW_FOG_B * light) >> 8);

    /* 128x128 texture window so per-poly UVs wrap within each texture's page.
       All four room textures and the sky's sit at Voff 0. No enemy sheet. */
    RECT tw = { 0, 0, 128 >> 3, 128 >> 3 };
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
        if (light > 0) {
            underworld_sky_set_light(light);
            underworld_sky_draw(ctx, BC_CX, BC_SKY_Y, BC_CZ);
            underworld_sky_set_light(256);
        }
        cage_mesh_draw(ctx, &look);
    }

    /* THE ANZU EMERGENT (src/anzu.h), its fire, wave and fireballs. Drawn on the
       room's own plain view matrix (its pose is built in world space), so
       nothing after it needs a restore. Then any pickup a later seed puts
       down, and the opening's two lines over everything. */
    if (exp != DBG_EXP_NO_ENTITIES) {
        anzu_draw(ctx, &view);
        item_pickups_draw(ctx);
    }
    anzu_boss_draw_overlay(ctx);
}
