#ifndef ANZU_FX_H
#define ANZU_FX_H

#include <stdint.h>
#include <psxgte.h>
#include "render.h"

/* WHAT THE ANZU'S TWO STAGES SHARE besides the model (src/anzu_model.h): the body
   as something to hit and bump into, the fire, the shockwave, the health bar and
   some sums. Split out of src/anzu.c when the Enraged's fight was built: a second
   copy of any of it comes out of the Emergent's ~18 KB of spare heap. */

/* ---- Sums --------------------------------------------------------------------- */
int32_t anzu_isqrt(int32_t n);
/* (dx, dz) to a 4096 unit vector; returns its length, 0 if it had none. */
int32_t anzu_unit(int32_t dx, int32_t dz, int32_t *ux, int32_t *uz);
/* How far inside wall i's plane a point is. The cage is convex, so "inside every
   plane" is "inside the cage" - its own ANZU_CAGE_WALLS, not a pillar's. */
#define ANZU_CAGE_WALLS 8
int     anzu_cage_walls(void);
int32_t anzu_wall_gap(int i, int32_t x, int32_t z);
/* Turn *yaw toward the unit vector by at most `rate`; returns the cosine (4096ths)
   of what was left BEFORE the turn. */
int32_t anzu_turn(int32_t *yaw, int32_t ux, int32_t uz, int32_t rate);
/* Damage, the cry, and the game over. */
void    anzu_hurt_player(int dmg);

/* ---- The body, in parts ---------------------------------------------------------
   Part p is vertices vert[first[p] .. first[p + 1]) of the pose. The first `parts`
   can be hit; all `solid` of them push. ONE BODY AT A TIME: the boxes are cached,
   and the cache follows `serial`, which changes with the pose. */
#define ANZU_PARTS_MAX 5
typedef struct {
    const SVECTOR  *v;          /* its own space, facing -Z                   */
    uint32_t        serial;
    int32_t         x, y, z, yaw;
    const uint16_t *first, *vert;
    const int16_t  *radius;
    int             parts, solid;
    int             ghost;      /* the push-out is off                       */
    int             overhead;   /* it flies: only what is at their height pushes */
} AnzuBody;
/* Each part's middle on the ground and its height, in the world. */
extern int32_t anzu_px[ANZU_PARTS_MAX], anzu_pz[ANZU_PARTS_MAX],
               anzu_py0[ANZU_PARTS_MAX], anzu_py1[ANZU_PARTS_MAX];
void anzu_place_parts(const AnzuBody *b);
/* The player against any solid part, `slack` past the push-out's own circles, and
   at its height. */
int  anzu_touching(const AnzuBody *b, int32_t slack);

/* ---- The fire, additive and Gouraud ------------------------------------------------
   Wants the plain view matrix in the GTE. `segs` divides 24. */
extern int32_t anzu_fx_clock;       /* the owner's update ticks it */
void anzu_flame(RenderContext *ctx, int32_t x, int32_t y, int32_t z,
                int32_t core, int32_t edge, int32_t level, int segs, int32_t seed);
/* A puff of grey dust, made the same way. */
void anzu_dust(RenderContext *ctx, int32_t x, int32_t y, int32_t z,
               int32_t core, int32_t edge, int32_t level, int32_t seed);

/* ---- The shockwave ------------------------------------------------------------------ */
typedef struct {
    int16_t t;                      /* 0 = none                               */
    int16_t frames, start, radius;  /* from `start` out to `radius`           */
    int8_t  hit;
    int32_t x, z;
} AnzuWave;
/* One frame on; 1 on the frame its edge reaches the player, once. */
int  anzu_wave_tick(AnzuWave *w);
void anzu_wave_draw(RenderContext *ctx, const AnzuWave *w);

/* ---- The health bar: over (x, y, z), held on the screen. ---------------------------- */
void anzu_bar(RenderContext *ctx, int32_t x, int32_t y, int32_t z, int health, int full);

/* What the Anzu says, over its dark strip: one line, or two (b may be NULL).
   40 characters a line at most. */
void anzu_speech(RenderContext *ctx, const char *a, const char *b);
/* The whole screen toward white, 0..255. */
void anzu_white(RenderContext *ctx, int32_t level);
void anzu_black(RenderContext *ctx, int32_t level);     /* ...and toward black */

/* ---- For more of the same: packets a word at a time, several to one OT node. ---------- */
#define ANZU_GLOW_TPAGE  (0xE1000000u | getTPage(0, 1 /* ABR=1: additive */, 320, 0))
#define ANZU_GLOW_G3     (0x32u << 24)
#define ANZU_GLOW_G4     (0x3Au << 24)
#define ANZU_XY(x, y)    (((uint32_t)(x) & 0xFFFF) | (uint32_t)(y) << 16)
static inline void anzu_ot_link(uint32_t *ot, uint32_t *q, uint32_t words) {
    uint32_t link = *ot;
    q[0] = words << 24 | (link & 0x00FFFFFF);
    *ot  = (link & 0xFF000000) | ((uint32_t)q & 0x00FFFFFF);
}
uint32_t anzu_glow_level(int32_t r, int32_t g, int32_t b, int32_t level);

#endif
