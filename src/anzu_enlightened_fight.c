#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include "render.h"
#include "camera.h"
#include "player.h"             /* game_over */
#include "sound.h"
#include "anzu.h"               /* the bar's and the flash's times */
#include "anzu_fx.h"
#include "anzu_light.h"
#include "anzu_enlightened.h"

/* THE ANZU ENLIGHTENED'S FIGHT: anzu_enlightened.h. Everything targets player_x/y/z(),
   never cam_*. */

#define E_IDLE_T        120         /* the brief's 2 s                        */
#define E_IDLE_TICKS      3         /* ...which is the float twice through    */

/* ---- The grid and its light --------------------------------------------------------- */
#define E_GRID            9
#define E_CELL(i)     ((int16_t)(((i) * 4800) / E_GRID))
#define E_BEAMS          10
#define E_L_WHITE        90         /* the brief's 1.5 s                      */
#define E_L_TURN         10
#define E_L_RED         120         /* 2 s                                    */
#define E_L_GONE         30         /* 0.5 s                                  */
#define E_L_RISE         45         /* white, climbing                        */
#define E_L_HEIGHT      460         /* over twice the player's eye            */
#define E_L_DAMAGE       25

/* ---- The fireballs ------------------------------------------------------------------- */
#define E_FB_COUNT       20
#define E_FB_AIMED        7
#define E_FB_GAP         30         /* 0.5 s                                  */
#define E_FB_POOL         8         /* the longest is ~170 frames in the air  */
#define E_FB_SPEED       55
#define E_FB_DAMAGE      20
#define E_FB_CORE       100
#define E_FB_EDGE       215
#define E_FB_HIT        185
#define E_FB_AIM_DROP    70         /* the Emergent's: chest, not eye         */
#define E_FB_GONE       900         /* down through the air under the arena   */
#define E_FB_SPREAD     220

/* ---- The glide ------------------------------------------------------------------------- */
/* TWICE THE SAME FLIGHT, a quarter turn apart: `s` along the pass from the arena's
   middle, `w` to the side it comes up on. The first goes south and comes up in the east,
   the second west and comes up in the north, which is home. Each leg starts at the speed
   the one before ended at (a quadratic: twice the control point's distance over the
   time). Eye level is E_LOW: the glide's body is 500 above its origin. */
#define E_LOW           311
#define E_LEGS            6
static const struct { int16_t s, w, y; } way[E_LEGS * 2 + 1] = {
    { -2900,    0,  -200 },                             /* where it hangs         */
    { -3140,    0,  -380 }, { -3380,    0,  -450 },     /* tips, and draws back   */
    { -3380,    0, E_LOW }, { -2300,    0, E_LOW },     /* swoops to the edge     */
    {   400,    0, E_LOW }, {  3100,    0, E_LOW },     /* 45 a frame, right over */
    {  4400,    0,   850 }, {  2950,  920,  1300 },     /* round and down         */
    {   608, 2444,  2200 }, {   160, 2780,   440 },     /* under the arena        */
    {     0, 2900,  -200 }, {     0, 2900,  -200 },     /* up, and coming to rest */
};
static const uint8_t leg_t[E_LEGS] = { 44, 48, 120, 58, 112, 40 };
#define E_LEG_OVER        2
#define E_LEG_REST        5
#define E_FLOAT_T        40         /* and to the end of the float's loop     */

typedef enum { E_OFF = 0, E_IDLE, E_RAISE, E_HOLD, E_LOWER, E_GLIDE, E_DYING } FightState;
enum { ATK_BEAMS = 0, ATK_GLIDE, ATK_FIRE, ATK_COUNT };

static FightState ai;
static int32_t t;
static int     attack;
static int16_t health, flash_t, bar_t;
static int32_t lit, staff;                  /* its glow, and the staff's: 0..256 */

static LightBox box[E_BEAMS];
static int     boxes;
static int32_t light_t;                     /* 0 = none                       */
static int     light_hit;

static struct { int32_t x, y, z, vx, vy, vz; int16_t t; } ball[E_FB_POOL];
static int     shots, aimed;                /* left to fire, and of those at the player */

static int     pass, leg;
static struct { int32_t x0, y0, z0, x1, y1, z1, len; } fall;        /* dying */

static void enter(FightState s) { ai = s; t = 0; }

int anzu_enlightened_health(void) { return health; }

int anzu_enlightened_vulnerable(void) {
    if (health <= 0) return 0;
    if (ai == E_RAISE) return attack == ATK_BEAMS;
    if (ai == E_HOLD)  return 1;
    return ai == E_GLIDE && (pass == 0 || leg <= E_LEG_OVER);
}

void anzu_enlightened_damage(void) {
    if (!anzu_enlightened_vulnerable()) return;
    health--;
    flash_t = ANZ_FLASH_FRAMES;
    bar_t   = ANZ_BAR_FRAMES;
    sound_play(SFX_AXEHIT);
}

static void clear_attacks(void) {
    int i;
    light_t = lit = staff = 0;
    flash_t = bar_t = 0;
    for (i = 0; i < E_FB_POOL; i++) ball[i].t = 0;
    sound_stop(SFX_LIGHT_BEAM);
    sound_stop(SFX_ENL_SPEECH);
}

void anzu_enlightened_fight_reset(void) {
    enter(E_OFF);
    health = ANL_MAX_HEALTH;
    attack = -1;
    clear_attacks();
}

void anzu_enlightened_fight_begin(void) {
    anzu_enlightened_fight_reset();
    enter(E_IDLE);
}

/* ---- The light ---------------------------------------------------------------------------- */
/* Its sound starts with the white and is as long as white and red together. */
static void light_begin(void) {
    light_t   = 1;
    light_hit = 0;
    sound_play(SFX_LIGHT_BEAM);
}

static int cell_of(int32_t p) {
    int c = (p * E_GRID) / 4800;
    return c < 0 ? 0 : c >= E_GRID ? E_GRID - 1 : c;
}

/* Any square but the four corners, which the walls cut off. */
static int random_cell(void) {
    int c;
    do c = rand() % (E_GRID * E_GRID);
    while (c % (E_GRID - 1) == 0 && (c < E_GRID || c >= E_GRID * (E_GRID - 1)));
    return c;
}

static void light_squares(void) {
    int cell[E_BEAMS], n, k;
    cell[0] = cell_of(player_z()) * E_GRID + cell_of(player_x());
    for (n = 1; n < E_BEAMS; n++)
        do {
            cell[n] = random_cell();
            for (k = 0; cell[k] != cell[n]; k++) ;
        } while (k < n);
    for (n = 0; n < E_BEAMS; n++) {
        int x = cell[n] % E_GRID, z = cell[n] / E_GRID;
        box[n].x0 = E_CELL(x); box[n].x1 = E_CELL(x + 1);
        box[n].z0 = E_CELL(z); box[n].z1 = E_CELL(z + 1);
    }
    boxes = E_BEAMS;
    light_begin();
}

/* Columns 3, 5 and 7, or rows on the second pass. */
static void light_lanes(void) {
    int k;
    for (k = 0; k < 3; k++) {
        int16_t a = E_CELL(2 + k * 2), b = E_CELL(3 + k * 2);
        box[k].x0 = pass ? 0    : a;  box[k].z0 = pass ? a : 0;
        box[k].x1 = pass ? 4800 : b;  box[k].z1 = pass ? b : 4800;
    }
    boxes = 3;
    light_begin();
}

static void light_tick(void) {
    int32_t px = player_x(), pz = player_z(), out;
    int k;
    if (light_t <= 0) return;
    light_t++;
    out = light_t - (E_L_WHITE + E_L_TURN + E_L_RED);
    if (out >= E_L_GONE) { light_t = 0; return; }
    if (out > 0 || light_t < E_L_WHITE + E_L_TURN || light_hit || game_over) return;
    for (k = 0; k < boxes; k++)
        if (px >= box[k].x0 && px < box[k].x1 && pz >= box[k].z0 && pz < box[k].z1) {
            light_hit = 1;
            anzu_hurt_player(E_L_DAMAGE);
            return;
        }
}

static void light_draw(RenderContext *ctx) {
    int32_t up = E_L_HEIGHT, level = 256, red = 256, turned = light_t - E_L_WHITE;
    int32_t out = turned - E_L_TURN - E_L_RED;
    if (light_t < E_L_RISE) {
        int32_t q = E_L_RISE - light_t;
        up = E_L_HEIGHT - (E_L_HEIGHT * q * q) / (E_L_RISE * E_L_RISE);
    }
    if (light_t < 16)       level = light_t * 16;
    if (turned <= 0)        red = 0;
    else if (turned < E_L_TURN) red = (256 * turned) / E_L_TURN;
    if (out > 0)            level = 256 - (256 * out) / E_L_GONE;
    anzu_light_boxes(ctx, box, boxes, up, level, red);
}

/* ---- The fireballs ------------------------------------------------------------------------- */
static void ball_fire(void) {
    int i, c, at_player = rand() % shots < aimed;       /* so the last ones make it up */
    int32_t tx, ty, tz, dx, dz, u, y;
    shots--;
    if (at_player) {
        aimed--;
        tx = player_x(); ty = player_y() + E_FB_AIM_DROP; tz = player_z();
    } else {
        c  = random_cell();
        tx = E_CELL(c % E_GRID) + 4800 / E_GRID / 2 + rand() % (2 * E_FB_SPREAD) - E_FB_SPREAD;
        tz = E_CELL(c / E_GRID) + 4800 / E_GRID / 2 + rand() % (2 * E_FB_SPREAD) - E_FB_SPREAD;
        ty = 0;
    }
    for (i = 0; i < E_FB_POOL && ball[i].t; i++) ;
    if (i == E_FB_POOL) return;
    anzu_enlightened_staff(&ball[i].x, &ball[i].y, &ball[i].z);
    dx = tx - ball[i].x; y = ty - ball[i].y; dz = tz - ball[i].z;
    u = anzu_isqrt(dx * dx + y * y + dz * dz) + 1;
    ball[i].vx = (dx * E_FB_SPEED) / u;
    ball[i].vy = (y  * E_FB_SPEED) / u;
    ball[i].vz = (dz * E_FB_SPEED) / u;
    ball[i].t  = 1;
    sound_play(SFX_FIREBALL);
}

static void balls_tick(void) {
    int i;
    for (i = 0; i < E_FB_POOL; i++) {
        if (!ball[i].t) continue;
        ball[i].x += ball[i].vx;
        ball[i].y += ball[i].vy;
        ball[i].z += ball[i].vz;
        if (++ball[i].t > 240 || ball[i].y > E_FB_GONE) { ball[i].t = 0; continue; }
        if (game_over) continue;
        int32_t x = player_x() - ball[i].x, z = player_z() - ball[i].z;
        int32_t y = player_y() + E_FB_AIM_DROP - ball[i].y;
        if (x > 400 || x < -400 || z > 400 || z < -400 || y > 400 || y < -400) continue;
        if (x * x + y * y + z * z > E_FB_HIT * E_FB_HIT) continue;
        ball[i].t = 0;
        anzu_hurt_player(E_FB_DAMAGE);
    }
}

/* ---- Flying ---------------------------------------------------------------------------------- */
static void face(int32_t dx, int32_t dz, int32_t rate) {
    int32_t ux, uz;
    if (anzu_unit(dx, dz, &ux, &uz)) anzu_turn(&anl_yaw, ux, uz, rate);
}

static void tip(int32_t to) {
    int32_t d = to - anl_pitch, s = d / 6;
    anl_pitch += s ? s : d > 0 ? 1 : d < 0 ? -1 : 0;
}

/* This leg, t frames in. */
static void fly(void) {
    int32_t x0 = anl_x, y0 = anl_y, z0 = anl_z, s, w, len = leg_t[leg];
    if (t >= len) {
        s = way[leg * 2 + 2].s; w = way[leg * 2 + 2].w; anl_y = way[leg * 2 + 2].y;
    } else {
        int32_t p = (t * 1024) / len, q, a, b, c;
        if (leg == 0) p = (((p * p) >> 10) * (3 * 1024 - 2 * p)) >> 10;     /* from a standstill, to one */
        q = 1024 - p;
        a = (q * q) >> 8; b = (2 * p * q) >> 8; c = (p * p) >> 8;           /* of 4096 */
        s     = (way[leg * 2].s * a + way[leg * 2 + 1].s * b + way[leg * 2 + 2].s * c) >> 12;
        w     = (way[leg * 2].w * a + way[leg * 2 + 1].w * b + way[leg * 2 + 2].w * c) >> 12;
        anl_y = (way[leg * 2].y * a + way[leg * 2 + 1].y * b + way[leg * 2 + 2].y * c) >> 12;
    }
    anl_x = ANL_X + (pass ? -s : w);
    anl_z = 2400  + (pass ? w : -s);

    /* Nose along the way it is going, but for drawing back and coming to rest. */
    if (leg == 0 || leg == E_LEG_REST) {
        tip(0);
        if (leg) face(pass ? 0 : -1, pass ? -1 : 0, 72);
        return;
    }
    int32_t dx = anl_x - x0, dy = anl_y - y0, dz = anl_z - z0;
    int32_t run = anzu_isqrt(dx * dx + dz * dz) + 1;
    int32_t up  = (dy * 652) / run;
    tip(up > 480 ? 480 : up < -480 ? -480 : up);
    if (run > 8) face(dx, dz, 72);
}

static void glide_pass(int k) {
    pass = k;
    leg  = 0;
    anzu_enlightened_play(ANL_GLIDE, 0, ANL_HOLD - 1, 0, ANL_TICKS);
    light_lanes();
    enter(E_GLIDE);
}

static void glide_tick(void) {
    if (leg == E_LEGS) {                    /* up in the east: it floats a moment */
        tip(0);
        face(-1, 0, 72);
        if (t >= E_FLOAT_T && anzu_enlightened_float_start()) glide_pass(1);
        return;
    }
    fly();
    if (leg == E_LEG_REST) anzu_enlightened_settle();
    else if (anzu_enlightened_clip_done())
        anzu_enlightened_play(ANL_GLIDE, ANL_HOLD, ANL_HOLD_LAST, 1, ANL_TICKS);
    if (t < leg_t[leg]) return;
    t = 0;
    if (++leg == E_LEG_OVER) sound_play(SFX_ENL_SPEECH);    /* at the edge, and across */
    if (leg == E_LEGS && pass) enter(E_IDLE);
}

/* ---- All of it ---------------------------------------------------------------------------------- */
static void attack_begin(void) {
    int a = rand() % ATK_COUNT;
    if (a == attack) a = (a + 1 + rand() % (ATK_COUNT - 1)) % ATK_COUNT;
    attack = a;
    if (a == ATK_GLIDE) { glide_pass(0); return; }
    anzu_enlightened_play(ANL_RAISE, 0, ANL_HOLD - 1, 0, ANL_TICKS);
    enter(E_RAISE);
}

static void lower(void) {
    anzu_enlightened_settle();
    enter(E_LOWER);
}

static void ai_tick(void) {
    t++;
    switch (ai) {
    case E_IDLE:
        tip(0);
        face(0, -1, 72);
        /* The two seconds are of the float, from its first frame. */
        if (t == 1) anzu_enlightened_play(ANL_FLOAT, 0, ANL_FLOAT_LAST, 1, E_IDLE_TICKS);
        if (t > E_IDLE_T && anzu_enlightened_float_start()) attack_begin();
        break;

    case E_RAISE:
        if (!anzu_enlightened_clip_done()) break;
        anzu_enlightened_play(ANL_RAISE, ANL_HOLD, ANL_HOLD_LAST, 1, ANL_TICKS);
        if (attack == ATK_BEAMS) light_squares();
        else                     { shots = E_FB_COUNT; aimed = E_FB_AIMED; }
        enter(E_HOLD);
        break;

    case E_HOLD:
        if (attack == ATK_BEAMS) {
            if (light_t == 0) lower();
            break;
        }
        if (staff < 256) staff += 16;
        if (t % E_FB_GAP == 0) ball_fire();
        if (shots == 0) lower();
        break;

    case E_LOWER:
        anzu_enlightened_settle();
        if (anzu_enlightened_float_start()) enter(E_IDLE);
        break;

    case E_GLIDE:
        glide_tick();
        break;

    case E_DYING:
        anzu_enlightened_settle();
        tip(0);
        if (t >= fall.len) { anl_y = fall.y1; break; }
        anl_y = fall.y0 + ((fall.y1 - fall.y0) * t) / fall.len;
        face(fall.x1 - anl_x, fall.z1 - anl_z, 72);
        break;

    default:
        break;
    }
}

void anzu_enlightened_fight_update(void) {
    if (ai == E_OFF) return;
    anzu_fx_clock++;
    if (flash_t > 0) flash_t--;
    if (bar_t   > 0) bar_t--;
    if (!anzu_enlightened_body()) return;   /* never loaded: an empty sky */
    ai_tick();
    if (ai == E_DYING) return;              /* the director has its light */
    light_tick();
    balls_tick();
    if (ai != E_HOLD && staff > 0) staff -= 16;
    if (anzu_enlightened_vulnerable()) { if (lit < 256) lit += 16; }
    else if (lit > 0)                  lit -= 16;
    anzu_enlightened_glow((lit * (112 + (isin((anzu_fx_clock * 70) & 4095) >> 7))) >> 8);
    anzu_enlightened_flash(flash_t > 0);
}

void anzu_enlightened_dies(int32_t frames, int32_t cx, int32_t cz) {
    clear_attacks();
    anzu_enlightened_glow(0);
    anzu_enlightened_flash(0);
    fall.y0  = anl_y;
    fall.y1  = anl_y < ANL_Y ? anl_y : ANL_Y;
    fall.x1  = cx;
    fall.z1  = cz;
    fall.len = frames;
    enter(E_DYING);
}

void anzu_enlightened_fight_draw(RenderContext *ctx) {
    const AnzuBody *b = anzu_enlightened_body();
    int i;
    if (ai == E_OFF || ai == E_DYING || !b) return;
    if (light_t > 0) light_draw(ctx);
    for (i = 0; i < E_FB_POOL; i++) {
        if (!ball[i].t) continue;
        /* Out of the staff small, and gone in the air under the arena. */
        int32_t k = ball[i].t < 12 ? ball[i].t * 21 : 256;
        if (ball[i].y > E_FB_GONE - 512) k = (E_FB_GONE - ball[i].y) / 2;
        anzu_light_fire(ctx, ball[i].x, ball[i].y, ball[i].z, (E_FB_CORE * k) >> 8,
                        (E_FB_EDGE * k) >> 8, 256, i * 700);
    }
    if (staff > 0) {
        int32_t x, y, z;
        anzu_enlightened_staff(&x, &y, &z);
        anzu_light_fire(ctx, x, y, z, 60, 170, staff, 0);
    }
    if (bar_t > 0) {
        anzu_place_parts(b);
        anzu_bar(ctx, anzu_px[0], anzu_py0[0], anzu_pz[0], health, ANL_MAX_HEALTH);
    }
}
