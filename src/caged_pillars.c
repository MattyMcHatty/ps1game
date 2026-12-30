#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <smd/smd.h>
#include "render.h"
#include "room_arena.h"
#include "overlay.h"
#include "room_data.h"
#include "tim_slots.h"
#include "texmgr.h"
#include "camera.h"
#include "collision.h"
#include "cage_mesh.h"
#include "anzu_skins.h"
#include "gte_matrix.h"
#include "underworld_sky.h"     /* the chapter's item art rides its uploader */
#include "hell_hath_no_fury.h"  /* the volcanic rock, a narrow uploader */
#include "save_point.h"
#include "dresser.h"
#include "sconce.h"
#include "oil_dispenser.h"
#include "bars.h"
#include "item_pickup.h"
#include "particles.h"
#include "anzu_pillars.h"
#include "anzu_enraged.h"
#include "anzu_boss2.h"
#include "caged_pillars.h"

/* See caged_pillars.h. */

#define CP_FLOOR_Y           0
#define CP_CEILING_Y     (-1601)    /* the Bird Cage's: above every wall      */
#define CP_SPAWN_X        2400      /* ...and its arrival: the fight starts   */
#define CP_SPAWN_Z         300      /* where the last one did                 */
#define CP_SPAWN_ROT         0
#define CP_EYE_Y(floor)  ((floor) - GROUND_FLOOR_Y - 40)

/* ---- Textures ---------------------------------------------------------------
     0  volcanic      Hell Hath No Fury's (4bpp x384 y256), narrow uploader
   and the pillar's, OWNED: anzu pillar.tim, the mansion's column art at x768 y0
   with the CLUT (672,483) - the hay's page and Destiny's Door's palette, neither
   of which is drawn here. The skin is src/anzu_enraged.c's. */
#define CP_TEX_COUNT 1
static uint16_t tex_tpage[CP_TEX_COUNT];
static uint16_t tex_clut[CP_TEX_COUNT];
static int pillar_tex_id = -1;

void caged_pillars_load_assets(void) {
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    pillar_tex_id = texmgr_register("\\TEXUNDW\\ANZUPLLR.TIM;1");
    TIM_SLOT(0, VOLCANIC);
}

void caged_pillars_upload_textures(void) {
    texmgr_upload(pillar_tex_id);
    hell_hath_no_fury_upload_volcanic();
    underworld_sky_upload_textures();       /* no sky here: the ITEMS' art
                                               (src/underworld.h rule 5)      */
    anzu_enraged_upload_texture();
}

void caged_pillars_load_geometry(void) {
    void *buff = room_arena_load("\\TEXUNDW\\CGDPILLR.SMD;1");
    SMD  *smd  = buff ? smdInitData(buff) : NULL;
    overlay_load(OVL_ANZU2);       /* the boss (src/overlay.h) */
    if (smd && !room_data_bind(smd->n_prims)) smd = NULL;
    cage_mesh_bind(smd, CP_TEX_COUNT, tex_tpage, tex_clut);
    anzu_pillars_load();
}

void caged_pillars_init(void) {
    room_data_collision(&current_collision_room);
    collision_set_ceiling_y(CP_CEILING_Y);
    floor_zones[0].type  = FLOOR_FLAT;
    floor_zones[0].min_x = 0;  floor_zones[0].max_x = 4800;
    floor_zones[0].min_z = 0;  floor_zones[0].max_z = 4800;
    floor_zones[0].y     = CP_FLOOR_Y;
    floor_zone_count = 1;

    cam_x     = CP_SPAWN_X;
    cam_y     = CP_EYE_Y(CP_FLOOR_Y);
    cam_vy    = 0;
    cam_z     = CP_SPAWN_Z;
    cam_rot   = CP_SPAWN_ROT;
    cam_pitch = 0;
    camera_look_cancel();

    /* The global prop arrays: another room's would block here unseen. */
    save_points_clear();
    dressers_clear();
    sconces_clear();
    oil_dispensers_clear();
    bars_clear();
    reset_particles();

    anzu_boss2_enter();     /* takes the camera from that spawn */
}

void caged_pillars_draw(RenderContext *ctx) {
    int exp = DEBUG_EXPERIMENT();
    CageLook look;
    anzu_boss2_look(&look);

    g_fog_near = look.near_d;
    g_fog_far  = DEBUG_CULL_DIST() ? DEBUG_CULL_DIST() : look.far_d;
    render_set_clear_colour(ctx, (look.r * look.light) >> 8, (look.g * look.light) >> 8,
                            (look.b * look.light) >> 8);

    /* 128x128 texture window: everything drawn here is at Voff 0. */
    RECT tw = { 0, 0, 128 >> 3, 128 >> 3 };
    if (ctx->next_packet + sizeof(DR_TWIN) <=
        ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH) {
        DR_TWIN *twin = (DR_TWIN *)ctx->next_packet;
        setTexWindow(twin, &tw);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_LENGTH - 1], twin);
        ctx->next_packet += sizeof(DR_TWIN);
    }

    MATRIX view;
    camera_build_view(&view);
    gte_load_matrix(&view);

    if (exp != DBG_EXP_NO_MESH) {
        cage_mesh_draw(ctx, &look);
        anzu_pillars_draw(ctx, &look);
    }
    if (exp != DBG_EXP_NO_ENTITIES) {
        anzu_enraged_draw(ctx, &view, &look);
        anzu_enraged_fight_draw(ctx, &view);
        /* Not in the opening: they would shine in its black. */
        if (!anzu_boss2_opening()) item_pickups_draw(ctx);
    }
    anzu_boss2_draw_overlay(ctx);
}
