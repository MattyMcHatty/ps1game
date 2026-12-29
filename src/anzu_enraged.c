#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include "render.h"
#include "camera.h"
#include "texmgr.h"
#include "title.h"              /* STATE_CAGED_PILLARS, current_area */
#include "tim_slots.h"
#include "gte_matrix.h"
#include "anzu_model.h"
#include "anzu.h"               /* anzu_read_file */
#include "anzu_enraged.h"
#include "anzu_enraged_nocull.h"

/* See anzu_enraged.h. */

static int       anr_tex = -1;
static AnzuModel body;
static int       model_loaded;

static int32_t anr_yaw, level;

/* ---- The clips (anzu_enraged.h) ------------------------------------------------- */
typedef enum { ANR_CLIP_IDLE = 0, ANR_CLIP_DIVE, ANR_CLIP_OUT, ANR_CLIP_COUNT } AnrClip;
static const char *const clip_file[ANR_CLIP_COUNT] = {
    "\\TEXUNDW\\ANREIDLE.PVA;1", "\\TEXUNDW\\ANREDIVE.PVA;1", "\\TEXUNDW\\ANREOUT.PVA;1",
};
typedef struct {                    /* the PVA3 file, as it is read */
    char     magic[4];
    uint16_t n_verts, n_frames, fps, pad;
    int16_t  lo[4];
    uint32_t v[1];                  /* x 11 bits | y 11 | z 10, each less its lo */
} Pva3;
static Pva3 *clips[ANR_CLIP_COUNT]; /* NULL: absent, and it shows its bind pose */
static int   pose_key = -1;         /* what body.pose holds: clip << 8 | frame */

/* All three, one after another. A segment is first..last inclusive, backwards when
   first > last. Every join is between neighbouring frames of a movement: frame 0 of
   each clip is the same pose, and a loop's last frame leads to its first. */
static const struct { int8_t clip, first, last, times; } show[] = {
    { ANR_CLIP_IDLE,  0, 13, 3 },
    { ANR_CLIP_DIVE,  0, 10, 1 }, { ANR_CLIP_DIVE, 11, 18, 4 }, { ANR_CLIP_DIVE, 11, 1, 1 },
    { ANR_CLIP_OUT,   0,  6, 1 }, { ANR_CLIP_OUT,   7, 18, 3 }, { ANR_CLIP_OUT,   7, 1, 1 },
};
#define ANR_SEGS ((int)(sizeof show / sizeof show[0]))
static int seg, times, frame, tick, performing;

/* A clip that is not this mesh's, or will not fit, is left out. */
static void load_clip(int c) {
    Pva3 *p = (Pva3 *)anzu_read_file(clip_file[c]);
    if (p && (p->magic[0] != 'P' || p->magic[3] != '3' ||
              p->n_verts != body.nv || p->n_frames == 0)) { free(p); p = NULL; }
    clips[c] = p;
}

void anzu_enraged_load_model(void) {
    if (model_loaded) return;
    anzu_read_begin();
    /* The no-cull bits are for the mesh they were made from, and no other. */
    if (anzu_model_load(&body, "\\TEXUNDW\\ANZUENRG.SMD;1",
                        TIM_TPAGE_ANZUENRG, TIM_CLUT_ANZUENRG) &&
        body.nt != ANR_NOCULL_PRIMS) anzu_model_free(&body);
    pose_key = -1;
    if (body.block)
        for (int c = 0; c < ANR_CLIP_COUNT; c++) load_clip(c);
    anzu_read_end();
    model_loaded = 1;
}

void anzu_enraged_free_model(void) {
    anzu_model_free(&body);
    for (int c = 0; c < ANR_CLIP_COUNT; c++) {
        if (clips[c]) free(clips[c]);
        clips[c] = NULL;
    }
    pose_key = -1;
    model_loaded = 0;
}

void anzu_enraged_load_assets(void) {
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    anr_tex = texmgr_register("\\TEXUNDW\\ANZUENRG.TIM;1");
}

void anzu_enraged_upload_texture(void) {
    if (anr_tex >= 0) texmgr_upload(anr_tex);
}

void anzu_enraged_reset(void) {
    anr_yaw = ANR_YAW;
    level   = 0;
    seg = times = frame = tick = performing = 0;
}

void anzu_enraged_show(int32_t l) { level = l; }

void anzu_enraged_perform(int on) { performing = on; times = 0; }

void anzu_enraged_update(void) {
    if (++tick < ANR_TICKS) return;
    tick = 0;
    if (frame != show[seg].last) {
        frame += show[seg].first <= show[seg].last ? 1 : -1;
        return;
    }
    /* Round again, or on to the next: the idle holds until it is to perform. */
    if (++times >= show[seg].times && (performing || seg != 0)) {
        times = 0;
        if (++seg >= ANR_SEGS) seg = 0;
    }
    frame = show[seg].first;
}

/* This clip frame into body.pose, once for as long as it is up. */
static void build_pose(void) {
    const Pva3 *p = clips[show[seg].clip];
    int f   = p && frame < p->n_frames ? frame : 0;
    int key = p ? (show[seg].clip << 8) | f : -2;
    int i, nv = body.nv;
    SVECTOR *d = body.pose;
    if (key == pose_key) return;
    pose_key = key;
    if (!p) {
        for (i = 0; i < nv; i++) d[i] = body.bind[i];
        return;
    }
    const uint32_t *s = p->v + f * nv;
    int32_t x = p->lo[0], y = p->lo[1], z = p->lo[2];
    for (i = 0; i < nv; i++, d++) {
        uint32_t w = *s++;
        d->vx = (int16_t)(x + (int32_t)(w & 2047));
        d->vy = (int16_t)(y + (int32_t)((w >> 11) & 2047));
        d->vz = (int16_t)(z + (int32_t)(w >> 22));
    }
}

/* The body's own space straight to the camera's: src/anzu.c's, with a height. */
static void load_body_matrix(const MATRIX *view, int32_t y) {
    MATRIX  m;
    int32_t fx = isin(anr_yaw), fz = icos(anr_yaw);
    int i;
    for (i = 0; i < 3; i++) {
        int32_t a = view->m[i][0], b = view->m[i][1], c = view->m[i][2];
        m.m[i][0] = (int16_t)((c * fx - a * fz) >> 12);
        m.m[i][1] = view->m[i][1];
        m.m[i][2] = (int16_t)(-(a * fx + c * fz) >> 12);
        m.t[i]    = view->t[i] + ((a * ANR_X + b * y + c * ANR_Z) >> 12);
    }
    gte_load_matrix(&m);
}

/* Red light, then red, then itself (anzu_enraged_show). */
static uint32_t body_code(const CageLook *look, int32_t clear) {
    if (level <= 256)
        return (uint32_t)((((level * 255) >> 8) * look->light) >> 8) | (0x26u << 24);
    int32_t k = level >= ANR_SHOWN ? 256 : level - 256;     /* 0 red, 256 itself */
    return cage_rgb(look, 255 - ((127 * k) >> 8), 32 + ((96 * k) >> 8),
                    32 + ((96 * k) >> 8), clear) | (0x24u << 24);
}

void anzu_enraged_draw(RenderContext *ctx, const MATRIX *view, const CageLook *look) {
    if (current_area != STATE_CAGED_PILLARS || !body.block ||
        level <= 0 || look->light <= 0) return;
    int32_t y = ANR_HOVER;
    int32_t clear = cage_clear(look, ANR_X, ANR_Z);
    if (clear <= 0) return;
    if (!cage_visible(ANR_X, ANR_Z, y - ANR_TOP, y + ANR_BOTTOM, ANR_CULL_RADIUS)) return;

    build_pose();
    load_body_matrix(view, y);

    anzu_model_draw(ctx, &body, body_code(look, clear), anr_nocull);
    gte_load_matrix(view);
}
