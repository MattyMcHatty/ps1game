#ifndef ANZU_MODEL_H
#define ANZU_MODEL_H

#include <stdint.h>
#include <psxgte.h>
#include <psxgpu.h>
#include "render.h"

/* THE ANZU'S BODIES: loading and drawing one, shared by src/anzu.c (the
   Emergent), src/anzu_enraged.c and src/anzu_enlightened.c. A mesh of flat textured TRIANGLES in one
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
/* The reader all three stages load through: exact-size malloc,
   NULL rather than a read over the stack. Between a begin and an end, in
   STATE_LOADING only. */
void  anzu_read_begin(void);
void *anzu_read_file(const char *name);
void  anzu_read_end(void);

/* ---- A CLIP: PVA3 (pack32 in tools/export_anzu.py), as it is read. A vertex is one
   word, x 11 bits | y 11 | z 10, each less its lo. NULL if it is not this mesh's or
   will not fit; free() it. ---- */
typedef struct {
    char     magic[4];
    uint16_t n_verts, n_frames, fps, pad;
    int16_t  lo[4];
    uint32_t v[1];
} AnzuClip3;
AnzuClip3 *anzu_clip_load(const AnzuModel *m, const char *file);
/* Frame f of it, dropped by dy, into the pose; the bind pose when p is NULL. */
void anzu_clip_pose(const AnzuModel *m, const AnzuClip3 *p, int f, int32_t dy);

/* The body's own space, facing -Z, straight to the camera's: standing at (x, y, z)
   and turned to `yaw`. The caller puts `view` back when it is done. */
void anzu_model_matrix(const MATRIX *view, int32_t x, int32_t y, int32_t z, int32_t yaw);
/* With the body's matrix in the GTE. `code` is the packed colour and the GP0
   command; bit k of `two_sided` keeps triangle k from behind (NULL: none). */
void anzu_model_draw(RenderContext *ctx, const AnzuModel *m, uint32_t code,
                     const uint32_t *two_sided);
/* The draw's first half alone, for a glow with no body under it: its matrix in the GTE. */
void anzu_model_project(const AnzuModel *m);
/* LIGHT ON TOP OF THE LAST DRAW: the same triangles again, flat and additive, in one
   colour. White is a white silhouette. From the frame's packet buffer (20 bytes a
   triangle seen); it stops when that is full.
   `two_sided` NULL: exactly what anzu_model_draw kept this frame, for a third of the time. */
void anzu_model_glow(RenderContext *ctx, const AnzuModel *m, uint32_t rgb,
                     const uint32_t *two_sided);

#endif
