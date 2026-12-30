#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "bullet_hit.h"

static BulletHit hits[MAX_BULLET_HITS];

#define BULLET_HIT_LIFE   10   /* frames the sprite shows (brief) */
#define BULLET_HIT_HALF   22   /* world-space half size for depth scaling */

/* VRAM sprite handle (ghit.tim). */
static uint16_t ghit_tpage = 0;
static uint16_t ghit_clut  = 0;
static uint8_t  ghit_u0, ghit_v0, ghit_u1, ghit_v1;

void bullet_hits_load_texture(void) {
    CdlFILE file;
    if (!CdSearchFile(&file, "\\TEX\\GHIT.TIM;1")) return;
    int   sectors = (file.size + 2047) / 2048;
    void *buf     = malloc(sectors * 2048);
    if (!buf) return;
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)buf, CdlModeSpeed);
    CdReadSync(0, NULL);

    TIM_IMAGE tim;
    GetTimInfo((uint32_t *)buf, &tim);
    LoadImage(tim.prect, tim.paddr);
    DrawSync(0);
    if (tim.mode & 0x8) {
        LoadImage(tim.crect, tim.caddr);
        DrawSync(0);
        ghit_clut = getClut(tim.crect->x, tim.crect->y);
    }
    ghit_tpage = getTPage(tim.mode & 0x3, 0, tim.prect->x, tim.prect->y);

    int bpp_mode = tim.mode & 3;
    int px_mult  = (bpp_mode == 0) ? 4 : (bpp_mode == 1) ? 2 : 1;
    int tex_w    = tim.prect->w * px_mult;
    int tex_h    = tim.prect->h;
    int u_off    = (tim.prect->x & 63) * px_mult;   /* x offset within the tpage */
    ghit_u0 = (uint8_t)u_off;
    ghit_v0 = (uint8_t)(tim.prect->y % 256);
    ghit_u1 = (uint8_t)(u_off + tex_w - 1);
    ghit_v1 = (uint8_t)(ghit_v0 + tex_h - 1);

    free(buf);
}

/* ---- The Atomic Round's explosion ------------------------------------------
   Everything in it is ADDED to the picture (abr 1), so it lights what is behind
   it, needs no texture and cannot sort wrongly against itself. It is one point
   projected and screen arithmetic after that: it faces the camera, so it is a
   flat figure scaled by 256 / depth (anzu_fx.c's puff, for the same reason).

   It has its own sparks rather than the particle pool's, which the dying enemy's
   own burst rewrites whole on the very frame the round lands. */
#define MAX_BLASTS      3
#define BLAST_FRAMES   44
#define BLAST_FLASH     9     /* frames of white at the start               */
#define BLAST_SEGS     16     /* points round every circle; divides 4096    */
#define BLAST_R       430     /* the fireball at its largest, world units   */
#define BLAST_RING_R 1000     /* ...and the shock ring                      */
#define BLAST_SPARKS   24
#define BLAST_MAX_PX  170     /* no circle is bigger than this on screen    */
#define BLAST_LIFT     60     /* OT buckets nearer than its depth           */

typedef struct { int32_t x, y, z; int t; uint32_t seed; } Blast;   /* t: frames left */
static Blast blasts[MAX_BLASTS];
static int   blast_next = 0;

void atomic_blast_spawn(int32_t x, int32_t y, int32_t z) {
    Blast *b = &blasts[blast_next];
    blast_next = (blast_next + 1) % MAX_BLASTS;
    b->seed = b->seed * 1103515245u + 12345u + (uint32_t)(x ^ (z << 4));
    b->x = x; b->y = y; b->z = z; b->t = BLAST_FRAMES;
}

static uint32_t blast_rgb(int32_t r, int32_t g, int32_t b, int32_t level) {
    return (uint32_t)((r * level) >> 8) | (uint32_t)((g * level) >> 8) << 8 |
           (uint32_t)((b * level) >> 8) << 16;
}

/* A disc: `hot` in the middle, `mid` at 45% of the radius, nothing at the rim,
   which boils if `rough`. Pixels. */
static void blast_disc(RenderContext *ctx, uint32_t *ot, int cx, int cy, int32_t r,
                       uint32_t hot, uint32_t mid, int rough, int32_t clock) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + BLAST_SEGS * (sizeof(POLY_G3) + sizeof(POLY_G4)) > buf_end) return;
    if (r > BLAST_MAX_PX) r = BLAST_MAX_PX;
    if (r < 2) return;
    int32_t core = (r * 115) >> 8;
    int16_t ix0 = 0, iy0 = 0, ox0 = 0, oy0 = 0;
    int s;
    for (s = 0; s <= BLAST_SEGS; s++) {
        int     k = s % BLAST_SEGS;
        int32_t a = k * (4096 / BLAST_SEGS);
        int32_t e = r;
        if (rough) e -= (r * (4096 + isin((clock * (90 + (k % 3) * 40) + k * 1337) & 4095))) >> 15;
        int16_t ix1 = (int16_t)(cx + ((icos(a) * core) >> 12));
        int16_t iy1 = (int16_t)(cy + ((isin(a) * core) >> 12));
        int16_t ox1 = (int16_t)(cx + ((icos(a) * e) >> 12));
        int16_t oy1 = (int16_t)(cy + ((isin(a) * e) >> 12));
        if (s > 0) {
            POLY_G3 *p = (POLY_G3 *)ctx->next_packet;
            *(uint32_t *)&p->r0 = hot; *(uint32_t *)&p->r1 = mid; *(uint32_t *)&p->r2 = mid;
            setPolyG3(p); setSemiTrans(p, 1);
            setXY3(p, cx, cy, ix0, iy0, ix1, iy1);
            addPrim(ot, p);
            POLY_G4 *q = (POLY_G4 *)(p + 1);
            *(uint32_t *)&q->r0 = mid; *(uint32_t *)&q->r1 = mid;
            *(uint32_t *)&q->r2 = 0;   *(uint32_t *)&q->r3 = 0;
            setPolyG4(q); setSemiTrans(q, 1);
            setXY4(q, ix0, iy0, ix1, iy1, ox0, oy0, ox1, oy1);
            addPrim(ot, q);
            ctx->next_packet = (uint8_t *)(q + 1);
        }
        ix0 = ix1; iy0 = iy1; ox0 = ox1; oy0 = oy1;
    }
}

/* The shock ring, seen lying down: an ellipse, bright on its outer edge. */
static void blast_ring(RenderContext *ctx, uint32_t *ot, int cx, int cy, int32_t r,
                       uint32_t rgb) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + BLAST_SEGS * sizeof(POLY_G4) > buf_end) return;
    if (r > 400) return;                    /* past the screen's edges */
    int32_t in = r - r / 5;
    int16_t ix0 = 0, iy0 = 0, ox0 = 0, oy0 = 0;
    int s;
    for (s = 0; s <= BLAST_SEGS; s++) {
        int32_t c = icos(s * (4096 / BLAST_SEGS)), n = isin(s * (4096 / BLAST_SEGS));
        int16_t ix1 = (int16_t)(cx + ((c * in) >> 12)), iy1 = (int16_t)(cy + ((n * in) >> 14));
        int16_t ox1 = (int16_t)(cx + ((c * r)  >> 12)), oy1 = (int16_t)(cy + ((n * r)  >> 14));
        if (s > 0) {
            POLY_G4 *q = (POLY_G4 *)ctx->next_packet;
            *(uint32_t *)&q->r0 = 0;   *(uint32_t *)&q->r1 = 0;
            *(uint32_t *)&q->r2 = rgb; *(uint32_t *)&q->r3 = rgb;
            setPolyG4(q); setSemiTrans(q, 1);
            setXY4(q, ix0, iy0, ix1, iy1, ox0, oy0, ox1, oy1);
            addPrim(ot, q);
            ctx->next_packet = (uint8_t *)(q + 1);
        }
        ix0 = ix1; iy0 = iy1; ox0 = ox1; oy0 = oy1;
    }
}

static void blast_draw(RenderContext *ctx, const Blast *b) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    SVECTOR at = { (int16_t)b->x, (int16_t)b->y, (int16_t)b->z, 0 };
    DVECTOR c;
    int32_t sz;
    gte_ldv0(&at);
    gte_rtps();
    gte_stsxy(&c);
    gte_stsz(&sz);
    if (sz < 48 || c.vx <= -400 || c.vx >= 720 || c.vy <= -400 || c.vy >= 640) return;
    int32_t otz = (sz >> 2) - BLAST_LIFT;
    if (otz < SCENE_OT_MIN)  otz = SCENE_OT_MIN;
    if (otz > OT_LENGTH - 1) otz = OT_LENGTH - 1;
    uint32_t *ot = &ctx->buffers[ctx->active_buffer].ot[otz];

    int32_t t    = BLAST_FRAMES - b->t;                 /* 0 at the bang      */
    int32_t left = (b->t * 256) / BLAST_FRAMES;         /* 256 down to 0      */
    int32_t grow = 256 - ((left * left) >> 8);          /* out fast, then slow */
    int32_t fade = b->t >= 26 ? 256 : (b->t * 256) / 26;

    /* Sparks: thrown out and falling. */
    {
        uint32_t rnd = b->seed;
        int i;
        for (i = 0; i < BLAST_SPARKS; i++) {
            rnd = rnd * 1103515245u + 12345u;
            int32_t vx = (int32_t)((rnd >> 8)  & 63) - 32;
            int32_t vy = (int32_t)((rnd >> 14) & 31) - 26;
            int32_t dx = vx * t, dy = vy * t + (t * t) / 3;
            if (ctx->next_packet + sizeof(TILE) > buf_end) break;
            TILE *p = (TILE *)ctx->next_packet;
            int   s = 1 + (900 / (sz + 200)) + (int)((rnd >> 20) & 1);
            *(uint32_t *)&p->r0 = (i & 1) ? blast_rgb(230, 255, 60, left)
                                          : blast_rgb(60, 255, 40, left);
            setTile(p); setSemiTrans(p, 1);
            setXY0(p, (int16_t)(c.vx + (dx * 256) / sz), (int16_t)(c.vy + (dy * 256) / sz));
            setWH(p, s * 2, s * 2);
            addPrim(ot, p);
            ctx->next_packet += sizeof(TILE);
        }
    }

    int32_t r    = (((BLAST_R * grow) >> 8) * 256) / sz;
    int32_t rise = (t * 5 * 256) / sz;
    blast_ring(ctx, ot, c.vx, c.vy, (((BLAST_RING_R * grow) >> 8) * 256) / sz,
               blast_rgb(110, 230, 60, left));
    /* Green outside, yellow inside, and the yellow climbs out of the green. */
    blast_disc(ctx, ot, c.vx, c.vy, r, blast_rgb(120, 230, 20, fade),
               blast_rgb(40, 170, 10, fade), 1, t);
    blast_disc(ctx, ot, c.vx, c.vy - rise, (r * 5) / 8, blast_rgb(255, 230, 60, fade),
               blast_rgb(170, 150, 0, fade), 1, t + 40);
    if (t < BLAST_FLASH)
        blast_disc(ctx, ot, c.vx, c.vy, (BLAST_R * 320) / sz,
                   blast_rgb(255, 255, 190, 256 - (t * 256) / BLAST_FLASH),
                   blast_rgb(180, 200, 60, 256 - (t * 256) / BLAST_FLASH), 0, 0);

    /* The blend mode, LAST so that it is drawn first. */
    if (ctx->next_packet + sizeof(DR_TPAGE) <= buf_end) {
        DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;
        setDrawTPage(dp, 0, 0, getTPage(0, 1, 320, 0));
        addPrim(ot, dp);
        ctx->next_packet += sizeof(DR_TPAGE);
    }
}

void bullet_hits_reset(void) {
    int i;
    for (i = 0; i < MAX_BLASTS; i++) blasts[i].t = 0;
    for (i = 0; i < MAX_BULLET_HITS; i++) hits[i].life = 0;
}

void bullet_hit_spawn(int32_t x, int32_t y, int32_t z) {
    int i;
    for (i = 0; i < MAX_BULLET_HITS; i++) {
        if (hits[i].life <= 0) {
            hits[i].x = x; hits[i].y = y; hits[i].z = z;
            hits[i].life = hits[i].max_life = BULLET_HIT_LIFE;
            return;
        }
    }
}

void bullet_hits_update(void) {
    int i;
    for (i = 0; i < MAX_BULLET_HITS; i++)
        if (hits[i].life > 0) hits[i].life--;
    for (i = 0; i < MAX_BLASTS; i++)
        if (blasts[i].t > 0) blasts[i].t--;
}

void bullet_hits_draw(RenderContext *ctx) {
    int n;
    for (n = 0; n < MAX_BLASTS; n++)
        if (blasts[n].t > 0) blast_draw(ctx, &blasts[n]);
    if (!ghit_tpage) return;
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    int i;
    for (i = 0; i < MAX_BULLET_HITS; i++) {
        BulletHit *h = &hits[i];
        if (h->life <= 0) continue;

        SVECTOR sv = {(int16_t)h->x, (int16_t)h->y, (int16_t)h->z, 0};
        DVECTOR screen;
        int32_t otz;
        gte_ldv0(&sv);
        gte_rtps();
        gte_stsxy(&screen);
        gte_avsz3();
        gte_stotz(&otz);
        if (otz <= 0 || otz >= OT_LENGTH) continue;
        if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) continue;

        int32_t dx = h->x - cam_x, dz = h->z - cam_z;
        int32_t wdist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
        if (wdist < 1) wdist = 1;
        int32_t half = (BULLET_HIT_HALF * 256) / wdist;
        if (half < 1)  half = 1;
        if (half > 24) half = 24;

        POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
        setPolyFT4(poly);
        setRGB0(poly, 128, 128, 128);   /* neutral: texture at full brightness */
        poly->x0 = (int16_t)(screen.vx - half); poly->y0 = (int16_t)(screen.vy - half);
        poly->x1 = (int16_t)(screen.vx + half); poly->y1 = (int16_t)(screen.vy - half);
        poly->x2 = (int16_t)(screen.vx - half); poly->y2 = (int16_t)(screen.vy + half);
        poly->x3 = (int16_t)(screen.vx + half); poly->y3 = (int16_t)(screen.vy + half);
        poly->u0 = ghit_u0; poly->v0 = ghit_v0;
        poly->u1 = ghit_u1; poly->v1 = ghit_v0;
        poly->u2 = ghit_u0; poly->v2 = ghit_v1;
        poly->u3 = ghit_u1; poly->v3 = ghit_v1;
        poly->clut  = ghit_clut;
        poly->tpage = ghit_tpage;
        addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
        ctx->next_packet += sizeof(POLY_FT4);
    }
}
