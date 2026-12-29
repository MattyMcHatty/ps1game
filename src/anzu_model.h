#ifndef ANZU_MODEL_H
#define ANZU_MODEL_H

#include <stdint.h>
#include <psxgte.h>
#include <psxgpu.h>
#include "render.h"

/* THE ANZU'S TWO BODIES: loading and drawing one, shared by src/anzu.c (the
   Emergent) and src/anzu_enraged.c. A mesh of flat textured TRIANGLES in one
   colour, which is what the tools/export_anzu*.py bakes write.

   >>> THE MESH FILE IS NOT KEPT. <<< Everything the draw needs - one packet a
   triangle for each frame buffer, the vertex indices, the bind pose - is built
   from it at load, and the 21 KB file handed back. Holding it too left the
   Emergent's last clip 1.5 KB from being refused (Dec 2026).

   THE DRAW projects every vertex ONCE, three at a time, and a triangle writes
   only its colour, its three points and its OT link (src/anzu.c's measured
   path, tools/DIAGNOSING_FRAME_RATE.txt STEP 3J). */
typedef struct {
    void     *block;            /* one allocation for all of it; NULL = none  */
    int       nv, nt, n3;       /* n3: nv rounded up to a multiple of 3       */
    SVECTOR  *pose;             /* n3 long: what is drawn, the owner's to fill */
    SVECTOR  *bind;             /* nv long: the mesh's own vertices           */
    uint32_t *xy;               /* each vertex on screen ...                  */
    int32_t  *z;                /* ... and its depth, 0 = unusable            */
    POLY_FT3 *set[2];
    uint16_t *idx;
} AnzuModel;

/* STATE_LOADING, between anzu_read_begin() and _end() (src/anzu.h). 0, holding
   nothing, if it will not fit or is not such a mesh. The pose starts as the
   bind pose. The packets are additive when a draw's code sets the STP bit. */
int  anzu_model_load(AnzuModel *m, const char *file, uint16_t tpage, uint16_t clut);
void anzu_model_free(AnzuModel *m);         /* idempotent */
/* With the body's matrix in the GTE. `code` is the packed colour and the GP0
   command; bit k of `two_sided` keeps triangle k from behind (NULL: none). */
void anzu_model_draw(RenderContext *ctx, const AnzuModel *m, uint32_t code,
                     const uint32_t *two_sided);

#endif
