#include <stdint.h>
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

static int32_t anr_yaw, level, bob_t;

void anzu_enraged_load_model(void) {
    if (model_loaded) return;
    anzu_read_begin();
    /* The no-cull bits are for the mesh they were made from, and no other. */
    if (anzu_model_load(&body, "\\TEXUNDW\\ANZUENRG.SMD;1",
                        TIM_TPAGE_ANZUENRG, TIM_CLUT_ANZUENRG) &&
        body.nt != ANR_NOCULL_PRIMS) anzu_model_free(&body);
    anzu_read_end();
    model_loaded = 1;
}

void anzu_enraged_free_model(void) {
    anzu_model_free(&body);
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
    bob_t   = 0;
}

void anzu_enraged_show(int32_t l) { level = l; }

void anzu_enraged_update(void) { bob_t = (bob_t + ANR_BOB_RATE) & 4095; }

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
    int32_t y = ANR_HOVER + ((isin(bob_t) * ANR_BOB) >> 12);
    int32_t clear = cage_clear(look, ANR_X, ANR_Z);
    if (clear <= 0) return;
    if (!cage_visible(ANR_X, ANR_Z, y - ANR_HEIGHT, y, ANR_CULL_RADIUS)) return;

    load_body_matrix(view, y);

    anzu_model_draw(ctx, &body, body_code(look, clear), anr_nocull);
    gte_load_matrix(view);
}
