#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <smd/smd.h>
#include "render.h"
#include "room_arena.h"
#include "overlay.h"
#include "room_data.h"
#include "texmgr.h"
#include "camera.h"
#include "collision.h"
#include "cage_mesh.h"
#include "gte_matrix.h"
#include "underworld.h"
#include "underworld_sky.h"
#include "save_point.h"
#include "dresser.h"
#include "sconce.h"
#include "oil_dispenser.h"
#include "bars.h"
#include "item_pickup.h"
#include "particles.h"
#include "anzu_enlightened.h"
#include "anzu_boss3.h"
#include "anzu_skins.h"
#include "anzu_sky.h"

/* See anzu_sky.h. */

#define AS_CX             2400
#define AS_CZ             2400
#define AS_FLOOR_Y           0
#define AS_CEILING_Y     (-1601)    /* the Bird Cage's: above every wall      */
#define AS_SPAWN_X        2400      /* ...and its arrival: the fight starts   */
#define AS_SPAWN_Z         300      /* where the last two did                 */
#define AS_EYE_Y(floor)  ((floor) - GROUND_FLOOR_Y - 40)

/* Behind the sky, where a cell of it was too wide to draw: its middle blue. */
#define AS_R  64
#define AS_G 152
#define AS_B 220

static int clouds_tex_id = -1;

void anzu_sky_load_assets(void) {
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    clouds_tex_id = texmgr_register("\\TEXUNDW\\CLOUDS.TIM;1");
}

void anzu_sky_upload_textures(void) {
    texmgr_upload(clouds_tex_id);
    underworld_sky_upload_textures();   /* the ITEMS' art rides it (underworld.h) */
    anzu_enlightened_upload_texture();
}

void anzu_sky_load_geometry(void) {
    void *buff = room_arena_load("\\TEXUNDW\\BIRDCAGE.SMD;1");
    SMD  *smd  = buff ? smdInitData(buff) : NULL;
    overlay_load(OVL_ANZU3);       /* the boss (src/overlay.h) */
    if (smd) room_data_bind(smd->n_prims);
    cage_mesh_bind(NULL, 0, NULL, NULL);        /* the last room's is gone */
    underworld_sky_load_clouds();
}

void anzu_sky_init(void) {
    room_data_collision(&current_collision_room);
    collision_set_ceiling_y(AS_CEILING_Y);
    /* THE WALLS STOP THE PLAYER AND NOTHING ELSE: there is nothing there to see, and
       the boss hangs outside them. (A shot asks this mask, a body does not.) */
    current_collision_room.shoot_over_mask = 0xFF;
    floor_zones[0].type  = FLOOR_FLAT;
    floor_zones[0].min_x = 0;  floor_zones[0].max_x = 4800;
    floor_zones[0].min_z = 0;  floor_zones[0].max_z = 4800;
    floor_zones[0].y     = AS_FLOOR_Y;
    floor_zone_count = 1;

    cam_x     = AS_SPAWN_X;
    cam_y     = AS_EYE_Y(AS_FLOOR_Y);
    cam_vy    = 0;
    cam_z     = AS_SPAWN_Z;
    cam_rot   = 0;
    cam_pitch = 0;
    camera_look_cancel();

    /* The global prop arrays: another room's would block here unseen. */
    save_points_clear();
    dressers_clear();
    sconces_clear();
    oil_dispensers_clear();
    bars_clear();
    reset_particles();

    anzu_boss3_enter();     /* takes the camera from that spawn */
}

void anzu_sky_draw(RenderContext *ctx) {
    static const CageLook look = { UW_FOG_NEAR, UW_FOG_FAR, AS_R, AS_G, AS_B, 256 };
    int exp = DEBUG_EXPERIMENT();

    g_fog_near = UW_FOG_NEAR;       /* for whatever else asks: the sky has none */
    g_fog_far  = DEBUG_CULL_DIST() ? DEBUG_CULL_DIST() : UW_FOG_FAR;
    render_set_clear_colour(ctx, AS_R, AS_G, AS_B);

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

    if (exp != DBG_EXP_NO_MESH) underworld_sky_draw(ctx, AS_CX, AS_FLOOR_Y, AS_CZ);
    if (exp != DBG_EXP_NO_ENTITIES) {
        anzu_enlightened_draw(ctx, &view, &look);
        anzu_boss3_draw(ctx);
        item_pickups_draw(ctx);
    }
    anzu_boss3_draw_overlay(ctx);
}
