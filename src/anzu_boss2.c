#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include "render.h"
#include "camera.h"
#include "cdaudio.h"
#include "title.h"              /* STATE_CAGED_PILLARS, current_area */
#include "underworld.h"         /* the chapter's fog distances */
#include "anzu_cam.h"
#include "anzu_pillars.h"
#include "anzu_enraged.h"
#include "anzu_boss2.h"

/* See anzu_boss2.h. */

/* ---- Timing, in frames at 60 fps -------------------------------------------------- */
#define B2_T_BLACK     120      /* the music alone                            */
#define B2_T_FADE      240      /* 4 s: the brief's                           */
#define B2_T_LOOK       60      /* the whole arena, lit                       */
#define B2_T_RISE      150      /* a pillar, floor to full height: all four   */
#define B2_T_REST       30      /* the first one's, before and after          */
#define B2_T_PAN       480      /* 8 s: past the other three without a pause  */
#define B2_T_PAN_EASE   40      /* getting going, and coming to rest          */
#define B2_T_BACK       90      /* out to the boss's shot                     */
#define B2_T_RED        80      /* the red light                              */
#define B2_T_BODY      100      /* ...and the body out of it                  */
#define B2_T_HOLD       75
#define B2_T_OUT        90      /* back to the player                         */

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
    B2_OUT,
    B2_FIGHT,                   /* free play: the fight goes here */
} B2State;

static B2State state;
static int32_t t;
static int32_t began[ANZU_PILLARS];     /* the frame each came into view      */
static int32_t light, fog_out;  /* 0..256 each                                */
static int32_t save_cx, save_cy, save_cz, save_crot, save_cvy;

/* The corners' bearings from the middle: SW, SE, NE, NW. */
static const int16_t corner_rot[ANZU_PILLARS] = { 2560, 1536, 512, 3584 };

int anzu_boss2_cutscene(void) { return state > B2_OFF && state < B2_FIGHT; }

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

void anzu_boss2_reset(void) {
    int i;
    enter(B2_OFF);
    light   = 256;
    fog_out = 0;
    for (i = 0; i < ANZU_PILLARS; i++) { anzu_pillars_set(i, 0); began[i] = 0; }
    anzu_enraged_reset();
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

void anzu_boss2_update(void) {
    if (current_area != STATE_CAGED_PILLARS || state == B2_OFF) return;
    t++;
    anzu_enraged_update();

    switch (state) {
    case B2_BLACK:
        if (t == 1) cdaudio_play(CDAUDIO_COURTYARD_TRACK, 1);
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
        anzu_pillars_set(0, ramp(t - B2_T_REST, B2_T_RISE));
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
            if (began[i]) anzu_pillars_set(i, ramp(t - began[i], B2_T_RISE));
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
        if (t <= B2_T_REST) break;
        anzu_cam_step(t - B2_T_REST, 1);
        if (t >= B2_T_REST + B2_T_BACK) enter(B2_BOSS);
        break;

    case B2_BOSS:
        anzu_enraged_show(ramp(t, B2_T_RED) + ramp(t - B2_T_RED, B2_T_BODY));
        if (t >= B2_T_RED + B2_T_BODY + B2_T_HOLD) {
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
            anzu_enraged_perform(1);    /* until there is a fight */
            enter(B2_FIGHT);
        }
        break;

    default:
        break;
    }
}
