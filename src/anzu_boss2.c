#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include "render.h"
#include "camera.h"
#include "cdaudio.h"
#include "sound.h"
#include "player.h"             /* game_over */
#include "title.h"              /* STATE_CAGED_PILLARS, current_area */
#include "underworld.h"         /* the chapter's fog distances */
#include "anzu_cam.h"
#include "anzu_fx.h"            /* anzu_fx_clock */
#include "anzu_pillars.h"
#include "anzu_enraged.h"
#include "anzu_boss.h"          /* anzu_speech */
#include "anzu_boss2.h"

/* See anzu_boss2.h. */

/* ---- Timing, in frames at 60 fps -------------------------------------------------- */
#define B2_T_BLACK     120      /* the music alone                            */
#define B2_T_FADE      240      /* 4 s: the brief's                           */
#define B2_T_LOOK       60      /* the whole arena, lit                       */
#define B2_T_RISE      150      /* a pillar, floor to full height: all four   */
#define B2_RUMBLE_LOOP  96      /* the clip's loop: sounds/make_rumble_column.py */
#define B2_RUMBLE_IN    12      /* up to its level as a pillar starts ...     */
#define B2_RUMBLE_OUT   24      /* ... and away once it stands                */
#define B2_T_REST       30      /* the first one's, before and after          */
#define B2_T_DUST_IN    20      /* the dust round its foot, as it starts ...  */
#define B2_T_DUST_OUT  B2_T_REST        /* ... and settling, once it stands: gone
                                   by the time the camera leaves it           */
#define B2_T_PAN       480      /* 8 s: past the other three without a pause  */
#define B2_T_PAN_EASE   40      /* getting going, and coming to rest          */
#define B2_T_BACK       90      /* out to the boss's shot                     */
#define B2_T_RED        80      /* the red light                              */
#define B2_T_BODY      100      /* ...and the body out of it                  */
#define B2_T_HOLD       45      /* the idle, before it speaks                 */
#define B2_T_LINE      360      /* 6 s a line: every boss's cadence           */
#define B2_T_OUT        90      /* back to the player                         */

/* ---- The death --------------------------------------------------------------------- */
#define B2_T_D_PAN      90
#define B2_T_D_PULSE   300      /* red, faster and faster                     */
#define B2_T_D_BEAT0    40      /* a pulse's rate at the start, 4096ths a frame */
#define B2_T_D_BEAT1   560      /* ...and at the end: 0.6 a second to 8       */
#define B2_T_D_FULL     40      /* ...and then it stays                       */
#define B2_T_D_WHITE    60      /* it turns white                             */
#define B2_T_D_FADE    120      /* everything does                            */
#define B2_T_D_HOLD    120      /* white, and nothing else                    */
#define B2_D_EXPLODE    98      /* into the pulse: SFX_EXPLODE's 5.4 s ends as
                                   the screen is white                        */
#define B2_D_BACK     1400
#define B2_D_AIM_Y   (-430)     /* its middle, from its origin                */
#define B2_D_CAM_Y   (-250)     /* from below that: it towers                 */
#define B2_WHITE_OT      2      /* over the room, under the sign-off's wash   */

/* ---- The shots -------------------------------------------------------------------- */
/* The whole arena, from outside its south side and above. */
#define B2_WIDE_X     2400
#define B2_WIDE_Y   (-3600)
#define B2_WIDE_Z   (-1900)
#define B2_WIDE_PITCH  514      /* 45 degrees: half way between its two ends  */
/* The first pillar: from toward the middle, looking back at its corner. */
#define B2_NEAR_XZ    1450
#define B2_NEAR_Y    (-550)
#define B2_NEAR_ROT   2560
#define B2_NEAR_DIST  1061
/* The other three, from the middle, in ONE steady turn (pan_turned). It starts a
   little to the right of the second pillar and stops on the fourth, and each
   pillar starts up AS IT COMES INTO THE PICTURE, whatever the others are doing. */
#define B2_MID_XZ     2400
#define B2_MID_Y     (-650)
#define B2_MID_DIST   2404
#define B2_PAN_OFF     200      /* 18 degrees: the second is in shot at once  */
#define B2_PAN_TURN   (B2_PAN_OFF + 2048)       /* and half a turn from it    */
#define B2_IN_VIEW     330      /* a corner this near the middle of the shot is
                                   just inside its edge (that is 364)         */
#define B2_PILLAR_AIM (-280)
/* The Anzu: drawn back south of it, looking down. */
#define B2_BOSS_Y   (-1350)
#define B2_BOSS_Z     1150
#define B2_BOSS_AIM (-620)

/* ---- The fog while the camera is out, against the chapter's -------------------------- */
#define B2_FAR_NEAR   6000
#define B2_FAR_FAR   16000

typedef enum {
    B2_OFF = 0,
    B2_BLACK,
    B2_FADE,
    B2_FIRST,
    B2_OTHERS,
    B2_BACK,
    B2_BOSS,
    B2_LINE1,
    B2_LINE2,
    B2_OUT,
    B2_FIGHT,                   /* free play: src/anzu_enraged_fight.c */
    B2_D_PAN,                   /* the death */
    B2_D_PULSE,
    B2_D_FULL,
    B2_D_WHITE,
    B2_D_FADE,
    B2_D_HOLD,
    B2_END,                     /* white: main starts the sign-off screen */
} B2State;

static B2State state;
static int32_t t;
static int32_t began[ANZU_PILLARS];     /* the frame each came into view      */
static int32_t light, fog_out;  /* 0..256 each                                */
static int32_t save_cx, save_cy, save_cz, save_crot, save_cvy;
static int32_t beat, white;     /* the pulse's clock; the screen's, 0..255    */
static int32_t rumble_t, rumble_l;  /* to the next re-key; its level, 0..256  */
static int32_t shot_x, shot_z;  /* the death's camera, which it turns to face */

/* The corners' bearings from the middle: SW, SE, NE, NW. */
static const int16_t corner_rot[ANZU_PILLARS] = { 2560, 1536, 512, 3584 };

int anzu_boss2_cutscene(void) { return state != B2_OFF && state != B2_FIGHT; }
int anzu_boss2_opening(void)  { return state != B2_OFF && state < B2_FIGHT; }
int anzu_boss2_finished(void) { return state == B2_END; }

static void enter(B2State s) { state = s; t = 0; }

static int32_t ramp(int32_t f, int32_t len) {       /* 0..256; the end first */
    if (f >= len) return 256;
    return f <= 0 ? 0 : (f * 256) / len;
}

/* How far round it is, f frames in: one speed, but for the two ends. */
static int32_t pan_turned(int32_t f) {
    const int32_t run = B2_T_PAN - B2_T_PAN_EASE, e = B2_T_PAN_EASE;
    if (f >= B2_T_PAN) return B2_PAN_TURN;
    if (f < e)         return (B2_PAN_TURN * f * f) / (2 * e * run);
    if (f > run) {
        f = B2_T_PAN - f;
        return B2_PAN_TURN - (B2_PAN_TURN * f * f) / (2 * e * run);
    }
    return (B2_PAN_TURN * (2 * f - e)) / (2 * run);
}

/* Pillar i, f frames after it started up, and its dust. */
static void raise(int i, int32_t f) {
    anzu_pillars_set(i, ramp(f, B2_T_RISE));
    anzu_pillars_dust(i, f < B2_T_RISE ? ramp(f, B2_T_DUST_IN)
                                       : 256 - ramp(f - B2_T_RISE, B2_T_DUST_OUT));
}

/* The pillars' rumble, once a frame: on while any is rising. */
static void rumble(int on) {
    if (on) {
        rumble_l += 256 / B2_RUMBLE_IN;
        if (rumble_l > 256) rumble_l = 256;
    } else {
        if (rumble_l <= 0) return;
        rumble_l -= 256 / B2_RUMBLE_OUT;
        if (rumble_l <= 0) {
            rumble_l = rumble_t = 0;
            sound_stop(SFX_CLMN_RUMBLE);
            return;
        }
    }
    int32_t vol = (SOUND_VOL_MAX * rumble_l) >> 8;
    if (--rumble_t <= 0) {
        rumble_t = B2_RUMBLE_LOOP;
        sound_play_vol(SFX_CLMN_RUMBLE, vol);
    } else {
        sound_set_volume(SFX_CLMN_RUMBLE, vol);
    }
}

void anzu_boss2_reset(void) {
    int i;
    rumble_t = rumble_l = 0;
    enter(B2_OFF);
    light   = 256;
    fog_out = 0;
    white   = 0;
    for (i = 0; i < ANZU_PILLARS; i++) { raise(i, 0); began[i] = 0; }
    anzu_enraged_reset();
    anzu_enraged_fight_reset();
    sound_stop(SFX_DMNSPEAK);
    sound_stop(SFX_EXPLODE);
    sound_stop(SFX_LASER);
    sound_stop(SFX_CLMN_RUMBLE);
    sound_stop(SFX_ROAR);
}

/* Cut to the wide shot AT ONCE, so the room's first frame is the scene's. */
void anzu_boss2_enter(void) {
    anzu_boss2_reset();
    save_cx = cam_x; save_cy = cam_y; save_cz = cam_z;
    save_crot = cam_rot; save_cvy = cam_vy;
    camera_anchor_player(save_cx, save_cy, save_cz);
    anzu_cam_cut(B2_WIDE_X, B2_WIDE_Y, B2_WIDE_Z, 0, B2_WIDE_PITCH);
    light   = 0;
    fog_out = 256;
    enter(B2_BLACK);
}

void anzu_boss2_look(CageLook *l) {
    l->near_d = (int16_t)(UW_FOG_NEAR + ((B2_FAR_NEAR - UW_FOG_NEAR) * fog_out) / 256);
    l->far_d  = (int16_t)(UW_FOG_FAR  + ((B2_FAR_FAR  - UW_FOG_FAR)  * fog_out) / 256);
    l->r = SKY_FOG_R;
    l->g = SKY_FOG_G;
    l->b = SKY_FOG_B;
    l->light = (int16_t)light;
}

/* THE DEATH'S SHOT, from the middle's side of it, so there is always room. In the
   middle itself, from the player's. */
static void death_begin(void) {
    int32_t x, y, z, ux = 0, uz = -4096;
    cdaudio_stop();
    sound_stop(SFX_LASER);
    sound_stop(SFX_ROAR);
    camera_anchor_player(cam_x, cam_y, cam_z);
    anzu_enraged_dies(B2_T_D_PAN);
    anzu_enraged_death_place(&x, &y, &z);
    if (anzu_unit(ANR_X - x, ANR_Z - z, &ux, &uz) < 700)
        anzu_unit(cam_x - x, cam_z - z, &ux, &uz);
    shot_x = x + ((ux * B2_D_BACK) >> 12);
    shot_z = z + ((uz * B2_D_BACK) >> 12);
    /* Its bearing as seen from there: no arctangent in this SDK, so turned to. */
    int32_t rot = cam_rot;
    while (anzu_turn(&rot, -ux, -uz, 64) < 4090) ;
    anzu_cam_to(shot_x, y + B2_D_CAM_Y, shot_z, rot,
                anzu_cam_aim(B2_D_AIM_Y - B2_D_CAM_Y, B2_D_BACK), B2_T_D_PAN);
    enter(B2_D_PAN);
}

void anzu_boss2_update(void) {
    if (current_area != STATE_CAGED_PILLARS || state == B2_OFF) return;
    int rising = 0;
    t++;
    if (state < B2_FIGHT) anzu_fx_clock++;      /* the fight ticks it after that */
    anzu_enraged_update();
    anzu_enraged_fight_update();
    if (state >= B2_D_PAN) anzu_enraged_death_face(shot_x, shot_z);

    switch (state) {
    case B2_BLACK:
        if (t == 1) cdaudio_play(CDAUDIO_ENRAGED_TRACK, 1);
        if (t >= B2_T_BLACK) enter(B2_FADE);
        break;

    case B2_FADE:
        light = ramp(t, B2_T_FADE);
        if (t >= B2_T_FADE + B2_T_LOOK) {
            anzu_cam_cut(B2_NEAR_XZ, B2_NEAR_Y, B2_NEAR_XZ, B2_NEAR_ROT,
                         anzu_cam_aim(B2_PILLAR_AIM - B2_NEAR_Y, B2_NEAR_DIST));
            enter(B2_FIRST);
        }
        break;

    case B2_FIRST:
        raise(0, t - B2_T_REST);
        rising = t > B2_T_REST && t < B2_T_REST + B2_T_RISE;
        if (t >= B2_T_REST + B2_T_RISE + B2_T_REST) {
            anzu_cam_cut(B2_MID_XZ, B2_MID_Y, B2_MID_XZ, corner_rot[1] + B2_PAN_OFF,
                         anzu_cam_aim(B2_PILLAR_AIM - B2_MID_Y, B2_MID_DIST));
            enter(B2_OTHERS);
        }
        break;

    case B2_OTHERS: {
        int32_t turned = pan_turned(t);
        int i;
        cam_rot = (corner_rot[1] + B2_PAN_OFF - turned) & 4095;
        for (i = 1; i < ANZU_PILLARS; i++) {
            /* Corner i is a quarter turn past the one before. */
            if (began[i] == 0 && turned >= B2_PAN_OFF + (i - 1) * 1024 - B2_IN_VIEW)
                began[i] = t;
            if (began[i]) {
                raise(i, t - began[i]);
                rising |= t < began[i] + B2_T_RISE;
            }
        }
        if (t >= B2_T_PAN && t >= began[ANZU_PILLARS - 1] + B2_T_RISE) {
            anzu_cam_to(ANR_X, B2_BOSS_Y, B2_BOSS_Z, 0,
                        anzu_cam_aim(B2_BOSS_AIM - B2_BOSS_Y, ANR_Z - B2_BOSS_Z), B2_T_BACK);
            enter(B2_BACK);
        }
        break;
    }

    case B2_BACK:
        /* The last pillar's own rest, before the camera leaves it. */
        raise(ANZU_PILLARS - 1, B2_T_RISE + t);
        if (t <= B2_T_REST) break;
        anzu_cam_step(t - B2_T_REST, 1);
        if (t >= B2_T_REST + B2_T_BACK) enter(B2_BOSS);
        break;

    case B2_BOSS:
        anzu_enraged_show(ramp(t, B2_T_RED) + ramp(t - B2_T_RED, B2_T_BODY));
        if (t >= B2_T_RED + B2_T_BODY + B2_T_HOLD) { sound_play(SFX_DMNSPEAK); enter(B2_LINE1); }
        break;

    case B2_LINE1:
        if (t >= B2_T_LINE) { sound_play(SFX_DMNSPEAK); enter(B2_LINE2); }
        break;

    case B2_LINE2:
        if (t >= B2_T_LINE) {
            anzu_cam_to(save_cx, save_cy, save_cz, save_crot, 0, B2_T_OUT);
            enter(B2_OUT);
        }
        break;

    case B2_OUT:
        anzu_cam_step(t, 0);
        fog_out = 256 - ramp(t, B2_T_OUT);
        if (t >= B2_T_OUT) {
            cam_vy = save_cvy;
            camera_release_player();
            anzu_enraged_fight_begin();
            enter(B2_FIGHT);
        }
        break;

    case B2_FIGHT:
        if (anzu_enraged_health() <= 0 && !game_over) death_begin();
        break;

    case B2_D_PAN:
        /* The fog out of the shot, as in the opening. */
        fog_out = ramp(t, B2_T_D_PAN);
        anzu_cam_step(t, 1);
        if (t >= B2_T_D_PAN) { beat = 0; enter(B2_D_PULSE); }
        break;

    case B2_D_PULSE: {
        if (t == B2_D_EXPLODE) sound_play(SFX_EXPLODE);
        beat += B2_T_D_BEAT0 + ((B2_T_D_BEAT1 - B2_T_D_BEAT0) * t) / B2_T_D_PULSE;
        /* Up from nothing and back; it goes on to FULL from the top of one. */
        int32_t l = 128 - (icos(beat & 4095) >> 5);
        if (t >= B2_T_D_PULSE && l > 240) { enter(B2_D_FULL); l = 256; }
        anzu_enraged_glow((l * 230) >> 8, (l * 16) >> 8, (l * 8) >> 8);
        break;
    }

    case B2_D_FULL:
        anzu_enraged_glow(230 + (25 * ramp(t, B2_T_D_FULL)) / 256, 16, 8);
        if (t >= B2_T_D_FULL) enter(B2_D_WHITE);
        break;

    case B2_D_WHITE: {
        int32_t l = ramp(t, B2_T_D_WHITE);
        anzu_enraged_glow(255, 16 + ((239 * l) >> 8), 8 + ((247 * l) >> 8));
        if (t >= B2_T_D_WHITE) enter(B2_D_FADE);
        break;
    }

    case B2_D_FADE:
        white = (ramp(t, B2_T_D_FADE) * 255) >> 8;
        if (t >= B2_T_D_FADE) enter(B2_D_HOLD);
        break;

    case B2_D_HOLD:
        if (t >= B2_T_D_HOLD) enter(B2_END);
        break;

    default:
        break;
    }
    rumble(rising);
}

void anzu_boss2_draw_overlay(RenderContext *ctx) {
    if (state == B2_LINE1) anzu_speech(ctx, "NO MERE MORTAL CAN DEFEAT ME!", 0);
    if (state == B2_LINE2) anzu_speech(ctx, "BOW DOWN TO ME NOW OR I SHALL PROLONG",
                                       "YOUR SUFFERING FOR ETERNITY!");
    anzu_white(ctx, white);
}

void anzu_white(RenderContext *ctx, int32_t level) {
    if (level <= 0) return;
    /* src/descent_to_hell.c's: added over everything, and the sign-off's wash in the
       slot in front takes it away again. */
    if (ctx->next_packet + sizeof(TILE) + sizeof(DR_TPAGE) >
        ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH) return;
    uint32_t *ot = &ctx->buffers[ctx->active_buffer].ot[B2_WHITE_OT];
    TILE *tl = (TILE *)ctx->next_packet;
    setTile(tl);
    setSemiTrans(tl, 1);
    setRGB0(tl, level, level, level);
    setXY0(tl, 0, 0);
    setWH(tl, SCREEN_XRES, SCREEN_YRES);
    addPrim(ot, tl);
    ctx->next_packet += sizeof(TILE);
    DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;    /* after the tile: LIFO */
    setDrawTPage(dp, 0, 0, getTPage(0, 1, 0, 0));
    addPrim(ot, dp);
    ctx->next_packet += sizeof(DR_TPAGE);
}
