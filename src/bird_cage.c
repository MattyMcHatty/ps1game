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
#include "bird_cage.h"
#include "bird_cage_tex_map.h"
#include "underworld.h"
#include "underworld_sky.h"
#include "stairway_to_heaven.h" /* the bars and the gate, a narrow uploader */
#include "save_point.h"
#include "dresser.h"
#include "sconce.h"
#include "oil_dispenser.h"
#include "bars.h"
#include "item_pickup.h"
#include "particles.h"
#include "anzu.h"              /* the Anzu Emergent, in the middle */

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

/* ---- The cull key, and its RADIUS ------------------------------------------
   bc_build_cull_keys() verbatim (src/stairway_to_heaven.c, itself Heavens
   Gate's; tools/DIAGNOSING_FRAME_RATE.txt STEP 3I for why the radius). Built
   on the same call that reloads the mesh it describes, and nowhere else. */
static int     bc_key_count = 0;
static int32_t bc_y_lo = 0, bc_y_hi = 0;

/* ---- THE CELL CULL: A WHOLE PATCH OF THE CAGE REJECTED BY ONE TEST ----------
   Measured (Dec 2026, force-booted at the gate facing the Anzu): of the 962
   primitives, 774 were rejected ONE AT A TIME by the distance, behind and side
   tests (37 hblanks of the mesh's 126) to keep 188. The mesh's own order is
   no help - smxlink writes it by texture, so a run of 16 consecutive prims
   spans the whole cage (tried: 1 run in 61 ever rejected, and slower).
   So at load every primitive is bucketed by its key point into a BC_GRID x
   BC_GRID grid over the cage, and each cell keeps one XZ box (centre cx/cz,
   half-extents hx/hz) holding its primitives' KEY POINTS, plus their largest
   cull radius. Key points, not vertices: the per-prim distance and behind
   tests read only the key, and the side test the key plus its radius, so
   that is all a cell must bound - a vertex box was tried first and the long
   walls and bars stretched every cell over the cage (nothing rejected).
   The draw tests a cell's box against each of the three
   per-primitive tests at its WORST case over the box; a cell that fails one
   holds only primitives that would each have failed it, and is skipped
   whole. A cell that passes is walked prim by prim through the SAME tests as
   before, so the drawn set is unchanged. (The draw ORDER within one OT slot
   changes, which matters only to two polys at exactly the same depth.)

   THE TABLES BORROW cull_boxes. That array is the arena's per-primitive box
   for the side test, and this room (Stairway's draw) never builds or reads
   it, so its 16 KB sit idle here; the bucket order, each prim's byte offset
   (in words) and the cells take ~4.6 KB of it. cull_arena.h's one rule holds:
   built in bird_cage_load_geometry with the keys, nowhere else. */
#define BC_GRID   8
#define BC_CELLS  (BC_GRID * BC_GRID)
typedef struct {
    int16_t  cx, cz, hx, hz;    /* the cell's key-point box               */
    uint16_t start, count;      /* its run in bc_order / bc_off4             */
    int16_t  rmax;              /* largest cull_keys[].pad among them        */
    int16_t  spare;
} BcCell;
static uint16_t *bc_order;      /* prim indices, cell by cell                */
static uint16_t *bc_off4;       /* each one's byte offset into p_prims, /4   */
static BcCell   *bc_cells;
static int       bc_cells_ok = 0;

static void bc_build_cells(int n) {
    bc_cells_ok = 0;
    uint8_t *arena = (uint8_t *)cull_boxes;
    if ((uint32_t)n * 5 + BC_CELLS * sizeof(BcCell) > sizeof(cull_boxes)) return;
    bc_cells = (BcCell *)arena;
    bc_order = (uint16_t *)(arena + BC_CELLS * sizeof(BcCell));
    bc_off4  = bc_order + n;

    /* The grid spans the key points. */
    int32_t kx0 = 32767, kx1 = -32768, kz0 = 32767, kz1 = -32768;
    int i;
    for (i = 0; i < n; i++) {
        if (cull_keys[i].x < kx0) kx0 = cull_keys[i].x;
        if (cull_keys[i].x > kx1) kx1 = cull_keys[i].x;
        if (cull_keys[i].z < kz0) kz0 = cull_keys[i].z;
        if (cull_keys[i].z > kz1) kz1 = cull_keys[i].z;
    }
    int32_t sx = (kx1 - kx0) / BC_GRID + 1, sz = (kz1 - kz0) / BC_GRID + 1;

    /* Each cell's vertex box and radius, and how many prims it holds. */
    int32_t lo_x[BC_CELLS], hi_x[BC_CELLS], lo_z[BC_CELLS], hi_z[BC_CELLS];
    for (i = 0; i < BC_CELLS; i++) {
        lo_x[i] = lo_z[i] = 32767;
        hi_x[i] = hi_z[i] = -32768;
        bc_cells[i].count = 0;
        bc_cells[i].rmax  = 0;
    }
    for (i = 0; i < n; i++) {
        int32_t kx = cull_keys[i].x, kz = cull_keys[i].z;
        int c = ((kz - kz0) / sz) * BC_GRID + (kx - kx0) / sx;
        if (kx < lo_x[c]) lo_x[c] = kx;
        if (kx > hi_x[c]) hi_x[c] = kx;
        if (kz < lo_z[c]) lo_z[c] = kz;
        if (kz > hi_z[c]) hi_z[c] = kz;
        if (cull_keys[i].pad > bc_cells[c].rmax) bc_cells[c].rmax = cull_keys[i].pad;
        bc_cells[c].count++;
        bc_order[i] = (uint16_t)c;        /* the cell, for the fill below */
    }
    int start = 0;
    for (i = 0; i < BC_CELLS; i++) {
        BcCell *e = &bc_cells[i];
        e->start = (uint16_t)start;
        start += e->count;
        if (e->count) {
            e->cx = (int16_t)((lo_x[i] + hi_x[i]) >> 1);
            e->cz = (int16_t)((lo_z[i] + hi_z[i]) >> 1);
            e->hx = (int16_t)(hi_x[i] - e->cx + 1);   /* +1: the >>1 rounding */
            e->hz = (int16_t)(hi_z[i] - e->cz + 1);
        }
        e->spare = 0;
    }

    /* Fill: a counting sort, the cell numbers (in bc_order) moved out to a
       scratch so the slot can take the prim index. */
    uint8_t *cell_of = (uint8_t *)(bc_off4 + n);   /* arena, past the tables */
    uint16_t fill[BC_CELLS];
    for (i = 0; i < n; i++) cell_of[i] = (uint8_t)bc_order[i];
    for (i = 0; i < BC_CELLS; i++) fill[i] = bc_cells[i].start;
    uint32_t off = 0;
    for (i = 0; i < n; i++) {
        uint16_t slot = fill[cell_of[i]]++;
        bc_order[slot] = (uint16_t)i;
        bc_off4[slot]  = (uint16_t)(off >> 2);
        if (cull_keys[i].stride & 3) return;   /* not word-sized: no cells */
        off += cull_keys[i].stride;
    }
    bc_cells_ok = (off >> 2) < 65536;
}

static void bc_build_cull_keys(void) {
    bc_key_count = 0;
    bc_cells_ok  = 0;
    if (!bc_smd) return;
    uint8_t *p = (uint8_t *)bc_smd->p_prims;
    int i, n = bc_smd->n_prims;
    if (n > BIRD_CAGE_PRIM_COUNT) n = BIRD_CAGE_PRIM_COUNT;
    bc_y_lo = bc_y_hi = 0;
    for (i = 0; i < n; i++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        uint16_t     *vi = (uint16_t *)(p + 4);
        SVECTOR      *v0 = &bc_smd->p_verts[vi[0]];
        int nv = (pt->type >= 2) ? 4 : 3;
        int16_t lo_x = v0->vx, hi_x = v0->vx;
        int16_t lo_z = v0->vz, hi_z = v0->vz;
        int k;
        for (k = 0; k < nv; k++) {
            SVECTOR *vk = &bc_smd->p_verts[vi[k]];
            if (vk->vx < lo_x) lo_x = vk->vx;
            if (vk->vx > hi_x) hi_x = vk->vx;
            if (vk->vz < lo_z) lo_z = vk->vz;
            if (vk->vz > hi_z) hi_z = vk->vz;
            if (vk->vy < bc_y_lo) bc_y_lo = vk->vy;
            if (vk->vy > bc_y_hi) bc_y_hi = vk->vy;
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
    bc_key_count = n;
    bc_build_cells(n);
}

void bird_cage_load_geometry(void) {
    bc_buff = room_arena_load("\\TEXUNDW\\BIRDCAGE.SMD;1");
    bc_smd  = bc_buff ? smdInitData(bc_buff) : NULL;
    /* ...and the tex map, no-cull bits and walls packed onto the end of the
       same file (src/room_data.h). No block, no room. */
    if (bc_smd && !room_data_bind(bc_smd->n_prims)) bc_smd = NULL;
    bc_build_cull_keys();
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
}

/* ---- The mesh --------------------------------------------------------------
   draw_bc_smd() is Stairway to Heaven's draw_stw_smd() verbatim (itself
   Heavens Gate's): the chapter's fog, set in src/underworld.h and changed by nothing,
   the key-point-and-radius side cull, and far primitives clamped one OT slot
   in front of the sky. */
static void draw_bc_smd(RenderContext *ctx) {
    if (!bc_smd) return;

    uint8_t *p = (uint8_t *)bc_smd->p_prims;
    int i, n = bc_key_count;

    /* HOISTED OUT OF THE LOOP (STEP 3C fix 1): none of these can change while
       a frame is being queued. */
    int32_t cull = DEBUG_CULL_DIST();
    if (!cull) cull = UW_FOG_FAR;
    int32_t fog_start = UW_FOG_NEAR < cull ? UW_FOG_NEAR : cull / 2;
    int32_t fog_inv   = ((256 << 16) + (cull - fog_start) - 1) / (cull - fog_start);
    int32_t sn = isin(cam_rot), cs = icos(cam_rot);
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    /* ---- THE SIDE-PLANE CULL'S PER-FRAME TERMS ------------------------------
       Hell Hath No Fury's, unchanged: see draw_hhnf_smd for the derivation
       (the pitch bound, the 10*R radius term and the arithmetic). */
#define BC_SIDE_MARGIN  (8 << 12)
    int     no_frustum = (DEBUG_EXPERIMENT() == DBG_EXP_NO_FRUSTUM);
    int     pitched    = (cam_pitch != 0);
    int32_t pc = icos(cam_pitch);
    int32_t pslack = 0;
    if (pc < 0) no_frustum = 1;
    if (pitched) {
        int32_t ps   = isin(cam_pitch);
        int32_t dylo = bc_y_lo - cam_y, dyhi = bc_y_hi - cam_y;
        if (ps   < 0) ps   = -ps;
        if (dylo < 0) dylo = -dylo;
        if (dyhi < 0) dyhi = -dyhi;
        pslack = ps * (dylo > dyhi ? dylo : dyhi) + 512;
    }

    /* The cell cull's per-frame terms (BcCell). Its side test is the per-prim
       one rearranged: a prim goes when 8*sd - 5*f (or -8*sd - 5*f) exceeds
       BC_SIDE_MARGIN + its radius term, and both forms are linear in dx/dz.
       Worked in sixteenths so nothing overflows across a 32k-unit world: the
       coefficients are floored (>>4) and every rounding is charged AGAINST
       the reject, so a cell is only ever dropped when the exact test agrees.
       Pitched, the side test is left to the prims (as their f changes). */
    int32_t a1 = (8 * cs - 5 * sn) >> 4,  b1 = (-8 * sn - 5 * cs) >> 4;
    int32_t a2 = (-8 * cs - 5 * sn) >> 4, b2 = (8 * sn - 5 * cs) >> 4;
    int32_t aa1 = (a1 < 0 ? -a1 : a1) + 1, ab1 = (b1 < 0 ? -b1 : b1) + 1;
    int32_t aa2 = (a2 < 0 ? -a2 : a2) + 1, ab2 = (b2 < 0 ? -b2 : b2) + 1;
    int32_t asn = sn < 0 ? -sn : sn, acs = cs < 0 ? -cs : cs;
    int     cell_sides = !no_frustum && !pitched;
    uint8_t *p0 = p;
    int      c = 0, cell_end = 0, j;

    for (j = 0; j < n; j++) {
        /* >>> A CELL WHOLLY OUT IS SKIPPED WHOLE (BcCell). <<< Each test is
           the per-primitive one below at its worst over the cell's box. */
        if (bc_cells_ok) {
            while (j >= cell_end && c < BC_CELLS) {
                const BcCell *e = &bc_cells[c++];
                cell_end = e->start + e->count;
                if (!e->count) continue;
                int32_t cdx = (int32_t)e->cx - cam_x;
                int32_t cdz = (int32_t)e->cz - cam_z;
                int32_t adx = cdx < 0 ? -cdx : cdx, adz = cdz < 0 ? -cdz : cdz;
                int32_t mx = adx - e->hx, mz = adz - e->hz;
                int out = (mx > 0 ? mx : 0) + (mz > 0 ? mz : 0) > cull;
                if (!out)
                    out = cdx * sn + cdz * cs + e->hx * asn + e->hz * acs < -(700 << 12);
                if (!out && cell_sides && e->rmax != 255) {
                    int32_t lim = ((BC_SIDE_MARGIN + ((e->rmax * 40) << 12)) >> 4) + 1;
                    int32_t m1 = cdx * a1 + cdz * b1 - e->hx * aa1 - e->hz * ab1 - adx - adz;
                    int32_t m2 = cdx * a2 + cdz * b2 - e->hx * aa2 - e->hz * ab2 - adx - adz;
                    out = m1 > lim || m2 > lim;
                }
                if (out) j = cell_end;
            }
            if (j >= n) break;
            i = bc_order[j];
            p = p0 + ((uint32_t)bc_off4[j] << 2);
        } else {
            i = j;
        }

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
            f = f * 5 + BC_SIDE_MARGIN + r;
            if (sd * 8 > f || -sd * 8 > f) { p += stride; continue; }
        }

        /* Survived both. NOW address the mesh. */
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        int is_quad = (pt->type >= 2);

        uint16_t *vi = (uint16_t *)(p + 4);
        SVECTOR *v0 = &bc_smd->p_verts[vi[0]];
        SVECTOR *v1 = &bc_smd->p_verts[vi[1]];
        SVECTOR *v2 = &bc_smd->p_verts[vi[2]];

        DVECTOR sv[4];
        int32_t sz[4];
        int32_t otz, nclip;

        gte_ldv3(v0, v1, v2);
        gte_rtpt();

        /* NCLIP BEFORE STORING THE SCREEN POINTS (STEP 3J, src/anzu.c): it
           reads the GTE's own SXY registers, so a back face is dropped
           without the three stores and the twelve-compare edge guard. A poly
           is drawn only if it passes both tests; the order changes nothing. */
        int nocull = (i < BIRD_CAGE_PRIM_COUNT) && room_nocull(i);
        if (!pt->nocull && !nocull) {
            gte_nclip();
            gte_stopz(&nclip);
            if (nclip <= 0) { p += stride; continue; }
        }

        gte_stsxy3c(sv);
        if (sv[0].vx <= -1023 || sv[0].vx >= 1023 || sv[0].vy <= -1023 || sv[0].vy >= 1023 ||
            sv[1].vx <= -1023 || sv[1].vx >= 1023 || sv[1].vy <= -1023 || sv[1].vy >= 1023 ||
            sv[2].vx <= -1023 || sv[2].vx >= 1023 || sv[2].vy <= -1023 || sv[2].vy >= 1023) {
            p += stride; continue;
        }

        gte_stsz4c(sz);
        if (sz[1] == 0 || sz[2] == 0 || sz[3] == 0) { p += stride; continue; }

        SVECTOR *v3    = 0;
        int32_t  v2_sz = sz[3];   /* v2's SZ, before the quad path reuses sz[3] */
        if (is_quad) {
            v3 = &bc_smd->p_verts[vi[3]];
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
        /* The per-poly DIVIDE as a multiply by the frame's reciprocal
           (fog_inv, hoisted above): (cull-fog)*fog_inv stays within 2^24+2^16, so
           no overflow at any debug cull, and it lands on the divide's answer
           or, rarely, one above it (never past 256) - a 1/256 shade. */
        int32_t fog_factor = ((cull - fog) * fog_inv) >> 16;

        uint8_t tex_idx = (i < BIRD_CAGE_PRIM_COUNT) ? room_tex_map[i] : 0xFF;
        int     textured = (tex_idx != 0xFF && tex_idx < BC_TEX_COUNT);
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

void bird_cage_draw(RenderContext *ctx) {
    int exp = DEBUG_EXPERIMENT();

    /* THE CHAPTER'S FOG, and nothing else's (src/underworld.h). */
    g_fog_near = UW_FOG_NEAR;
    g_fog_far  = DEBUG_CULL_DIST() ? DEBUG_CULL_DIST() : UW_FOG_FAR;

    /* The clear colour, not a full-screen TILE (wrong turn #3). */
    render_set_clear_colour(ctx, UW_FOG_R, UW_FOG_G, UW_FOG_B);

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
        underworld_sky_draw(ctx, BC_CX, BC_SKY_Y, BC_CZ);
        draw_bc_smd(ctx);
    }

    /* THE ANZU EMERGENT (src/anzu.h): in the middle of the cage, looping its
       clip - no fight yet. Drawn on the room's own plain view matrix (its pose
       is built in world space), so nothing after it needs a restore. Then any
       pickup a later seed puts down. */
    if (exp != DBG_EXP_NO_ENTITIES) {
        anzu_draw(ctx);
        item_pickups_draw(ctx);
    }
}
