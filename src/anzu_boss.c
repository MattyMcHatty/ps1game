#include <stdint.h>
#include <string.h>
#include <psxgpu.h>
#include <psxgte.h>
#include "render.h"
#include "camera.h"
#include "cdaudio.h"
#include "sound.h"
#include "btn_glyph.h"     /* btn_prompt_draw - screen-space text */
#include "title.h"         /* STATE_BIRD_CAGE, current_area */
#include "anzu.h"
#include "anzu_boss.h"

/* The Anzu's opening. See anzu_boss.h; the camera is src/lamashtu_boss.c's. */

/* ---- The shot --------------------------------------------------------------------
   In front of it and above, looking down at about 29 degrees. The half-field is
   25 degrees up and down: the top of the rear (y -585) is 22 above the middle
   and the front paws 18 below it. (1250 back was tried first: it looked
   small.) */
#define ABS_CAM_X     ANZ_START_X
#define ABS_CAM_Y     (-700)
#define ABS_CAM_Z     (ANZ_START_Z - 1000)
#define ABS_AIM_Y     (-150)

/* ---- Timing, in frames at 60 fps ------------------------------------------------- */
#define ABS_T_IN       180   /* 3 s down the length of the cage                */
#define ABS_T_POISE     60   /* 1 s of it crouched there, the music starting   */
#define ABS_T_SETTLE    45   /* the idle, before it speaks                     */
#define ABS_T_LINE     360   /* 6 s a line: every boss's cadence               */
#define ABS_T_OUT       90   /* 1.5 s back to the gate                         */
#define ABS_T_JOLT      24   /* the slam landing: the camera shakes and stills */
#define ABS_JOLT        24

/* The debug font is 8 px a character on a 320 screen: 40 is the limit. */
static const char *const LINE[2][2] = {
    { "NINURTAS SLAVE.",             "YOU HAVE FREED ME FROM MY CAGE" },
    { "DESTINY IS MINE TO COMMAND.", "NOW YOU WILL BE A SLAVE TO ME!" },
};
#define ABS_TEXT_Y0    194
#define ABS_TEXT_Y1    208
#define ABS_TEXT_OT      2
/* The strip behind them: the Wingscape tablet's (wings_tablet.c), SUBTRACTIVE
   and the width of the screen, so the letters read over the lit floor. */
#define ABS_BAND_Y     186
#define ABS_BAND_H      38
#define ABS_BAND        96
#define ABS_BAND_OT      6

typedef enum {
    ABS_IDLE = 0,     /* not running: arms itself on the first update */
    ABS_IN,
    ABS_POISE,
    ABS_RISE,
    ABS_SLAM,
    ABS_SETTLE,
    ABS_LINE1,
    ABS_LINE2,
    ABS_OUT,
    ABS_FIGHT,        /* free play */
    ABS_DONE,         /* free play, and it is gone */
} AbsState;

static AbsState state;
static int32_t  phase_t, jolt_t;
static int32_t  save_cx, save_cy, save_cz, save_crot, save_cvy;

typedef struct { int32_t x, y, z, rot, pitch; } CamShot;
static CamShot  src, dst;
static int32_t  rot_delta, glide_len;

static void glide_begin(int32_t x, int32_t y, int32_t z, int32_t rot, int32_t pitch,
                        int32_t frames) {
    src.x = cam_x; src.y = cam_y; src.z = cam_z; src.rot = cam_rot; src.pitch = cam_pitch;
    dst.x = x; dst.y = y; dst.z = z; dst.rot = rot; dst.pitch = pitch;
    rot_delta = (rot - cam_rot) & 4095;
    if (rot_delta > 2048) rot_delta -= 4096;
    glide_len = frames;
}

/* Ease in and out for the long pan, out only for the return (the runbook's two
   curves). */
static void glide_step(int32_t t, int smooth) {
    int32_t p = (t * 256) / glide_len;
    if (p > 256) p = 256;
    int32_t e = smooth ? (p * p * (3 * 256 - 2 * p)) / (256 * 256)
                       : 256 - ((256 - p) * (256 - p)) / 256;
    cam_x     = src.x + ((dst.x - src.x) * e) / 256;
    cam_y     = src.y + ((dst.y - src.y) * e) / 256;
    cam_z     = src.z + ((dst.z - src.z) * e) / 256;
    cam_rot   = (src.rot + (rot_delta * e) / 256) & 4095;
    cam_pitch = src.pitch + ((dst.pitch - src.pitch) * e) / 256;
    cam_vy    = 0;
}

/* Pitch aiming at a point dy below and dz in front (rabisu_boss.c's). */
static int32_t aim_pitch(int32_t dy, int32_t dz) {
    int32_t lo = -1024, hi = 1024;
    while (hi - lo > 1) {
        int32_t mid = (lo + hi) >> 1, a = mid & 4095;
        if (isin(a) * dz < icos(a) * dy) lo = mid;
        else                             hi = mid;
    }
    return lo;
}

int anzu_boss_cutscene(void) { return state > ABS_IDLE && state < ABS_FIGHT; }

static void enter(AbsState s) { state = s; phase_t = 0; }

/* A slam and what follows it, for the roar and for the second line. The thud
   is the body's; the jolt is the shot's. 1 once it is back in its idle. */
static void slam_begin(void) { jolt_t = 0; anzu_play_slam(); }
static int slam_step(void) {
    if (anzu_slam_landed() && jolt_t < ABS_T_JOLT) {
        int32_t a = (ABS_JOLT * (ABS_T_JOLT - ++jolt_t)) / ABS_T_JOLT;
        cam_y = ABS_CAM_Y + ((jolt_t & 2) ? a : -a);
    }
    if (!anzu_clip_done()) return 0;
    cam_y = ABS_CAM_Y;
    anzu_play_idle();
    return 1;
}

void anzu_boss_enter(void) {
    enter(ABS_IDLE);
    jolt_t    = 0;
    cam_pitch = 0;
    camera_release_player();
    anzu_reset();
}

void anzu_boss_reset(void) {
    anzu_boss_enter();
    sound_stop(SFX_DMNSPEAK);
}

void anzu_boss_update(void) {
    if (current_area != STATE_BIRD_CAGE || state == ABS_DONE) return;

    /* The model went out from under it (a debug jump), or never loaded. */
    if (!anzu_model_loaded()) {
        if (anzu_boss_cutscene()) {
            camera_release_player();
            cam_pitch = 0;
            state = ABS_DONE;
        }
        return;
    }
    phase_t++;

    switch (state) {
    case ABS_IDLE:
        save_cx = cam_x; save_cy = cam_y; save_cz = cam_z;
        save_crot = cam_rot; save_cvy = cam_vy;
        camera_anchor_player(save_cx, save_cy, save_cz);
        glide_begin(ABS_CAM_X, ABS_CAM_Y, ABS_CAM_Z, 0,
                    aim_pitch(ABS_AIM_Y - ABS_CAM_Y, ANZ_START_Z - ABS_CAM_Z), ABS_T_IN);
        enter(ABS_IN);
        break;

    case ABS_IN:
        glide_step(phase_t, 1);
        if (phase_t >= ABS_T_IN) {
            cdaudio_play(CDAUDIO_COURTYARD_TRACK, 1);
            enter(ABS_POISE);
        }
        break;

    case ABS_POISE:
        if (phase_t >= ABS_T_POISE) { anzu_play_rise(); enter(ABS_RISE); }
        break;

    case ABS_RISE:
        if (anzu_clip_done()) { slam_begin(); enter(ABS_SLAM); }
        break;

    case ABS_SLAM:
        if (slam_step()) enter(ABS_SETTLE);
        break;

    case ABS_SETTLE:
        if (phase_t >= ABS_T_SETTLE) { sound_play(SFX_DMNSPEAK); enter(ABS_LINE1); }
        break;

    case ABS_LINE1:
        if (phase_t >= ABS_T_LINE) {
            sound_play(SFX_DMNSPEAK);
            slam_begin();                 /* the second line comes with a slam */
            enter(ABS_LINE2);
        }
        break;

    case ABS_LINE2:
        slam_step();        /* the idle it ends in loops, so is never "done" */
        if (phase_t >= ABS_T_LINE) {
            glide_begin(save_cx, save_cy, save_cz, save_crot, 0, ABS_T_OUT);
            enter(ABS_OUT);
        }
        break;

    case ABS_OUT:
        glide_step(phase_t, 0);
        if (phase_t >= ABS_T_OUT) {
            cam_x = save_cx; cam_y = save_cy; cam_z = save_cz;
            cam_rot = save_crot; cam_vy = save_cvy; cam_pitch = 0;
            camera_release_player();
            anzu_fight_begin();
            enter(ABS_FIGHT);
        }
        break;

    case ABS_FIGHT:
        /* >>> THE DEATH SEQUENCE GOES HERE, LATER. <<< */
        if (anzu_health() <= 0) { anzu_remove(); enter(ABS_DONE); }
        break;

    default:
        break;
    }
}

void anzu_boss_draw_overlay(RenderContext *ctx) {
    if (state != ABS_LINE1 && state != ABS_LINE2) return;
    const char *const *l = LINE[state - ABS_LINE1];
    int i;
    for (i = 0; i < 2; i++)
        btn_prompt_draw(ctx, (SCREEN_XRES - (int)strlen(l[i]) * 8) / 2,
                        i ? ABS_TEXT_Y1 : ABS_TEXT_Y0, l[i], ABS_TEXT_OT);

    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    if (ctx->next_packet + sizeof(TILE) + sizeof(DR_TPAGE) >
        ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH) return;
    TILE *t = (TILE *)ctx->next_packet;
    setTile(t);
    setSemiTrans(t, 1);
    setXY0(t, 0, ABS_BAND_Y);
    setWH(t, SCREEN_XRES, ABS_BAND_H);
    setRGB0(t, ABS_BAND, ABS_BAND, ABS_BAND);
    addPrim(&ot[ABS_BAND_OT], t);
    ctx->next_packet += sizeof(TILE);
    DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;   /* after the tile: LIFO */
    setDrawTPage(dp, 0, 0, getTPage(0, 2, 0, 0));  /* B - F */
    addPrim(&ot[ABS_BAND_OT], dp);
    ctx->next_packet += sizeof(DR_TPAGE);
}
