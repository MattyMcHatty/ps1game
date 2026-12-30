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

/* Past the GPU's 1023 x 511 primitive limit? Asked only of a SKC_WIDE cell. */
static int sky_too_wide(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    uint32_t e[4] = { a, b, c, d };
    int32_t x0 = 2000, x1 = -2000, y0 = 2000, y1 = -2000;
    int k;
    for (k = 0; k < 4; k++) {
        int32_t x = (int16_t)e[k], y = (int32_t)e[k] >> 16;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    return x1 - x0 > 1023 || y1 - y0 > 511;
}

/* ---- EVERY OTHER FACE: the dome's, and the cloud's lids ------------------------
   Any quad or triangle, by the same means (STEP 3K): the model's corners are
   projected ONCE for the whole sky (each is shared by about four faces), a face is
   rejected on their outcodes before anything is built, and only then its grid.
   The dome cost 105 hblanks of the Chamber of Destiny's 262 without this.

   A TRIANGLE is drawn as a quad whose last corner is its third: the grid folds
   the v2-v3 edge to a point and so covers the triangle. */
static uint8_t corner[UW_SKY_TURNED];

/* >>> WHICH OF THE VIEW'S FIVE PLANES A CORNER IS OUTSIDE, IN VIEW SPACE. <<< Not
   off its screen position: that means nothing for a corner behind the eye, and
   standing inside a dome most faces that are off to one side have one. In view
   space each side of the screen is a plane through the eye (GTE H 256, centre
   160,120: 8x = 5z across, 32y = 15z down), and a face with every corner outside
   the same plane is outside it whole. The margins cover the grid's rounding. */
static void sky_corners(int32_t cx, int32_t cy, int32_t cz) {
    int i, n = sky_smd->n_verts;
    if (n > UW_SKY_TURNED) n = UW_SKY_TURNED;
    for (i = 0; i < n; i++) {
        SVECTOR w = { (int16_t)(sky_v[i].vx + cx), (int16_t)(sky_v[i].vy + cy),
                      (int16_t)(sky_v[i].vz + cz), 0 };
        VECTOR  m;
        gte_ldv0(&w);
        gte_rtps();
        gte_stlvnl(&m);
        int32_t x = m.vx * 8, y = m.vy * 32, z = m.vz;
        corner[i] = (uint8_t)((x + 5 * z  < -64)          | (x - 5 * z  > 64)  << 1 |
                              (y + 15 * z < -192)    << 2 | (y - 15 * z > 192) << 3 |
                              (z < UW_SKY_NEAR - 4)  << 4);
    }
}

static void draw_face(RenderContext *ctx, const uint8_t *p, uint8_t *buf_end,
                      int32_t cx, int32_t cy, int32_t cz, int is_quad) {
    const uint16_t *vi = (const uint16_t *)(p + 4);
    const uint8_t  *uv = p + 20;
    const int i0 = vi[0], i1 = vi[1], i2 = vi[2], i3 = is_quad ? vi[3] : vi[2];
    int s, t, all;

    if (sky_smd->n_verts <= UW_SKY_TURNED) {
        /* Every grid point is a blend of the corners, so it is outside with them. */
        all = corner[i0] & corner[i1] & corner[i2] & corner[i3];
        if (all) return;
    }

    const SVECTOR *a = &sky_v[i0], *b = &sky_v[i1], *c = &sky_v[i2], *d = &sky_v[i3];
    int32_t u0, v0, u1, v1, u2, v2, u3, v3;
    if (sky_gen_uv) {
        /* v0-v1 across, v0-v2 down; off the unturned corners, so they never move. */
        const SVECTOR *m = sky_smd->p_verts;
        u0 = u2 = v0 = v1 = 0;
        u1 = u3 = sky_tile_span(sky_edge_len(&m[i0], &m[i1]));
        v2 = v3 = sky_tile_span(sky_edge_len(&m[i0], &m[i2]));
    } else {
        int k = is_quad ? 6 : 4;
        u0 = uv[0]; v0 = uv[1]; u1 = uv[2]; v1 = uv[3];
        u2 = uv[4]; v2 = uv[5]; u3 = uv[k]; v3 = uv[k + 1];
    }

    uint32_t *ot  = &ctx->buffers[ctx->active_buffer].ot[UW_SKY_OT];
    uint32_t *q   = (uint32_t *)ctx->next_packet;
    uint32_t *qe  = (uint32_t *)(buf_end - sizeof(POLY_FT4));
    uint32_t  rgb = (uint32_t)((p[16] * sky_light) >> 8) | (uint32_t)((p[17] * sky_light) >> 8) << 8 |
                    (uint32_t)((p[18] * sky_light) >> 8) << 16 | (0x2Cu << 24);
    uint32_t  cl  = (uint32_t)sky_clut << 16, tp = (uint32_t)sky_tpage << 16;

    /* A row of the grid at a time, down v0->v2 / v1->v3; each row is shared by the
       cells above it and below it. */
    SVECTOR  w[6];
    uint32_t xy[2][6], tuv[2][UW_SKY_ROW];
    int32_t  sz[6];
    uint8_t  code[2][UW_SKY_ROW];
    for (t = 0; t <= UW_SKY_SUB; t++) {
        uint32_t *cur = xy[t & 1],   *was = xy[(t & 1) ^ 1];
        uint32_t *cu  = tuv[t & 1],  *wu  = tuv[(t & 1) ^ 1];
        uint8_t  *cc  = code[t & 1], *wc  = code[(t & 1) ^ 1];
        int32_t lx = a->vx + (((c->vx - a->vx) * t) >> UW_SKY_SHIFT) + cx;
        int32_t ly = a->vy + (((c->vy - a->vy) * t) >> UW_SKY_SHIFT) + cy;
        int32_t lz = a->vz + (((c->vz - a->vz) * t) >> UW_SKY_SHIFT) + cz;
        int32_t lu = u0 + (((u2 - u0) * t) >> UW_SKY_SHIFT);
        int32_t lv = v0 + (((v2 - v0) * t) >> UW_SKY_SHIFT);
        int32_t ex = b->vx + (((d->vx - b->vx) * t) >> UW_SKY_SHIFT) + cx - lx;
        int32_t ey = b->vy + (((d->vy - b->vy) * t) >> UW_SKY_SHIFT) + cy - ly;
        int32_t ez = b->vz + (((d->vz - b->vz) * t) >> UW_SKY_SHIFT) + cz - lz;
        int32_t eu = u1 + (((u3 - u1) * t) >> UW_SKY_SHIFT) - lu;
        int32_t ev = v1 + (((v3 - v1) * t) >> UW_SKY_SHIFT) - lv;
        int32_t sx = 0, sy = 0, sw = 0, su = 0, sv = 0;
        for (s = 0; s <= UW_SKY_SUB; s++) {
            w[s].vx = (int16_t)(lx + (sx >> UW_SKY_SHIFT));
            w[s].vy = (int16_t)(ly + (sy >> UW_SKY_SHIFT));
            w[s].vz = (int16_t)(lz + (sw >> UW_SKY_SHIFT));
            cu[s] = (uint32_t)(uint8_t)(lu + (su >> UW_SKY_SHIFT)) |
                    (uint32_t)(uint8_t)(lv + (sv >> UW_SKY_SHIFT)) << 8;
            sx += ex; sy += ey; sw += ez; su += eu; sv += ev;
        }
        w[UW_SKY_ROW] = w[UW_SKY_SUB];
        gte_ldv3c(w);
        gte_rtpt();
        gte_stsxy3c(cur);
        gte_stsz3c(sz);
        gte_ldv3c(w + 3);
        gte_rtpt();
        gte_stsxy3c(cur + 3);
        gte_stsz3c(sz + 3);
        for (s = 0; s <= UW_SKY_SUB; s++) cc[s] = (uint8_t)sky_code(cur[s], sz[s]);

        if (t > 0) for (s = 0; s < UW_SKY_SUB; s++) {
            int any = wc[s] | wc[s + 1] | cc[s] | cc[s + 1];
            all     = wc[s] & wc[s + 1] & cc[s] & cc[s + 1];
            if ((all & SKC_SIDES) || (any & SKC_BAD)) continue;
            if ((any & SKC_WIDE) && sky_too_wide(was[s], was[s + 1], cur[s], cur[s + 1])) continue;
            if (q > qe) goto full;
            uint32_t link = *ot;
            q[0] = (9u << 24) | (link & 0x00FFFFFF);
            q[1] = rgb;
            q[2] = was[s];     q[3] = wu[s]     | cl;
            q[4] = was[s + 1]; q[5] = wu[s + 1] | tp;
            q[6] = cur[s];     q[7] = cu[s];
            q[8] = cur[s + 1]; q[9] = cu[s + 1];
            *ot = (link & 0xFF000000) | ((uint32_t)q & 0x00FFFFFF);
            q += 10;
        }
    }
full:
    ctx->next_packet = (uint8_t *)q;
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
            if ((any & SKC_WIDE) && sky_too_wide(was[t], cur[t], was[t + 1], cur[t + 1])) continue;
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
    if (sky_model != UW_SKY_RING) {
        sky_turn();
        sky_corners(cx, cy, cz);
    }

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
