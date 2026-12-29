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
#include "anzu_enraged_parts.h"

/* See anzu_enraged.h. */

static int       anr_tex = -1;
static AnzuModel body;
static int       model_loaded;

int32_t        anr_x, anr_y, anr_z, anr_yaw;
static int32_t level;
static int     flash;
static uint32_t glow;

/* ---- The clips (anzu_enraged.h) ------------------------------------------------- */
static const char *const clip_file[ANR_CLIP_COUNT] = {
    "\\TEXUNDW\\ANREIDLE.PVA;1", "\\TEXUNDW\\ANREDIVE.PVA;1", "\\TEXUNDW\\ANREOUT.PVA;1",
};
static AnzuClip3 *clips[ANR_CLIP_COUNT]; /* NULL: absent, and it shows its bind pose */
static int   pose_key = -1;         /* what body.pose holds: clip << 8 | frame */
static uint32_t pose_serial;

/* One segment of a clip, first..last inclusive, backwards when first > last. It
   loops, or holds its last frame and raises `done`. */
static int cur, seg_first, seg_last, seg_loop, frame, tick, done;

void anzu_enraged_load_model(void) {
    if (model_loaded) return;
    anzu_read_begin();
    /* The no-cull bits are for the mesh they were made from, and no other. */
    if (anzu_model_load(&body, "\\TEXUNDW\\ANZUENRG.SMD;1",
                        TIM_TPAGE_ANZUENRG, TIM_CLUT_ANZUENRG) &&
        body.nt != ANR_NOCULL_PRIMS) anzu_model_free(&body);
    pose_key = -1;
    if (body.block)
        for (int c = 0; c < ANR_CLIP_COUNT; c++) clips[c] = anzu_clip_load(&body, clip_file[c]);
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

void anzu_enraged_play(int clip, int first, int last, int loop) {
    cur       = clip;
    seg_first = frame = first;
    seg_last  = last;
    seg_loop  = loop;
    tick = done = 0;
}
int     anzu_enraged_clip(void)      { return cur; }
int     anzu_enraged_frame(void)     { return frame; }
int     anzu_enraged_clip_done(void) { return done; }
int32_t anzu_enraged_feet(void)      { return anr_feet[cur][frame]; }
int     anzu_enraged_open(void) {
    if (!done) return seg_loop && cur == ANR_CLIP_OUT;
    if (cur == ANR_CLIP_OUT && seg_last == ANR_OUT_HOLD - 1)
        anzu_enraged_play(ANR_CLIP_OUT, ANR_OUT_HOLD, ANR_OUT_LAST, 1);
    else
        anzu_enraged_play(ANR_CLIP_OUT, 0, ANR_OUT_HOLD - 1, 0);
    return 0;
}

void anzu_enraged_reset(void) {
    anr_x   = ANR_X;
    anr_y   = ANR_HOVER;
    anr_z   = ANR_Z;
    anr_yaw = ANR_YAW;
    level   = 0;
    flash   = 0;
    glow    = 0;
    anzu_enraged_play(ANR_CLIP_IDLE, 0, ANR_IDLE_LAST, 1);
}

void anzu_enraged_show(int32_t l) { level = l; }
void anzu_enraged_flash(int f)    { flash = f; }
void anzu_enraged_glow(int32_t r, int32_t g, int32_t b) {
    glow = (uint32_t)r | (uint32_t)g << 8 | (uint32_t)b << 16;
}

void anzu_enraged_update(void) {
    if (++tick < ANR_TICKS) return;
    tick = 0;
    if (frame != seg_last)  frame += seg_first <= seg_last ? 1 : -1;
    else if (seg_loop)      frame = seg_first;
    else                    done = 1;
}

/* This clip frame into body.pose, once for as long as it is up. */
static void build_pose(void) {
    const AnzuClip3 *p = clips[cur];
    int f   = p && frame < p->n_frames ? frame : 0;
    int key = p ? (cur << 8) | f : -2;
    if (key == pose_key) return;
    pose_key = key;
    pose_serial++;
    anzu_clip_pose(&body, p, f, 0);
}

/* This stage as something to hit (src/anzu_fx.h); NULL when it is not here. */
const AnzuBody *anzu_enraged_body(void) {
    static const int16_t radius[] = ANR_PART_RADII;
    static AnzuBody b;
    if (current_area != STATE_CAGED_PILLARS || !body.block || level < ANR_SHOWN) return NULL;
    build_pose();
    b.v      = body.pose;
    b.serial = pose_serial;
    b.x = anr_x; b.y = anr_y; b.z = anr_z; b.yaw = anr_yaw;
    b.first  = anr_part_first;
    b.vert   = anr_part_vert;
    b.radius = radius;
    b.parts  = b.solid = ANR_PARTS;
    b.ghost  = anzu_enraged_ghost();
    b.overhead = 1;
    return &b;
}

/* The body's own space straight to the camera's: src/anzu.c's, with a height. */
static void load_body_matrix(const MATRIX *view) {
    MATRIX  m;
    int32_t fx = isin(anr_yaw), fz = icos(anr_yaw);
    int i;
    for (i = 0; i < 3; i++) {
        int32_t a = view->m[i][0], b = view->m[i][1], c = view->m[i][2];
        m.m[i][0] = (int16_t)((c * fx - a * fz) >> 12);
        m.m[i][1] = view->m[i][1];
        m.m[i][2] = (int16_t)(-(a * fx + c * fz) >> 12);
        m.t[i]    = view->t[i] + ((a * anr_x + b * anr_y + c * anr_z) >> 12);
    }
    gte_load_matrix(&m);
}

/* Red light, then red, then itself (anzu_enraged_show). */
static uint32_t body_code(const CageLook *look, int32_t clear) {
    if (level <= 256)
        return (uint32_t)((((level * 255) >> 8) * look->light) >> 8) | (0x26u << 24);
    int32_t k = level >= ANR_SHOWN ? 256 : level - 256;     /* 0 red, 256 itself */
    uint32_t c = cage_rgb(look, 255 - ((127 * k) >> 8), 32 + ((96 * k) >> 8),
                          32 + ((96 * k) >> 8), clear);
    /* Hit: green and blue to a quarter, the Emergent's. */
    if (flash) c = (c & 0xFF) | ((c >> 2) & 0x3F3F00);
    return c | (0x24u << 24);
}

void anzu_enraged_draw(RenderContext *ctx, const MATRIX *view, const CageLook *look) {
    if (current_area != STATE_CAGED_PILLARS || !body.block ||
        level <= 0 || look->light <= 0) return;
    /* NEVER LOST ALTOGETHER: right across the arena is past the chapter's fog, and
       the player must see which pillar it lands on. */
    int32_t clear = cage_clear(look, anr_x, anr_z);
    if (clear < ANR_MIN_CLEAR) clear = ANR_MIN_CLEAR;
    if (!cage_visible(anr_x, anr_z, anr_y - ANR_TOP, anr_y + ANR_BOTTOM, ANR_CULL_RADIUS)) return;

    build_pose();
    load_body_matrix(view);
    anzu_model_draw(ctx, &body, body_code(look, clear), anr_nocull);
    if (glow) anzu_model_glow(ctx, &body, glow, anr_nocull);
    gte_load_matrix(view);
}
