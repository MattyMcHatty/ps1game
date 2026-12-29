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
#include "collision.h"     /* the bars, for the death's shot */
#include "player.h"        /* game_over */
#include "anzu.h"
#include "anzu_cam.h"
#include "anzu_boss.h"

/* The Anzu's opening and its death. See anzu_boss.h; the camera is src/lamashtu_boss.c's. */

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

/* ---- The death: Lamashtu's beats (LBE_T_D_*), and the arena going out ------------- */
#define ABS_T_D_PAN     90
#define ABS_T_D_FREEZE 120
#define ABS_T_D_BURN   232   /* with the fade, SFX_EXPLODE's 5.4 s to the frame */
#define ABS_T_D_RED     60   /* ...the first second of it, to full red         */
#define ABS_T_D_FADE    90
#define ABS_T_D_BLACK   60   /* nothing left on the screen                     */
#define ABS_T_D_DARK   240   /* the room to black, from the freeze on          */
#define ABS_D_SHAKE     11
#define ABS_D_BACK    1000   /* the shot: this far off, above, looking down    */
#define ABS_D_CAM_Y   (-700)
#define ABS_D_AIM_Y   (-250)
#define ABS_D_BARS     250   /* and at least this far inside the bars          */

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
    ABS_D_PAN,        /* the death: the camera to it, the pose already frozen */
    ABS_D_FREEZE,
    ABS_D_BURN,
    ABS_D_FADE,
    ABS_D_BLACK,
    ABS_LEAVE,        /* main takes it to Caged Pillars, still black */
    ABS_DONE,         /* the model never loaded: free play in an empty cage */
} AbsState;

static AbsState state;
static int32_t  phase_t, jolt_t;
static int32_t  dark_t, room_light = 256;      /* the arena going out */
static int32_t  save_cx, save_cy, save_cz, save_crot, save_cvy;

int anzu_boss_cutscene(void) {
    return state > ABS_IDLE && state < ABS_DONE && state != ABS_FIGHT;
}
int     anzu_boss_leaving(void)    { return state == ABS_LEAVE; }
int32_t anzu_boss_room_light(void) { return room_light; }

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

/* THE DEATH'S SHOT: in front of it if the bars leave room there, or else the
   nearest way round that they do. It is inside the ring it circles, so toward
   the middle of the cage always has. */
static void death_begin(void) {
    int32_t x, z, yaw, px = cam_x, pz = cam_z, dir = 0;
    int k, i;
    cdaudio_stop();
    camera_anchor_player(cam_x, cam_y, cam_z);
    anzu_death_begin();
    anzu_where(&x, &z, &yaw);
    for (k = 0; k < 16; k++) {
        dir = yaw + ((k & 1) ? 1 : -1) * ((k + 1) / 2) * 256;
        px  = x + (isin(dir & 4095) * ABS_D_BACK) / 4096;
        pz  = z + (icos(dir & 4095) * ABS_D_BACK) / 4096;
        for (i = 0; i < current_collision_room.wall_count; i++) {
            const Wall *w = &current_collision_room.walls[i];
            if (((px - w->x1) * w->nx + (pz - w->z1) * w->nz) / 4096 < ABS_D_BARS) break;
        }
        if (i == current_collision_room.wall_count) break;
    }
    anzu_cam_to(px, ABS_D_CAM_Y, pz, (dir + 2048) & 4095,
                anzu_cam_aim(ABS_D_AIM_Y - ABS_D_CAM_Y, ABS_D_BACK), ABS_T_D_PAN);
    dark_t = 0;
    enter(ABS_D_PAN);
}

/* From the freeze on, whatever beat it is in. */
static void darken(void) {
    room_light = ++dark_t >= ABS_T_D_DARK ? 0 : 256 - (dark_t * 256) / ABS_T_D_DARK;
    anzu_set_room_light(room_light);
}

void anzu_boss_enter(void) {
    enter(ABS_IDLE);
    room_light = 256;
    jolt_t    = 0;
    cam_pitch = 0;
    camera_release_player();
    anzu_reset();
}

void anzu_boss_reset(void) {
    anzu_boss_enter();
    sound_stop(SFX_DMNSPEAK);
    sound_stop(SFX_EXPLODE);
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
        anzu_cam_to(ABS_CAM_X, ABS_CAM_Y, ABS_CAM_Z, 0,
                    anzu_cam_aim(ABS_AIM_Y - ABS_CAM_Y, ANZ_START_Z - ABS_CAM_Z), ABS_T_IN);
        enter(ABS_IN);
        break;

    case ABS_IN:
        anzu_cam_step(phase_t, 1);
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
            anzu_cam_to(save_cx, save_cy, save_cz, save_crot, 0, ABS_T_OUT);
            enter(ABS_OUT);
        }
        break;

    case ABS_OUT:
        anzu_cam_step(phase_t, 0);
        if (phase_t >= ABS_T_OUT) {
            cam_x = save_cx; cam_y = save_cy; cam_z = save_cz;
            cam_rot = save_crot; cam_vy = save_cvy; cam_pitch = 0;
            camera_release_player();
            anzu_fight_begin();
            enter(ABS_FIGHT);
        }
        break;

    case ABS_FIGHT:
        if (anzu_health() <= 0 && !game_over) death_begin();
        break;

    case ABS_D_PAN:
        anzu_cam_step(phase_t, 1);
        if (phase_t >= ABS_T_D_PAN) enter(ABS_D_FREEZE);
        break;

    case ABS_D_FREEZE:
        darken();
        if (phase_t >= ABS_T_D_FREEZE) { sound_play(SFX_EXPLODE); enter(ABS_D_BURN); }
        break;

    case ABS_D_BURN:
        darken();
        anzu_death_look(phase_t >= ABS_T_D_RED ? 256 : (phase_t * 256) / ABS_T_D_RED, 256,
                        (ABS_D_SHAKE * phase_t) / ABS_T_D_BURN,
                        (phase_t * 256) / ABS_T_D_BURN);
        if (phase_t >= ABS_T_D_BURN) enter(ABS_D_FADE);
        break;

    case ABS_D_FADE: {
        int32_t f = phase_t >= ABS_T_D_FADE ? 0 : 256 - (phase_t * 256) / ABS_T_D_FADE;
        anzu_death_look(256, f, ABS_D_SHAKE, f);
        if (phase_t >= ABS_T_D_FADE) enter(ABS_D_BLACK);
        break;
    }

    case ABS_D_BLACK:
        if (phase_t >= ABS_T_D_BLACK) enter(ABS_LEAVE);
        break;

    default:
        break;
    }
}

void anzu_boss_draw_overlay(RenderContext *ctx) {
    if (state == ABS_LINE1 || state == ABS_LINE2)
        anzu_speech(ctx, LINE[state - ABS_LINE1][0], LINE[state - ABS_LINE1][1]);
}

void anzu_speech(RenderContext *ctx, const char *a, const char *b) {
    btn_prompt_draw(ctx, (SCREEN_XRES - (int)strlen(a) * 8) / 2,
                    b ? ABS_TEXT_Y0 : (ABS_TEXT_Y0 + ABS_TEXT_Y1) / 2, a, ABS_TEXT_OT);
    if (b) btn_prompt_draw(ctx, (SCREEN_XRES - (int)strlen(b) * 8) / 2, ABS_TEXT_Y1, b, ABS_TEXT_OT);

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
