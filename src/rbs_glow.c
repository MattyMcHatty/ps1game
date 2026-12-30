#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "rabisu.h"

/* Always in RAM, unlike the boss they were written for (src/rabisu.c): Asag, Lamashtu,
   the Golems, the Anzu and the Seal use them too. */

static int32_t isqrt32(int32_t v) {
    if (v <= 0) return 0;
    int32_t x = v, last;
    if (x > 1 << 16) x = 1 << 16;
    do { last = x; x = (x + v / x) >> 1; } while (x < last);
    return last;
}

/* ===========================================================================
 * SHARED ADDITIVE-GLOW HELPERS
 * ===========================================================================
 * See the block comment in rabisu.h. Everything the encounter and the boss's
 * attacks light up goes through these, so the reveal, the beam and the death
 * cannot drift into looking like three different effects.
 *
 * The blend is ABR=1, additive, and the DR_TPAGE that selects it is added to
 * the SAME OT bucket immediately AFTER its poly — the OT is LIFO, so "after"
 * is what puts it in front. Same pattern as lightswitch_puzzle.c's ls_quad,
 * which this is descended from. */

int32_t rbs_glow_clock = 0;

/* White -> orange -> red -> white, one leg per RBS_PULSE_STEP frames. */
static const uint8_t RBS_PULSE_RGB[3][3] = {
    { 255, 250, 235 },   /* white  */
    { 255, 145,  30 },   /* orange */
    { 255,  35,  10 },   /* red    */
};
#define RBS_PULSE_STEP        26

void rbs_glow_pulse(int32_t clock, int32_t level,
                    uint8_t *r, uint8_t *g, uint8_t *b) {
    if (clock < 0) clock = -clock;
    if (level < 0) level = 0;
    if (level > 256) level = 256;
    int32_t leg = (clock / RBS_PULSE_STEP) % 3;
    int32_t f   = ((clock % RBS_PULSE_STEP) * 256) / RBS_PULSE_STEP;
    const uint8_t *a = RBS_PULSE_RGB[leg];
    const uint8_t *c = RBS_PULSE_RGB[(leg + 1) % 3];
    int32_t rr = (a[0] * (256 - f) + c[0] * f) >> 8;
    int32_t gg = (a[1] * (256 - f) + c[1] * f) >> 8;
    int32_t bb = (a[2] * (256 - f) + c[2] * f) >> 8;
    *r = (uint8_t)((rr * level) >> 8);
    *g = (uint8_t)((gg * level) >> 8);
    *b = (uint8_t)((bb * level) >> 8);
}

/* The body of rbs_glow_quad, plus an optional BACKFACE CULL.
 *
 * >>> CULLING AN ADDITIVE QUAD IS NOT FREE THE WAY CULLING A SOLID ONE IS. <<<
 * A solid back face is hidden by the front face and costs only fill. An
 * ADDITIVE one is not hidden by anything — it adds through whatever is in front
 * of it — so dropping it genuinely removes light from the picture. It is
 * therefore an option here rather than something done everywhere, and the
 * caller that takes it PAYS FOR IT IN BRIGHTNESS: see RBS_SHAFT_LEVEL.
 *
 * It is worth it for one shape only: a CLOSED BOX of additive walls, which is
 * what a light shaft is. Every camera sees two of its four walls from in front
 * and two from behind, and the sum through the middle is the same whether it is
 * two walls at level L or four at level L/2 — so the cull halves the pixels for
 * a look that one constant restores. The pool quad and the glow-point rings are
 * NOT closed boxes and must never take it; they would simply disappear when
 * viewed from the wrong side. */
static void rbs_glow_quad_ex(RenderContext *ctx, const SVECTOR v[4],
                             uint8_t r, uint8_t g, uint8_t b, int cull) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(POLY_F4) + sizeof(DR_TPAGE) > buf_end) return;

    DVECTOR sv[4];
    int32_t sz[4], otz, nclip;
    int k;

    gte_ldv3(&v[0], &v[1], &v[2]);
    gte_rtpt();
    gte_stsxy3c(sv);
    gte_stsz4c(sz);
    if (cull) {
        gte_nclip();
        gte_stopz(&nclip);
        if (nclip <= 0) return;
    }
    gte_ldv0(&v[3]);
    gte_rtps();
    gte_stsxy(&sv[3]);
    gte_stsz(&sz[3]);
    if (sz[1] == 0 || sz[2] == 0 || sz[3] == 0) return;

    for (k = 0; k < 4; k++)
        if (sv[k].vx <= -1023 || sv[k].vx >= 1023 ||
            sv[k].vy <= -1023 || sv[k].vy >= 1023) return;

    gte_avsz4();
    gte_stotz(&otz);
    if (otz <= SCENE_OT_MIN) return;
    otz += 40;   /* the room mesh's own bias, so a wall in front still occludes */
    if (otz >= OT_LENGTH - 1) otz = OT_LENGTH - 2;

    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;

    POLY_F4 *p = (POLY_F4 *)ctx->next_packet;
    setPolyF4(p);
    setSemiTrans(p, 1);
    setRGB0(p, r, g, b);
    p->x0 = sv[0].vx; p->y0 = sv[0].vy;
    p->x1 = sv[1].vx; p->y1 = sv[1].vy;
    p->x2 = sv[2].vx; p->y2 = sv[2].vy;
    p->x3 = sv[3].vx; p->y3 = sv[3].vy;
    addPrim(&ot[otz], p);
    ctx->next_packet += sizeof(POLY_F4);

    DR_TPAGE *tp = (DR_TPAGE *)ctx->next_packet;
    setDrawTPage(tp, 0, 0, getTPage(0, 1 /* ABR=1: additive */, 320, 0));
    addPrim(&ot[otz], tp);
    ctx->next_packet += sizeof(DR_TPAGE);
}

/* The public one: never culled, because every other user of it — the pool, the
   light beam's burning path, the shockwave's band and skirt — is a single
   surface rather than a closed volume. */
void rbs_glow_quad(RenderContext *ctx, const SVECTOR v[4],
                   uint8_t r, uint8_t g, uint8_t b) {
    rbs_glow_quad_ex(ctx, v, r, g, b, 0);
}

#define RBS_GLOW_WORLD       230   /* world half-size of the outermost square */
#define RBS_GLOW_RINGS         3

void rbs_glow_point(RenderContext *ctx, const VECTOR *at, int32_t bright,
                    int32_t clock) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    SVECTOR pt;
    pt.vx = (int16_t)at->vx; pt.vy = (int16_t)at->vy; pt.vz = (int16_t)at->vz;
    pt.pad = 0;

    DVECTOR sv;
    int32_t sz;
    gte_ldv0(&pt);
    gte_rtps();
    gte_stsxy(&sv);
    gte_stsz(&sz);
    if (sz == 0) return;
    if (sv.vx <= -1023 || sv.vx >= 1023 || sv.vy <= -1023 || sv.vy >= 1023) return;

    int32_t dx = at->vx - cam_x, dy = at->vy - cam_y, dz = at->vz - cam_z;
    int32_t dist = isqrt32(dx * dx + dy * dy + dz * dz);
    if (dist < 64) dist = 64;

    int32_t otz = sz >> 2;
    if (otz <= SCENE_OT_MIN) otz = SCENE_OT_MIN;
    if (otz >= OT_LENGTH - 1) otz = OT_LENGTH - 2;

    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;

    int ring;
    for (ring = 0; ring < RBS_GLOW_RINGS; ring++) {
        if (ctx->next_packet + sizeof(POLY_F4) + sizeof(DR_TPAGE) > buf_end) return;

        /* Outermost ring is full width and dimmest; each step in halves the
           square and raises the level, so the three add up to a soft falloff
           with a hot core. */
        int32_t world_half = RBS_GLOW_WORLD >> ring;
        int32_t half = (world_half * 256) / dist;   /* gte_SetGeomScreen(256) */
        if (half < 1)   half = 1;
        if (half > 400) half = 400;

        uint8_t r, g, b;
        rbs_glow_pulse(clock + ring * 5, (bright * (60 + ring * 70)) >> 8,
                       &r, &g, &b);

        POLY_F4 *p = (POLY_F4 *)ctx->next_packet;
        setPolyF4(p);
        setSemiTrans(p, 1);
        setRGB0(p, r, g, b);
        p->x0 = (int16_t)(sv.vx - half); p->y0 = (int16_t)(sv.vy - half);
        p->x1 = (int16_t)(sv.vx + half); p->y1 = (int16_t)(sv.vy - half);
        p->x2 = (int16_t)(sv.vx - half); p->y2 = (int16_t)(sv.vy + half);
        p->x3 = (int16_t)(sv.vx + half); p->y3 = (int16_t)(sv.vy + half);
        addPrim(&ot[otz], p);
        ctx->next_packet += sizeof(POLY_F4);

        DR_TPAGE *tp = (DR_TPAGE *)ctx->next_packet;
        setDrawTPage(tp, 0, 0, getTPage(0, 1 /* ABR=1: additive */, 320, 0));
        addPrim(&ot[otz], tp);
        ctx->next_packet += sizeof(DR_TPAGE);
    }
}

/* Brightness split between the pool on the ground and the shaft above it. The
   shaft is faint because twelve of them overlap during the reveal and would
   otherwise white out the middle of the garden. */
/* >>> DOUBLED WHEN THE SHAFT'S BACK WALLS WERE CULLED. <<< It was 60 while all
   four walls of the box were drawn, so the middle of a beam summed two of them.
   Two walls at 120 sum to the same 240 through the middle; what changes is only
   the silhouette edges, where a single wall is now seen at 120 rather than 60.
   Judged the better trade: the reveal is the one moment in the fight that is
   FILL-bound (twelve beams x four walls x three bands = 144 overlapping
   semi-transparent quads, plus twelve bright pools), and this halves the
   shaft's share of it.
   >>> IF THE BEAMS EVER LOOK WRONG, CHANGE THIS NUMBER, NOT THE CULL. <<< The
   two are a pair: restore the cull to 0 in rbs_glow_pillar and this goes back
   to 60. The runbook's ceiling still applies — keep it well under the pool's
   210, or twelve overlapping beams white out the middle of the arena. */
#define RBS_SHAFT_LEVEL      120
#define RBS_SHAFT_H          900   /* how far up the beam reaches               */
#define RBS_SHAFT_FLARE      150   /* how far out each corner is pushed at the top */
#define RBS_SHAFT_SEGS         3

void rbs_glow_pillar(RenderContext *ctx, int32_t x0, int32_t x1,
                     int32_t z0, int32_t z1, int32_t floor_y,
                     int32_t bright, int32_t clock) {
    uint8_t r, g, b;
    SVECTOR v[4];
    int k;
    for (k = 0; k < 4; k++) v[k].pad = 0;

    /* --- The pool, 4 above the surface so it never z-fights the floor poly --- */
    rbs_glow_pulse(clock, (bright * RBS_POOL_LEVEL) >> 8, &r, &g, &b);
    v[0].vx = (int16_t)x0; v[0].vy = (int16_t)(floor_y - 4); v[0].vz = (int16_t)z0;
    v[1].vx = (int16_t)x1; v[1].vy = (int16_t)(floor_y - 4); v[1].vz = (int16_t)z0;
    v[2].vx = (int16_t)x0; v[2].vy = (int16_t)(floor_y - 4); v[2].vz = (int16_t)z1;
    v[3].vx = (int16_t)x1; v[3].vy = (int16_t)(floor_y - 4); v[3].vz = (int16_t)z1;
    rbs_glow_quad(ctx, v, r, g, b);

    /* --- The shaft: four walls, FLARING as it rises so the beam widens out of
           the poly it is pouring from. Banded along its length both so no
           single quad can blow past the GTE's +/-1023 screen clamp and so the
           brightness can fall off with height — a beam lit evenly top to
           bottom looks like a solid box, and the point is that its source is
           the ground. --- */
    {
        const int32_t cx[4] = { x0, x1, x1, x0 };
        const int32_t cz[4] = { z0, z0, z1, z1 };
        const int32_t mx = (x0 + x1) / 2, mz = (z0 + z1) / 2;
        int s, t;
        for (t = 0; t < RBS_SHAFT_SEGS; t++) {
            int32_t e0 = t, e1 = t + 1;
            int32_t y0 = floor_y - (RBS_SHAFT_H * e0) / RBS_SHAFT_SEGS;
            int32_t y1 = floor_y - (RBS_SHAFT_H * e1) / RBS_SHAFT_SEGS;
            int32_t o0 = (RBS_SHAFT_FLARE * e0) / RBS_SHAFT_SEGS;
            int32_t o1 = (RBS_SHAFT_FLARE * e1) / RBS_SHAFT_SEGS;

            int32_t drop = 256 - (170 * e0) / RBS_SHAFT_SEGS;
            rbs_glow_pulse(clock, (((bright * RBS_SHAFT_LEVEL) >> 8) * drop) >> 8,
                           &r, &g, &b);

            for (s = 0; s < 4; s++) {
                int n = (s + 1) & 3;
                /* Away from the centre, not toward it: this is light coming
                   OUT of the ground, and which end of a cone is wide is the
                   whole read. */
                #define PUSHX(c, o) ((c) + ((mx - (c)) > 0 ? -(o) : (o)))
                #define PUSHZ(c, o) ((c) + ((mz - (c)) > 0 ? -(o) : (o)))
                v[0].vx = (int16_t)PUSHX(cx[s], o0); v[0].vz = (int16_t)PUSHZ(cz[s], o0); v[0].vy = (int16_t)y0;
                v[1].vx = (int16_t)PUSHX(cx[n], o0); v[1].vz = (int16_t)PUSHZ(cz[n], o0); v[1].vy = (int16_t)y0;
                v[2].vx = (int16_t)PUSHX(cx[s], o1); v[2].vz = (int16_t)PUSHZ(cz[s], o1); v[2].vy = (int16_t)y1;
                v[3].vx = (int16_t)PUSHX(cx[n], o1); v[3].vz = (int16_t)PUSHZ(cz[n], o1); v[3].vy = (int16_t)y1;
                #undef PUSHX
                #undef PUSHZ
                /* CULLED: this is a closed box, so two of these four walls face
                   away from any camera. See rbs_glow_quad_ex. */
                rbs_glow_quad_ex(ctx, v, r, g, b, 1);
            }
        }
    }
}
