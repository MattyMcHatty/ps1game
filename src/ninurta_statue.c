#include <stdint.h>
#include <stddef.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxpad.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "camera.h"
#include "collision.h"      /* GROUND_FLOOR_Y */
#include "texmgr.h"
#include "title.h"          /* current_area gate */
#include "player.h"         /* the FLAG_STATUE_* bits, items, the log line */
#include "menu.h"           /* the picker's cells and item icons */
#include "sound.h"
#include "btn_glyph.h"
#include "door.h"           /* the sign */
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

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

/* ---- THE FIVE PARTS ----------------------------------------------------------
   Which part of Ninurta each prim is, BY PRIM INDEX: the SMX's poly order,
   which smxlink keeps in the SMD (checked 48/48 against the export of Nov
   2026). Read off the user's five UV maps (misc/ninurta body/thunder/sharur/
   tablet/wings.png) by each poly's place on the figure. Prims 0-7 are the
   pedestal, drawn always (BODY).

   >>> A RE-EXPORT THAT CHANGES THE POLY COUNT OR ORDER BREAKS THIS TABLE. <<<
   A mesh of any other size than NS_EXPORT_PRIMS is drawn whole (every part
   shown) rather than with the wrong polys missing; re-derive the table with
   the polys' positions (tools/NINURTA_STATUE_CHECKLIST.txt, DESIGN). */
enum { NS_PART_BODY = 0, NS_PART_WINGS, NS_PART_ARM, NS_PART_BOLT, NS_PART_TABLET,
       NS_PARTS };
#define NS_EXPORT_PRIMS 48
#define B NS_PART_BODY
#define W NS_PART_WINGS
#define A NS_PART_ARM
#define L NS_PART_BOLT
#define T NS_PART_TABLET
static const uint8_t NS_PART_OF[NS_EXPORT_PRIMS] = {
    B, B, B, B, B, B, B, B,     /*  0- 7 the pedestal                       */
    B, L, L, T, W, B, W, A,     /*  8-15                                    */
    B, W, W, B, W, W, B, W,     /* 16-23                                    */
    W, B, W, W, W, W, B, W,     /* 24-31                                    */
    T, W, A, A, T, L, W, W,     /* 32-39                                    */
    W, A, L, L, A, W, T, W,     /* 40-47                                    */
};
#undef B
#undef W
#undef A
#undef L
#undef T

/* ---- THE FOUR SQUARES ---------------------------------------------------------
   Square s is part s + 1. Screen order: the top square, then the middle row
   left to right. */
#define NS_SQUARES 4
enum { NS_SQ_TOP = 0, NS_SQ_LEFT, NS_SQ_MID, NS_SQ_RIGHT };
static const struct {
    uint8_t item;    /* ItemType bit, consumed when placed right */
    uint8_t slot;    /* MENU_SLOT_* the picker deals in          */
    uint8_t flag;    /* GameFlag set when placed right           */
} NS_SQ[NS_SQUARES] = {
    { ITEM_NINURTAS_WINGS,           MENU_SLOT_NINURTAS_WINGS,           FLAG_STATUE_WINGS  },
    { ITEM_NINURTAS_ARM,             MENU_SLOT_NINURTAS_ARM,             FLAG_STATUE_ARM    },
    { ITEM_LIGHTNING_BOLT,           MENU_SLOT_LIGHTNING_BOLT,           FLAG_STATUE_BOLT   },
    { ITEM_FAKE_TABLET_OF_DESTINIES, MENU_SLOT_FAKE_TABLET_OF_DESTINIES, FLAG_STATUE_TABLET },
};
_Static_assert(NS_SQUARES == NS_PARTS - 1, "one square per part but the body");

static int ns_sq_done(int s) { return game_flag((GameFlag)NS_SQ[s].flag); }

int ninurta_statue_complete(void) {
    int s;
    for (s = 0; s < NS_SQUARES; s++) if (!ns_sq_done(s)) return 0;
    return 1;
}

/* Is prim `pi` drawn this frame? */
static int ns_prim_shown(int pi) {
    int part;
    if (!ns_smd || ns_smd->n_prims != NS_EXPORT_PRIMS) return 1;
    part = NS_PART_OF[pi];
    return part == NS_PART_BODY || ns_sq_done(part - 1);
}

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
        if (!kind || pt->type < 2 || !ns_prim_shown(pi)) { p += stride; continue; }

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

/* ---- The puzzle ------------------------------------------------------------- */

/* THE SIGN AND THE REACH. The pedestal stands free on three sides (the
   gatehouse wall is 150 behind it), so the statue is worked from any side:
   the reach is measured to the pedestal's box, and the sign stands between
   the statue and the eye, turned to face it - the cut-out's own trick. */
#define NS_REACH          400
#define NS_TEXT_RADIUS   1500
#define NS_FADE_NEAR     1000
#define NS_SIGN_UP        200     /* over the floor                          */
#define NS_SIGN_OUT       160     /* towards the eye: past the pedestal's 100 */

/* THE SHOT: in front of the statue (the lawn side, +Z - the side the cut-out
   was authored to be seen from), looking south and DOWN 30 degrees onto the
   middle of the figure from 850 away - 736 out and 425 up. The figure's 700
   (floor to head) is ~180 of the screen's 240 lines at that range. */
#define NS_SHOT_ROT      2048
#define NS_SHOT_PITCH     341     /* 30 degrees of 4096; + tilts the view down */
#define NS_SHOT_OUT       736
#define NS_SHOT_UP        425
#define NS_INTRO_FRAMES    30
#define NS_DONE_FRAMES     90     /* the finished statue held in shot        */

typedef enum { NS_IDLE = 0, NS_INTRO, NS_BOARD, NS_PICKER, NS_DONE } NsState;

static NsState  ns_state = NS_IDLE;
static int32_t  ns_t     = 0;
static int      ns_cur   = NS_SQ_MID;       /* the board cursor: a square    */
static int      ns_pick  = 0;               /* the picker cursor: a cell     */
/* A WRONG item sitting in square s (a MENU_SLOT_*), or -1. A copy: it never
   left the inventory, so leaving the board only has to forget it. A square
   placed RIGHT reads its flag instead. */
static int      ns_wrong[NS_SQUARES];
static int      ns_circle_prev = 1;
static uint16_t ns_btn_prev    = 0xFFFF;

static int32_t ns_save_x, ns_save_y, ns_save_z, ns_save_rot, ns_save_pitch, ns_save_vy;
static int32_t ns_src_x, ns_src_y, ns_src_z, ns_src_rot, ns_src_pitch, ns_rot_delta;

int ninurta_statue_examining(void) { return ns_state != NS_IDLE; }

static void ns_wrong_clear(void) {
    int s;
    for (s = 0; s < NS_SQUARES; s++) ns_wrong[s] = -1;
}

void ninurta_statue_arm(void) {
    if (ns_state != NS_IDLE) camera_release_player();
    ns_state       = NS_IDLE;
    ns_t           = 0;
    ns_cur         = NS_SQ_MID;
    ns_circle_prev = interact_tapped();
    ns_wrong_clear();
}

static int32_t ns_clamp(int32_t v, int32_t lo, int32_t hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Manhattan distance from the eye to the pedestal's box. */
static int32_t ns_reach_dist(void) {
    int32_t qx = ns_clamp(cam_x, ns_min_x, ns_max_x);
    int32_t qz = ns_clamp(cam_z, ns_min_z, ns_max_z);
    return ns_abs(cam_x - qx) + ns_abs(cam_z - qz);
}

static int32_t ns_ease(int32_t t, int32_t len) {
    int32_t lin, inv;
    /* THE ENDS BEFORE THE DIVIDE (memory: clamp before divide). */
    if (t <= 0)   return 0;
    if (t >= len) return 256;
    lin = (t << 8) / len;
    inv = 256 - lin;
    return 256 - ((inv * inv) >> 8);
}

static int32_t ns_shot_x(void) { return ns_cx; }
static int32_t ns_shot_y(void) { return (ns_min_y + ns_max_y) / 2 - NS_SHOT_UP; }
static int32_t ns_shot_z(void) { return ns_cz + NS_SHOT_OUT; }

static void ns_start(void) {
    int32_t d;
    ns_save_x = cam_x; ns_save_y = cam_y; ns_save_z = cam_z;
    ns_save_rot = cam_rot; ns_save_pitch = cam_pitch; ns_save_vy = cam_vy;
    /* The player stays at the statue while the camera flies up: pinned, as
       the stove pins them. */
    camera_anchor_player(cam_x, cam_y, cam_z);

    ns_src_x = cam_x; ns_src_y = cam_y; ns_src_z = cam_z;
    ns_src_rot = cam_rot; ns_src_pitch = cam_pitch;
    d = ((NS_SHOT_ROT - ns_src_rot) % 4096 + 4096) % 4096;
    if (d > 2048) d -= 4096;
    ns_rot_delta = d;

    ns_wrong_clear();
    ns_cur   = NS_SQ_MID;
    ns_t     = 0;
    ns_state = NS_INTRO;
}

/* Back where the player stood, control returned. Every WRONG item goes back
   to the inventory - which, as they were copies, is only forgetting them. */
static void ns_exit(void) {
    cam_x = ns_save_x; cam_y = ns_save_y; cam_z = ns_save_z;
    cam_rot = ns_save_rot; cam_pitch = ns_save_pitch; cam_vy = ns_save_vy;
    camera_release_player();
    ns_state       = NS_IDLE;
    ns_t           = 0;
    ns_circle_prev = 1;      /* the held Circle must not re-open it */
    ns_wrong_clear();
}

/* Item `slot` is sitting, wrong, in a square other than `s`. */
static int ns_taken_elsewhere(int slot, int s) {
    int k;
    for (k = 0; k < NS_SQUARES; k++)
        if (k != s && ns_wrong[k] == slot) return 1;
    return 0;
}

/* The board: the d-pad between the squares, Circle opens a square's picker,
   Cross leaves. The top square sits over the middle one. */
static void ns_board_input(uint16_t pressed) {
    int next = ns_cur;
    if (pressed & PAD_CROSS) {
        sound_play(SFX_BACK);
        ns_exit();
        return;
    }
    if (pressed & PAD_UP)    { if (ns_cur != NS_SQ_TOP) next = NS_SQ_TOP; }
    if (pressed & PAD_DOWN)  { if (ns_cur == NS_SQ_TOP) next = NS_SQ_MID; }
    if (pressed & PAD_LEFT)  { if (ns_cur == NS_SQ_MID) next = NS_SQ_LEFT;
                               else if (ns_cur == NS_SQ_RIGHT) next = NS_SQ_MID; }
    if (pressed & PAD_RIGHT) { if (ns_cur == NS_SQ_MID) next = NS_SQ_RIGHT;
                               else if (ns_cur == NS_SQ_LEFT) next = NS_SQ_MID; }
    if (next != ns_cur) { ns_cur = next; sound_play(SFX_CURSOR); }

    if (pressed & PAD_CIRCLE) {
        /* A square placed right is done for good: nothing to open. */
        if (ns_sq_done(ns_cur)) { sound_play(SFX_BACK); return; }
        sound_play(SFX_SELECT);
        /* Synced first, so a grant since the last menu visit is in a cell;
           opened on the square's wrong item if it has one. */
        menu_inventory_sync();
        ns_pick = menu_cell_of_item(ns_wrong[ns_cur]);
        if (ns_pick < 0) ns_pick = 0;
        ns_state = NS_PICKER;
    }
}

/* The picker: the stove's 4 x 3 grid over the inventory's cells. */
#define NS_PICK_COLS 4
#define NS_PICK_ROWS ((MENU_ITEM_CELLS + NS_PICK_COLS - 1) / NS_PICK_COLS)

static void ns_picker_input(uint16_t pressed) {
    int row = ns_pick / NS_PICK_COLS, col = ns_pick % NS_PICK_COLS, next, it;
    if (pressed & PAD_UP)    { if (row > 0) row--; }
    if (pressed & PAD_DOWN)  { if (row < NS_PICK_ROWS - 1) row++; }
    if (pressed & PAD_LEFT)  { if (col > 0) col--; }
    if (pressed & PAD_RIGHT) { if (col < NS_PICK_COLS - 1) col++; }
    next = row * NS_PICK_COLS + col;
    if (next < MENU_ITEM_CELLS && next != ns_pick) {
        ns_pick = next;
        sound_play(SFX_CURSOR);
    }

    if (pressed & PAD_CROSS) { sound_play(SFX_BACK); ns_state = NS_BOARD; return; }

    it = menu_item_at_cell(ns_pick);
    if (!(pressed & PAD_CIRCLE) || it < 0 || !menu_item_held(it)) return;

    /* An item sitting wrong in another square MOVES here: the player has one
       of each, so it can only be in one square at a time. */
    {
        int k;
        for (k = 0; k < NS_SQUARES; k++)
            if (k != ns_cur && ns_wrong[k] == it) ns_wrong[k] = -1;
    }

    if (it == NS_SQ[ns_cur].slot) {
        /* RIGHT: spent at once, the part on the statue this frame, the square
           locked. The flag and the consumption land together. */
        player_items &= ~(1 << NS_SQ[ns_cur].item);
        game_flag_set((GameFlag)NS_SQ[ns_cur].flag);
        ns_wrong[ns_cur] = -1;
        menu_inventory_sync();
        sound_play(SFX_SELECT);
        if (ninurta_statue_complete()) {
            ns_state = NS_DONE;
            ns_t     = 0;
            return;
        }
    } else {
        /* WRONG: it sits in the square, still in the inventory, until it is
           swapped or the player leaves. */
        ns_wrong[ns_cur] = it;
        sound_play(SFX_SELECT);
    }
    ns_state = NS_BOARD;
}

void ninurta_statue_update(int lock) {
    uint16_t btn = 0, pressed;
    if (!ns_live()) return;
    if (pad_buff_len[0]) { PadResponse *pad = (PadResponse *)pad_buff[0]; btn = ~pad->btn; }

    if (ns_state == NS_IDLE) {
        int held = interact_tapped();
        int just = held && !ns_circle_prev;
        ns_circle_prev = held;
        if (lock || !just || ninurta_statue_complete()) return;
        if (ns_reach_dist() >= NS_REACH) return;
        if (!interact_facing(ns_cx, ns_cz)) return;
        ns_start();
        ns_btn_prev = btn;              /* the Circle that opened it is not a press */
        return;
    }

    pressed     = btn & ~ns_btn_prev;
    ns_btn_prev = btn;

    if (ns_state == NS_INTRO) {
        int32_t e;
        if (pressed & PAD_CROSS) {      /* Cross during the flight leaves */
            sound_play(SFX_BACK);
            ns_exit();
            return;
        }
        ns_t++;
        e = ns_ease(ns_t, NS_INTRO_FRAMES);
        cam_x     = ns_src_x     + (((ns_shot_x() - ns_src_x) * e) >> 8);
        cam_y     = ns_src_y     + (((ns_shot_y() - ns_src_y) * e) >> 8);
        cam_z     = ns_src_z     + (((ns_shot_z() - ns_src_z) * e) >> 8);
        cam_rot   = ns_src_rot   + ((ns_rot_delta * e) >> 8);
        cam_pitch = ns_src_pitch + (((NS_SHOT_PITCH - ns_src_pitch) * e) >> 8);
        cam_vy    = 0;
        if (ns_t >= NS_INTRO_FRAMES) {
            cam_x = ns_shot_x(); cam_y = ns_shot_y(); cam_z = ns_shot_z();
            cam_rot = NS_SHOT_ROT; cam_pitch = NS_SHOT_PITCH; cam_vy = 0;
            ns_t     = 0;
            ns_state = NS_BOARD;
        }
        return;
    }

    if (ns_state == NS_DONE) {          /* the finished statue, no input */
        if (++ns_t >= NS_DONE_FRAMES) {
            ns_exit();
            sound_play(SFX_UNLOCK);
            show_pickup_msg_raw("You have unlocked the Gate to Heaven");
        }
        return;
    }

    if (ns_state == NS_BOARD) ns_board_input(pressed);
    else                      ns_picker_input(pressed);
}

/* ---- Drawing: the world ----------------------------------------------------- */

void ninurta_statue_draw(RenderContext *ctx) {
    if (!ns_live()) return;
    /* Past the fog, plus the figure's half width: nothing of it can show. */
    int32_t dist = ns_abs(ns_cx - cam_x) + ns_abs(ns_cz - cam_z);
    if (dist - ns_half_w > g_fog_far) return;

    ns_draw_pedestal(ctx);
    ns_draw_cutout(ctx);

    /* THE SIGN, only while the statue can be worked: not complete, not in
       the shot. Between the statue and the eye, turned to face it. */
    if (ns_state == NS_IDLE && !ninurta_statue_complete()) {
        int32_t xz = ns_reach_dist();
        int fade = 256;
        if (xz < NS_TEXT_RADIUS) {
            int32_t fx = isin(cam_rot), fz = icos(cam_rot);   /* forward */
            if (xz > NS_FADE_NEAR) {
                int range = NS_TEXT_RADIUS - NS_FADE_NEAR;
                int prog  = xz - NS_FADE_NEAR;
                if (prog > range) prog = range;
                fade = 256 - ((prog * 256) / range);
            }
            door_draw_string_3d_yaw(ctx, "Press " BTN_CIRCLE " to interact",
                                    ns_cx - ((fx * NS_SIGN_OUT) >> 12),
                                    ns_max_y - NS_SIGN_UP,
                                    ns_cz - ((fz * NS_SIGN_OUT) >> 12),
                                    50, 255, 50, fade, cam_rot, DOOR_PIXEL_SIZE);
        }
    }
}

/* ---- Drawing: the board (screen space, 320 x 240) ------------------------------
   THE SQUARES, the user's layout: three across the middle of the screen and
   one over the middle one. See-through (a SUBTRACTIVE dark fill) so the
   statue reads behind them - the placed parts appear there as they go in.
   Clear of the log box (bottom right from y=191, which stays up: main.c's
   `puzzle` list) and of the controls line at 206.

   THE PICKER is the stove's (src/stove_puzzle.c), panel and grid exactly; it
   replaces the squares while it is up, as it would sit across them.

   OT SLOTS: the puzzles' 12/10/8/7/3/1 (stove_puzzle.c's). */
#define NS_OT_PANEL    12
#define NS_OT_LINE     10
#define NS_OT_TEXWIN    8
#define NS_OT_ICON      7
#define NS_OT_CURSOR    3
#define NS_OT_TEXT      1

#define NS_BOX          56
#define NS_BOX_GAP      12
#define NS_BOX_ICON     40
#define NS_ROW_Y        96                          /* the middle row's top */
#define NS_ROW_X        ((320 - 3 * NS_BOX - 2 * NS_BOX_GAP) / 2)
#define NS_TOP_Y        (NS_ROW_Y - NS_BOX_GAP - NS_BOX)

#define NS_PICK_X       24
#define NS_PICK_Y       30
#define NS_PICK_W      168
#define NS_PICK_H      168
#define NS_PICK_CELL    42
#define NS_PICK_ICON    30
#define NS_PICK_PAD      6
#define NS_PICK_GRID_X  (NS_PICK_X + (NS_PICK_W - NS_PICK_COLS * NS_PICK_CELL) / 2)
#define NS_PICK_GRID_Y  (NS_PICK_Y + 22)
#define NS_PICK_NAME_Y  (NS_PICK_Y + NS_PICK_H - 16)
_Static_assert(NS_PICK_ROWS <= 3, "the picker panel fits three rows");

static void ns_sq_xy(int s, int *x, int *y) {
    if (s == NS_SQ_TOP) {
        *x = NS_ROW_X + NS_BOX + NS_BOX_GAP;
        *y = NS_TOP_Y;
    } else {
        *x = NS_ROW_X + (s - NS_SQ_LEFT) * (NS_BOX + NS_BOX_GAP);
        *y = NS_ROW_Y;
    }
}

static void ns_tile(RenderContext *ctx, int ot, int x, int y, int w, int h,
                    uint8_t r, uint8_t g, uint8_t b, int semi) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    TILE *t;
    if (ctx->next_packet + sizeof(TILE) > buf_end) return;
    t = (TILE *)ctx->next_packet;
    setTile(t);
    setSemiTrans(t, semi);
    setXY0(t, x, y);
    setWH(t, w, h);
    setRGB0(t, r, g, b);
    addPrim(&ctx->buffers[ctx->active_buffer].ot[ot], t);
    ctx->next_packet += sizeof(TILE);
}

static void ns_outline(RenderContext *ctx, int x, int y, int w, int h,
                       uint8_t r, uint8_t g, uint8_t b, int ot) {
    ns_tile(ctx, ot, x,         y,         w, 2, r, g, b, 0);
    ns_tile(ctx, ot, x,         y + h - 2, w, 2, r, g, b, 0);
    ns_tile(ctx, ot, x,         y,         2, h, r, g, b, 0);
    ns_tile(ctx, ot, x + w - 2, y,         2, h, r, g, b, 0);
}

/* The stove's double reticule. */
static void ns_cursor(RenderContext *ctx, int x, int y, int w, int h) {
    ns_outline(ctx, x - 4, y - 4, w + 8, h + 8,  80,  80, 200, NS_OT_CURSOR);
    ns_outline(ctx, x - 2, y - 2, w + 4, h + 4, 180, 180, 255, NS_OT_CURSOR);
}

/* The blend for the semi-transparent prims in slot `ot`, added AFTER them: an
   OT node is LIFO, so the GPU sees the mode first (destiny_tablet.c). */
static void ns_blend(RenderContext *ctx, int ot, int abr) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    DR_TPAGE *tp;
    if (ctx->next_packet + sizeof(DR_TPAGE) > buf_end) return;
    tp = (DR_TPAGE *)ctx->next_packet;
    setDrawTPage(tp, 0, 0, getTPage(0, abr, 320, 0));
    addPrim(&ctx->buffers[ctx->active_buffer].ot[ot], tp);
    ctx->next_packet += sizeof(DR_TPAGE);
}

static void ns_draw_squares(RenderContext *ctx) {
    int s;
    for (s = 0; s < NS_SQUARES; s++) {
        int x, y, slot = -1, done = ns_sq_done(s);
        ns_sq_xy(s, &x, &y);
        /* The fill subtracts, so the statue shows through it darkened. */
        ns_tile(ctx, NS_OT_PANEL, x, y, NS_BOX, NS_BOX, 90, 90, 80, 1);
        if (done)
            ns_outline(ctx, x, y, NS_BOX, NS_BOX, 220, 180, 70, NS_OT_LINE);  /* gold */
        else
            ns_outline(ctx, x, y, NS_BOX, NS_BOX, 120, 110, 140, NS_OT_LINE);
        if (done)                slot = NS_SQ[s].slot;
        else if (ns_wrong[s] >= 0) slot = ns_wrong[s];
        /* A placed item has left the inventory, so no ownership test. */
        if (slot >= 0)
            menu_draw_item_icon_any(ctx, slot, x + (NS_BOX - NS_BOX_ICON) / 2,
                                    y + (NS_BOX - NS_BOX_ICON) / 2,
                                    NS_BOX_ICON, NS_OT_ICON);
    }
    ns_blend(ctx, NS_OT_PANEL, 2);
    if (ns_state == NS_BOARD) {
        int x, y;
        ns_sq_xy(ns_cur, &x, &y);
        ns_cursor(ctx, x, y, NS_BOX, NS_BOX);
    }
}

static void ns_draw_picker(RenderContext *ctx) {
    int c;
    const char *label = "Empty";
    int it;
    ns_tile(ctx, NS_OT_PANEL, NS_PICK_X, NS_PICK_Y, NS_PICK_W, NS_PICK_H, 15, 12, 20, 0);
    ns_outline(ctx, NS_PICK_X, NS_PICK_Y, NS_PICK_W, NS_PICK_H, 80, 80, 80, NS_OT_LINE);
    btn_prompt_draw(ctx, NS_PICK_X + 8, NS_PICK_Y + 6, "ITEMS", NS_OT_TEXT);

    for (c = 0; c < MENU_ITEM_CELLS; c++) {
        int cx = NS_PICK_GRID_X + (c % NS_PICK_COLS) * NS_PICK_CELL;
        int cy = NS_PICK_GRID_Y + (c / NS_PICK_COLS) * NS_PICK_CELL;
        int ci = menu_item_at_cell(c);
        /* Sitting in another square: red. Choosing it moves it here. */
        int taken = ci >= 0 && ns_taken_elsewhere(ci, ns_cur);
        ns_tile(ctx, NS_OT_PANEL, cx, cy, NS_PICK_CELL, NS_PICK_CELL,
                taken ? 60 : 35, taken ? 25 : 30, taken ? 30 : 45, 0);
        ns_outline(ctx, cx, cy, NS_PICK_CELL, NS_PICK_CELL,
                   taken ? 140 : 80, 70, taken ? 70 : 100, NS_OT_LINE);
        menu_draw_item_icon(ctx, ci, cx + NS_PICK_PAD, cy + NS_PICK_PAD,
                            NS_PICK_ICON, NS_OT_ICON);
    }
    ns_cursor(ctx, NS_PICK_GRID_X + (ns_pick % NS_PICK_COLS) * NS_PICK_CELL,
              NS_PICK_GRID_Y + (ns_pick / NS_PICK_COLS) * NS_PICK_CELL,
              NS_PICK_CELL, NS_PICK_CELL);

    it = menu_item_at_cell(ns_pick);
    if (it >= 0 && menu_item_held(it)) label = menu_item_name(it);
    btn_prompt_draw(ctx, NS_PICK_X + 8, NS_PICK_NAME_Y, label, NS_OT_TEXT);
}

void ninurta_statue_draw_overlay(RenderContext *ctx) {
    if (!ns_live()) return;
    if (ns_state != NS_BOARD && ns_state != NS_PICKER && ns_state != NS_DONE) return;

    /* The texture window off before any icon: the room's 128 window is still
       set down here and would wrap the icons' UVs (stove_puzzle.c). */
    {
        uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
        if (ctx->next_packet + sizeof(DR_TWIN) <= buf_end) {
            RECT full = { 0, 0, 0, 0 };
            DR_TWIN *tw = (DR_TWIN *)ctx->next_packet;
            setTexWindow(tw, &full);
            addPrim(&ctx->buffers[ctx->active_buffer].ot[NS_OT_TEXWIN], tw);
            ctx->next_packet += sizeof(DR_TWIN);
        }
    }

    if (ns_state == NS_PICKER) ns_draw_picker(ctx);
    else                       ns_draw_squares(ctx);

    if (ns_state == NS_BOARD)
        btn_prompt_draw(ctx, 8, 206, BTN_CIRCLE " - Place  " BTN_CROSS " - Exit",
                        NS_OT_TEXT);
    else if (ns_state == NS_PICKER)
        btn_prompt_draw(ctx, 8, 206, BTN_CIRCLE " - Select  " BTN_CROSS " - Back",
                        NS_OT_TEXT);
}
