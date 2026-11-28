#include <stdint.h>
#include <stddef.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "camera.h"
#include "collision.h"      /* GROUND_FLOOR_Y */
#include "texmgr.h"
#include "title.h"          /* current_area gate */
#include "underworld.h"     /* the chapter's fog */
#include "underworld_sky.h" /* UW_SKY_OT         */
#include "room_arena.h"     /* the mesh rides in the room's arena */
#include "ninurta_statue.h"

/* The Ninurta Statue - see ninurta_statue.h. The mesh handling (arena tail,
   generation check, box measured off the vertices, texture told apart by its
   baked palette) is the Lightning Tablet's (src/lightning_tablet.c); the turn
   is the sprite enemies' billboard (src/creep.c draw_crp_sprite); the window
   bracket is spider.c's add_ft4_windowed, once round a whole OT slot. */

/* 48 prims and 64 vertices as exported; the caps bound the per-prim and
   per-vertex tables. */
#define NS_MAX_PRIMS   64
#define NS_MAX_VERTS   96

static SMD  *ns_smd = NULL;
static void *ns_buf = NULL;
static int   ns_gen = -1;

static int ns_tex_top = -1;   /* \TEXUNDW\NNSTTOP.TIM - x896 y256, Voff 0   */
static int ns_tex_bot = -1;   /* \TEXUNDW\NNSTBOT.TIM - x448 y128, Voff 128 */

/* Per prim: 0 the pedestal, 1 the cut-out drawn with the top texture, 2 the
   cut-out drawn with the bottom one. Per vertex: 1 if any cut-out prim uses
   it - those are the ones that turn. The pedestal's top face shares two of
   them (its middle edge, on the cut-out's foot), so the pedestal's prims
   always read the authored array and the cut-out's the turned copy. */
static uint8_t ns_kind[NS_MAX_PRIMS];
static uint8_t ns_turns[NS_MAX_VERTS];
static SVECTOR ns_rot[NS_MAX_VERTS];

/* The pedestal's box (collision), the whole prop's height, and the pivot:
   the middle of the cut-out's footprint (1400, 2650 as authored). WORLD
   space; -Y is up, so ns_min_y is the statue's head and ns_max_y the floor. */
static int32_t ns_min_x = 0, ns_max_x = 0;
static int32_t ns_min_z = 0, ns_max_z = 0;
static int32_t ns_min_y = 0, ns_max_y = 0;
static int32_t ns_cx = 0, ns_cz = 0;
static int32_t ns_half_w = 0;      /* the cut-out's half width, for the cull */

#define NS_PLAYER_HEAD 30

/* The cut-out's polys queued this frame, before their one shared slot is
   known. */
#define NS_MAX_CUT     48

static int32_t ns_abs(int32_t v) { return v < 0 ? -v : v; }

/* The mesh was read for this visit and is still in the arena (no area test:
   the room's load runs before main.c sets current_area - lightning_tablet.c
   lt_loaded). */
static int ns_loaded(void) {
    return ns_smd && ns_gen == room_arena_generation();
}

static int ns_live(void) {
    return ns_loaded() && current_area == STATE_HEAVENS_GATE;
}

/* ---- Load ------------------------------------------------------------------ */

void ninurta_statue_load_assets(void) {
    /* BANK: Chapter 4 (heavens_gate_upload_textures reaches this module's
       uploader; py tools/check_tex_banks.py). */
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    ns_tex_top = texmgr_register("\\TEXUNDW\\NNSTTOP.TIM;1");
    ns_tex_bot = texmgr_register("\\TEXUNDW\\NNSTBOT.TIM;1");
}

void ninurta_statue_upload_textures(void) {
    if (ns_tex_top >= 0) texmgr_upload(ns_tex_top);
    if (ns_tex_bot >= 0) texmgr_upload(ns_tex_bot);
}

/* Sort the prims into pedestal / cut-out by their baked palette, fix the
   cut-out's UV edges, and mark the vertices that turn. */
static void ns_index_prims(void) {
    uint8_t *p = (uint8_t *)ns_smd->p_prims;
    uint16_t clut_top = texmgr_clut(ns_tex_top);
    uint16_t clut_bot = texmgr_clut(ns_tex_bot);
    int pi, k;

    for (k = 0; k < NS_MAX_VERTS; k++) ns_turns[k] = 0;

    for (pi = 0; pi < ns_smd->n_prims; pi++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        int       n    = (pt->type >= 2) ? 4 : 3;
        uint16_t *vi   = (uint16_t *)(p + 4);
        uint8_t  *uv   = p + 20;
        uint16_t  clut = *(uint16_t *)(p + 30);
        uint8_t   kind = 0;

        if (pt->texture && clut == clut_top) kind = 1;
        else if (pt->texture && clut == clut_bot) kind = 2;
        ns_kind[pi] = kind;

        if (kind) {
            for (k = 0; k < n; k++) {
                /* THE 128 EDGE (lt_index_prims): the exporter's UVs run to
                   128, one texel past a 128 texture. */
                if (uv[2 * k] > 127) uv[2 * k] = 127;
                if (kind == 1) {
                    if (uv[2 * k + 1] > 127) uv[2 * k + 1] = 127;
                } else {
                    /* The bottom texture sits at Voff 128, and smxlink added
                       the 128 into the baked V - so its bottom edge, 128+128,
                       wrapped to 0. Every true V here is >= 128. */
                    if (uv[2 * k + 1] < 128) uv[2 * k + 1] = 255;
                }
                if (vi[k] < NS_MAX_VERTS) ns_turns[vi[k]] = 1;
            }
        }
        p += pt->len;
    }
}

/* ROOM ENTRY, from heavens_gate_load_geometry() after the room's own
   room_data_bind(): read the mesh into the arena's tail, rebase it, sort its
   prims and measure it. */
void ninurta_statue_load_geometry(void) {
    int i, have_ped = 0, have_cut = 0;
    int32_t cmin_x = 0, cmax_x = 0, cmin_z = 0, cmax_z = 0;

    ns_smd = NULL;
    ns_buf = room_arena_load_extra("\\TEXUNDW\\NNRTSTAT.SMD;1");
    ns_gen = room_arena_generation();
    if (ns_buf) ns_smd = smdInitData(ns_buf);

    if (!ns_smd || ns_smd->n_verts <= 0 || ns_smd->n_verts > NS_MAX_VERTS ||
        ns_smd->n_prims > NS_MAX_PRIMS) {
        ns_smd = NULL;
        return;
    }

    ns_index_prims();

    ns_min_y = ns_max_y = ns_smd->p_verts[0].vy;
    for (i = 0; i < ns_smd->n_verts; i++) {
        int32_t vx = ns_smd->p_verts[i].vx;
        int32_t vy = ns_smd->p_verts[i].vy;
        int32_t vz = ns_smd->p_verts[i].vz;
        if (vy < ns_min_y) ns_min_y = vy;
        if (vy > ns_max_y) ns_max_y = vy;
        if (ns_turns[i]) {
            if (!have_cut) { cmin_x = cmax_x = vx; cmin_z = cmax_z = vz; have_cut = 1; }
            if (vx < cmin_x) cmin_x = vx;
            if (vx > cmax_x) cmax_x = vx;
            if (vz < cmin_z) cmin_z = vz;
            if (vz > cmax_z) cmax_z = vz;
        } else {
            if (!have_ped) { ns_min_x = ns_max_x = vx; ns_min_z = ns_max_z = vz; have_ped = 1; }
            if (vx < ns_min_x) ns_min_x = vx;
            if (vx > ns_max_x) ns_max_x = vx;
            if (vz < ns_min_z) ns_min_z = vz;
            if (vz > ns_max_z) ns_max_z = vz;
        }
    }
    if (!have_cut || !have_ped) { ns_smd = NULL; return; }

    ns_cx     = (cmin_x + cmax_x) / 2;
    ns_cz     = (cmin_z + cmax_z) / 2;
    ns_half_w = (cmax_x - cmin_x) / 2;
}

/* ---- Collision (the Lightning Tablet's box) -------------------------------- */

void ninurta_statue_collide(int32_t *px, int32_t py, int32_t *pz, int32_t radius) {
    if (!ns_live()) return;

    int32_t feet = py + GROUND_FLOOR_Y, head = py - NS_PLAYER_HEAD;
    if (head >= ns_max_y || feet <= ns_min_y) return;

    int32_t min_x = ns_min_x - radius, max_x = ns_max_x + radius;
    int32_t min_z = ns_min_z - radius, max_z = ns_max_z + radius;
    if (*px <= min_x || *px >= max_x) return;
    if (*pz <= min_z || *pz >= max_z) return;

    int32_t pl = *px - min_x, pr = max_x - *px;
    int32_t pf = *pz - min_z, pb = max_z - *pz;
    int32_t m = pl, ddx = -pl, ddz = 0;
    if (pr < m) { m = pr; ddx =  pr; ddz = 0; }
    if (pf < m) { m = pf; ddx = 0; ddz = -pf; }
    if (pb < m) {         ddx = 0; ddz =  pb; }
    *px += ddx; *pz += ddz;
}

/* ---- The turn ----------------------------------------------------------------
   As authored the cut-out is seen true from the lawn looking south, cam_rot
   2048, where the screen's right is world -X and the side towards the viewer
   +Z. So each vertex's offset from the pivot is read in that frame - a along
   the authored right (-dx), b towards the authored viewer (+dz) - and laid
   back down on the CURRENT camera's: right (cos r, -sin r), the creep's axis,
   and towards-viewer (-sin r, -cos r). At r = 2048 that is the identity. */
static void ns_turn(void) {
    int32_t c = icos(cam_rot), s = isin(cam_rot);
    int i;
    for (i = 0; i < ns_smd->n_verts; i++) {
        SVECTOR *v = &ns_smd->p_verts[i];
        if (!ns_turns[i]) continue;
        int32_t a = -((int32_t)v->vx - ns_cx);
        int32_t b =  (int32_t)v->vz - ns_cz;
        ns_rot[i].vx  = (int16_t)(ns_cx + ((a * c - b * s) >> 12));
        ns_rot[i].vy  = v->vy;
        ns_rot[i].vz  = (int16_t)(ns_cz - ((a * s + b * c) >> 12));
        ns_rot[i].pad = 0;
    }
}

/* ---- Drawing ----------------------------------------------------------------- */

static int ns_fog_rgb(int32_t dist, const uint8_t *col,
                      uint8_t *r, uint8_t *g, uint8_t *b) {
    if (dist > g_fog_far) return 0;
    int32_t f = render_fog_scale(dist);
    *r = (uint8_t)(((int32_t)col[0] * f + UW_FOG_R * (256 - f)) >> 8);
    *g = (uint8_t)(((int32_t)col[1] * f + UW_FOG_G * (256 - f)) >> 8);
    *b = (uint8_t)(((int32_t)col[2] * f + UW_FOG_B * (256 - f)) >> 8);
    return 1;
}

/* Project one quad (the prop is all FT4s; a triangle is skipped). Returns 0
   if any corner is off the GTE's guard or on the eye plane. */
static int ns_project4(const SVECTOR *v0, const SVECTOR *v1,
                       const SVECTOR *v2, const SVECTOR *v3, int cull,
                       DVECTOR sv[4], int32_t sz[4], int32_t *otz) {
    int32_t nclip;
    gte_ldv3(v0, v1, v2);
    gte_rtpt();
    gte_stsxy3c(sv);
    if (sv[0].vx <= -1023 || sv[0].vx >= 1023 || sv[0].vy <= -1023 || sv[0].vy >= 1023 ||
        sv[1].vx <= -1023 || sv[1].vx >= 1023 || sv[1].vy <= -1023 || sv[1].vy >= 1023 ||
        sv[2].vx <= -1023 || sv[2].vx >= 1023 || sv[2].vy <= -1023 || sv[2].vy >= 1023)
        return 0;
    if (cull) {
        gte_nclip();
        gte_stopz(&nclip);
        if (nclip <= 0) return 0;
    }
    gte_stsz4c(sz);
    if (sz[1] == 0 || sz[2] == 0 || sz[3] == 0) return 0;
    int32_t v2_sz = sz[3];
    gte_ldv0(v3);
    gte_rtps();
    gte_stsxy(&sv[3]);
    gte_stsz(&sz[3]);
    if (sv[3].vx <= -1023 || sv[3].vx >= 1023 || sv[3].vy <= -1023 || sv[3].vy >= 1023) return 0;
    if (sz[3] == 0) return 0;
    gte_avsz4();
    gte_stotz(otz);
    /* Flat polys (the pedestal's top) sort by their farthest corner, as the
       room's do (render.h), so the cut-out standing on it stays in front. */
    if (poly_is_flat_y(v0, v1, v2, v3))
        *otz = otz_far4(sz[1], sz[2], v2_sz, sz[3]);
    return *otz > 0;
}

static POLY_FT4 *ns_ft4(RenderContext *ctx, const uint8_t *p, const DVECTOR sv[4],
                        uint8_t r, uint8_t g, uint8_t b,
                        uint16_t tpage, uint16_t clut) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    const uint8_t *uv = p + 20;
    if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) return NULL;
    POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(poly);
    setRGB0(poly, r, g, b);
    poly->tpage = tpage;
    poly->clut  = clut;
    poly->u0 = uv[0]; poly->v0 = uv[1];
    poly->u1 = uv[2]; poly->v1 = uv[3];
    poly->u2 = uv[4]; poly->v2 = uv[5];
    poly->u3 = uv[6]; poly->v3 = uv[7];
    poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
    poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
    poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
    poly->x3 = sv[3].vx; poly->y3 = sv[3].vy;
    ctx->next_packet += sizeof(POLY_FT4);
    return poly;
}

static int32_t ns_clamp_otz(int32_t otz) {
    if (otz < SCENE_OT_MIN) otz = SCENE_OT_MIN;
    if (otz >= UW_SKY_OT)   otz = UW_SKY_OT - 1;
    return otz;
}

/* THE PEDESTAL: the room's prim loop in small, baked tpage/clut (the room's
   own heavens bricks), per-face fog, backface culled. */
static void ns_draw_pedestal(RenderContext *ctx) {
    uint8_t *p = (uint8_t *)ns_smd->p_prims;
    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    int pi;
    for (pi = 0; pi < ns_smd->n_prims; pi++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        uint8_t stride = pt->len;
        if (ns_kind[pi] || pt->type < 2 || !pt->texture) { p += stride; continue; }

        uint16_t *vi = (uint16_t *)(p + 4);
        SVECTOR *v0 = &ns_smd->p_verts[vi[0]];
        SVECTOR *v1 = &ns_smd->p_verts[vi[1]];
        SVECTOR *v2 = &ns_smd->p_verts[vi[2]];
        SVECTOR *v3 = &ns_smd->p_verts[vi[3]];

        int32_t fdx = ((int32_t)v0->vx + v2->vx) / 2 - cam_x;
        int32_t fdz = ((int32_t)v0->vz + v2->vz) / 2 - cam_z;
        uint8_t r, g, b;
        if (!ns_fog_rgb(ns_abs(fdx) + ns_abs(fdz), p + 16, &r, &g, &b)) { p += stride; continue; }

        DVECTOR sv[4];
        int32_t sz[4], otz;
        if (!ns_project4(v0, v1, v2, v3, !pt->nocull, sv, sz, &otz)) { p += stride; continue; }

        POLY_FT4 *poly = ns_ft4(ctx, p, sv, r, g, b,
                                *(uint16_t *)(p + 28), *(uint16_t *)(p + 30));
        if (poly) addPrim(&ot[ns_clamp_otz(otz)], poly);
        p += stride;
    }
}

/* THE CUT-OUT: turned to the camera, no backface cull (a camera-facing quad
   has no back - creep.c), one fog value for the whole figure, and every poly
   in ONE OT slot - the figure's mean depth, a sprite's sort. Its polys are
   coplanar and never overlap each other, so their order inside the slot does
   not matter, and the one slot lets ONE window bracket cover them all: the
   bottom texture sits at Voff 128, which the room's 128 window would fold
   back onto the page's top half. addPrim prepends, so adding restore, the
   polys, then disable draws disable -> polys -> restore. */
static void ns_draw_cutout(RenderContext *ctx) {
    uint8_t  *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    uint32_t *ot      = ctx->buffers[ctx->active_buffer].ot;
    POLY_FT4 *queued[NS_MAX_CUT];
    int       nq = 0, pi, k;
    int32_t   otz_sum = 0;

    int32_t dist = ns_abs(ns_cx - cam_x) + ns_abs(ns_cz - cam_z);
    static const uint8_t grey[3] = { 128, 128, 128 };
    uint8_t r, g, b;
    if (!ns_fog_rgb(dist, grey, &r, &g, &b)) return;

    uint16_t tp_top = texmgr_tpage(ns_tex_top), cl_top = texmgr_clut(ns_tex_top);
    uint16_t tp_bot = texmgr_tpage(ns_tex_bot), cl_bot = texmgr_clut(ns_tex_bot);

    ns_turn();

    uint8_t *p = (uint8_t *)ns_smd->p_prims;
    for (pi = 0; pi < ns_smd->n_prims && nq < NS_MAX_CUT; pi++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        uint8_t stride = pt->len;
        uint8_t kind   = ns_kind[pi];
        if (!kind || pt->type < 2) { p += stride; continue; }

        uint16_t *vi = (uint16_t *)(p + 4);
        DVECTOR sv[4];
        int32_t sz[4], otz;
        if (!ns_project4(&ns_rot[vi[0]], &ns_rot[vi[1]], &ns_rot[vi[2]], &ns_rot[vi[3]],
                         0, sv, sz, &otz)) { p += stride; continue; }

        POLY_FT4 *poly = ns_ft4(ctx, p, sv, r, g, b,
                                kind == 1 ? tp_top : tp_bot,
                                kind == 1 ? cl_top : cl_bot);
        if (!poly) break;
        queued[nq++] = poly;
        otz_sum += otz;
        p += stride;
    }
    if (!nq) return;

    int32_t slot = ns_clamp_otz(otz_sum / nq);
    if (ctx->next_packet + 2 * sizeof(DR_TWIN) > buf_end) {
        /* No room for the bracket: drop the figure rather than draw the
           bottom half folded onto the wrong art. */
        return;
    }
    {
        RECT room_tw = { 0, 0, 128 >> 3, 128 >> 3 };   /* heavens_gate_draw's */
        DR_TWIN *restore = (DR_TWIN *)ctx->next_packet;
        setTexWindow(restore, &room_tw);
        addPrim(&ot[slot], restore);
        ctx->next_packet += sizeof(DR_TWIN);
    }
    for (k = 0; k < nq; k++) addPrim(&ot[slot], queued[k]);
    {
        RECT full = { 0, 0, 0, 0 };                     /* mask 0: no window */
        DR_TWIN *disable = (DR_TWIN *)ctx->next_packet;
        setTexWindow(disable, &full);
        addPrim(&ot[slot], disable);
        ctx->next_packet += sizeof(DR_TWIN);
    }
}

void ninurta_statue_draw(RenderContext *ctx) {
    if (!ns_live()) return;
    /* Past the fog, plus the figure's half width: nothing of it can show. */
    int32_t dist = ns_abs(ns_cx - cam_x) + ns_abs(ns_cz - cam_z);
    if (dist - ns_half_w > g_fog_far) return;

    ns_draw_pedestal(ctx);
    ns_draw_cutout(ctx);
}
