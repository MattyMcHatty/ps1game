#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "tim_slots.h"
#include "underworld_sky.h"     /* UW_SKY_OT */
#include "cage_mesh.h"          /* cage_visible */
#include "anzu_fx.h"
#include "anzu_light.h"

/* See anzu_light.h. */

#define LT_NEAR       100       /* nearer than this a quad is cut             */
#define LT_CUT_Z       64       /* ...to here                                 */
/* >>> ...AND TO THIS FAR EITHER SIDE OF THE MIDDLE, WELL OFF THE SCREEN. <<< The GPU's
   limit is 1023 x 511 a primitive. As wide as that allows, a corner that is not cut
   keeps the GTE's own point, and so meets the uncut quad beside it exactly: cut at the
   screen's edge there was a bright line down every join. */
#define LT_CUT_X      480
#define LT_CUT_Y      240
#define LT_WHITE       60       /* no more, or the boss is lost behind it     */
#define LT_RED        200
#define LT_SEGS         4       /* a column's length: Gouraud is affine       */
#define LT_CORNERS ((LT_SEGS + 1) * 4)
#define LT_TAKE_TPAGE (0xE1000000u | getTPage(0, 2 /* ABR=2: B - F */, 320, 0))

static uint8_t add[3], take[3];         /* the colour, at full level          */

typedef struct { int32_t x, y, z, l; uint32_t xy; } Point;  /* in the camera's space;
                                   xy the GTE's, or 0 for one made here */

/* The depth's place in the ordering table; NULL when the frame's packets are full. */
static uint32_t *place(RenderContext *ctx, int32_t depth) {
    if (ctx->next_packet + 20 * 4 > ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH) return NULL;
    int32_t otz = (depth >> 2) + 36;
    if (otz < SCENE_OT_MIN) otz = SCENE_OT_MIN;
    if (otz >= UW_SKY_OT)   otz = UW_SKY_OT - 1;
    return &ctx->buffers[ctx->active_buffer].ot[otz];
}

/* Three or four corners in the GPU's order, each at its own level. */
static void emit(RenderContext *ctx, int32_t depth, const uint32_t *xy, const int32_t *l, int n) {
    uint32_t *q  = (uint32_t *)ctx->next_packet;
    uint32_t *ot = place(ctx, depth);
    if (!ot) return;
    uint32_t code = n == 4 ? ANZU_GLOW_G4 : ANZU_GLOW_G3;
    int pass, k;
    /* Added is linked first, so it is drawn last. */
    for (pass = 0; pass < 2; pass++) {
        const uint8_t *c = pass ? take : add;
        if (!(c[0] | c[1] | c[2])) continue;
        int32_t  was = -1;
        uint32_t rgb = 0;
        q[1] = pass ? LT_TAKE_TPAGE : ANZU_GLOW_TPAGE;
        for (k = 0; k < n; k++) {
            if (l[k] != was) { was = l[k]; rgb = anzu_glow_level(c[0], c[1], c[2], was); }
            q[2 + k * 2] = rgb | (k ? 0 : code);
            q[3 + k * 2] = xy[k];
        }
        anzu_ot_link(ot, q, 1 + n * 2);
        q += 2 + n * 2;
    }
    ctx->next_packet = (uint8_t *)q;
}

/* >>> THE SAME, FOR A QUAD OF THE COLUMNS THAT NEEDS NO CUTTING, WHICH IS MOST OF
   THEM. <<< Its two colours are worked out once a frame, not once a corner: one for the
   first two corners, the "2"s for the others. Half the cost of emit(). */
typedef struct { uint32_t add, add2, take, take2; } Paint;

static void emit_flat(RenderContext *ctx, int32_t depth, uint32_t a, uint32_t b, uint32_t c,
                      uint32_t d, const Paint *p) {
    uint32_t *q  = (uint32_t *)ctx->next_packet;
    uint32_t *ot = place(ctx, depth);
    if (!ot) return;
    q[1] = ANZU_GLOW_TPAGE;
    q[2] = p->add | ANZU_GLOW_G4;
    q[3] = a;
    q[4] = p->add;
    q[5] = b;
    q[6] = p->add2;
    q[7] = c;
    q[8] = p->add2;
    q[9] = d;
    anzu_ot_link(ot, q, 9);
    q += 10;
    if (p->take) {
        q[1] = LT_TAKE_TPAGE;
        q[2] = p->take | ANZU_GLOW_G4;
        q[3] = a;
        q[4] = p->take;
        q[5] = b;
        q[6] = p->take2;
        q[7] = c;
        q[8] = p->take2;
        q[9] = d;
        anzu_ot_link(ot, q, 9);
        q += 10;
    }
    ctx->next_packet = (uint8_t *)q;
}

/* How far inside edge i of the picture a point is. */
static int32_t inside(const Point *p, int i) {
    switch (i) {
    case 0:  return (p->z - LT_CUT_Z) * 256;
    case 1:  return p->z * LT_CUT_X + p->x * 256;
    case 2:  return p->z * LT_CUT_X - p->x * 256;
    case 3:  return p->z * LT_CUT_Y + p->y * 256;
    default: return p->z * LT_CUT_Y - p->y * 256;
    }
}

/* `view` is in the GTE, as it is for everything here. */
static void cut_quad(RenderContext *ctx, const SVECTOR *const v[4],
                     const uint32_t *sxy, const int32_t *sz, const int32_t *l) {
    static const uint8_t round_it[4] = { 0, 1, 3, 2 };
    /* The corners are never copied: each cut passes on a list of them. */
    Point pool[4 + 10], *made = pool + 4;
    const Point *a[10], *b[10], **p = a, **o = b;
    int n = 4, i, k, all = 31, any = 0;
    for (k = 0; k < 4; k++) {
        const SVECTOR *w = v[round_it[k]];
        VECTOR e;
        int out = 0;
        gte_ldv0(w);
        gte_rtv0tr();
        gte_stlvnl(&e);
        Point *c = &pool[k];
        c->x = e.vx;
        c->y = e.vy;
        c->z = e.vz;
        for (i = 0; i < 5; i++) if (inside(c, i) < 0) out |= 1 << i;
        c->l  = l[round_it[k]];
        c->xy = sz[round_it[k]] >= LT_NEAR ? sxy[round_it[k]] : 0;
        p[k]  = c;
        all &= out;
        any |= out;
    }
    if (all) return;                    /* all of it past one edge */
    for (i = 0; i < 5; i++) {
        /* Cutting never takes a point past an edge that no corner was past. */
        if (!(any >> i & 1)) continue;
        const Point *u = p[n - 1];
        int32_t d0 = inside(u, i);
        int c = 0;
        for (k = 0; k < n; k++) {
            const Point *w = p[k];
            int32_t d1 = inside(w, i);
            if ((d0 < 0) != (d1 < 0)) {
                /* Always from the end that stays: the quad beside this one comes
                   along the same edge the other way, and must land on the same point. */
                const Point *g = d0 < 0 ? w : u, *h = d0 < 0 ? u : w;
                int32_t dg = d0 < 0 ? d1 : d0, f = (d0 < 0 ? d1 - d0 : d0 - d1) >> 4;
                f = f ? ((dg >> 4) << 12) / f : 0;
                made->x  = g->x + (((h->x - g->x) * f) >> 12);
                made->y  = g->y + (((h->y - g->y) * f) >> 12);
                made->z  = g->z + (((h->z - g->z) * f) >> 12);
                made->l  = g->l + (((h->l - g->l) * f) >> 12);
                made->xy = 0;
                o[c++] = made++;
            }
            if (d1 >= 0) o[c++] = w;
            u = w; d0 = d1;
        }
        if (c < 3) return;
        n = c;
        const Point **s = p; p = o; o = s;
    }
    uint32_t xy[10];
    int32_t  depth = 0;
    for (k = 0; k < n; k++) {
        const Point *c = p[k];
        int32_t z = c->z > 32 ? c->z : 32;
        xy[k] = c->xy ? c->xy : ANZU_XY(SCREEN_XRES / 2 + (c->x * 256) / z, SCREEN_YRES / 2 + (c->y * 256) / z);
        depth += c->z;
    }
    depth /= n;
    /* Four corners at a time, the last three when they are odd. */
    for (k = 1; k + 1 < n; k += 2) {
        int four = k + 2 < n;
        uint32_t t[4] = { xy[0], xy[k], 0, 0 };
        int32_t  e[4] = { p[0]->l, p[k]->l, 0, 0 };
        t[2] = four ? xy[k + 2]   : xy[k + 1];
        e[2] = four ? p[k + 2]->l : p[k + 1]->l;
        if (four) { t[3] = xy[k + 1]; e[3] = p[k + 1]->l; }
        emit(ctx, depth, t, e, 3 + four);
    }
}

/* One quad whose corners the GTE has seen. A depth of 0 is behind the eye. */
static void quad(RenderContext *ctx, const SVECTOR *v, const uint32_t *sxy,
                 const int32_t *sz, int i0, int i1, int i2, int i3, const int32_t *l,
                 const Paint *paint) {
    const int ix[4] = { i0, i1, i2, i3 };
    int32_t x0 = 32767, x1 = -32768, y0 = x0, y1 = x1, z0 = 0x7FFFFFFF, z1 = 0;
    uint32_t xy[4];
    int k;
    for (k = 0; k < 4; k++) {
        int32_t x = (int16_t)sxy[ix[k]], y = (int16_t)(sxy[ix[k]] >> 16), z = sz[ix[k]];
        xy[k] = sxy[ix[k]];
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
        if (z < z0) z0 = z;
        if (z > z1) z1 = z;
    }
    if (z1 < LT_CUT_Z) return;
    if (z0 >= LT_NEAR) {
        if (x1 < 0 || x0 >= SCREEN_XRES || y1 < 0 || y0 >= SCREEN_YRES) return;
        if (x0 > SCREEN_XRES / 2 - LT_CUT_X && x1 < SCREEN_XRES / 2 + LT_CUT_X &&
            y0 > SCREEN_YRES / 2 - LT_CUT_Y && y1 < SCREEN_YRES / 2 + LT_CUT_Y) {
            int32_t depth = (sz[i0] + sz[i1] + sz[i2] + sz[i3]) >> 2;
            if (paint) emit_flat(ctx, depth, xy[0], xy[1], xy[2], xy[3], paint);
            else       emit(ctx, depth, xy, l, 4);
            return;
        }
    }
    const SVECTOR *const c[4] = { &v[i0], &v[i1], &v[i2], &v[i3] };
    const int32_t d[4] = { sz[i0], sz[i1], sz[i2], sz[i3] };
    cut_quad(ctx, c, xy, d, l);
}

static void project(const SVECTOR *v, uint32_t *sxy, int32_t *sz, int n) {
    int i;
    for (i = 0; i < n; i += 3) {
        gte_ldv3c(&v[i]);
        gte_rtpt();
        gte_stsxy3c(&sxy[i]);
        gte_stsz3c(&sz[i]);
    }
}

void anzu_light_boxes(RenderContext *ctx, const LightBox *b, int n,
                      int32_t height, int32_t level, int32_t red) {
    /* Room for the last triple to run over. */
    static SVECTOR  v[LT_CORNERS + 2];
    static uint32_t sxy[LT_CORNERS + 2];
    static int32_t  sz[LT_CORNERS + 2];
    int32_t rest = LT_WHITE - ((LT_WHITE + LT_RED) * red) / 256;    /* added, then taken */
    if (level <= 0 || height <= 0) return;
    add[0]  = (uint8_t)(LT_WHITE + ((LT_RED - LT_WHITE) * red) / 256);
    add[1]  = add[2]  = (uint8_t)(rest > 0 ? rest : 0);
    take[0] = 0;
    take[1] = take[2] = (uint8_t)(rest < 0 ? -rest : 0);

    const int32_t wall[4] = { level, level, 0, 0 };
    const int32_t foot[4] = { level * 3 / 4, level * 3 / 4, level * 3 / 4, level * 3 / 4 };
    const Paint side  = { anzu_glow_level(add[0], add[1], add[2], level), 0,
                          anzu_glow_level(take[0], take[1], take[2], level), 0 };
    const uint32_t under = anzu_glow_level(add[0], add[1], add[2], foot[0]);
    const uint32_t gone  = anzu_glow_level(take[0], take[1], take[2], foot[0]);
    const Paint floor = { under, under, gone, gone };
    for (; n > 0; n--, b++) {
        int along_z = b->z1 - b->z0 > b->x1 - b->x0;
        int segs = along_z || b->x1 - b->x0 > b->z1 - b->z0 ? LT_SEGS : 1;
        if (segs == 1 && !cage_visible((b->x0 + b->x1) >> 1, (b->z0 + b->z1) >> 1, -height, 0,
                                       ((b->x1 - b->x0) * 3) >> 2)) continue;
        /* The long way is `a`, across it `c`. */
        int32_t a0 = along_z ? b->z0 : b->x0, a1 = along_z ? b->z1 : b->x1;
        int32_t c0 = along_z ? b->x0 : b->z0, c1 = along_z ? b->x1 : b->z1;
        int32_t ea = along_z ? cam_z : cam_x, ec = along_z ? cam_x : cam_z;
        int in = ea > a0 && ea < a1 && ec > c0 && ec < c1;
        int s, k;
        for (s = 0; s <= segs; s++)
            for (k = 0; k < 4; k++) {               /* near foot, far foot, near top, far top */
                SVECTOR *w = &v[s * 4 + k];
                int32_t at = a0 + ((a1 - a0) * s) / segs, ac = k & 1 ? c1 : c0;
                w->vx = (int16_t)(along_z ? ac : at);
                w->vz = (int16_t)(along_z ? at : ac);
                w->vy = (int16_t)(k & 2 ? -height : 0);
            }
        project(v, sxy, sz, (segs + 1) * 4);
        /* Every corner off one side of the picture, or behind it: none of it shows. */
        int off = 15;
        for (k = 0; k < (segs + 1) * 4 && off; k++) {
            int32_t sx = (int16_t)sxy[k], sy = (int16_t)(sxy[k] >> 16);
            off &= sz[k] < LT_CUT_Z ? 1 :
                   sz[k] < LT_NEAR  ? 0 : (sx < 0 ? 2 : sx >= SCREEN_XRES ? 4 : 0) | (sy >= SCREEN_YRES ? 8 : 0);
        }
        if (off) continue;
        for (s = 0; s < segs; s++) {
            int i = s * 4, j = i + 4;
            if (in || ec <= c0) quad(ctx, v, sxy, sz, i, j, i + 2, j + 2, wall, &side);
            if (in || ec >= c1) quad(ctx, v, sxy, sz, i + 1, j + 1, i + 3, j + 3, wall, &side);
            quad(ctx, v, sxy, sz, i, j, i + 1, j + 1, foot, &floor);
        }
        s = segs * 4;
        if (in || ea <= a0) quad(ctx, v, sxy, sz, 0, 1, 2, 3, wall, &side);
        if (in || ea >= a1) quad(ctx, v, sxy, sz, s, s + 1, s + 2, s + 3, wall, &side);
    }
}

void anzu_light_fire(RenderContext *ctx, int32_t x, int32_t y, int32_t z,
                     int32_t core, int32_t edge, int32_t level, int32_t seed) {
    static const int8_t ring[9][2] = { { 64, 0 }, { 45, 45 }, { 0, 64 }, { -45, 45 }, { -64, 0 },
                                       { -45, -45 }, { 0, -64 }, { 45, -45 }, { 64, 0 } };
    static const uint8_t dark[3] = { 0, 130, 255 };
    const SVECTOR at = { (int16_t)x, (int16_t)y, (int16_t)z, 0 };
    const int32_t l[3] = { level, 0, 0 };
    DVECTOR c;
    int32_t sz, r, k;
    anzu_flame(ctx, x, y, z, core, edge, level, 8, seed);
    gte_ldv0(&at);
    gte_rtps();
    gte_stsxy(&c);
    gte_stsz(&sz);
    if (sz < 64 || c.vx <= -600 || c.vx >= 600 || c.vy <= -600 || c.vy >= 600) return;
    r = (edge * 256) / sz;              /* the flame's own sizes, and its slot */
    if (r > 300) r = 300;
    for (k = 0; k < 3; k++) { add[k] = 0; take[k] = dark[k]; }
    for (k = 0; k < 8; k++) {
        const uint32_t xy[3] = { ANZU_XY(c.vx, c.vy),
            ANZU_XY(c.vx + ((ring[k][0] * r) >> 6),     c.vy + ((ring[k][1] * r) >> 6)),
            ANZU_XY(c.vx + ((ring[k + 1][0] * r) >> 6), c.vy + ((ring[k + 1][1] * r) >> 6)) };
        emit(ctx, sz, xy, l, 3);
    }
}

/* ---- The Tablet ------------------------------------------------------------------- */
void anzu_light_tail(RenderContext *ctx, const SVECTOR *p, int n,
                     int32_t half) {
    static const uint8_t in[3] = { 40, 255, 70 }, out[3] = { 170, 0, 170 };
    SVECTOR  v[6];
    uint32_t sxy[6];
    int32_t  sz[6], l0 = 256;
    int i, k;
    for (k = 0; k < 3; k++) { add[k] = in[k]; take[k] = out[k]; }
    for (i = 0; i < n; i++) {
        int32_t l1 = (256 * (n - 1 - i)) / (n - 1), h = (half * (n - i)) / n;
        for (k = 0; k < 3; k++) {
            v[3 + k] = p[i];
            v[3 + k].vy = (int16_t)(p[i].vy + (k - 1) * h);
        }
        project(&v[3], &sxy[3], &sz[3], 3);
        if (i) {
            const int32_t up[4] = { 0, 0, l0, l1 }, low[4] = { l0, l1, 0, 0 };
            quad(ctx, v, sxy, sz, 0, 3, 1, 4, up, NULL);
            quad(ctx, v, sxy, sz, 1, 4, 2, 5, low, NULL);
        }
        for (k = 0; k < 3; k++) { v[k] = v[3 + k]; sxy[k] = sxy[3 + k]; sz[k] = sz[3 + k]; }
        l0 = l1;
    }
}

void anzu_light_tablet(RenderContext *ctx, const SVECTOR *p, int32_t half,
                       int32_t turn, int32_t roll) {
    DVECTOR c;
    int32_t sz;
    gte_ldv0(p);
    gte_rtps();
    gte_stsxy(&c);
    gte_stsz(&sz);
    if (sz < 48 || c.vx <= -700 || c.vx >= 1000 || c.vy <= -700 || c.vy >= 900) return;
    if (ctx->next_packet + sizeof(POLY_FT4) >
        ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH) return;
    half = (half * 256) / sz;
    if (half > 170) half = 170;
    int32_t w  = (half * icos(turn & 4095)) >> 12;
    int32_t cs = icos(roll & 4095), sn = isin(roll & 4095);
    int32_t wx = (w * cs) >> 12, wy = (w * sn) >> 12;               /* its right ...  */
    int32_t hx = -((half * sn) >> 12), hy = (half * cs) >> 12;      /* ... and down   */
    int32_t otz = (sz >> 2) + 36;
    if (otz < SCENE_OT_MIN) otz = SCENE_OT_MIN;
    if (otz >= UW_SKY_OT)   otz = UW_SKY_OT - 1;
    POLY_FT4 *f = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(f);
    setRGB0(f, 128, 128, 128);
    setXY4(f, c.vx - wx - hx, c.vy - wy - hy, c.vx + wx - hx, c.vy + wy - hy,
              c.vx - wx + hx, c.vy - wy + hy, c.vx + wx + hx, c.vy + wy + hy);
    setUV4(f, 0, 64, 63, 64, 0, 127, 63, 127);      /* its 64 x 64 at Voff 64 */
    f->tpage = TIM_TPAGE_TBLTDST;
    f->clut  = TIM_CLUT_TBLTDST;
    addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], f);
    ctx->next_packet += sizeof(POLY_FT4);
}
