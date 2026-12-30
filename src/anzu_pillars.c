#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "camera.h"
#include "room_arena.h"
#include "texmgr.h"
#include "tim_slots.h"
#include "underworld_sky.h"     /* UW_SKY_OT */
#include "anzu_fx.h"
#include "anzu_pillars.h"

/* See anzu_pillars.h. */

#define PIL_ARENA     4800      /* the arena, both ways                       */
#define PIL_FLOOR_Y      0
#define PIL_STANDOFF   195      /* COLLISION_WALL_RADIUS: the walls' own      */
#define PIL_PUFFS        8      /* of dust, round one foot                    */
#define PIL_MAX_VERTS   36      /* a multiple of 3, for RTPT                  */

static SMD     *pil_smd;
static int      pil_gen = -1;               /* room_arena_generation at load  */
static int32_t  pil_cx, pil_cz, pil_hx, pil_hz, pil_h;
static int32_t  rise[ANZU_PILLARS];
static int32_t  dust[ANZU_PILLARS];         /* 0..256                         */
static int      lit;                        /* the one with a light on it ... */
static int32_t  glow;                       /* ... and how much, 0..256       */
static SVECTOR  pil_v[PIL_MAX_VERTS];

void anzu_pillars_load(void) {
    void *buf = room_arena_load_extra("\\TEXUNDW\\ANZUPLLR.SMD;1");
    pil_smd = buf ? smdInitData(buf) : NULL;
    pil_gen = room_arena_generation();
    if (!pil_smd || pil_smd->n_verts > PIL_MAX_VERTS) { pil_smd = NULL; return; }
    int32_t x0 = 32767, x1 = -32768, z0 = x0, z1 = x1, y0 = x0;
    int i;
    for (i = 0; i < pil_smd->n_verts; i++) {
        const SVECTOR *v = &pil_smd->p_verts[i];
        if (v->vx < x0) x0 = v->vx;
        if (v->vx > x1) x1 = v->vx;
        if (v->vz < z0) z0 = v->vz;
        if (v->vz > z1) z1 = v->vz;
        if (v->vy < y0) y0 = v->vy;
    }
    pil_cx   = (x0 + x1) / 2;
    pil_cz   = (z0 + z1) / 2;
    pil_hx   = (x1 - x0) / 2;
    pil_hz   = (z1 - z0) / 2;
    pil_h    = PIL_FLOOR_Y - y0;
}

void anzu_pillars_set(int i, int32_t r) { rise[i] = r; }
void anzu_pillars_dust(int i, int32_t l) { dust[i] = l; }
void anzu_pillars_glow(int i, int32_t l) { lit = i; glow = l; }
int32_t anzu_pillars_top(void) { return PIL_FLOOR_Y - pil_h; }

void anzu_pillars_where(int i, int32_t *x, int32_t *z) {
    *x = (i == 1 || i == 2) ? PIL_ARENA - pil_cx : pil_cx;
    *z = (i >= 2)           ? PIL_ARENA - pil_cz : pil_cz;
}

void anzu_pillars_collide(int32_t *px, int32_t *pz) {
    int i;
    if (!pil_smd) return;
    for (i = 0; i < ANZU_PILLARS; i++) {
        int32_t x, z, hx = pil_hx, hz = pil_hz;
        if (rise[i] <= 0) continue;
        anzu_pillars_where(i, &x, &z);
        /* How far past the nearest corner it is, each way; both, or it is square
           on to a side and the wall has it. */
        int32_t dx = *px - x, dz = *pz - z;
        int32_t ox = (dx < 0 ? -dx : dx) - hx, oz = (dz < 0 ? -dz : dz) - hz;
        if (ox < 0 || oz < 0 || ox >= PIL_STANDOFF || oz >= PIL_STANDOFF) continue;
        int32_t d = 0, b, sq = ox * ox + oz * oz;
        if (sq >= PIL_STANDOFF * PIL_STANDOFF) continue;
        for (b = 128; b; b >>= 1) if ((d + b) * (d + b) <= sq) d += b;
        if (d == 0) { ox = oz = 1; d = 1; }
        ox = (ox * PIL_STANDOFF) / d;
        oz = (oz * PIL_STANDOFF) / d;
        *px = x + (dx < 0 ? -(hx + ox) : hx + ox);
        *pz = z + (dz < 0 ? -(hz + oz) : hz + oz);
    }
}

/* A corner under the floor, slid up its own side to it: toward whichever of its
   two neighbours round the quad is above. */
static void cut_corner(const SVECTOR *const v[4], const uint8_t *uv, int k,
                       SVECTOR *o, uint8_t *u, uint8_t *w) {
    int n = v[k ^ 2]->vy < PIL_FLOOR_Y ? k ^ 2 : k ^ 1;
    int32_t span = v[k]->vy - v[n]->vy;
    *o = *v[k];
    *u = uv[k * 2];
    *w = uv[k * 2 + 1];
    if (span <= 0) return;
    int32_t t = ((v[k]->vy - PIL_FLOOR_Y) * 256) / span;
    o->vx = (int16_t)(v[k]->vx + (((v[n]->vx - v[k]->vx) * t) >> 8));
    o->vz = (int16_t)(v[k]->vz + (((v[n]->vz - v[k]->vz) * t) >> 8));
    o->vy = PIL_FLOOR_Y;
    *u = (uint8_t)(uv[k * 2]     + ((((int32_t)uv[n * 2]     - uv[k * 2])     * t) >> 8));
    *w = (uint8_t)(uv[k * 2 + 1] + ((((int32_t)uv[n * 2 + 1] - uv[k * 2 + 1]) * t) >> 8));
}

static void draw_one(RenderContext *ctx, const CageLook *look, int i) {
    static uint32_t xy[PIL_MAX_VERTS];
    static int32_t  sz[PIL_MAX_VERTS];
    int32_t x, z;
    int k, n = pil_smd->n_verts;
    anzu_pillars_where(i, &x, &z);

    int32_t clear = cage_clear(look, x, z);
    uint32_t light = 0;
    if (i == lit && glow > 0) {
        /* A slow beat between two thirds and full. */
        int32_t l = (glow * (213 + (isin((anzu_fx_clock * 90) & 4095) * 43) / 4096)) >> 8;
        light = anzu_glow_level(255, 120, 30, l) | (0x2Au << 24);
    }
    /* All fog, as the walls behind it - but the light shows through it. */
    if (clear <= 0 && !light) return;
    if (!cage_visible(x, z, PIL_FLOOR_Y - pil_h, PIL_FLOOR_Y, pil_hx + pil_hz)) return;

    /* Placed and projected once a corner, not once a face that has it. */
    int32_t ox = x - pil_cx, oz = z - pil_cz;
    int32_t oy = ((256 - rise[i]) * pil_h) >> 8;
    const SVECTOR *s = pil_smd->p_verts;
    for (k = 0; k < n; k++) {
        pil_v[k].vx = (int16_t)(s[k].vx + ox);
        pil_v[k].vy = (int16_t)(s[k].vy + oy);
        pil_v[k].vz = (int16_t)(s[k].vz + oz);
    }
    for (k = 0; k < n; k += 3) {
        uint32_t flg;
        gte_ldv3c(&pil_v[k]);
        gte_rtpt();
        gte_stsxy3c(&xy[k]);
        gte_stsz3c(&sz[k]);
        __asm__ volatile ("cfc2 %0, $31\n\tnop" : "=r"(flg));
        if (flg & ((1u << 18) | (1u << 14) | (1u << 13))) {
            DVECTOR *d = (DVECTOR *)&xy[k];
            int j;
            for (j = 0; j < 3; j++)
                if (d[j].vx <= -1023 || d[j].vx >= 1023 ||
                    d[j].vy <= -1023 || d[j].vy >= 1023) sz[k + j] = 0;
        }
    }

    uint32_t  rgb  = cage_rgb(look, 128, 128, 128, clear) | (0x2Cu << 24);
    uint32_t *ot   = ctx->buffers[ctx->active_buffer].ot;
    uint32_t *q    = (uint32_t *)ctx->next_packet;
    uint32_t *qend = (uint32_t *)(ctx->buffers[ctx->active_buffer].buffer +
                                  BUFFER_LENGTH - sizeof(POLY_FT4));
    const uint8_t *p = (const uint8_t *)pil_smd->p_prims;
    int prims = pil_smd->n_prims;
    for (; prims > 0; prims--, p += ((const SMD_PRI_TYPE *)p)->len) {
        if (((const SMD_PRI_TYPE *)p)->type < 2) continue;      /* all quads */
        const uint16_t *vi = (const uint16_t *)(p + 4);
        const uint8_t  *uv = p + 20;
        uint32_t c[4];
        int32_t  d[4], nclip, otz;
        uint8_t  tu[4], tv[4];
        int under = 0;
        for (k = 0; k < 4; k++) {
            c[k]  = xy[vi[k]];
            d[k]  = sz[vi[k]];
            tu[k] = uv[k * 2];
            tv[k] = uv[k * 2 + 1];
            if (pil_v[vi[k]].vy > PIL_FLOOR_Y) under |= 1 << k;
        }
        if (under == 15) continue;
        if (under) {
            const SVECTOR *v[4] = { &pil_v[vi[0]], &pil_v[vi[1]], &pil_v[vi[2]], &pil_v[vi[3]] };
            for (k = 0; k < 4; k++) if (under & (1 << k)) {
                SVECTOR  o;
                uint32_t flg;
                cut_corner(v, uv, k, &o, &tu[k], &tv[k]);
                gte_ldv0(&o);
                gte_rtps();
                gte_stsxy(&c[k]);
                gte_stsz(&d[k]);
                __asm__ volatile ("cfc2 %0, $31\n\tnop" : "=r"(flg));
                if (flg & ((1u << 18) | (1u << 14) | (1u << 13))) d[k] = 0;
            }
        }
        if (!d[0] || !d[1] || !d[2] || !d[3]) continue;
        gte_ldsxy3(c[0], c[1], c[2]);
        gte_nclip();
        gte_stopz(&nclip);
        if (nclip <= 0) continue;
        gte_ldsz4(d[0], d[1], d[2], d[3]);
        gte_avsz4();
        gte_stotz(&otz);
        if (otz <= 0) continue;
        otz += 38;
        if (otz >= UW_SKY_OT) otz = UW_SKY_OT - 1;
        if (q + 8 > qend) break;
        if (light) {                        /* over the face: linked first */
            q[1] = ANZU_GLOW_TPAGE;
            q[2] = light;
            q[3] = c[0]; q[4] = c[1]; q[5] = c[2]; q[6] = c[3];
            anzu_ot_link(&ot[otz], q, 6);
            q += 7;
            if (clear <= 0) continue;
        }
        uint32_t link = ot[otz];
        q[0] = (9u << 24) | (link & 0x00FFFFFF);
        q[1] = rgb;
        q[2] = c[0]; q[3] = tu[0] | (uint32_t)tv[0] << 8 | (uint32_t)TIM_CLUT_ANZUPLLR  << 16;
        q[4] = c[1]; q[5] = tu[1] | (uint32_t)tv[1] << 8 | (uint32_t)TIM_TPAGE_ANZUPLLR << 16;
        q[6] = c[2]; q[7] = tu[2] | (uint32_t)tv[2] << 8;
        q[8] = c[3]; q[9] = tu[3] | (uint32_t)tv[3] << 8;
        ot[otz] = (link & 0xFF000000) | ((uint32_t)q & 0x00FFFFFF);
        q += 10;
    }
    ctx->next_packet = (uint8_t *)q;
}

/* Puffs all round the foot, each on its own turn: out of the crack, away from the
   pillar and up, growing, and gone. */
static void draw_dust(RenderContext *ctx, const CageLook *look, int i) {
    static const int8_t at[PIL_PUFFS][2] = { { -1, -1 }, { 0, 1 }, { 1, -1 }, { -1, 0 },
                                             { 1, 1 }, { 0, -1 }, { -1, 1 }, { 1, 0 } };
    int32_t x, z;
    int k;
    anzu_pillars_where(i, &x, &z);
    int32_t level = (((dust[i] * cage_clear(look, x, z)) >> 8) * look->light) >> 8;
    if (level <= 0 || !cage_visible(x, z, -300, PIL_FLOOR_Y, pil_hx + pil_hz + 150)) return;
    for (k = 0; k < PIL_PUFFS; k++) {
        int32_t p = (anzu_fx_clock * 3 + k * (256 / PIL_PUFFS)) & 255;
        int32_t l = p < 48 ? (p * 16) / 3 : p < 128 ? 256 : (255 - p) * 2;
        anzu_dust(ctx, x + at[k][0] * (pil_hx + p / 3), PIL_FLOOR_Y - 20 - p / 4,
                  z + at[k][1] * (pil_hz + p / 3), 65 + p / 4, 150 + p / 2,
                  (level * l) >> 8, k * 900);
    }
}

void anzu_pillars_draw(RenderContext *ctx, const CageLook *look) {
    int i;
    if (!pil_smd || pil_gen != room_arena_generation() || look->light <= 0) return;
    for (i = 0; i < ANZU_PILLARS; i++)
        if (rise[i] > 0) {
            draw_one(ctx, look, i);
            if (dust[i] > 0) draw_dust(ctx, look, i);
        }
}
