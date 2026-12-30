#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include "render.h"
#include "texmgr.h"
#include "tim_slots.h"
#include "gte_matrix.h"
#include "anzu.h"               /* anzu_read_file */
#include "anzu_model.h"
#include "anzu_enlightened.h"
#include "anzu_enlightened_nocull.h"

/* See anzu_enlightened.h. */

static int       anl_tex = -1;
static AnzuModel body;
static int       model_loaded;

enum { ANL_FLOAT = 0, ANL_GLIDE, ANL_RAISE, ANL_CLIP_COUNT };
static const char *const clip_file[ANL_CLIP_COUNT] = {
    "\\TEXUNDW\\ANLFLOAT.PVA;1", "\\TEXUNDW\\ANLGLIDE.PVA;1", "\\TEXUNDW\\ANLRAISE.PVA;1",
};
static AnzuClip3 *clips[ANL_CLIP_COUNT];    /* NULL: absent, its bind pose shows */
static int pose_key = -1;                   /* what body.pose holds              */

/* THE ROUND. A segment is first..last, backwards when first > last, `times` over.
   Every one ends a step short of where the next begins. */
static const struct { uint8_t clip, first, last, times; } round_of[] = {
    { ANL_FLOAT, 0, 19, 2 },
    { ANL_GLIDE, 0,  6, 1 }, { ANL_GLIDE, 7, 26, 2 }, { ANL_GLIDE, 7, 1, 1 },
    { ANL_FLOAT, 0, 19, 2 },
    { ANL_RAISE, 0,  6, 1 }, { ANL_RAISE, 7, 26, 2 }, { ANL_RAISE, 7, 1, 1 },
};
#define ROUND_LEN ((int)(sizeof round_of / sizeof round_of[0]))
static int seg, played, frame, tick, performing;

static int32_t drop, glow;

void anzu_enlightened_load_model(void) {
    if (model_loaded) return;
    anzu_read_begin();
    /* The two-sided bits are for the mesh they were made from, and no other. */
    if (anzu_model_load(&body, "\\TEXUNDW\\ANZUENLT.SMD;1",
                        TIM_TPAGE_ANZUENLT, TIM_CLUT_ANZUENLT) &&
        body.nt != ANL_NOCULL_PRIMS) anzu_model_free(&body);
    pose_key = -1;
    if (body.block)
        for (int c = 0; c < ANL_CLIP_COUNT; c++) clips[c] = anzu_clip_load(&body, clip_file[c]);
    anzu_read_end();
    model_loaded = 1;
}

void anzu_enlightened_free_model(void) {
    anzu_model_free(&body);
    for (int c = 0; c < ANL_CLIP_COUNT; c++) {
        if (clips[c]) free(clips[c]);
        clips[c] = NULL;
    }
    pose_key = -1;
    model_loaded = 0;
}

void anzu_enlightened_load_assets(void) {
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    anl_tex = texmgr_register("\\TEXUNDW\\ANZUENLT.TIM;1");
}

void anzu_enlightened_upload_texture(void) {
    if (anl_tex >= 0) texmgr_upload(anl_tex);
}

void anzu_enlightened_reset(void) {
    seg = played = frame = tick = performing = 0;
    drop = glow = 0;
}

void anzu_enlightened_drop(int32_t down)  { drop = down; }
void anzu_enlightened_glow(int32_t level) { glow = level; }
void anzu_enlightened_perform(void)       { performing = 1; }

void anzu_enlightened_update(void) {
    if (++tick < ANL_TICKS) return;
    tick = 0;
    if (frame != round_of[seg].last) {
        frame += round_of[seg].first <= round_of[seg].last ? 1 : -1;
        return;
    }
    /* Until it is told to perform it stays in the float. */
    if (performing && ++played >= round_of[seg].times) {
        played = 0;
        if (++seg == ROUND_LEN) seg = 0;
    }
    frame = round_of[seg].first;
}

void anzu_enlightened_draw(RenderContext *ctx, const MATRIX *view, const CageLook *look) {
    int32_t y = ANL_Y + drop;
    if (!body.block || drop == ANL_HIDDEN ||
        !cage_visible(ANL_X, ANL_Z, y - ANL_TOP, y + ANL_BOTTOM, ANL_CULL_RADIUS)) return;

    const AnzuClip3 *p = clips[round_of[seg].clip];
    int f   = p && frame < p->n_frames ? frame : 0;
    int key = p ? (round_of[seg].clip << 8) | f : -2;
    if (key != pose_key) {
        pose_key = key;
        anzu_clip_pose(&body, p, f, 0);
    }
    /* NO FOG: nothing else here has any, and it stands past the chapter's. */
    anzu_model_matrix(view, ANL_X, y, ANL_Z, ANL_YAW);
    anzu_model_draw(ctx, &body, cage_rgb(look, 128, 128, 128, 256) | (0x24u << 24), anl_nocull);
    if (glow > 0) anzu_model_glow(ctx, &body, (uint32_t)glow * 0x010101u, anl_nocull);
    gte_load_matrix(view);
}
