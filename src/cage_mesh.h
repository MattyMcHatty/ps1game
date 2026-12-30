#ifndef CAGE_MESH_H
#define CAGE_MESH_H

#include <stdint.h>
#include <smd/smd.h>
#include "render.h"

/* =========================================================================
   THE CAGE'S DRAW LOOP - shared by the Anzu fight's two arenas, and since
   Dec 2026 by the CHAMBER OF DESTINY and SHARUR'S TRIAL
   =========================================================================
   The BIRD CAGE (src/bird_cage.c) and CAGED PILLARS (src/caged_pillars.c) are
   the same octagon in different art, so they share one tuned loop: the cell
   cull, the per-prim answers packed into cull_boxes, the shade table, packets
   written a word at a time. One room's mesh is bound at a time.

   ANY ROOM MAY USE IT whose mesh is ALL TEXTURED and ALL 128,128,128 (every
   smxlink export is), with at most CAGE_MESH_PRIMS prims and 8 textures.

   A look is the room's fog and how lit the room is. `light` scales everything
   the mesh draws, fog included, from 256 (as made) to 0 (nothing drawn): how
   an arena fades to and from black without a full-screen tile. The room must
   scale its clear colour to match. */
typedef struct {
    int16_t near_d, far_d;      /* Manhattan; far is also the cull distance    */
    uint8_t r, g, b;            /* the fog, and the room's clear colour        */
    int16_t light;              /* 0..256                                      */
} CageLook;

/* Room entry, after room_data_bind(): builds the cull tables. NULL is safe.
   `tpage`/`clut` are the room's own tables, n_tex long and kept by pointer. */
void cage_mesh_bind(SMD *smd, int n_tex, const uint16_t *tpage, const uint16_t *clut);
/* A fog ceiling per primitive, in the MESH's order: 255 = none, 0 = not drawn,
   else the most of its own colour it may keep (Sharur's Trial's south-west
   section). Copied, straight after the bind; `use` turns it on for the draws
   that follow, and a bind turns it off. */
void cage_mesh_set_caps(const uint8_t *caps);
void cage_mesh_use_caps(int use);
/* With the view matrix in the GTE. */
void cage_mesh_draw(RenderContext *ctx, const CageLook *look);

/* ---- For whatever stands in it, by the mesh's own rules: ---------------------
   the behind and side culls on one upright cylinder (0 = nothing of it can be on
   screen); how clear of the fog a point is, 256..0; a colour through the fog
   and the light, packed. */
int      cage_visible(int32_t x, int32_t z, int32_t y_lo, int32_t y_hi, int32_t radius);
int32_t  cage_clear(const CageLook *l, int32_t x, int32_t z);
uint32_t cage_rgb(const CageLook *l, int32_t r, int32_t g, int32_t b, int32_t clear);

#endif
