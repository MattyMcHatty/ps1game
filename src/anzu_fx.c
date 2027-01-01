#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <inline_c.h>
#include "render.h"
#include "btn_glyph.h"     /* btn_prompt_draw - screen-space text */
#include "camera.h"
#include "collision.h"
#include "underworld_sky.h"/* UW_SKY_OT */
#include "crucifaxe.h"     /* SWING_RANGE, melee_damage */
#include "weapon.h"        /* weapon_aim_in_box */
#include "player.h"        /* player_hurt, game_over */
#include "sound.h"
#include "rabisu.h"        /* rbs_glow_pulse: the bosses' fire colours */
#include "title.h"         /* the two arenas' states, current_area */
#include "anzu.h"
#include "anzu_enraged.h"
#include "anzu_enlightened.h"
#include "anzu_fx.h"

/* See anzu_fx.h. Moved here from src/anzu.c, whose measurements the notes cite. */

int32_t anzu_fx_clock;

/* ---- Sums --------------------------------------------------------------------- */
int32_t anzu_isqrt(int32_t n) {
    int32_t r = 0, b = 1 << 30;
    while (b > n) b >>= 2;
    while (b) {
        if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}

/* (dx, dz) to a 4096 unit vector; returns its length, 0 if it had none. */
int32_t anzu_unit(int32_t dx, int32_t dz, int32_t *ux, int32_t *uz) {
    int32_t d = anzu_isqrt(dx * dx + dz * dz);
    if (d <= 0) return 0;
    *ux = (dx * 4096) / d;
    *uz = (dz * 4096) / d;
    return d;
}

/* Turn the yaw toward the unit vector (ux, uz) by at most `rate`, and return
   the cosine (4096ths) of what was left BEFORE the turn. No arctangent in
   this SDK: the cross product gives the side and, for a small error, the angle
   itself (4096 / 2pi = 652). */
int32_t anzu_turn(int32_t *yaw, int32_t ux, int32_t uz, int32_t rate) {
    int32_t fx = isin(*yaw), fz = icos(*yaw);
    int32_t sn = (ux * fz - uz * fx) >> 12;
    int32_t cs = (ux * fx + uz * fz) >> 12;
    if (cs <= 0 || sn > isin(rate) || sn < -isin(rate))
        *yaw += (sn < 0) ? -rate : rate;
    else
        *yaw += (sn * 652) / 4096;
    *yaw &= 4095;
    return cs;
}

/* How far inside wall i's plane a point is. The cage is convex, so "inside
   every plane" is "inside the cage". */
int32_t anzu_wall_gap(int i, int32_t x, int32_t z) {
    const Wall *w = &current_collision_room.walls[i];
    return ((x - w->x1) * w->nx + (z - w->z1) * w->nz) >> 12;
}

int anzu_cage_walls(void) {
    int n = current_collision_room.wall_count;
    return n < ANZU_CAGE_WALLS ? n : ANZU_CAGE_WALLS;
}

void anzu_hurt_player(int dmg) {
    player_hurt(dmg);
    sound_play(SFX_HURT);
    if (player_health <= 0) {
        player_health = 0;
        game_over     = 1;
        flash_timer   = 90;
        sound_play(SFX_DIE);
    }
}

/* ---- The body, in parts ------------------------------------------------------- */
int32_t anzu_px[ANZU_PARTS_MAX], anzu_pz[ANZU_PARTS_MAX],
        anzu_py0[ANZU_PARTS_MAX], anzu_py1[ANZU_PARTS_MAX];

/* What a weapon or the player can meet: whichever stage's arena this is. */
static const AnzuBody *here(void) {
    if (current_area == STATE_BIRD_CAGE)     return anzu_body();
    if (current_area == STATE_CAGED_PILLARS) return anzu_enraged_body();
    if (current_area == STATE_ANZU_SKY)      return anzu_enlightened_body();
    return NULL;
}
/* ...and can be hurt: the last two only at times. */
static const AnzuBody *target(void) {
    if (current_area == STATE_CAGED_PILLARS && !anzu_enraged_vulnerable()) return NULL;
    if (current_area == STATE_ANZU_SKY && !anzu_enlightened_vulnerable())  return NULL;
    return here();
}

/* The box measured in the body's own space once per pose, its middle placed
   whenever it moves. */
void anzu_place_parts(const AnzuBody *b) {
    static const SVECTOR *had_v;
    static uint32_t had;
    static int16_t lx[ANZU_PARTS_MAX], lz[ANZU_PARTS_MAX],
                   ly0[ANZU_PARTS_MAX], ly1[ANZU_PARTS_MAX];
    int32_t fx = isin(b->yaw), fz = icos(b->yaw);
    int i, k;
    if (had != b->serial || had_v != b->v) {
        had = b->serial; had_v = b->v;
        for (i = 0; i < b->solid; i++) {
            int32_t x0 = 32767, x1 = -32768, z0 = x0, z1 = x1, y0 = x0, y1 = x1;
            for (k = b->first[i]; k < b->first[i + 1]; k++) {
                const SVECTOR *q = &b->v[b->vert[k]];
                if (q->vx < x0) x0 = q->vx;
                if (q->vx > x1) x1 = q->vx;
                if (q->vy < y0) y0 = q->vy;
                if (q->vy > y1) y1 = q->vy;
                if (q->vz < z0) z0 = q->vz;
                if (q->vz > z1) z1 = q->vz;
            }
            lx[i]  = (int16_t)((x0 + x1) / 2);
            lz[i]  = (int16_t)((z0 + z1) / 2);
            ly0[i] = (int16_t)y0;
            ly1[i] = (int16_t)y1;
        }
    }
    for (i = 0; i < b->solid; i++) {
        anzu_px[i]  = b->x - ((lx[i] * fz + lz[i] * fx) >> 12);
        anzu_pz[i]  = b->z + ((lx[i] * fx - lz[i] * fz) >> 12);
        anzu_py0[i] = b->y + ly0[i];
        anzu_py1[i] = b->y + ly1[i];
    }
}

/* Is part i where a player with their eye at py stands? */
static int level_with(const AnzuBody *b, int i, int32_t py) {
    return !b->overhead ||
           (anzu_py1[i] > py - ANZU_HEAD_ROOM && anzu_py0[i] < py + GROUND_FLOOR_Y);
}

/* The push-out's own circles, so what stops the player is what hits them, plus a
   little for the rounding. */
int anzu_touching(const AnzuBody *b, int32_t slack) {
    int32_t px = player_x(), pz = player_z();
    int32_t ax = px - b->x, az = pz - b->z;
    int i;
    if (ax > 700 || ax < -700 || az > 700 || az < -700) return 0;
    anzu_place_parts(b);
    for (i = 0; i < b->solid; i++) {
        int32_t need = b->radius[i] + ANZ_COLLIDE_RADIUS + ANZ_PUSH_MARGIN + slack;
        int32_t dx = px - anzu_px[i], dz = pz - anzu_pz[i];
        if (dx * dx + dz * dz < need * need && level_with(b, i, player_y())) return 1;
    }
    return 0;
}

int anzu_part(int i, AnzuPart *p) {
    const AnzuBody *b = target();
    if (!b || i >= b->parts) return 0;
    int32_t sn = isin(cam_rot), cs = icos(cam_rot);
    int32_t fx = isin(b->yaw), fz = icos(b->yaw);
    int32_t r0 = 0x7FFFFFFF, r1 = -0x7FFFFFFF, d0 = r0, d1 = r1, y0 = r0, y1 = r1;
    for (int k = b->first[i]; k < b->first[i + 1]; k++) {
        const SVECTOR *q = &b->v[b->vert[k]];
        int32_t dx = -((q->vx * fz + q->vz * fx) >> 12), y = q->vy;
        int32_t dz = (q->vx * fx - q->vz * fz) >> 12;
        int32_t r = dx * cs - dz * sn, d = dx * sn + dz * cs;    /* across, along */
        if (r < r0) r0 = r;
        if (r > r1) r1 = r;
        if (d < d0) d0 = d;
        if (d > d1) d1 = d;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    r0 >>= 12; r1 >>= 12; d0 >>= 12; d1 >>= 12;
    int32_t r = (r0 + r1) / 2, d = (d0 + d1) / 2;
    p->x     = b->x + ((r * cs + d * sn) >> 12);
    p->z     = b->z + ((d * cs - r * sn) >> 12);
    p->cy    = b->y + (y0 + y1) / 2;
    p->hw    = ((r1 - r0) * (128 - ANZ_HIT_INSET)) >> 8;
    p->hh    = ((y1 - y0) * (128 - ANZ_HIT_INSET)) >> 8;
    p->front = (d1 - d0) / 2;
    return 1;
}

int anzu_aim_part(int32_t fx, int32_t fz, int32_t rx, int32_t ry,
                  int32_t range, AnzuPart *out) {
    int32_t best = 0x7FFFFFFF;
    for (int i = 0; i < ANZ_PARTS; i++) {
        AnzuPart p;
        int32_t depth;
        if (!anzu_part(i, &p)) break;       /* the Enraged has fewer */
        if (!weapon_aim_in_box(p.x, p.cy, p.z, p.hw, p.hh, fx, fz, rx, ry,
                               range, &depth) || depth >= best) continue;
        best = depth;
        /* To the near side ALONG THE LINE FROM THE EYE, the rectangle shrunk to
           match, so it covers the same pixels there and the caller's own test of
           it agrees with this one. Never past halfway to the camera. */
        int32_t keep = depth - (p.front < depth / 2 ? p.front : depth / 2);
        p.x  = cam_x + ((p.x  - cam_x) * keep) / depth;
        p.cy = cam_y + ((p.cy - cam_y) * keep) / depth;
        p.z  = cam_z + ((p.z  - cam_z) * keep) / depth;
        p.hw = (p.hw * keep) / depth;
        p.hh = (p.hh * keep) / depth;
        *out = p;
    }
    return best != 0x7FFFFFFF;
}

/* rabisus_collide's radial push, once per part and twice over, since leaving one
   circle can enter the next. No height gate: nothing here can be walked under.

   >>> THEN BACK INSIDE THE CAGE. <<< The wall test ran before this and only
   pushes from a wall's front, so a player shoved through the bars by the body
   would be out for good. The cage is convex: eight plane tests settle it. */
void anzu_collide(int32_t *px, int32_t *pz, int32_t radius) {
    const AnzuBody *b = here();
    int i, n;
    if (!b) return;
    int32_t ax = *px - b->x, az = *pz - b->z;
    if (!b->ghost && ax <= 700 && ax >= -700 && az <= 700 && az >= -700) {
        anzu_place_parts(b);
        for (n = 0; n < 2 * b->solid; n++) {
            i = n % b->solid;
            int32_t need = b->radius[i] + radius + ANZ_PUSH_MARGIN;
            int32_t dx = *px - anzu_px[i], dz = *pz - anzu_pz[i];
            if (dx >= need || -dx >= need || dz >= need || -dz >= need) continue;
            if (!level_with(b, i, cam_y)) continue;
            int32_t d = anzu_isqrt(dx * dx + dz * dz);
            if (d >= need) continue;
            if (d == 0) { *px = anzu_px[i] + need; continue; }
            *px = anzu_px[i] + (dx * need) / d;
            *pz = anzu_pz[i] + (dz * need) / d;
        }
    }
    for (i = 0; i < anzu_cage_walls(); i++) {
        int32_t in = ANZ_PLAYER_WALL - anzu_wall_gap(i, *px, *pz);
        if (in <= 0) continue;
        *px += (current_collision_room.walls[i].nx * in) / 4096;
        *pz += (current_collision_room.walls[i].nz * in) / 4096;
    }
}

/* EVERY weapon lands here with its own damage in swing units (src/anzu.h). */
void anzu_damage(int dmg) {
    if (dmg <= 0) return;
    if (current_area == STATE_CAGED_PILLARS) anzu_enraged_damage(dmg);
    /* THE ONE ENEMY SHARUR DOES NOT HURT MORE: one a hit, whatever hit it. */
    else if (current_area == STATE_ANZU_SKY) anzu_enlightened_damage();
    else                                     anzu_emergent_damage(dmg);
}

/* The axe: the gap to a part's SURFACE, the same circles the push uses
   (tools/ADDING_A_3D_ENEMY.txt STEP 7). */
int anzu_try_hit(void) {
    const AnzuBody *b = target();
    int i;
    if (!b) return 0;
    anzu_place_parts(b);
    for (i = 0; i < b->parts; i++) {
        int32_t dx = anzu_px[i] - cam_x, dz = anzu_pz[i] - cam_z;
        if (dx > 700 || dx < -700 || dz > 700 || dz < -700) continue;
        int32_t gh = anzu_isqrt(dx * dx + dz * dz) - b->radius[i], gv = 0;
        if (gh < 0) gh = 0;
        if (cam_y < anzu_py0[i]) gv = anzu_py0[i] - cam_y;
        if (cam_y > anzu_py1[i]) gv = cam_y - anzu_py1[i];
        if (gh + gv >= SWING_RANGE) continue;
        if (dx * isin(cam_rot) + dz * icos(cam_rot) <= 0) continue;
        anzu_damage(melee_damage);
        return 1;
    }
    return 0;
}

/* ---- The wave's going out ----------------------------------------------------- */
static int32_t wave_reach(const AnzuWave *w) {
    return w->start + ((w->radius - w->start) * w->t) / w->frames;
}

int anzu_wave_tick(AnzuWave *w) {
    if (w->t <= 0) return 0;
    if (++w->t > w->frames) { w->t = 0; return 0; }
    if (w->hit || game_over) return 0;
    int32_t dx = player_x() - w->x, dz = player_z() - w->z;
    int32_t d  = anzu_isqrt(dx * dx + dz * dz), reach = wave_reach(w);
    if (d > reach || d < reach - ANZ_WAVE_HIT_BAND) return 0;
    w->hit = 1;
    return 1;
}

/* ==== THE FIRE AND THE WAVE ====================================================
   Additive (ABR=1) and GOURAUD, so an edge can fade to black, which adds
   nothing: the bosses' fire (rbs_glow_pulse) without a hard outline. */
/* The unit circle, in the steps a flame's 8 or 12 points and the wave's 36
   need: the SDK's isin/icos are calls, and these were most of both draws. */
static int16_t circ24[25][2], circ36[ANZ_WAVE_SEGS + 1][2];     /* sin, cos */
static void circles_build(void) {
    int i;
    if (circ24[0][1]) return;
    for (i = 0; i <= 24; i++) {
        circ24[i][0] = (int16_t)isin((i * 4096) / 24);
        circ24[i][1] = (int16_t)icos((i * 4096) / 24);
    }
    for (i = 0; i <= ANZ_WAVE_SEGS; i++) {
        circ36[i][0] = (int16_t)isin((i * 4096) / ANZ_WAVE_SEGS);
        circ36[i][1] = (int16_t)icos((i * 4096) / ANZ_WAVE_SEGS);
    }
}

static uint32_t glow_rgb(int32_t clock, int32_t level) {
    uint8_t r, g, b;
    rbs_glow_pulse(clock, level, &r, &g, &b);
    return r | (uint32_t)g << 8 | (uint32_t)b << 16;
}

uint32_t anzu_glow_level(int32_t r, int32_t g, int32_t b, int32_t level) {
    return (uint32_t)((r * level) >> 8) | (uint32_t)((g * level) >> 8) << 8 |
           (uint32_t)((b * level) >> 8) << 16;
}

/* FIRE: a disc facing the camera at one point, hot in the middle, orange at
   `core` and out to nothing at `edge`, whose rim is tongues - each point of it
   on its own clock, the upper ones licking higher. No outline from any side.

   >>> ONE POINT PROJECTED, THE REST IS SCREEN ARITHMETIC. <<< It faces the
   camera, so it is a flat figure scaled by 256 / depth. Built as world quads
   through glow_quad first, the head's three cost the rush its frame rate (184
   frames in 186 took two vblanks). One blend-mode packet serves them all, for
   being one OT slot: added LAST, so drawn first. */
#define DUST_TAKE_TPAGE (0xE1000000u | getTPage(0, 2 /* ABR=2: B - F */, 320, 0))
static void puff(RenderContext *ctx, int32_t x, int32_t y, int32_t z,
                 int32_t core, int32_t edge, int segs, int32_t seed,
                 uint32_t hot, uint32_t mid, uint32_t tpage, int slow) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + segs * (sizeof(POLY_G3) + sizeof(POLY_G4)) + sizeof(DR_TPAGE)
        > buf_end) return;
    circles_build();

    SVECTOR at = { (int16_t)x, (int16_t)y, (int16_t)z, 0 };
    DVECTOR c;
    int32_t sz;
    gte_ldv0(&at);
    gte_rtps();
    gte_stsxy(&c);
    gte_stsz(&sz);
    if (sz < 64 || c.vx <= -600 || c.vx >= 600 || c.vy <= -600 || c.vy >= 600) return;
    int32_t otz = (sz >> 2) + 36;           /* just nearer than the body's 38 */
    if (otz <= SCENE_OT_MIN) otz = SCENE_OT_MIN;
    if (otz >= UW_SKY_OT) otz = UW_SKY_OT - 1;
    uint32_t *ot = &ctx->buffers[ctx->active_buffer].ot[otz];

    core = (core * 256) / sz;               /* gte_SetGeomScreen(256) */
    edge = (edge * 256) / sz;
    if (edge > 300) { core = (core * 300) / edge; edge = 300; }
    if (edge < 2) return;

    uint32_t  mid4 = mid | ANZU_GLOW_G4, hot3 = hot | ANZU_GLOW_G3, cc = ANZU_XY(c.vx, c.vy);
    uint32_t  in0 = 0, out0 = 0;
    uint32_t *q = (uint32_t *)ctx->next_packet;
    int32_t   low = edge - edge / 5;
    int s, step = 24 / segs;
    for (s = 0; s <= segs; s++) {
        int     k  = s == segs ? 0 : s;     /* the last closes on the first */
        int32_t sa = circ24[k * step][0], ca = circ24[k * step][1];
        int32_t fl = isin((((anzu_fx_clock * (150 + (k % 3) * 45)) >> slow) + k * 1337 + seed) & 4095);
        int32_t r  = low + (edge * fl) / 20480;                   /* 0.6 .. 1 */
        if (sa > 0) r += (edge * sa) / 10240;                     /* +0.4 up  */
        uint32_t in  = ANZU_XY(c.vx + ((ca * core) >> 12), c.vy - ((sa * core) >> 12));
        uint32_t out = ANZU_XY(c.vx + ((ca * r) >> 12),    c.vy - ((sa * r) >> 12));
        if (s > 0) {
            /* The hot wedge and the tongue outside it, one node. */
            q[1]  = hot3; q[2]  = cc;
            q[3]  = mid;  q[4]  = in0;
            q[5]  = mid;  q[6]  = in;
            q[7]  = mid4; q[8]  = in0;
            q[9]  = mid;  q[10] = in;
            q[11] = 0;    q[12] = out0;
            q[13] = 0;    q[14] = out;
            anzu_ot_link(ot, q, 14);
            q += 15;
        }
        in0 = in; out0 = out;
    }
    q[1] = tpage;
    anzu_ot_link(ot, q, 1);
    ctx->next_packet = (uint8_t *)(q + 2);
}

void anzu_flame(RenderContext *ctx, int32_t x, int32_t y, int32_t z,
                int32_t core, int32_t edge, int32_t level, int segs, int32_t seed) {
    puff(ctx, x, y, z, core, edge, segs, seed, anzu_glow_level(255, 190, 90, level),
         anzu_glow_level(210, 70, 8, level), ANZU_GLOW_TPAGE, 0);
}

/* The same in grey, its rim rolling at an eighth of the speed.

   >>> TWO PASSES: IT TAKES LIGHT AWAY (B - F), THEN ADDS THE GREY. <<< Added alone it
   was a white glow, brighter with every puff that overlapped, and bleached the pillar.
   It takes about two thirds of what it adds: as much or more, and the rims were soot.
   The taking is linked last, so it is drawn first. */
void anzu_dust(RenderContext *ctx, int32_t x, int32_t y, int32_t z,
               int32_t core, int32_t edge, int32_t level, int32_t seed) {
    puff(ctx, x, y, z, core, edge, 8, seed, anzu_glow_level(125, 118, 108, level),
         anzu_glow_level(95, 89, 81, level), ANZU_GLOW_TPAGE, 3);
    puff(ctx, x, y, z, core, edge, 8, seed, anzu_glow_level(88, 86, 82, level),
         anzu_glow_level(67, 65, 62, level), DUST_TAKE_TPAGE, 3);
}

/* THE WAVE: a band on the hay, bright at its leading edge, and a skirt standing
   on that edge - the part seen coming at eye level (Lamashtu's, Gouraud). Stops
   at the bars.

   Each of the ring's 37 spokes is ONE RTPT (inner edge, leading edge, top of
   the skirt), shared by the segments either side; and only the bars the wave
   has reached are tested. As two world quads a segment, projected and tested
   against all eight walls apiece, it took 45 hblanks. */
void anzu_wave_draw(RenderContext *ctx, const AnzuWave *w) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + ANZ_WAVE_SEGS * 20 * sizeof(uint32_t) > buf_end) return;
    circles_build();

    int32_t reach = wave_reach(w), inner = reach - ANZ_WAVE_BAND;
    if (inner < 0) inner = 0;
    int32_t lvl = 256 - (w->t * 170) / w->frames;
    uint32_t lead = glow_rgb(20, lvl), skirt = glow_rgb(26, (lvl * 220) >> 8);
    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    uint32_t *q  = (uint32_t *)ctx->next_packet;

    int near_wall[8], walls = 0, seg, i;
    for (i = 0; i < anzu_cage_walls(); i++)
        if (anzu_wall_gap(i, w->x, w->z) <= reach) near_wall[walls++] = i;

    SVECTOR  v[3];
    uint32_t xy[2][3];
    int32_t  sz[2][3];
    int      ok[2] = { 0, 0 };
    v[0].vy = v[1].vy = ANZ_FLOOR_Y - 4;
    v[2].vy = ANZ_FLOOR_Y - 4 - ANZ_WAVE_WALL_H;
    for (seg = 0; seg <= ANZ_WAVE_SEGS; seg++) {
        int       n = seg & 1, o = n ^ 1;
        uint32_t *a = xy[o], *b = xy[n], flg;
        int32_t   sn = circ36[seg][0], cs = circ36[seg][1];
        v[0].vx = (int16_t)(w->x + ((sn * inner) >> 12));
        v[0].vz = (int16_t)(w->z + ((cs * inner) >> 12));
        v[1].vx = v[2].vx = (int16_t)(w->x + ((sn * reach) >> 12));
        v[1].vz = v[2].vz = (int16_t)(w->z + ((cs * reach) >> 12));
        gte_ldv3c(v);
        gte_rtpt();
        gte_stsxy3c(b);
        gte_stsz3c(sz[n]);
        __asm__ volatile ("cfc2 %0, $31\n\tnop" : "=r"(flg));
        /* 18: behind the eye. 14/13: past the GPU's coordinates. */
        ok[n] = !(flg & ((1u << 18) | (1u << 14) | (1u << 13)));
        if (seg == 0 || !ok[0] || !ok[1]) continue;

        /* Off one side of the screen: nothing. */
        int32_t x0 = (int16_t)a[0], x1 = (int16_t)a[1], x2 = (int16_t)b[0], x3 = (int16_t)b[1];
        if (x0 < 0 && x1 < 0 && x2 < 0 && x3 < 0) continue;
        if (x0 >= SCREEN_XRES && x1 >= SCREEN_XRES && x2 >= SCREEN_XRES && x3 >= SCREEN_XRES) continue;

        if (walls) {
            int32_t mx = w->x + (((circ36[seg - 1][0] + sn) * reach) >> 13);
            int32_t mz = w->z + (((circ36[seg - 1][1] + cs) * reach) >> 13);
            for (i = 0; i < walls; i++) if (anzu_wall_gap(near_wall[i], mx, mz) < 0) break;
            if (i < walls) continue;
        }

        /* The mean depth / 4, as AVSZ4 has it, just nearer than the body's 38. */
        int32_t lz = sz[o][1] + sz[n][1];
        int32_t zb = ((sz[o][0] + sz[n][0] + lz) >> 4) + 36;
        int32_t zw = ((sz[o][2] + sz[n][2] + lz) >> 4) + 36;
        if (zb >= UW_SKY_OT) zb = UW_SKY_OT - 1;
        if (zw >= UW_SKY_OT) zw = UW_SKY_OT - 1;
        q[1] = ANZU_GLOW_TPAGE;
        q[2] = ANZU_GLOW_G4;      q[3] = a[0];
        q[4] = 0;            q[5] = b[0];
        q[6] = lead;         q[7] = a[1];
        q[8] = lead;         q[9] = b[1];
        anzu_ot_link(&ot[zb], q, 9);
        q += 10;
        q[1] = ANZU_GLOW_TPAGE;
        q[2] = ANZU_GLOW_G4;      q[3] = a[2];
        q[4] = 0;            q[5] = b[2];
        q[6] = skirt;        q[7] = a[1];
        q[8] = skirt;        q[9] = b[1];
        anzu_ot_link(&ot[zw], q, 9);
        q += 10;
    }
    ctx->next_packet = (uint8_t *)q;
}

/* THE HEALTH BAR, for a while after each hit: draw_rbs_bar's (src/rabisu.c),
   but over the HEAD. Up close the head's top is off the screen, so the bar stops at the top
   edge. Wants the plain view matrix. */
static void bar_tile(RenderContext *ctx, int x, int y, int w, int h,
                     uint32_t rgb, int slot) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(TILE) > buf_end) return;
    TILE *t = (TILE *)ctx->next_packet;
    *(uint32_t *)&t->r0 = rgb;
    setTile(t);
    setXY0(t, x, y);
    setWH(t, w, h);
    addPrim(&ctx->buffers[ctx->active_buffer].ot[slot], t);
    ctx->next_packet += sizeof(TILE);
}

void anzu_bar(RenderContext *ctx, int32_t x, int32_t y, int32_t z, int health, int full) {
    DVECTOR sv;
    int32_t sz;
    SVECTOR top = { (int16_t)x, (int16_t)(y - ANZ_BAR_CLEAR),
                    (int16_t)z, 0 };
    gte_ldv0(&top);
    gte_rtps();
    gte_stsxy(&sv);
    gte_stsz(&sz);
    if (sz == 0 || sv.vx <= -1023 || sv.vx >= 1023) return;
    int top_y = sv.vy < ANZ_BAR_TOP ? ANZ_BAR_TOP : sv.vy;
    int w = (health * 60) / full;
    /* The black edge is this room's: the red alone is lost on the red sky. */
    bar_tile(ctx, sv.vx - 31, top_y - 1, 62, 8, 0, SCENE_OT_MIN + 2);
    bar_tile(ctx, sv.vx - 30, top_y, 60, 6, 40 | 40 << 8 | 40 << 16, SCENE_OT_MIN + 1);
    if (w > 0) bar_tile(ctx, sv.vx - 30, top_y, w, 6, 200 | 20 << 8 | 20 << 16, SCENE_OT_MIN);
}

/* ---- What it says, and the screen going white: every stage's scenes ---- */
#define ABS_TEXT_Y0    194
#define ABS_TEXT_Y1    208
#define ABS_TEXT_OT      2
/* The strip behind them: the Wingscape tablet's (wings_tablet.c), SUBTRACTIVE
   and the width of the screen, so the letters read over the lit floor. */
#define ABS_BAND_Y     186
#define ABS_BAND_H      38
#define ABS_BAND        96
#define ABS_BAND_OT      6
#define WHITE_OT         2      /* over the room, under the credits' wash     */

void anzu_speech(RenderContext *ctx, const char *a, const char *b) {
    btn_prompt_draw(ctx, (SCREEN_XRES - (int)strlen(a) * 8) / 2,
                    b ? ABS_TEXT_Y0 : (ABS_TEXT_Y0 + ABS_TEXT_Y1) / 2, a, ABS_TEXT_OT);
    if (b) btn_prompt_draw(ctx, (SCREEN_XRES - (int)strlen(b) * 8) / 2, ABS_TEXT_Y1, b, ABS_TEXT_OT);

    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    if (ctx->next_packet + sizeof(TILE) + sizeof(DR_TPAGE) >
        ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH) return;
    TILE *t = (TILE *)ctx->next_packet;
    setTile(t);
    setSemiTrans(t, 1);
    setXY0(t, 0, ABS_BAND_Y);
    setWH(t, SCREEN_XRES, ABS_BAND_H);
    setRGB0(t, ABS_BAND, ABS_BAND, ABS_BAND);
    addPrim(&ot[ABS_BAND_OT], t);
    ctx->next_packet += sizeof(TILE);
    DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;   /* after the tile: LIFO */
    setDrawTPage(dp, 0, 0, getTPage(0, 2, 0, 0));  /* B - F */
    addPrim(&ot[ABS_BAND_OT], dp);
    ctx->next_packet += sizeof(DR_TPAGE);
}

static void wash(RenderContext *ctx, int32_t level, int abr) {
    if (level <= 0) return;
    /* src/descent_to_hell.c's: added over everything, and the credits' wash in the
       slot in front takes it away again. */
    if (ctx->next_packet + sizeof(TILE) + sizeof(DR_TPAGE) >
        ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH) return;
    uint32_t *ot = &ctx->buffers[ctx->active_buffer].ot[WHITE_OT];
    TILE *tl = (TILE *)ctx->next_packet;
    setTile(tl);
    setSemiTrans(tl, 1);
    setRGB0(tl, level, level, level);
    setXY0(tl, 0, 0);
    setWH(tl, SCREEN_XRES, SCREEN_YRES);
    addPrim(ot, tl);
    ctx->next_packet += sizeof(TILE);
    DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;    /* after the tile: LIFO */
    setDrawTPage(dp, 0, 0, getTPage(0, abr, 0, 0));
    addPrim(ot, dp);
    ctx->next_packet += sizeof(DR_TPAGE);
}

void anzu_white(RenderContext *ctx, int32_t level) { wash(ctx, level, 1); }   /* B + F */
void anzu_black(RenderContext *ctx, int32_t level) { wash(ctx, level, 2); }   /* B - F */
