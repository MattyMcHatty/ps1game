#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include "render.h"
#include "camera.h"
#include "title.h"              /* STATE_ANZU_SKY, current_area */
#include "player.h"             /* game_over */
#include "cdaudio.h"
#include "anzu_cam.h"
#include "anzu_fx.h"            /* anzu_unit, anzu_turn, anzu_speech, anzu_white, anzu_black */
#include "anzu_enlightened.h"
#include "sound.h"
#include "anzu_boss3.h"

/* See anzu_boss3.h. */

/* ---- Timing, in frames at 60 fps -------------------------------------------------- */
#define B3_T_HIGH      240      /* 4 s: the brief's                           */
#define B3_T_FADE      120      /* ...the first two of them out of the white  */
#define B3_T_RISE      600      /* the whole climb                            */
#define B3_T_SLOW      180      /* ...the last of it coming to rest           */
#define B3_T_PAN       210      /* tail to head                               */
#define B3_T_SETTLED    30      /* on its face, still, before the cuts        */
#define B3_T_CUT        30      /* 0.5 s each: the brief's                    */
#define B3_T_QUIET      30      /* the snare, before it speaks                */
#define B3_T_LINE      241      /* SFX_ENL_SPEECH, 4.01 s                     */
#define B3_T_OUT       180      /* 3 s: the brief's                           */

/* ---- The death -------------------------------------------------------------------- */
#define B3_T_D_PAN     120      /* the camera to it, and it upright           */
#define B3_T_D_PAUSE    60      /* 1 s: the brief's                           */
#define B3_T_D_FADE     45      /* to black: the video comes out of it       */

#define B3_SNARE_VOL (SOUND_VOL_MAX / 2)
#define B3_LIGHT_HOLD 1024      /* of 4096 of the climb: still all white      */

/* ---- The shots -------------------------------------------------------------------- */
/* The second stage's wide one: outside the south side and above. */
#define B3_HIGH_X     2400
#define B3_HIGH_Y   (-3600)
#define B3_HIGH_Z   (-1900)
#define B3_HIGH_PITCH  514      /* 45 degrees */
/* Straight on, near level with where its head ends. */
#define B3_FAR_Y    (ANL_Y - 485)
#define B3_FAR_Z    (ANL_Z - 1600)
#define B3_BELOW      1100      /* it starts this far down: just out of the picture */
/* Close up: what is in the middle of the picture, from its origin. */
#define B3_NEAR_DIST   480
#define B3_TAIL_X       60
#define B3_TAIL_Y    (-80)
#define B3_HEAD_X       20
#define B3_HEAD_Y   (-655)

typedef struct { int16_t x, y, z, rot, pitch, dist; } Look;
static const Look cuts[] = {
    { -180, -725, -35,  400, -170, 230 },       /* the staff's tip, from below  */
    { -195, -500,  70, 2260,    0, 440 },       /* its right wing, from behind  */
    {   19, -680,  30,  300,  120, 270 },       /* the halo, from above         */
};
/* Looking down at the whole of it, clear of the text under it. */
static const Look speaks = { 10, -365, 0, 0, 400, 1150 };
static const char *const lines[] = {
    "I HAVE ASCENDED",
    "I WILL SCORCH THIS EARTH",
    "THIS IS YOUR FATE",
    "YOUR EXISTENCE IS FUTILE",
};
#define B3_LINES ((int)(sizeof lines / sizeof lines[0]))
static const char *const last_words[] = {
    "IT CANNOT BE",
    "YOU ARE BUT A MORTAL",
    "CURSE YOU! CURSE YOU ALL!",
};
#define B3_LAST_WORDS ((int)(sizeof last_words / sizeof last_words[0]))
#define B3_CUTS ((int)(sizeof cuts / sizeof cuts[0]))

typedef enum { B3_OFF = 0, B3_HIGH, B3_FAR, B3_CLOSE, B3_CUT, B3_QUIET,
               B3_LINE, B3_OUT, B3_PLAY,
               B3_D_PAN, B3_D_PAUSE, B3_D_LINE, B3_D_FADE, B3_END } B3State;

static B3State state;
static int32_t t, climb;        /* in this state; since the climb began       */
static int     cut;             /* which cut, then which line                 */
static int32_t white, black;
static int32_t save_cx, save_cy, save_cz, save_crot, save_cvy;

int anzu_boss3_cutscene(void) { return state != B3_OFF && state != B3_PLAY; }
int anzu_boss3_finished(void) { return state == B3_END; }

static void enter(B3State s) { state = s; t = 0; }

/* How much of the climb is done, 0..4096: one speed, then slowing to a stop. */
static int32_t climbed(int32_t f) {
    const int32_t run = B3_T_RISE - B3_T_SLOW / 2;
    if (f >= B3_T_RISE)             return 4096;
    if (f <= B3_T_RISE - B3_T_SLOW) return (4096 * f) / run;
    f = B3_T_RISE - f;
    return 4096 - (2048 * f * f) / (B3_T_SLOW * run);
}

/* Cut to a look at (x, y, z), from `dist` back along it. */
static void look_at(int32_t x, int32_t y, int32_t z, int32_t rot, int32_t pitch, int32_t dist) {
    int32_t flat = (dist * icos(pitch)) >> 12;
    anzu_cam_cut(x - ((flat * isin(rot)) >> 12), y - ((dist * isin(pitch)) >> 12),
                 z - ((flat * icos(rot)) >> 12), rot, pitch);
}

static void cut_to(const Look *c) {
    sound_play_vol(SFX_SNARE, B3_SNARE_VOL);
    look_at(ANL_X + c->x, ANL_Y + c->y, ANL_Z + c->z, c->rot, c->pitch, c->dist);
}

/* Up its body, then with its head, wherever the climb has it. */
static void close_up(int32_t down) {
    int32_t p = t >= B3_T_PAN ? 256 : (t * 256) / B3_T_PAN;
    p = (p * p * (768 - 2 * p)) >> 16;
    look_at(ANL_X + B3_TAIL_X + (((B3_HEAD_X - B3_TAIL_X) * p) >> 8),
            ANL_Y + down + B3_TAIL_Y + (((B3_HEAD_Y - B3_TAIL_Y) * p) >> 8),
            ANL_Z, 0, 0, B3_NEAR_DIST);
}

void anzu_boss3_reset(void) {
    enter(B3_OFF);
    white = black = 0;
    sound_stop(SFX_SNARE);
    sound_stop(SFX_ENL_SPEECH);
    anzu_enlightened_reset();
    anzu_enlightened_fight_reset();
}

/* Cut to the high shot AT ONCE, so the room's first frame is the scene's. */
void anzu_boss3_enter(void) {
    anzu_boss3_reset();
    save_cx = cam_x; save_cy = cam_y; save_cz = cam_z;
    save_crot = cam_rot; save_cvy = cam_vy;
    camera_anchor_player(save_cx, save_cy, save_cz);
    anzu_cam_cut(B3_HIGH_X, B3_HIGH_Y, B3_HIGH_Z, 0, B3_HIGH_PITCH);
    anzu_enlightened_drop(ANL_HIDDEN);      /* the high shot is of the arena */
    anzu_enlightened_glow(255);
    white = 255;
    climb = 0;
    enter(B3_HIGH);
}

/* ---- The death ------------------------------------------------------------------------ */
/* The lines' own shot, from the side of it the player is on. */
static void death_begin(void) {
    int32_t ux = 0, uz = -4096, y = anl_y < ANL_Y ? anl_y : ANL_Y, rot = cam_rot, k;
    cdaudio_stop();
    camera_anchor_player(cam_x, cam_y, cam_z);
    anzu_unit(cam_x - anl_x, cam_z - anl_z, &ux, &uz);
    /* No arctangent in this SDK, so turned to. */
    for (k = 0; k < 200 && anzu_turn(&rot, -ux, -uz, 64) < 4094; k++) ;
    k = (speaks.dist * icos(speaks.pitch)) >> 12;
    anzu_enlightened_dies(B3_T_D_PAN, anl_x + ux, anl_z + uz);
    anzu_cam_to(anl_x - ((k * isin(rot)) >> 12), y + speaks.y - ((speaks.dist * isin(speaks.pitch)) >> 12),
                anl_z - ((k * icos(rot)) >> 12), rot, speaks.pitch, B3_T_D_PAN);
    enter(B3_D_PAN);
}

void anzu_boss3_update(void) {
    if (current_area != STATE_ANZU_SKY || state == B3_OFF) return;
    int32_t down = 0;
    t++;
    anzu_enlightened_update();
    anzu_enlightened_fight_update();

    if (state == B3_FAR || state == B3_CLOSE) {
        int32_t up = climbed(++climb), l = 4096 - up;
        down = (B3_BELOW * l) >> 12;
        anzu_enlightened_drop(down);
        l = l >= 4096 - B3_LIGHT_HOLD ? 255 : (255 * l) / (4096 - B3_LIGHT_HOLD);
        anzu_enlightened_glow(l);
    }

    switch (state) {
    case B3_HIGH:
        white = t >= B3_T_FADE ? 0 : 255 - (255 * t) / B3_T_FADE;
        if (t >= B3_T_HIGH) {
            sound_play_vol(SFX_SNARE, B3_SNARE_VOL);
            anzu_cam_cut(ANL_X, B3_FAR_Y, B3_FAR_Z, 0, 0);
            enter(B3_FAR);
        }
        break;

    case B3_FAR:
        if (down <= B3_BELOW / 2) { sound_play_vol(SFX_SNARE, B3_SNARE_VOL); enter(B3_CLOSE); close_up(down); }
        break;

    case B3_CLOSE:
        close_up(down);
        if (climb >= B3_T_RISE + B3_T_SETTLED) { cut = 0; cut_to(&cuts[0]); enter(B3_CUT); }
        break;

    case B3_CUT:
        if (t < B3_T_CUT) break;
        if (++cut < B3_CUTS) {
            cut_to(&cuts[cut]);
            enter(B3_CUT);
        } else {
            cut_to(&speaks);
            enter(B3_QUIET);
        }
        break;

    case B3_QUIET:
        if (t >= B3_T_QUIET) { cut = 0; sound_play(SFX_ENL_SPEECH); enter(B3_LINE); }
        break;

    case B3_LINE:
        if (t < B3_T_LINE) break;
        if (++cut < B3_LINES) {
            if (!(cut & 1)) sound_play(SFX_ENL_SPEECH);     /* the first and third */
            enter(B3_LINE);
        } else {
            anzu_cam_to(save_cx, save_cy, save_cz, save_crot, 0, B3_T_OUT);
            enter(B3_OUT);
        }
        break;

    case B3_OUT:
        anzu_cam_step(t, 1);
        if (t >= B3_T_OUT) {
            cam_vy = save_cvy;
            camera_release_player();
            anzu_enlightened_fight_begin();
            enter(B3_PLAY);
        }
        break;

    case B3_PLAY:
        if (anzu_enlightened_health() <= 0 && !game_over) death_begin();
        break;

    case B3_D_PAN:
        anzu_cam_step(t, 1);
        if (t >= B3_T_D_PAN) enter(B3_D_PAUSE);
        break;

    case B3_D_PAUSE:
        if (t >= B3_T_D_PAUSE) { cut = 0; sound_play(SFX_ENL_SPEECH); enter(B3_D_LINE); }
        break;

    case B3_D_LINE:
        if (t < B3_T_LINE) break;
        if (++cut < B3_LAST_WORDS) {
            if (!(cut & 1)) sound_play(SFX_ENL_SPEECH);     /* the first and third */
            enter(B3_D_LINE);
        } else {
            enter(B3_D_FADE);
        }
        break;

    case B3_D_FADE:
        black = (255 * t) / B3_T_D_FADE;
        if (t >= B3_T_D_FADE) enter(B3_END);
        break;

    default:
        break;
    }
}

/* Wants the plain view matrix, and leaves it. */
void anzu_boss3_draw(RenderContext *ctx) {
    anzu_enlightened_fight_draw(ctx);
}

void anzu_boss3_draw_overlay(RenderContext *ctx) {
    if (state == B3_LINE)   anzu_speech(ctx, lines[cut], 0);
    if (state == B3_D_LINE) anzu_speech(ctx, last_words[cut], 0);
    anzu_white(ctx, white);
    anzu_black(ctx, black);
}
