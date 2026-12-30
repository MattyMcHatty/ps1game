#ifndef ANZU_LIGHT_H
#define ANZU_LIGHT_H

#include <stdint.h>
#include <psxgte.h>
#include "render.h"

/* THE ANZU ENLIGHTENED'S LIGHT: the boxes of it that climb out of the arena, and the
   Tablet of Destinies with its tail, at the end.

   >>> TWO PASSES, NOT ONE. <<< This arena's background is a BRIGHT sky, and light that is
   only added to it cannot be red or green: red on that blue comes out pink. So a colour
   is laid down as what it takes away (B - F) and then what it adds (B + F). White takes
   nothing away and stays one pass.

   >>> CLIPPED, BECAUSE THE PLAYER STANDS IN IT. <<< A wall of light with a corner behind
   the eye, or past what the GPU will draw, is cut to the picture in view space first
   (src/anzu_light.c); every other goes straight through the GTE.

   All of it wants the plain view matrix in the GTE, and leaves it there. */
typedef struct { int16_t x0, z0, x1, z1; } LightBox;

/* Up from the floor (y 0), brightest at the foot and nothing at `height`. `level` 0..256;
   `red` 0 is white, 256 red. From outside, a box's near walls and its floor; from inside,
   all of it. */
void anzu_light_boxes(RenderContext *ctx, const LightBox *b, int n,
                      int32_t height, int32_t level, int32_t red);

/* anzu_flame, with the blue taken out from under it first: over this sky it would
   otherwise be pink. */
void anzu_light_fire(RenderContext *ctx, int32_t x, int32_t y, int32_t z,
                     int32_t core, int32_t edge, int32_t level, int32_t seed);

/* A green ribbon through p[0] (the bright end) .. p[n - 1], `half` tall there. */
void anzu_light_tail(RenderContext *ctx, const SVECTOR *p, int n,
                     int32_t half);

/* The Tablet of Destinies at p, facing the camera: `turn` spins it about its own upright
   and `roll` in the plane of the picture. */
void anzu_light_tablet(RenderContext *ctx, const SVECTOR *p, int32_t half,
                       int32_t turn, int32_t roll);

#endif
