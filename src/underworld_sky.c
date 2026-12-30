#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "tim_slots.h"
#include "cdaudio.h"
#include "descent_to_hell.h"
#include "underworld_sky.h"
#include "item_pickup.h"        /* the chapter's item art, re-stamped on entry */

/* The Underworld skybox - see underworld_sky.h. */

static void *sky_buff = NULL;
static SMD  *sky_smd  = NULL;

/* WHICH MODEL IS HELD. Three. Two since the Chamber of Destiny (Nov 2026):
     UW_SKY_RING  the chapter's ring, hell bg - every sky room but the one below
     UW_SKY_DOME  the Chamber of Destiny's own dome, the night sky
     UW_SKY_CLOUD the Anzu's third arena's closed box of cloud (src/anzu_sky.h)
   A move between two rooms that draw the SAME model keeps it; a move onto the
   other one frees this and reads that. */
#define UW_SKY_NONE  (-1)
#define UW_SKY_RING    0
#define UW_SKY_DOME    1
#define UW_SKY_CLOUD   2
static int sky_model = UW_SKY_NONE;

/* The dome's faces carry UVs the exporter CLAMPED at 255 (its Blender UVs run
   past the two tiles an SMX can hold), so they are not used: each face is
   tiled at draw time instead, the night sky being a plain starfield that
   repeats without a seam worth seeing. See draw_face. */
static int sky_gen_uv = 0;

/* THE DOME TURNS (the user's ask, Nov 2026: the stars should be seen to move), AND
   SO DOES THE CLOUD (Dec 2026), at the same rate. The ring stays still. Every vertex is turned about the
   vertical axis through the dome's own XZ centre (its bounding box, found on
   load, so the turn never swings it off the room), by sky_spin_clock >>
   UW_SKY_SPIN_SHIFT in isin units: 4096 << 3 frames a full turn, ~9 minutes.
   The angle is drawn-frame based, and the generated UVs come from edge
   lengths, which a turn leaves alone - so the stars ride on their faces. */
#define UW_SKY_SPIN_SHIFT  3
static int32_t sky_spin_clock = 0;
static int32_t turned_at      = -1;    /* the angle turned[] holds          */
static int32_t sky_light = 256;         /* underworld_sky_set_light */
void underworld_sky_set_light(int32_t light) { sky_light = light; }
static int32_t spin_cx = 0, spin_cz = 0;

static void sky_find_spin_centre(void) {
    int i;
    int32_t x0 = 32767, x1 = -32768, z0 = 32767, z1 = -32768;
    for (i = 0; i < sky_smd->n_verts; i++) {
        const SVECTOR *v = &sky_smd->p_verts[i];
        if (v->vx < x0) x0 = v->vx;
        if (v->vx > x1) x1 = v->vx;
        if (v->vz < z0) z0 = v->vz;
        if (v->vz > z1) z1 = v->vz;
    }
    spin_cx = (x0 + x1) / 2;
    spin_cz = (z0 + z1) / 2;
}

/* ---- The texture -----------------------------------------------------------
   ONE, and not ours: hell bg, the Descent's backdrop (4bpp x640 y0, CLUT
   576,502), uploaded through its narrow uploader rather than registered twice.
   It sits at Voff 0 of a page start, so the sky draws under the room's 128
   window like everything else - the ring's v runs 0..128 and wraps cleanly. */
static uint16_t sky_tpage;
static uint16_t sky_clut;

void underworld_sky_load_assets(void) {
    sky_tpage = TIM_TPAGE_HELLBG;   /* the ring's; sky_load_model sets each */
    sky_clut  = TIM_CLUT_HELLBG;
}

/* Pure LoadImage from the RAM copy texmgr holds - no CD access, safe during
   the transition (main's STATE_LOADING DrawSyncs first). */
void underworld_sky_upload_textures(void) {
    descent_to_hell_upload_hell_bg();
    /* ...and THE CHAPTER'S ITEM ART, which rides here because this is the one
       uploader every room the player can carry an Underworld item into
       already calls (all but the Descent, which is never re-entered). Its
       page is Chapter 1-3 room art's, so it must be re-stamped on entry;
       src/underworld.h rule 5. */
    item_pickups_upload_underworld();
}

/* ---- The model -------------------------------------------------------------
   Read on entry to a sky room, in STATE_LOADING. A room-to-room move inside the
   chapter keeps it (the read is skipped), and main.c's load_area_geometry hands
   it back on the way into any room that does not draw it. */
void underworld_sky_unload(void) {
    if (sky_buff) free(sky_buff);
    sky_buff  = NULL;
    sky_smd   = NULL;
    sky_model = UW_SKY_NONE;
}

static void sky_load_model(int model, const char *path) {
    /* Each model brings its texture: the ring the Descent's hell bg, the dome
       the Chamber of Destiny's night sky, the box its clouds (each owned and
       uploaded by its room). */
    sky_tpage  = (model == UW_SKY_DOME)  ? TIM_TPAGE_NIGHTSKY :
                 (model == UW_SKY_CLOUD) ? TIM_TPAGE_CLOUDS : TIM_TPAGE_HELLBG;
    sky_clut   = (model == UW_SKY_DOME)  ? TIM_CLUT_NIGHTSKY :
                 (model == UW_SKY_CLOUD) ? TIM_CLUT_CLOUDS : TIM_CLUT_HELLBG;
    sky_gen_uv = (model == UW_SKY_DOME);
    if (sky_smd && sky_model == model) return;
    underworld_sky_unload();
    CdlFILE file;
    /* room_arena_load resumes CD-DA on its way out, so this read brackets
       itself (descent_to_hell_load_geometry's tube, the same note). */
    cdaudio_suspend();
    if (CdSearchFile(&file, (char *)path)) {
        int sectors = (file.size + 2047) / 2048;
        sky_buff = malloc(sectors * 2048);
        if (sky_buff) {
            CdControl(CdlSetloc, &file.pos, NULL);
            CdRead(sectors, (uint32_t *)sky_buff, CdlModeSpeed);
            CdReadSync(0, NULL);
            sky_smd   = smdInitData(sky_buff);
            sky_model = model;
            sky_find_spin_centre();
            turned_at = -1;
        }
    }
    cdaudio_resume();
}

void underworld_sky_load(void) {
    sky_load_model(UW_SKY_RING, "\\TEXUNDW\\UWSKY.SMD;1");
}

void underworld_sky_load_destiny(void) {
    sky_load_model(UW_SKY_DOME, "\\TEXUNDW\\CDSKY.SMD;1");
}

void underworld_sky_load_clouds(void) {
    sky_load_model(UW_SKY_CLOUD, "\\TEXUNDW\\ANLSKY.SMD;1");
}

/* ---- The draw --------------------------------------------------------------
   Each face is a bilinear grid of UW_SKY_SUB x UW_SKY_SUB cells over its four
   corners, in GPU quad order (v0-v1 one edge, v2-v3 the opposite one). Every
   grid corner is projected once; a cell is queued only if all four corners are
   in front of the camera and inside the GTE's +-1023, and its on-screen size
   is inside the GPU's 1023 x 511 primitive limit.

   4 x 4 cells is ~1950 x 3000 world units a cell on the ring's sixteen faces
   (each ~7800 wide, 12000 tall, radius 20000). The nearest the ring ever is to
   a camera inside a room is ~16500, so a visible cell is ~50 px at most, and a
   cell with a corner behind the camera is ~80 degrees off the view axis - far
   outside the screen, so dropping it loses nothing. A face whose four corners
   are ALL behind the camera is rejected before its grid is built, so a frame
   cuts about half the ring.

   NO FOG AND NO DISTANCE CULL, by the chapter's rule (src/underworld.h): the
   vertex colour goes to the GPU untouched. */
#define UW_SKY_SHIFT   2
#define UW_SKY_SUB     (1 << UW_SKY_SHIFT)
#define UW_SKY_ROW     (UW_SKY_SUB + 1)
#define UW_SKY_NEAR    32

/* One spare: a row is projected as two threes, its sixth point the next row's first. */
static DVECTOR g_sv[UW_SKY_ROW * UW_SKY_ROW + 1];
static int32_t g_sz[UW_SKY_ROW * UW_SKY_ROW + 1];
static uint8_t g_u [UW_SKY_ROW * UW_SKY_ROW];
static uint8_t g_v [UW_SKY_ROW * UW_SKY_ROW];
static uint8_t g_ok[UW_SKY_ROW * UW_SKY_ROW];

static int on_screen(const DVECTOR *v) {
    return v->vx > -1023 && v->vx < 1023 && v->vy > -1023 && v->vy < 1023;
}

/* The dome's generated UVs: one 128 tile per UW_SKY_TILE world units along
   each edge, at most two (255) - the room's 128 window wraps the second. */
#define UW_SKY_TILE   1600

static int32_t sky_edge_len(const SVECTOR *a, const SVECTOR *b) {
    int32_t dx = a->vx - b->vx, dy = a->vy - b->vy, dz = a->vz - b->vz, t;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dz < 0) dz = -dz;
    /* the largest plus half the other two: near enough, and no root */
    if (dx < dy) { t = dx; dx = dy; dy = t; }
    if (dx < dz) { t = dx; dx = dz; dz = t; }
    return dx + ((dy + dz) >> 1);
}

static int32_t sky_tile_span(int32_t len) {
    int32_t s = (len * 128) / UW_SKY_TILE;
    if (s < 32)  s = 32;
    if (s > 255) s = 255;
    return s;
}

/* >>> THE MODEL AS IT STANDS THIS FRAME: its own corners, or those TURNED ONCE FOR
   EACH ANGLE. <<< The angle lasts 1 << UW_SKY_SPIN_SHIFT frames; turned again at every
   corner of every face it cost the Anzu's glide its frame rate. */
#define UW_SKY_TURNED  64               /* the dome has 49, the cloud 38      */
static SVECTOR        turned[UW_SKY_TURNED];
static const SVECTOR *sky_v;

static void sky_turn(void) {
    int i, n = sky_smd->n_verts;
    int32_t a = (++sky_spin_clock >> UW_SKY_SPIN_SHIFT) & 4095;
    if (n > UW_SKY_TURNED) return;      /* it stands still                    */
    sky_v = turned;
    if (a == turned_at) return;
    turned_at = a;
    int32_t sn = isin(a), cs = icos(a);
    for (i = 0; i < n; i++) {
        const SVECTOR *v = &sky_smd->p_verts[i];
        int32_t dx = v->vx - spin_cx, dz = v->vz - spin_cz;
        turned[i].vx = (int16_t)(spin_cx + ((dx * cs - dz * sn) >> 12));
        turned[i].vy = v->vy;
        turned[i].vz = (int16_t)(spin_cz + ((dx * sn + dz * cs) >> 12));
    }
}

static void draw_face(RenderContext *ctx, uint8_t *p, uint8_t *buf_end,
                      int32_t cx, int32_t cy, int32_t cz, int is_quad) {
    uint16_t *vi  = (uint16_t *)(p + 4);
    uint8_t  *col = p + 16;
    uint8_t  *uv  = p + 20;
    int32_t qx[4], qy[4], qz[4], qu[4], qv[4];
    int k, s, t, behind = 0;
    int left = 0, right = 0, above = 0, below = 0;

    /* A TRIANGLE is drawn as a quad whose last corner is its third: the grid
       below folds the v2-v3 edge to a point and so covers the triangle. */
    int vk[4];
    vk[0] = vi[0]; vk[1] = vi[1]; vk[2] = vi[2];
    vk[3] = is_quad ? vi[3] : vi[2];

    /* The dome's UVs, made here (sky_gen_uv): v0-v1 across, v0-v2 down. */
    int32_t gu = 0, gv = 0;
    if (sky_gen_uv) {
        gu = sky_tile_span(sky_edge_len(&sky_smd->p_verts[vk[0]],
                                        &sky_smd->p_verts[vk[1]]));
        gv = sky_tile_span(sky_edge_len(&sky_smd->p_verts[vk[0]],
                                        &sky_smd->p_verts[vk[2]]));
    }

    for (k = 0; k < 4; k++) {
        const SVECTOR *v = &sky_v[vk[k]];
        qx[k] = v->vx + cx;
        qz[k] = v->vz + cz;
        qy[k] = v->vy + cy;
        if (sky_gen_uv) {
            qu[k] = (k & 1) ? gu : 0;
            qv[k] = (k & 2) ? gv : 0;
        } else {
            int uk = (is_quad || k < 3) ? k : 2;
            qu[k] = uv[uk * 2];
            qv[k] = uv[uk * 2 + 1];
        }

        SVECTOR w = { (int16_t)qx[k], (int16_t)qy[k], (int16_t)qz[k], 0 };
        DVECTOR sv;
        int32_t sz;
        gte_ldv0(&w);
        gte_rtps();
        gte_stsxy(&sv);
        gte_stsz(&sz);
        if (sz <= UW_SKY_NEAR) behind++;
        if (sv.vx < 0)            left++;
        if (sv.vx >= SCREEN_XRES) right++;
        if (sv.vy < 0)            above++;
        if (sv.vy >= SCREEN_YRES) below++;
    }
    if (behind == 4) return;   /* the whole face is behind the camera */

    /* >>> A FACE WHOLLY OFF ONE SIDE OF THE SCREEN IS REJECTED HERE TOO. <<<
       Only when all four corners are IN FRONT: then every grid point, being a
       blend of the corners, lies in the convex region "in front of the camera
       and beyond that screen edge", so every cell the grid would build is off
       the screen and the cell loop below would discard it after projecting 25
       points to find that out. The GTE clamps SX/SY to +-1024, which keeps a
       point on the same side of 0 and of the screen size, so the counts are
       exact. A face with a corner behind the camera is left to the cell loop:
       its corners' screen positions prove nothing. Measured (Oct 2026, Hell
       Hath No Fury, force-booted): 53-55 hblanks a frame -> 36, in every
       direction, and in every room that draws the ring. */
    if (behind == 0 &&
        (left == 4 || right == 4 || above == 4 || below == 4)) return;

    /* Project the grid, a row at a time down the v0->v2 / v1->v3 edges. */
    for (t = 0; t <= UW_SKY_SUB; t++) {
        int32_t lx = qx[0] + (((qx[2] - qx[0]) * t) >> UW_SKY_SHIFT);
        int32_t ly = qy[0] + (((qy[2] - qy[0]) * t) >> UW_SKY_SHIFT);
        int32_t lz = qz[0] + (((qz[2] - qz[0]) * t) >> UW_SKY_SHIFT);
        int32_t lu = qu[0] + (((qu[2] - qu[0]) * t) >> UW_SKY_SHIFT);
        int32_t lv = qv[0] + (((qv[2] - qv[0]) * t) >> UW_SKY_SHIFT);
        int32_t rx = qx[1] + (((qx[3] - qx[1]) * t) >> UW_SKY_SHIFT);
        int32_t ry = qy[1] + (((qy[3] - qy[1]) * t) >> UW_SKY_SHIFT);
        int32_t rz = qz[1] + (((qz[3] - qz[1]) * t) >> UW_SKY_SHIFT);
        int32_t ru = qu[1] + (((qu[3] - qu[1]) * t) >> UW_SKY_SHIFT);
        int32_t rv = qv[1] + (((qv[3] - qv[1]) * t) >> UW_SKY_SHIFT);
        int g = t * UW_SKY_ROW;
        SVECTOR w[UW_SKY_ROW + 1];
        for (s = 0; s <= UW_SKY_SUB; s++) {
            w[s].vx = (int16_t)(lx + (((rx - lx) * s) >> UW_SKY_SHIFT));
            w[s].vy = (int16_t)(ly + (((ry - ly) * s) >> UW_SKY_SHIFT));
            w[s].vz = (int16_t)(lz + (((rz - lz) * s) >> UW_SKY_SHIFT));
        }
        w[UW_SKY_ROW] = w[UW_SKY_SUB];
        gte_ldv3c(w);
        gte_rtpt();
        gte_stsxy3c(&g_sv[g]);
        gte_stsz3c(&g_sz[g]);
        gte_ldv3c(w + 3);
        gte_rtpt();
        gte_stsxy3c(&g_sv[g + 3]);
        gte_stsz3c(&g_sz[g + 3]);
        for (s = 0; s <= UW_SKY_SUB; s++, g++) {
            g_u[g] = (uint8_t)(lu + (((ru - lu) * s) >> UW_SKY_SHIFT));
            g_v[g] = (uint8_t)(lv + (((rv - lv) * s) >> UW_SKY_SHIFT));
            g_ok[g] = (g_sz[g] > UW_SKY_NEAR) && on_screen(&g_sv[g]);
        }
    }

    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    for (t = 0; t < UW_SKY_SUB; t++) {
        for (s = 0; s < UW_SKY_SUB; s++) {
            int a = t * UW_SKY_ROW + s, b = a + 1, c = a + UW_SKY_ROW, d = c + 1;
            if (!g_ok[a] || !g_ok[b] || !g_ok[c] || !g_ok[d]) continue;

            int32_t x0 = g_sv[a].vx, x1 = x0, y0 = g_sv[a].vy, y1 = y0;
            const DVECTOR *e[3] = { &g_sv[b], &g_sv[c], &g_sv[d] };
            for (k = 0; k < 3; k++) {
                if (e[k]->vx < x0) x0 = e[k]->vx;
                if (e[k]->vx > x1) x1 = e[k]->vx;
                if (e[k]->vy < y0) y0 = e[k]->vy;
                if (e[k]->vy > y1) y1 = e[k]->vy;
            }
            if (x1 - x0 > 1023 || y1 - y0 > 511) continue;
            if (x1 < 0 || x0 >= SCREEN_XRES || y1 < 0 || y0 >= SCREEN_YRES) continue;

            if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) return;
            POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
            setPolyFT4(poly);
            setRGB0(poly, (col[0] * sky_light) >> 8, (col[1] * sky_light) >> 8,
                    (col[2] * sky_light) >> 8);
            poly->tpage = sky_tpage;
            poly->clut  = sky_clut;
            poly->u0 = g_u[a]; poly->v0 = g_v[a];
            poly->u1 = g_u[b]; poly->v1 = g_v[b];
            poly->u2 = g_u[c]; poly->v2 = g_v[c];
            poly->u3 = g_u[d]; poly->v3 = g_v[d];
            poly->x0 = g_sv[a].vx; poly->y0 = g_sv[a].vy;
            poly->x1 = g_sv[b].vx; poly->y1 = g_sv[b].vy;
            poly->x2 = g_sv[c].vx; poly->y2 = g_sv[c].vy;
            poly->x3 = g_sv[d].vx; poly->y3 = g_sv[d].vy;
            addPrim(&ot[UW_SKY_OT], poly);
            ctx->next_packet += sizeof(POLY_FT4);
        }
    }
}

/* ---- THE RING'S OWN DRAW --------------------------------------------------------
   draw_face's picture, exactly, for a third of its time (tools/DIAGNOSING_FRAME_
   RATE.txt STEP 3J, third fix: 38 hblanks of the Bird Cage's 262 went on this). A
   ring face is an upright rectangle with straight UVs, so a grid COLUMN has one
   x and one z: five points, two RTPTs, and each column is shared by the cells
   either side of it. Each point gets an outcode; a cell is off screen when its
   four share a side. A face that is not such a rectangle (the dome's) still goes
   through draw_face. */
#define SKC_SIDES  15           /* left, right, above, below                 */
#define SKC_BAD    16           /* behind, or past the GTE's +-1023          */
#define SKC_WIDE   32           /* far enough out for the size limit to bite */

static int face_is_upright(const uint8_t *p) {
    const uint16_t *vi = (const uint16_t *)(p + 4);
    const uint8_t  *uv = p + 20;
    const SVECTOR  *a = &sky_smd->p_verts[vi[0]], *b = &sky_smd->p_verts[vi[1]];
    const SVECTOR  *c = &sky_smd->p_verts[vi[2]], *d = &sky_smd->p_verts[vi[3]];
    return a->vx == c->vx && a->vz == c->vz && b->vx == d->vx && b->vz == d->vz &&
           a->vy == b->vy && c->vy == d->vy &&
           uv[0] == uv[4] && uv[2] == uv[6] && uv[1] == uv[3] && uv[5] == uv[7];
}

static inline int sky_code(uint32_t xy, int32_t sz) {
    int32_t x = (int16_t)xy, y = (int32_t)xy >> 16;
    int c = 0;
    if (sz <= UW_SKY_NEAR) return SKC_BAD;
    if ((uint32_t)x < SCREEN_XRES && (uint32_t)y < SCREEN_YRES) return 0;
    if (x <= -1023 || x >= 1023 || y <= -1023 || y >= 1023) return SKC_BAD;
    if (x < 0) c = 1; else if (x >= SCREEN_XRES) c = 2;
    if (y < 0) c |= 4; else if (y >= SCREEN_YRES) c |= 8;
    if (x < -300 || x > 620 || y < -130 || y > 370) c |= SKC_WIDE;
    return c;
}

static void draw_upright_face(RenderContext *ctx, const uint8_t *p, uint8_t *buf_end,
                              int32_t cx, int32_t cy, int32_t cz) {
    const uint16_t *vi = (const uint16_t *)(p + 4);
    const uint8_t  *uv = p + 20;
    const SVECTOR  *a = &sky_v[vi[0]], *b = &sky_v[vi[1]];
    int32_t  y0 = a->vy + cy, y1 = sky_v[vi[2]].vy + cy;
    int32_t  xl = a->vx + cx, zl = a->vz + cz, xd = b->vx - a->vx, zd = b->vz - a->vz;
    SVECTOR  w[6];
    uint32_t xy[2][6];
    int32_t  sz[6];
    uint8_t  code[2][6];
    uint32_t v[UW_SKY_ROW];
    int s, t, all, any;

    /* The corners: all behind, or all in front and off one side - gone. */
    w[0].vx = w[2].vx = (int16_t)xl;        w[0].vz = w[2].vz = (int16_t)zl;
    w[1].vx = w[3].vx = (int16_t)(xl + xd); w[1].vz = w[3].vz = (int16_t)(zl + zd);
    w[0].vy = w[1].vy = (int16_t)y0;        w[2].vy = w[3].vy = (int16_t)y1;
    gte_ldv3c(w);
    gte_rtpt();
    gte_stsxy3c(xy[0]);
    gte_stsz3c(sz);
    gte_ldv0(&w[3]);
    gte_rtps();
    gte_stsxy(&xy[0][3]);
    gte_stsz(&sz[3]);
    all = SKC_SIDES;
    for (t = s = 0; t < 4; t++) {
        int32_t x = (int16_t)xy[0][t], y = (int32_t)xy[0][t] >> 16;
        if (sz[t] <= UW_SKY_NEAR) { s++; continue; }
        all &= (x < 0 ? 1 : x >= SCREEN_XRES ? 2 : 0) | (y < 0 ? 4 : y >= SCREEN_YRES ? 8 : 0);
    }
    if (s == 4 || (s == 0 && all)) return;

    for (t = 0; t <= UW_SKY_SUB; t++) {
        w[t].vy = (int16_t)(y0 + (((y1 - y0) * t) >> UW_SKY_SHIFT));
        v[t]    = (uint32_t)(uint8_t)(uv[1] + ((((int32_t)uv[5] - uv[1]) * t) >> UW_SKY_SHIFT)) << 8;
    }
    w[UW_SKY_SUB + 1].vy = 0;

    uint32_t *ot  = &ctx->buffers[ctx->active_buffer].ot[UW_SKY_OT];
    uint32_t *q   = (uint32_t *)ctx->next_packet;
    uint32_t *qe  = (uint32_t *)(buf_end - sizeof(POLY_FT4));
    uint32_t  rgb = (uint32_t)((p[16] * sky_light) >> 8) | (uint32_t)((p[17] * sky_light) >> 8) << 8 |
                    (uint32_t)((p[18] * sky_light) >> 8) << 16 | (0x2Cu << 24);
    uint32_t  cl  = (uint32_t)sky_clut << 16, tp = (uint32_t)sky_tpage << 16;
    uint32_t  ul = 0;
    for (s = 0; s <= UW_SKY_SUB; s++) {
        uint32_t *cur = xy[s & 1], *was = xy[(s & 1) ^ 1];
        uint8_t  *cc  = code[s & 1], *wc = code[(s & 1) ^ 1];
        int16_t   wx  = (int16_t)(xl + ((xd * s) >> UW_SKY_SHIFT));
        int16_t   wz  = (int16_t)(zl + ((zd * s) >> UW_SKY_SHIFT));
        uint32_t  u   = (uint8_t)(uv[0] + ((((int32_t)uv[2] - uv[0]) * s) >> UW_SKY_SHIFT));
        for (t = 0; t < UW_SKY_SUB + 2; t++) { w[t].vx = wx; w[t].vz = wz; }
        gte_ldv3c(w);
        gte_rtpt();
        gte_stsxy3c(cur);
        gte_stsz3c(sz);
        gte_ldv3c(w + 3);
        gte_rtpt();
        gte_stsxy3c(cur + 3);
        gte_stsz3c(sz + 3);
        for (t = 0; t <= UW_SKY_SUB; t++) cc[t] = (uint8_t)sky_code(cur[t], sz[t]);

        if (s > 0) for (t = 0; t < UW_SKY_SUB; t++) {
            all = wc[t] & cc[t] & wc[t + 1] & cc[t + 1];
            any = wc[t] | cc[t] | wc[t + 1] | cc[t + 1];
            if ((all & SKC_SIDES) || (any & SKC_BAD)) continue;
            if (any & SKC_WIDE) {
                uint32_t e[4] = { was[t], cur[t], was[t + 1], cur[t + 1] };
                int32_t x0 = 2000, x1 = -2000, yy0 = 2000, yy1 = -2000;
                int k;
                for (k = 0; k < 4; k++) {
                    int32_t x = (int16_t)e[k], y = (int32_t)e[k] >> 16;
                    if (x < x0)  x0  = x;
                    if (x > x1)  x1  = x;
                    if (y < yy0) yy0 = y;
                    if (y > yy1) yy1 = y;
                }
                if (x1 - x0 > 1023 || yy1 - yy0 > 511) continue;
            }
            if (q > qe) break;
            uint32_t link = *ot;
            q[0] = (9u << 24) | (link & 0x00FFFFFF);
            q[1] = rgb;
            q[2] = was[t];     q[3] = ul | v[t] | cl;
            q[4] = cur[t];     q[5] = u  | v[t] | tp;
            q[6] = was[t + 1]; q[7] = ul | v[t + 1];
            q[8] = cur[t + 1]; q[9] = u  | v[t + 1];
            *ot = (link & 0xFF000000) | ((uint32_t)q & 0x00FFFFFF);
            q += 10;
        }
        ul = u;
    }
    ctx->next_packet = (uint8_t *)q;
}

void underworld_sky_draw(RenderContext *ctx, int32_t cx, int32_t cy, int32_t cz) {
    if (!sky_smd) return;
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    sky_v = sky_smd->p_verts;
    if (sky_model != UW_SKY_RING) sky_turn();

    uint8_t *p = (uint8_t *)sky_smd->p_prims;
    int i, n = sky_smd->n_prims;
    for (i = 0; i < n; i++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        /* Quads, and since the Chamber of Destiny's dome triangles too: its
           crown is twelve of them (the ring has none). */
        if (sky_model != UW_SKY_DOME && pt->type >= 2 && face_is_upright(p))
            draw_upright_face(ctx, p, buf_end, cx, cy, cz);
        else
            draw_face(ctx, p, buf_end, cx, cy, cz, pt->type >= 2);
        p += pt->len;
    }
}
