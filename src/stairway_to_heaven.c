#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "room_arena.h"
#include "cull_arena.h"
#include "tim_slots.h"
#include "texmgr.h"
#include "camera.h"
#include "collision.h"
#include "room_data.h"
#include "stairway_to_heaven.h"
#include "stairway_to_heaven_tex_map.h"
#include "underworld.h"
#include "underworld_sky.h"
#include "conservatory.h"       /* the lawn, a narrow uploader                   */
#include "heavens_gate.h"       /* the bricks, stairs and gate leaves, likewise  */
#include "save_point.h"
#include "dresser.h"
#include "sconce.h"
#include "oil_dispenser.h"
#include "bars.h"
#include "item_pickup.h"
#include "sml_med.h"
#include "particles.h"
#include "btn_glyph.h"
#include "door.h"

/* Stairway to Heaven - see stairway_to_heaven.h. The room half is
   src/heavens_gate.c's (itself Lightnings Edge's, the Lava Maze's and Hell
   Hath No Fury's): cull keys, radius side cull and all, copied verbatim. */

static SMD  *stw_smd  = NULL;
static void *stw_buff = NULL;

/* ---- The room --------------------------------------------------------------
   The proxy's bounds are x[200,5000] z[-2400,0] - the LAWN ONLY since the
   re-export of 29 Nov 2026: its wall 1 runs across the head of the stairs
   (z=0, x[1800,3400]), so the stairs are scenery the player looks down, and
   the climb itself is the gold gate's transition (src/stair_anim.c, the
   heaven mode). The drawn mesh runs wider,
   x[-400,5600] z[-4600,2200] (the lawn and its fence go on past the proxy),
   and from y=0 at the foot of the stairs up to y=-2800 at the top of the
   bars. The sky is centred on the middle of the drawn mesh, half way up. */
#define STW_CX            2600
#define STW_CZ           (-1200)
#define STW_SKY_Y        (-1400)

#define STW_LAWN_Y       (-1000)     /* the head of the stairs, the lawn  */
/* Above everything drawn (the bars' tops, -2800) and every proxy wall. */
#define STW_CEILING_Y    (-2801)

/* ---- THE WAY DOWN, back to Heavens Gate ---------------------------------------
   The HEAD OF THE STAIRS, the proxy's wall 1: z=0, x[1800,3400], facing -Z
   (south, onto the lawn) - the user's, Nov 2026: the start moved up onto the
   grass in front of the stairs, and the stair foot (the gold gate's back) is
   out of reach behind that wall, so the way down is pressed here. So:
     - the PRESS point is the middle of the head, (2600,0);
     - THE SIGN, "Press (O) to descend to Hell" with "Hell" in red, is 11 off
       it along the normal at 250 over the lawn, on a free yaw facing the way
       the reader faces - 0, north, toward the stairs;
     - THE SPAWN, for the arrival through the gold gate, is 250 in
       ((2600,-250)), clear of the 195 push radius, on the lawn, facing
       south (2048) across it, the stairs at the player's back.
   Both ways round it plays DOOR_PANEL_HEAVEN and then the heaven stairs
   (src/stair_anim.c): down, fading to red. Its leaves (heavens gate
   left/right) and the stairs' texture this room uploads for the purpose. */
#define STW_GATE_X          2600
#define STW_GATE_Z             0
#define STW_GATE_TEXT_X     2600
#define STW_GATE_TEXT_Z      (-11)
#define STW_GATE_TEXT_Y    (STW_LAWN_Y - 250)
#define STW_GATE_TEXT_YAW      0
#define STW_GATE_SPAWN_X    2600
#define STW_GATE_SPAWN_Z    (-250)
#define STW_GATE_SPAWN_ROT  2048
#define STW_EYE_Y(floor)   ((floor) - GROUND_FLOOR_Y - 40)

/* ---- THE ANZU GATE -------------------------------------------------------------
   The anzu gate's two halves stand in the plane z=-2400, x[2200,3000], from
   the lawn (y=-1000) to y=-2200, in the proxy's south wall (facing +Z). So:
     - the PRESS point is the middle of its foot, (2600,-2400);
     - THE SIGN is 11 off it at 250 over the lawn, on a free yaw facing the
       way the reader faces - 2048, south. */
#define STW_ANZU_X          2600
#define STW_ANZU_Z        (-2400)
#define STW_ANZU_TEXT_X     2600
#define STW_ANZU_TEXT_Z   (-2389)
#define STW_ANZU_TEXT_Y    (STW_LAWN_Y - 250)
#define STW_ANZU_TEXT_YAW   2048

/* ---- THE SAVE POINT --------------------------------------------------------
   Beside the anzu gate, to its LEFT as the player looks at it from the lawn
   (the user's, 29 Nov 2026): the gate is x[2200,3000] in the south fence
   (z=-2400), and facing south +X is on the left. 800 past the gate's east
   edge, 200 in from the fence - Hell Hath No Fury's rim standoff (the model's
   70 footprint plus the 55 collide standoff stop the player 125 short). Its
   press is 1200+ from the anzu gate's, so their 500 circles never meet. y is
   the lawn less 300 and rot/scale are reception's, as everywhere. */
#define STW_SAVE_X          3800
#define STW_SAVE_Y         (STW_LAWN_Y - 300)
#define STW_SAVE_Z        (-2200)

#define STW_TEXT_RADIUS    1500
#define STW_FADE_NEAR      1000
#define STW_TRIGGER_RADIUS  500

/* Circle edge-detect. Seeded "held" by the arm so a press carried in through
   the transition cannot fire on the arrival frame. */
static int gate_circle_prev = 1;
static int anzu_circle_prev = 1;

/* ---- THE FLOOR ------------------------------------------------------------------
   One zone, THE LAWN, flat at y=-1000, south of z=0. Wider than the walls,
   which keep the player out of its cut corners. (The stairs' ramp went with
   the re-export: the player never stands on them now.)
   No lava texture in the mesh, so no ROOMS line in tools/gen_lava_floors.py
   (Heavens Gate's reasoning, the chapter's rule 5). */
static void stw_floor_zones_init(void) {
    floor_zones[0].type  = FLOOR_FLAT;
    floor_zones[0].min_x = 0;      floor_zones[0].max_x = 5400;
    floor_zones[0].min_z = -2400;  floor_zones[0].max_z = 0;
    floor_zones[0].y     = STW_LAWN_Y;
    floor_zone_count = 1;
}

/* ---- Textures --------------------------------------------------------------
   SEVEN mesh textures, FOUR owned, each on a Voff-0 page start this room
   draws nothing else from, whose other tenants are re-uploaded by their own
   rooms on entry (tools/VRAM_MAP_UNDERWORLD.txt):
     0  grss              the Conservatory's GRSS.TIM (4bpp x768 y0), through
                          conservatory_upload_grss() - Heavens Gate's lawn.
     1  heavens bricks    Heavens Gate's HVNBRCK (4bpp x384 y0), through
                          heavens_gate_upload_stairway_art().
     2  heavens stairs    Heavens Gate's HVNSTRS (4bpp x512 y0), likewise.
     3  rocks_128         OWNED, ROCKSSTW.TIM x832 y0 CLUT (672,498) - Sharur's
                          ROCKS.TIM byte for byte, moved: its own x512 y0 is
                          heavens stairs'. The inner door's page and CLUT.
     4  bars_128          OWNED, BARSSTW.TIM x384 y256 CLUT (928,502) - the
                          Catacombs' BARS.TIM byte for byte, moved: its own
                          x512 y256 holds boot-only item art down here.
                          Volcanic's page and CLUT.
     5  anzu gate top     OWNED, ANZUGTT.TIM 8bpp x896 y256 CLUT (672,490) -
                          the statue top's page and palette.
     6  anzu gate bottom  OWNED, ANZUGTB.TIM 8bpp x320 y256 CLUT (256,490) -
                          marble's page and palette.
   ...and, drawn by no poly here but by the transition OUT: the gold gate's
   leaves, Heavens Gate's HVNGTL (x576 y0) and HVNGTR (x704 y0), for
   DOOR_PANEL_HEAVEN - through the same narrow uploader.
   The sky's texture is src/underworld_sky.c's business. */
#define STW_TEX_COUNT 7

static uint16_t tex_tpage[STW_TEX_COUNT];
static uint16_t tex_clut[STW_TEX_COUNT];

/* The four textures this room owns, in slot order 3..6. */
static const char *const new_tex_file[4] = {
    "\\TEXUNDW\\ROCKSSTW.TIM;1",
    "\\TEXUNDW\\BARSSTW.TIM;1",
    "\\TEXUNDW\\ANZUGTT.TIM;1",
    "\\TEXUNDW\\ANZUGTB.TIM;1",
};
static int new_tex_id[4] = { -1, -1, -1, -1 };

void stairway_to_heaven_load_assets(void) {
    int i;
    /* BANK: the four are drawn here alone. Derived, not guessed - py
       tools/check_tex_banks.py. */
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    for (i = 0; i < 4; i++)
        new_tex_id[i] = texmgr_register(new_tex_file[i]);

    TIM_SLOT(0, GRSS);
    TIM_SLOT(1, HVNBRCK);
    TIM_SLOT(2, HVNSTRS);
    TIM_SLOT(3, ROCKSSTW);
    TIM_SLOT(4, BARSSTW);
    TIM_SLOT(5, ANZUGTT);
    TIM_SLOT(6, ANZUGTB);
}

/* Pure LoadImage, inside main's STATE_LOADING (which DrawSyncs first). */
void stairway_to_heaven_upload_textures(void) {
    int i;
    conservatory_upload_grss();
    heavens_gate_upload_stairway_art();  /* bricks, stairs, and the panel's leaves */
    for (i = 0; i < 4; i++)
        texmgr_upload(new_tex_id[i]);
    underworld_sky_upload_textures();
}

/* NARROW, for the Bird Cage (src/bird_cage.c): the cage's bars and the anzu
   gate's two halves - slots 4, 5 and 6, new_tex_id[1..3] - and NOT the rocks,
   whose page (x832 y0) the cage does not need. Pure LoadImage, inside
   STATE_LOADING like the room's own. */
void stairway_to_heaven_upload_cage_art(void) {
    int i;
    for (i = 1; i < 4; i++)
        texmgr_upload(new_tex_id[i]);
}

/* ---- The cull key, and its RADIUS ------------------------------------------
   stw_build_cull_keys() verbatim (src/heavens_gate.c, itself Lightnings
   Edge's; tools/DIAGNOSING_FRAME_RATE.txt STEP 3I for why the radius). Built
   on the same call that reloads the mesh it describes, and nowhere else. */
static int     stw_key_count = 0;
static int32_t stw_y_lo = 0, stw_y_hi = 0;

static void stw_build_cull_keys(void) {
    stw_key_count = 0;
    if (!stw_smd) return;
    uint8_t *p = (uint8_t *)stw_smd->p_prims;
    int i, n = stw_smd->n_prims;
    if (n > STAIRWAY_TO_HEAVEN_PRIM_COUNT) n = STAIRWAY_TO_HEAVEN_PRIM_COUNT;
    stw_y_lo = stw_y_hi = 0;
    for (i = 0; i < n; i++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        uint16_t     *vi = (uint16_t *)(p + 4);
        SVECTOR      *v0 = &stw_smd->p_verts[vi[0]];
        int nv = (pt->type >= 2) ? 4 : 3;
        int16_t lo_x = v0->vx, hi_x = v0->vx;
        int16_t lo_z = v0->vz, hi_z = v0->vz;
        int k;
        for (k = 0; k < nv; k++) {
            SVECTOR *vk = &stw_smd->p_verts[vi[k]];
            if (vk->vx < lo_x) lo_x = vk->vx;
            if (vk->vx > hi_x) hi_x = vk->vx;
            if (vk->vz < lo_z) lo_z = vk->vz;
            if (vk->vz > hi_z) hi_z = vk->vz;
            if (vk->vy < stw_y_lo) stw_y_lo = vk->vy;
            if (vk->vy > stw_y_hi) stw_y_hi = vk->vy;
        }
        cull_keys[i].x      = v0->vx;
        cull_keys[i].z      = v0->vz;
        cull_keys[i].stride = pt->len;
        {
            int32_t rad = (hi_x - lo_x) + (hi_z - lo_z);   /* >= any |v - v0| */
            rad = (rad + 3) >> 2;
            cull_keys[i].pad = (uint8_t)(rad >= 255 ? 255 : rad);
        }
        p += pt->len;
    }
    stw_key_count = n;
}

void stairway_to_heaven_load_geometry(void) {
    stw_buff = room_arena_load("\\TEXUNDW\\STWYHVN.SMD;1");
    stw_smd  = stw_buff ? smdInitData(stw_buff) : NULL;
    /* ...and the tex map, no-cull bits and walls packed onto the end of the
       same file (src/room_data.h). No block, no room. */
    if (stw_smd && !room_data_bind(stw_smd->n_prims)) stw_smd = NULL;
    stw_build_cull_keys();
    /* The sky: kept across Chapter 4's rooms (a no-op when already held). */
    underworld_sky_load();
}

/* ---- The two gates ------------------------------------------------------------ */
void stairway_to_heaven_doors_arm(void) {
    gate_circle_prev = interact_tapped();
    anzu_circle_prev = gate_circle_prev;
}

/* A fresh Circle within reach of a gate and facing it. The edge state is
   kept up to date even while locked. */
static int stw_door_triggered(int lock, int32_t x, int32_t z, int *prev) {
    int held = interact_tapped();
    int just = held && !*prev;
    int32_t dx, dz;
    *prev = held;
    if (lock || !just) return 0;
    dx = cam_x - x;
    dz = cam_z - z;
    if ((dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) >= STW_TRIGGER_RADIUS)
        return 0;
    return interact_facing(x, z);
}

int stairway_to_heaven_gate_triggered(int lock) {
    return stw_door_triggered(lock, STW_GATE_X, STW_GATE_Z, &gate_circle_prev);
}

int stairway_to_heaven_anzu_triggered(int lock) {
    return stw_door_triggered(lock, STW_ANZU_X, STW_ANZU_Z, &anzu_circle_prev);
}

/* A gate's floating sign, faded in from STW_TEXT_RADIUS to STW_FADE_NEAR.
   `word`, when given, is drawn in its own colour (the way down's red Hell). */
static void stw_door_text(RenderContext *ctx, int32_t x, int32_t z,
                          int32_t tx, int32_t ty, int32_t tz, int yaw,
                          const char *str, const char *word,
                          uint8_t wr, uint8_t wg, uint8_t wb) {
    int32_t dx = cam_x - x;
    int32_t dz = cam_z - z;
    int32_t xz = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    int fade = 256;

    if (xz >= STW_TEXT_RADIUS) return;
    if (xz > STW_FADE_NEAR) {
        int range = STW_TEXT_RADIUS - STW_FADE_NEAR;
        int prog  = xz - STW_FADE_NEAR;
        if (prog > range) prog = range;
        fade = 256 - ((prog * 256) / range);
    }
    if (word)
        door_draw_string_3d_yaw_word(ctx, str, word, tx, ty, tz,
                                     50, 255, 50, wr, wg, wb, fade, yaw,
                                     DOOR_PIXEL_SIZE);
    else
        door_draw_string_3d_yaw(ctx, str, tx, ty, tz, 50, 255, 50, fade, yaw,
                                DOOR_PIXEL_SIZE);
}

void stairway_to_heaven_spawn_gate(void) {
    cam_x     = STW_GATE_SPAWN_X;
    cam_y     = STW_EYE_Y(STW_LAWN_Y);
    cam_vy    = 0;
    cam_z     = STW_GATE_SPAWN_Z;
    cam_rot   = STW_GATE_SPAWN_ROT;
    cam_pitch = 0;
    camera_look_cancel();
    stairway_to_heaven_doors_arm();
}

void stairway_to_heaven_init(void) {
    room_data_collision(&current_collision_room);
    collision_set_ceiling_y(STW_CEILING_Y);
    stw_floor_zones_init();

    /* The one arrival, and where a debug jump lands: the lawn at the head of
       the stairs. */
    stairway_to_heaven_spawn_gate();

    /* The global prop arrays, as every Chapter 4 room clears them: Hell Hath
       No Fury's save point and tank would otherwise block invisibly inside
       this room's bounds. THEN this room's own save point, beside the anzu
       gate. The clear drops the placement, never OD_TANK_HHNF's oil. */
    save_points_clear();
    save_point_add(STW_SAVE_X, STW_SAVE_Y, STW_SAVE_Z, 512, 2048);
    dressers_clear();
    sconces_clear();
    oil_dispensers_clear();
    bars_clear();
    reset_particles();
    save_point_arm();
}

/* ---- The mesh --------------------------------------------------------------
   draw_stw_smd() is Heavens Gate's draw_hg_smd() verbatim (itself Lightnings
   Edge's): the chapter's fog, set in src/underworld.h and changed by nothing,
   the key-point-and-radius side cull, and far primitives clamped one OT slot
   in front of the sky. */
static void draw_stw_smd(RenderContext *ctx) {
    if (!stw_smd) return;

    uint8_t *p = (uint8_t *)stw_smd->p_prims;
    int i, n = stw_key_count;

    /* HOISTED OUT OF THE LOOP (STEP 3C fix 1): none of these can change while
       a frame is being queued. */
    int32_t cull = DEBUG_CULL_DIST();
    if (!cull) cull = UW_FOG_FAR;
    int32_t fog_start = UW_FOG_NEAR < cull ? UW_FOG_NEAR : cull / 2;
    int32_t sn = isin(cam_rot), cs = icos(cam_rot);
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    /* ---- THE SIDE-PLANE CULL'S PER-FRAME TERMS ------------------------------
       Hell Hath No Fury's, unchanged: see draw_hhnf_smd for the derivation
       (the pitch bound, the 10*R radius term and the arithmetic). */
#define STW_SIDE_MARGIN  (8 << 12)
    int     no_frustum = (DEBUG_EXPERIMENT() == DBG_EXP_NO_FRUSTUM);
    int     pitched    = (cam_pitch != 0);
    int32_t pc = icos(cam_pitch);
    int32_t pslack = 0;
    if (pc < 0) no_frustum = 1;
    if (pitched) {
        int32_t ps   = isin(cam_pitch);
        int32_t dylo = stw_y_lo - cam_y, dyhi = stw_y_hi - cam_y;
        if (ps   < 0) ps   = -ps;
        if (dylo < 0) dylo = -dylo;
        if (dyhi < 0) dyhi = -dyhi;
        pslack = ps * (dylo > dyhi ? dylo : dyhi) + 512;
    }

    for (i = 0; i < n; i++) {
        /* >>> THE REJECT PATH READS cull_keys, NOT THE MESH. <<< */
        uint8_t stride = cull_keys[i].stride;
        {
            int32_t dx = (int32_t)cull_keys[i].x - cam_x;
            int32_t dz = (int32_t)cull_keys[i].z - cam_z;
            if ((dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) > cull)
                { p += stride; continue; }
            if (dx * sn + dz * cs < -(700 << 12))
                { p += stride; continue; }
        }
        /* The side planes, off the key point and its radius. */
        if (!no_frustum && cull_keys[i].pad != 255) {
            int32_t dx = (int32_t)cull_keys[i].x - cam_x;
            int32_t dz = (int32_t)cull_keys[i].z - cam_z;
            int32_t f  = dx * sn + dz * cs;
            int32_t sd = dx * cs - dz * sn;
            int32_t r  = ((int32_t)cull_keys[i].pad * 40) << 12;   /* >= 10R */
            if (pitched) f = (((f >> 8) * pc) >> 4) + pslack;
            f = f * 5 + STW_SIDE_MARGIN + r;
            if (sd * 8 > f || -sd * 8 > f) { p += stride; continue; }
        }

        /* Survived both. NOW address the mesh. */
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        int is_quad = (pt->type >= 2);

        uint16_t *vi = (uint16_t *)(p + 4);
        SVECTOR *v0 = &stw_smd->p_verts[vi[0]];
        SVECTOR *v1 = &stw_smd->p_verts[vi[1]];
        SVECTOR *v2 = &stw_smd->p_verts[vi[2]];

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

        int nocull = (i < STAIRWAY_TO_HEAVEN_PRIM_COUNT) && room_nocull(i);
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
            v3 = &stw_smd->p_verts[vi[3]];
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
        if (otz >= UW_SKY_OT) otz = UW_SKY_OT - 1;   /* in front of the sky */

        uint8_t *col = p + 16;
        int32_t face_cx = ((int32_t)v0->vx + v2->vx) / 2;
        int32_t face_cz = ((int32_t)v0->vz + v2->vz) / 2;
        int32_t dx = face_cx - cam_x;
        int32_t dz = face_cz - cam_z;
        int32_t dist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
        int32_t fog = dist < fog_start ? fog_start : (dist > cull ? cull : dist);
        int32_t fog_factor = ((cull - fog) << 8) / (cull - fog_start);

        uint8_t tex_idx = (i < STAIRWAY_TO_HEAVEN_PRIM_COUNT) ? room_tex_map[i] : 0xFF;
        int     textured = (tex_idx != 0xFF && tex_idx < STW_TEX_COUNT);
        uint8_t r = (uint8_t)(((int32_t)col[0] * fog_factor + UW_FOG_R * (256 - fog_factor)) >> 8);
        uint8_t g = (uint8_t)(((int32_t)col[1] * fog_factor + UW_FOG_G * (256 - fog_factor)) >> 8);
        uint8_t b = (uint8_t)(((int32_t)col[2] * fog_factor + UW_FOG_B * (256 - fog_factor)) >> 8);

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

void stairway_to_heaven_draw(RenderContext *ctx) {
    int exp = DEBUG_EXPERIMENT();

    /* THE CHAPTER'S FOG, and nothing else's (src/underworld.h). */
    g_fog_near = UW_FOG_NEAR;
    g_fog_far  = DEBUG_CULL_DIST() ? DEBUG_CULL_DIST() : UW_FOG_FAR;

    /* The clear colour, not a full-screen TILE (wrong turn #3). */
    render_set_clear_colour(ctx, UW_FOG_R, UW_FOG_G, UW_FOG_B);

    /* 128x128 texture window so per-poly UVs wrap within each texture's page.
       All seven room textures and the sky's sit at Voff 0. No enemy sheet. */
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
        underworld_sky_draw(ctx, STW_CX, STW_SKY_Y, STW_CZ);
        draw_stw_smd(ctx);
    }

    /* >>> LEVEL 8 IS THE SAVE POINT AND THE TWO GATE SIGNS <<< - no enemies - and any
       pickup a later seed puts down. */
    if (exp != DBG_EXP_NO_ENTITIES) {
        save_points_draw(ctx);
        item_pickups_draw(ctx);
        sml_meds_draw(ctx);
        stw_door_text(ctx, STW_GATE_X, STW_GATE_Z, STW_GATE_TEXT_X, STW_GATE_TEXT_Y,
                      STW_GATE_TEXT_Z, STW_GATE_TEXT_YAW,
                      "Press " BTN_CIRCLE " to descend to Hell", "Hell",
                      255, 30, 30);
        stw_door_text(ctx, STW_ANZU_X, STW_ANZU_Z, STW_ANZU_TEXT_X, STW_ANZU_TEXT_Y,
                      STW_ANZU_TEXT_Z, STW_ANZU_TEXT_YAW,
                      "Press " BTN_CIRCLE " to enter", NULL, 0, 0, 0);
    }
}
