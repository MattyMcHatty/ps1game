#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <inline_c.h>
#include "render.h"
#include "texmgr.h"
#include "tim_slots.h"
#include "gte_matrix.h"
#include "anzu.h"               /* anzu_read_file */
#include "anzu_model.h"
#include "anzu_enlightened.h"
#include "anzu_enlightened_nocull.h"
#include "anzu_enlightened_parts.h"
#include "title.h"              /* STATE_ANZU_SKY, current_area */

/* See anzu_enlightened.h. */

static int       anl_tex = -1;
static AnzuModel body;
static int       model_loaded;

static const char *const clip_file[ANL_CLIP_COUNT] = {
    "\\TEXUNDW\\ANLFLOAT.PVA;1", "\\TEXUNDW\\ANLGLIDE.PVA;1", "\\TEXUNDW\\ANLRAISE.PVA;1",
};
static AnzuClip3 *clips[ANL_CLIP_COUNT];    /* NULL: absent, its bind pose shows */
static int32_t  pose_key = -1;              /* what body.pose holds              */
static uint32_t pose_serial;

/* One segment of a clip, first..last inclusive, backwards when first > last. It loops,
   or holds its last frame and raises `done` (src/anzu_enraged.c's). */
static int cur, seg_first, seg_last, seg_loop, seg_ticks, frame, tick, done;

int32_t        anl_x, anl_y, anl_z, anl_yaw, anl_pitch;
static int     hidden, ghost, flash;
static int32_t glow, shake;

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

void anzu_enlightened_play(int clip, int first, int last, int loop, int ticks) {
    cur       = clip;
    seg_first = frame = first;
    seg_last  = last;
    seg_loop  = loop;
    seg_ticks = ticks;
    tick = done = 0;
}
int anzu_enlightened_clip_done(void) { return done; }
int anzu_enlightened_float_start(void) { return cur == ANL_FLOAT && frame == 0 && tick == 0; }

void anzu_enlightened_settle(void) {
    if (cur == ANL_FLOAT) return;
    if (done && frame == 0) { anzu_enlightened_play(ANL_FLOAT, 0, ANL_FLOAT_LAST, 1, ANL_TICKS); return; }
    if (seg_last == 0) return;                      /* on its way */
    anzu_enlightened_play(cur, frame < ANL_HOLD ? frame : ANL_HOLD, 0, 0, ANL_TICKS);
}

void anzu_enlightened_reset(void) {
    anl_x = ANL_X; anl_y = ANL_Y; anl_z = ANL_Z;
    anl_yaw = ANL_YAW; anl_pitch = 0;
    hidden = ghost = flash = 0;
    glow = shake = 0;
    anzu_enlightened_play(ANL_FLOAT, 0, ANL_FLOAT_LAST, 1, ANL_TICKS);
}

void anzu_enlightened_drop(int32_t down) { hidden = down == ANL_HIDDEN; anl_y = ANL_Y + (hidden ? 0 : down); }
void anzu_enlightened_glow(int32_t level) { glow = level; }
void anzu_enlightened_flash(int on)       { flash = on; }
void anzu_enlightened_shake(int32_t by)   { shake = by; }
void anzu_enlightened_ghost(int on)       { ghost = on; }

void anzu_enlightened_update(void) {
    if (++tick < seg_ticks) return;
    tick = 0;
    if (frame != seg_last)  frame += seg_first <= seg_last ? 1 : -1;
    else if (seg_loop)      frame = seg_first;
    else                    done = 1;
}

/* This clip frame, tipped by the pitch about its middle, into body.pose: the draw and
   the parts both read it, so neither has to know about the pitch.
   >>> IT TAKES THE GTE'S MATRIX <<< when there is any pitch: a draw calls it first. */
static void build_pose(void) {
    const AnzuClip3 *p = clips[cur];
    int f = p && frame < p->n_frames ? frame : 0;
    int32_t key = p ? (cur << 8) | f : 0xFFFF;
    key |= (anl_pitch & 4095) << 16;
    if (key == pose_key) return;
    pose_key = key;
    pose_serial++;
    anzu_clip_pose(&body, p, f, 0);
    if (!anl_pitch) return;
    int32_t sn = isin(anl_pitch), cs = icos(anl_pitch);
    MATRIX m = { { { 4096, 0, 0 },
                   { 0, (int16_t)cs, (int16_t)-sn },
                   { 0, (int16_t)sn, (int16_t)cs } },
                 { 0, ((ANL_MIDDLE * cs) >> 12) - ANL_MIDDLE, (ANL_MIDDLE * sn) >> 12 } };
    gte_load_matrix(&m);
    SVECTOR *v = body.pose;
    for (int i = body.nv; i > 0; i--, v++) {
        gte_ldv0(v);
        gte_rtv0tr();
        gte_stsv(v);
    }
}

/* This stage as something to hit (src/anzu_fx.h); NULL when it is not here. It never
   pushes: what it flies over is hurt by the light under it, not by it. */
const AnzuBody *anzu_enlightened_body(void) {
    static const int16_t radius[ANL_PARTS] = ANL_PART_RADII;
    static AnzuBody b;
    if (current_area != STATE_ANZU_SKY || !body.block || hidden) return NULL;
    build_pose();
    b.v      = body.pose;
    b.serial = pose_serial;
    b.x = anl_x; b.y = anl_y; b.z = anl_z; b.yaw = anl_yaw;
    b.first  = anl_part_first;
    b.vert   = anl_part_vert;
    b.radius = radius;
    b.parts  = b.solid = ANL_PARTS;
    b.ghost  = 1;
    b.overhead = 1;
    return &b;
}

void anzu_enlightened_staff(int32_t *x, int32_t *y, int32_t *z) {
    *x = anl_x; *y = anl_y - ANL_TOP; *z = anl_z;
    if (!body.block) return;
    build_pose();
    const SVECTOR *v = &body.pose[ANL_STAFF_TIP];
    int32_t fx = isin(anl_yaw), fz = icos(anl_yaw);
    *x = anl_x - ((v->vx * fz + v->vz * fx) >> 12);
    *y = anl_y + v->vy;
    *z = anl_z + ((v->vx * fx - v->vz * fz) >> 12);
}

void anzu_enlightened_draw(RenderContext *ctx, const MATRIX *view, const CageLook *look) {
    if (!body.block) return;
    build_pose();                   /* seen or not: what is drawn after this reads it */
    gte_load_matrix(view);
    if (hidden || (ghost && glow <= 0) ||
        !cage_visible(anl_x, anl_z, anl_y - ANL_TOP, anl_y + ANL_BOTTOM, ANL_CULL_RADIUS)) return;

    int32_t x = anl_x, z = anl_z;
    if (shake > 0) {
        x += rand() % (2 * shake + 1) - shake;
        z += rand() % (2 * shake + 1) - shake;
    }
    /* NO FOG: nothing else here has any, and it stands past the chapter's. */
    anzu_model_matrix(view, x, anl_y, z, anl_yaw);
    if (ghost) anzu_model_project(&body);
    else       anzu_model_draw(ctx, &body, cage_rgb(look, 128, 128, 128, 256) | (0x24u << 24), anl_nocull);
    const uint32_t *bits = ghost ? anl_nocull : NULL;       /* NULL: what was just drawn */
    if (flash)         anzu_model_glow(ctx, &body, 0x000000D0u, bits);
    else if (glow > 0) anzu_model_glow(ctx, &body, (uint32_t)glow * 0x010101u, bits);
    gte_load_matrix(view);
}
