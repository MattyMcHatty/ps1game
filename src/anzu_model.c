#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "cdaudio.h"            /* the bracket around the entry-time reads */
#include "gte_matrix.h"
#include "underworld_sky.h"     /* UW_SKY_OT */
#include "anzu_fx.h"
#include "anzu_model.h"

/* See anzu_model.h. */

/* ---- read_file, src/lamashtu.c's (itself src/asag.c's): exact-size buffer,
   the tail sector through one shared scratch, and the $sp guard - a read that
   would cross the stack is REFUSED, and the Anzu stands in its bind pose (or,
   for the mesh, is not drawn) rather than the room going black. Read the notes
   in src/asag.c before changing it. */
#define ANZ_STACK_MARGIN 2048
static uint8_t *tail_scratch;

void anzu_read_begin(void) {
    cdaudio_suspend();
    tail_scratch = (uint8_t *)malloc(2048);
}

void anzu_read_end(void) {
    if (tail_scratch) { free(tail_scratch); tail_scratch = NULL; }
    cdaudio_resume();
}

void *anzu_read_file(const char *name) {
    CdlFILE file;
    if (!CdSearchFile(&file, (char *)name)) return NULL;
    int size  = (int)file.size;
    if (size <= 0) return NULL;
    int whole = size / 2048;
    int tail  = size - whole * 2048;
    int alloc = (size + 3) & ~3;

    if (tail > 0 && !tail_scratch) return NULL;

    void *buf = malloc(alloc);
    if (!buf) return NULL;

    uint32_t sp;
    __asm__ volatile("move %0, $sp" : "=r"(sp));
    if ((uint32_t)buf + (uint32_t)alloc + ANZ_STACK_MARGIN > sp) {
        free(buf);
        return NULL;
    }

    if (whole > 0) {
        CdControl(CdlSetloc, &file.pos, NULL);
        CdRead(whole, (uint32_t *)buf, CdlModeSpeed);
        CdReadSync(0, NULL);
    }
    if (tail > 0) {
        CdlLOC pos;
        CdIntToPos(CdPosToInt(&file.pos) + whole, &pos);
        CdControl(CdlSetloc, &pos, NULL);
        CdRead(1, (uint32_t *)tail_scratch, CdlModeSpeed);
        CdReadSync(0, NULL);
        memcpy((uint8_t *)buf + whole * 2048, tail_scratch, tail);
    }
    return buf;
}

int anzu_model_load(AnzuModel *m, const char *file, uint16_t tpage, uint16_t clut) {
    memset(m, 0, sizeof *m);
    /* >>> READ TWICE, SO THE FILE ENDS UP ABOVE WHAT IS BUILT FROM IT. <<< The
       first read is for its size; the block then takes its place at the bottom
       of the heap, the second goes in after it, and freeing THAT leaves the room
       on top, in one piece, for the clips. */
    void *buf = anzu_read_file(file);
    SMD  *smd = buf ? smdInitData(buf) : NULL;
    if (!smd) return 0;
    int nv = smd->n_verts, nt = smd->n_prims, n3 = (nv + 2) / 3 * 3, k, b;
    free(buf);

    int size = 2 * nt * sizeof(POLY_FT3) + (n3 + nv) * sizeof(SVECTOR) + n3 * 8 +
               nt * 3 * sizeof(uint16_t);
    uint8_t *p = (uint8_t *)malloc(size);
    uint32_t sp;
    __asm__ volatile("move %0, $sp" : "=r"(sp));
    if (!p) return 0;
    if ((uint32_t)p + size + 2048 > sp) { free(p); return 0; }  /* the stack's */
    buf = anzu_read_file(file);
    smd = buf ? smdInitData(buf) : NULL;
    if (!smd) { free(p); return 0; }

    m->block  = p;
    m->nv = nv; m->nt = nt; m->n3 = n3;
    m->set[0] = (POLY_FT3 *)p;
    m->set[1] = m->set[0] + nt;
    m->pose   = (SVECTOR *)(m->set[1] + nt);
    m->bind   = m->pose + n3;
    m->xy     = (uint32_t *)(m->bind + nv);
    m->z      = (int32_t *)(m->xy + n3);
    m->idx    = (uint16_t *)(m->z + n3);
    memcpy(m->bind, smd->p_verts, nv * sizeof(SVECTOR));
    memset(m->pose, 0, n3 * sizeof(SVECTOR));
    memcpy(m->pose, smd->p_verts, nv * sizeof(SVECTOR));

    const uint8_t *q = (const uint8_t *)smd->p_prims;
    for (k = 0; k < nt; k++) {
        const SMD_PRI_TYPE *pt = (const SMD_PRI_TYPE *)q;
        const uint16_t *vi = (const uint16_t *)(q + 4);
        const uint8_t  *uv = q + 20;
        if (pt->type >= 2 || pt->c_type || !pt->texture) break;
        for (b = 0; b < 3; b++) m->idx[k * 3 + b] = vi[b];
        for (b = 0; b < 2; b++) {
            POLY_FT3 *f = &m->set[b][k];
            setPolyFT3(f);
            f->u0 = uv[0]; f->v0 = uv[1];
            f->u1 = uv[2]; f->v1 = uv[3];
            f->u2 = uv[4]; f->v2 = uv[5];
            f->tpage = tpage | getTPage(0, 1, 0, 0);
            f->clut  = clut;
            f->pad   = 0;
        }
        q += pt->len;
    }
    free(buf);
    if (k < nt) { anzu_model_free(m); return 0; }
    return 1;
}

void anzu_model_free(AnzuModel *m) {
    if (m->block) free(m->block);
    memset(m, 0, sizeof *m);
}

AnzuClip3 *anzu_clip_load(const AnzuModel *m, const char *file) {
    AnzuClip3 *p = (AnzuClip3 *)anzu_read_file(file);
    if (p && (p->magic[0] != 'P' || p->magic[3] != '3' ||
              p->n_verts != m->nv || p->n_frames == 0)) { free(p); p = NULL; }
    return p;
}

void anzu_clip_pose(const AnzuModel *m, const AnzuClip3 *p, int f, int32_t dy) {
    SVECTOR *d = m->pose;
    int i, nv = m->nv;
    if (!p) {
        for (i = 0; i < nv; i++) {
            d[i] = m->bind[i];
            d[i].vy = (int16_t)(d[i].vy + dy);
        }
        return;
    }
    const uint32_t *s = p->v + f * nv;
    int32_t x = p->lo[0], y = p->lo[1] + dy, z = p->lo[2];
    for (i = 0; i < nv; i++, d++) {
        uint32_t w = *s++;
        d->vx = (int16_t)(x + (int32_t)(w & 2047));
        d->vy = (int16_t)(y + (int32_t)((w >> 11) & 2047));
        d->vz = (int16_t)(z + (int32_t)(w >> 22));
    }
}

/* src/anzu.c's, with a height. */
void anzu_model_matrix(const MATRIX *view, int32_t x, int32_t y, int32_t z, int32_t yaw) {
    MATRIX  m;
    int32_t fx = isin(yaw), fz = icos(yaw);
    int i;
    for (i = 0; i < 3; i++) {
        int32_t a = view->m[i][0], b = view->m[i][1], c = view->m[i][2];
        m.m[i][0] = (int16_t)((c * fx - a * fz) >> 12);
        m.m[i][1] = view->m[i][1];
        m.m[i][2] = (int16_t)(-(a * fx + c * fz) >> 12);
        m.t[i]    = view->t[i] + ((a * x + b * y + c * z) >> 12);
    }
    gte_load_matrix(&m);
}

void anzu_model_project(const AnzuModel *m) {
    /* >>> EVERY VERTEX PROJECTED ONCE, NOT ONCE PER TRIANGLE THAT USES IT. <<<
       A vertex past the +-1023 guard, or with no depth, gets z 0, which the
       triangle loop drops. AND THAT TEST ONLY ON A TRIPLE THE GTE SAYS
       OVERFLOWED: RTPT raises FLAG bits 14/13 when any of its three points
       leaves the range, and a separate pass over all of them measured 9
       hblanks, twice the projection itself. */
    {
        const SVECTOR *s3 = m->pose;
        uint32_t *xy = m->xy;
        int32_t  *zz = m->z;
        int v, j, n3 = m->n3;
        for (v = 0; v < n3; v += 3, s3 += 3, xy += 3, zz += 3) {
            uint32_t flg;
            gte_ldv3c(s3);
            gte_rtpt();
            gte_stsxy3c(xy);
            gte_stsz3c(zz);
            __asm__ volatile ("cfc2 %0, $31\n\tnop" : "=r"(flg));
            if (flg & ((1u << 14) | (1u << 13))) {
                DVECTOR *d = (DVECTOR *)xy;
                for (j = 0; j < 3; j++)
                    if (d[j].vx <= -1023 || d[j].vx >= 1023 ||
                        d[j].vy <= -1023 || d[j].vy >= 1023) zz[j] = 0;
            }
        }
    }
}

void anzu_model_draw(RenderContext *ctx, const AnzuModel *m, uint32_t code,
                     const uint32_t *two_sided) {
    anzu_model_project(m);

    /* These packets live outside the frame's packet buffer, so the perf meter's
       B/p does not count them. */
    uint32_t       *ot  = ctx->buffers[ctx->active_buffer].ot;
    uint32_t       *q   = (uint32_t *)m->set[ctx->active_buffer];
    const uint16_t *ix  = m->idx;
    const uint32_t *sxy = m->xy;
    const int32_t  *szz = m->z;
    int k, n = m->nt;
    for (k = 0; k < n; k++, q += 8, ix += 3) {
        int i0 = ix[0], i1 = ix[1], i2 = ix[2];
        uint32_t xy0 = sxy[i0], xy1 = sxy[i1], xy2 = sxy[i2];
        int32_t nclip, otz;
        q[1] = 0;                       /* dropped, unless it gets to the end */
        gte_ldsxy3(xy0, xy1, xy2);
        gte_nclip();
        gte_stopz(&nclip);
        if (nclip <= 0 && (nclip == 0 || !two_sided ||
                           !(two_sided[k >> 5] >> (k & 31) & 1))) continue;
        int32_t z0 = szz[i0], z1 = szz[i1], z2 = szz[i2];
        if (z0 == 0 || z1 == 0 || z2 == 0) continue;
        gte_ldsz3(z0, z1, z2);
        gte_avsz3();
        gte_stotz(&otz);
        if (otz <= 0) continue;
        otz += 38;   /* two nearer than the room's +40: Asag's tie-break */
        if (otz >= UW_SKY_OT) otz = UW_SKY_OT - 1;
        q[1] = code;
        q[2] = xy0;
        q[4] = xy1;
        q[6] = xy2;
        uint32_t link = ot[otz];
        q[0]    = (7u << 24) | (link & 0x00FFFFFF);
        ot[otz] = (link & 0xFF000000) | ((uint32_t)q & 0x00FFFFFF);
    }
}

void anzu_model_glow(RenderContext *ctx, const AnzuModel *m, uint32_t rgb,
                     const uint32_t *two_sided) {
    uint32_t *q    = (uint32_t *)ctx->next_packet;
    uint32_t *qend = (uint32_t *)(ctx->buffers[ctx->active_buffer].buffer +
                                  BUFFER_LENGTH - 16 * sizeof(uint32_t));
    /* One node, nearer than all of the body: additive, so the order in it is
       nothing, and one blend mode (linked last, so met first) does for all. */
    uint32_t *ot   = &ctx->buffers[ctx->active_buffer].ot[SCENE_OT_MIN + 4];
    const uint16_t *ix = m->idx;
    int k, n = m->nt;
    if (!two_sided) {
        /* The same triangles the draw has just kept, out of its own packets: no test
           made twice. */
        const uint32_t *p = (const uint32_t *)m->set[ctx->active_buffer];
        rgb |= 0x22u << 24;
        for (k = 0; k < n && q < qend; k++, p += 8) {
            if (!p[1]) continue;
            q[1] = rgb;
            q[2] = p[2];
            q[3] = p[4];
            q[4] = p[6];
            anzu_ot_link(ot, q, 4);
            q += 5;
        }
        n = 0;
    }
    for (k = 0; k < n && q < qend; k++, ix += 3) {
        uint32_t xy0 = m->xy[ix[0]], xy1 = m->xy[ix[1]], xy2 = m->xy[ix[2]];
        int32_t nclip;
        if (!m->z[ix[0]] || !m->z[ix[1]] || !m->z[ix[2]]) continue;
        gte_ldsxy3(xy0, xy1, xy2);
        gte_nclip();
        gte_stopz(&nclip);
        if (nclip <= 0 && (nclip == 0 || !(two_sided[k >> 5] >> (k & 31) & 1))) continue;
        q[1] = rgb | (0x22u << 24);
        q[2] = xy0;
        q[3] = xy1;
        q[4] = xy2;
        anzu_ot_link(ot, q, 4);
        q += 5;
    }
    q[1] = ANZU_GLOW_TPAGE;
    anzu_ot_link(ot, q, 1);
    ctx->next_packet = (uint8_t *)(q + 2);
}
