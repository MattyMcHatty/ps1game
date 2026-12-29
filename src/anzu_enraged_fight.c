#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "collision.h"
#include "player.h"             /* game_over */
#include "sound.h"
#include "underworld_sky.h"     /* UW_SKY_OT */
#include "anzu.h"               /* ANZ_PLAYER_WALL, the bar's and the flash's times */
#include "anzu_fx.h"
#include "anzu_pillars.h"
#include "anzu_enraged.h"

/* THE ANZU ENRAGED'S FIGHT: anzu_enraged.h. Everything targets player_x/y/z(),
   never cam_*; only a shove moves the camera, through player_knockback. */

/* ---- Flying, in units and 4096ths of a turn a frame -------------------------------- */
#define F_SPEED          30         /* a lap in ~5.5 s; a sprint is 20        */
#define F_RING         1550         /* a wing (640) clears a pillar (2263)    */
#define F_RING_Y      (-600 + ANR_CHEST)    /* chest at the pillars' tops     */
#define F_OVER_Y      (-380)        /* the feet clear of the player's head    */
#define F_OVER_R       1500         /* ...and turn here, short of the walls   */
#define F_PULL            8
#define F_TURN           64
#define F_CLIMB          12

/* ---- The pillar ---------------------------------------------------------------------- */
#define F_LAND_FROM    1900         /* sine: starts up 28 degrees before it   */
#define F_LAND_T         70
#define F_LAND_HUMP     260
#define F_PERCH_T        60         /* the brief's 1 s                        */
#define F_CHARGE_T       45         /* the golem's is 90                      */
#define F_LOCK           15         /* into the charge: half a second's warning */
#define F_FIRE_T         90
#define F_RAKE_T         36         /* the beams' feet going out              */
#define F_LEAVE_T        64
#define F_LEAVE_AHEAD   455         /* 40 degrees round, back on the ring     */
#define F_LEAVE_HUMP    150

#define F_BEAMS           5
#define F_BEAM_STEP     284         /* 25 degrees: four of them are 100       */
#define F_BEAM_NEAR     500         /* where its foot starts ...              */
#define F_BEAM_FAR     3200         /* ... and stops: 2/3 of the arena's 4800 */
#define F_BEAM_HIT_R     60         /* the golem's                            */
#define F_BEAM_DAMAGE    25
#define F_BEAM_AGAIN     60
#define F_BEAM_SEGS       9
#define F_BEAM_CLIP     128         /* nearest to the eye it is drawn         */

/* ---- The dive -------------------------------------------------------------------------- */
#define F_SWOOP_T        40
#define F_SWOOP_RISE      6
#define F_DIVE_SPEED     46
#define F_DIVE_LOW      190         /* the glide's body at the player's head  */
#define F_DIVE_PAST     700         /* and on past them, climbing             */
#define F_DIVE_NOSE     330
#define F_DIVE_PILLAR   450         /* stops this short of one                */
#define F_DIVE_MIN      500
#define F_DIVE_DAMAGE    20
#define F_DIVE_KNOCK    140
#define F_FIRE_FADE      12

/* ---- The middle ----------------------------------------------------------------------- */
#define F_BEAM_SETS       3         /* before each                            */
#define F_MID_T         100
#define F_MID_HUMP      200
#define F_MID_Y       (-110)        /* the idle's tail just off the floor ... */
#define F_MID_OPEN_Y   (-60)        /* ... and the outstretched's             */
#define F_SPIN_UP_T      50
#define F_SPIN          170         /* 2.5 turns a second                     */
#define F_SPIN_FIRE       4         /* the fire's growth a frame: 64 to full  */
#define F_SPIN_DOWN_T    75
#define F_RISE_T         28
#define F_WAVE_START    200
#define F_WAVE_RADIUS  1600         /* 2/3 of the way from there to the walls */
#define F_WAVE_T         42
#define F_WAVE_DAMAGE    20
#define F_CARRY         150         /* under ANZ_PLAYER_WALL, as every knock  */
#define F_CARRY_T        45

typedef enum {
    F_OFF = 0,          /* the director's                                     */
    F_OVER,             /* over the player's head                             */
    F_CIRCLE,
    F_LAND, F_PERCH,
    F_OPEN, F_CHARGE, F_FIRE, F_CLOSE,      /* these four: it can be hurt     */
    F_LEAVE,
    F_SWOOP, F_DIVE,
    F_TO_MID, F_SPIN_UP, F_SPIN_OPEN, F_SPIN_BURN, F_SPIN_DOWN, F_RISE,
    F_DYING,
} FightState;

static FightState ai;
static int32_t t;
static int16_t health, flash_t, bar_t, ghost_t, beam_cool;
static int32_t fire;                        /* 0..256                         */

static int     pillar, sets;
static int32_t lit;                         /* the light ...                  */
static int     lit_pillar;                  /* ... on the one it stood on     */
static int32_t lap;                         /* 16ths of 4096ths, since taking off */
static int32_t dive_at;                     /* the lap to dive at; -1 = none  */

static struct { int32_t x0, y0, z0, cx, cz, x1, y1, z1, hump, len; } path;

static int32_t mid_dx, mid_dz;                /* the middle beam, unit          */
static int32_t beam_dx[F_BEAMS], beam_dz[F_BEAMS], beam_room[F_BEAMS];
static int32_t gun_x, gun_y, gun_z;         /* where they leave the chest     */

static int32_t dive_dx, dive_dz, dive_to, dive_len, dive_gone, dive_y0;
static int8_t  dive_hit;

static int32_t spin;
static AnzuWave wave;
static int16_t carry;
static int32_t carry_x, carry_z;

static void enter(FightState s) { ai = s; t = 0; }

int anzu_enraged_health(void) { return health; }
int anzu_enraged_ghost(void)  { return ghost_t > 0; }
int anzu_enraged_vulnerable(void) {
    return health > 0 && ((ai >= F_OPEN && ai <= F_CLOSE) || (ai != F_DYING && fire > 0));
}

void anzu_enraged_damage(int dmg) {
    if (!anzu_enraged_vulnerable()) return;
    health -= dmg;
    if (health < 0) health = 0;
    flash_t = ANZ_FLASH_FRAMES;
    bar_t   = ANZ_BAR_FRAMES;
    sound_play(SFX_AXEHIT);
}

static void clear_attacks(void) {
    fire = lit = 0;
    wave.t = 0;
    carry = 0;
    beam_cool = ghost_t = bar_t = flash_t = 0;
    anzu_pillars_glow(lit_pillar, 0);
}

void anzu_enraged_fight_reset(void) {
    enter(F_OFF);
    health  = ANR_MAX_HEALTH;
    sets    = 0;
    lap     = 0;
    dive_at = -1;
    clear_attacks();
}

/* ---- Moving ------------------------------------------------------------------------------ */
static void forward(int32_t speed) {
    anr_x += (isin(anr_yaw) * speed) / 4096;
    anr_z += (icos(anr_yaw) * speed) / 4096;
}

static void climb(int32_t y, int32_t most) {
    int32_t d = y - anr_y, s = d / 8;
    if (s == 0) s = d > 0 ? 1 : d < 0 ? -1 : 0;
    anr_y += s > most ? most : s < -most ? -most : s;
}

static void face(int32_t x, int32_t z, int32_t rate) {
    int32_t ux, uz;
    if (anzu_unit(x - anr_x, z - anr_z, &ux, &uz)) anzu_turn(&anr_yaw, ux, uz, rate);
}

/* From here to there by way of a control point, so it leaves and arrives along the
   way it is flying; the height goes straight, plus a hump. */
static void path_from_here(int32_t len, int32_t hump) {
    path.x0 = anr_x; path.y0 = anr_y; path.z0 = anr_z;
    path.len = len; path.hump = hump;
}
/* The end FIRST, and no clamp after a divide (tools: the MULT pair). */
static int path_step(void) {
    if (t >= path.len) { anr_x = path.x1; anr_y = path.y1; anr_z = path.z1; return 1; }
    int32_t p = (t * 256) / path.len, q = 256 - p;
    int32_t a = q * q, b = 2 * p * q, c = p * p;
    anr_x = (path.x0 * a + path.cx * b + path.x1 * c) >> 16;
    anr_z = (path.z0 * a + path.cz * b + path.z1 * c) >> 16;
    anr_y = path.y0 + (((path.y1 - path.y0) * p) >> 8) - ((path.hump * 2 * b) >> 16);
    return 0;
}

/* ---- The pillar ------------------------------------------------------------------------ */
/* Which way pillar i is from the middle, unit. */
static void pillar_way(int i, int32_t *ux, int32_t *uz) {
    int32_t x, z;
    anzu_pillars_where(i, &x, &z);
    anzu_unit(x - ANR_X, z - ANR_Z, ux, uz);
}

/* Its feet on top of it: they are ahead of its origin, further when it is open. */
static void perch_at(int32_t *x, int32_t *y, int32_t *z) {
    int32_t ahead = 40;
    if (anzu_enraged_clip() == ANR_CLIP_OUT) {
        int f = anzu_enraged_frame();
        ahead += (f > 6 ? 6 : f) * 10;
    }
    anzu_pillars_where(pillar, x, z);
    *x -= (isin(anr_yaw) * ahead) / 4096;
    *z -= (icos(anr_yaw) * ahead) / 4096;
    *y  = anzu_pillars_top() - anzu_enraged_feet();
}

static void take_off(void) {                /* a new lap, a new pillar */
    lap    = 0;
    pillar = rand() % ANZU_PILLARS;
    if (anzu_enraged_clip() != ANR_CLIP_IDLE && anzu_enraged_clip_done())
        anzu_enraged_play(ANR_CLIP_IDLE, 0, ANR_IDLE_LAST, 1);
}

void anzu_enraged_fight_begin(void) {
    anzu_enraged_fight_reset();
    take_off();
    enter(F_OVER);
}

/* ---- The ring ---------------------------------------------------------------------------
   The Emergent's steering (src/anzu.c circle_tick): along the tangent, leaning in
   or out, and a big turn that faces the walls goes by way of the middle. */
static void circle_tick(void) {
    int32_t ux = 4096, uz = 0, wx, wz, x0 = anr_x, z0 = anr_z;
    int32_t r    = anzu_unit(anr_x - ANR_X, anr_z - ANR_Z, &ux, &uz);
    int32_t lean = (F_RING - r) * F_PULL;
    if (lean >  4096) lean =  4096;
    if (lean < -4096) lean = -4096;
    wx = -uz; wz = ux;
    anzu_unit(-uz + (ux * lean) / 4096, ux + (uz * lean) / 4096, &wx, &wz);
    int32_t cs  = (isin(anr_yaw) * wx + icos(anr_yaw) * wz) >> 12;
    int32_t out = (isin(anr_yaw) * ux + icos(anr_yaw) * uz) >> 12;
    if (cs < -711 && out > -512 && r > 600) anzu_turn(&anr_yaw, -ux, -uz, F_TURN);
    else                                    anzu_turn(&anr_yaw, wx, wz, F_TURN);
    forward(cs >= 2896 ? F_SPEED : cs >= 0 ? F_SPEED / 2 : F_SPEED / 3);
    climb(F_RING_Y, F_CLIMB);
    if (r > 600)        /* how far round that was: along the tangent, over r */
        lap += ((((anr_z - z0) * ux - (anr_x - x0) * uz) >> 8) * 652) / r;

    /* Right round, on the ring, and coming up to it? */
    int32_t px, pz;
    pillar_way(pillar, &px, &pz);
    int32_t ahead = (pz * ux - px * uz) >> 12;          /* sine of what is left */
    if (lap < 4096 * 16 || ahead <= 1200 || ahead > F_LAND_FROM ||
        px * ux + pz * uz <= 0 || r < F_RING - 260 || r > F_RING + 260 ||
        anr_y < F_RING_Y - 60 || anr_y > F_RING_Y + 60) return;
    path_from_here(F_LAND_T, F_LAND_HUMP);
    path.cx = anr_x + (isin(anr_yaw) * (F_SPEED * F_LAND_T / 2)) / 4096;
    path.cz = anr_z + (icos(anr_yaw) * (F_SPEED * F_LAND_T / 2)) / 4096;
    enter(F_LAND);
}

/* ---- The beams ---------------------------------------------------------------------------- */
static void gun_place(void) {
    anzu_place_parts(anzu_enraged_body());
    gun_x = anzu_px[1];
    gun_z = anzu_pz[1];
    gun_y = (anzu_py0[1] + anzu_py1[1]) / 2;
}

/* Where they go, once, and how far each has before a wall. */
static void beams_lock(void) {
    int i, k;
    mid_dx = isin(anr_yaw);
    mid_dz = icos(anr_yaw);
    anzu_unit(player_x() - gun_x, player_z() - gun_z, &mid_dx, &mid_dz);
    for (i = 0; i < F_BEAMS; i++) {
        int32_t a = ((i - F_BEAMS / 2) * F_BEAM_STEP) & 4095;
        int32_t dx = (mid_dx * icos(a) + mid_dz * isin(a)) >> 12;
        int32_t dz = (mid_dz * icos(a) - mid_dx * isin(a)) >> 12;
        int32_t room = F_BEAM_FAR;
        for (k = 0; k < anzu_cage_walls(); k++) {
            const Wall *w = &current_collision_room.walls[k];
            int32_t in = -((dx * w->nx + dz * w->nz) >> 12);
            if (in <= 64) continue;
            int32_t len = (anzu_wall_gap(k, gun_x, gun_z) * 4096) / in;
            if (len < room) room = len;
        }
        beam_dx[i] = dx; beam_dz[i] = dz; beam_room[i] = room < 1 ? 1 : room;
    }
}

/* Beam i's end: its foot on the floor, or the wall it meets first. */
static int32_t beam_end(int i, int32_t *y) {
    int32_t foot = F_BEAM_FAR;
    if (t < F_RAKE_T) foot = F_BEAM_NEAR + ((F_BEAM_FAR - F_BEAM_NEAR) * t) / F_RAKE_T;
    *y = 0;
    if (foot <= beam_room[i]) return foot;
    *y = gun_y - (gun_y * beam_room[i]) / foot;
    return beam_room[i];
}

/* The golem's test (glm_beam_hits_player), and a pillar between is cover. */
static void beams_hit(void) {
    int32_t wx = player_x() - gun_x, wz = player_z() - gun_z, py = player_y();
    int i;
    if (beam_cool > 0 || game_over) return;
    for (i = 0; i < F_BEAMS; i++) {
        int32_t y, len = beam_end(i, &y);
        int32_t along = (wx * beam_dx[i] + wz * beam_dz[i]) >> 12;
        int32_t off   = (wx * beam_dz[i] - wz * beam_dx[i]) >> 12;
        if (along < 0 || along > len || off > F_BEAM_HIT_R || off < -F_BEAM_HIT_R) continue;
        y = gun_y + ((y - gun_y) * along) / len;
        if (y < py - 70 || y > py + GROUND_FLOOR_Y) continue;
        if (collision_segment_blocked(gun_x, gun_y, gun_z, player_x(), y, player_z())) continue;
        beam_cool = F_BEAM_AGAIN;
        anzu_hurt_player(F_BEAM_DAMAGE);
        return;
    }
}

/* ---- The dive -------------------------------------------------------------------------------- */
/* Aim at the player and measure the run: past them, but short of the first wall or
   pillar. 0 when there is no room for one. */
static int dive_aim(void) {
    int i;
    int32_t len, x, z;
    dive_to = anzu_unit(player_x() - anr_x, player_z() - anr_z, &dive_dx, &dive_dz);
    if (dive_to < 1) return 0;
    len = dive_to + F_DIVE_PAST;
    for (i = 0; i < anzu_cage_walls(); i++) {
        const Wall *w = &current_collision_room.walls[i];
        int32_t in = -((dive_dx * w->nx + dive_dz * w->nz) >> 12);
        if (in <= 64) continue;
        int32_t l = (anzu_wall_gap(i, anr_x, anr_z) * 4096) / in - F_DIVE_NOSE;
        if (l < len) len = l;
    }
    for (i = 0; i < ANZU_PILLARS; i++) {
        anzu_pillars_where(i, &x, &z);
        x -= anr_x; z -= anr_z;
        int32_t along = (x * dive_dx + z * dive_dz) >> 12;
        int32_t off   = (x * dive_dz - z * dive_dx) >> 12;
        if (along <= 0 || off > 270 || off < -270) continue;
        if (along - F_DIVE_PILLAR < len) len = along - F_DIVE_PILLAR;
    }
    dive_len = len;
    return len >= F_DIVE_MIN;
}

static void dive_ends(void) {
    anzu_enraged_play(ANR_CLIP_DIVE, anzu_enraged_frame() < ANR_DIVE_HOLD ?
                      anzu_enraged_frame() : ANR_DIVE_HOLD, 1, 0);
    enter(F_CIRCLE);
}

static void dive_tick(void) {
    const AnzuBody *b;
    anzu_turn(&anr_yaw, dive_dx, dive_dz, 160);
    anr_x += (dive_dx * F_DIVE_SPEED) / 4096;
    anr_z += (dive_dz * F_DIVE_SPEED) / 4096;
    dive_gone += F_DIVE_SPEED;

    /* Down to the player, levelling out as it gets there, and up again after. */
    if (dive_gone < dive_to) {
        int32_t q = 256 - (dive_gone * 256) / dive_to;
        anr_y = F_DIVE_LOW + (((dive_y0 - F_DIVE_LOW) * q * q) >> 16);
    } else {
        climb(F_RING_Y, 24);
    }

    /* The Emergent's: nothing as it sets off, full by half way. */
    fire = (dive_gone * 512) / dive_len;
    if (fire > 256) fire = 256;
    if (fire < 8)   fire = 8;

    b = anzu_enraged_body();
    if (!dive_hit && !game_over && b && anzu_touching(b, 12)) {
        /* Thrown clear, to whichever side of the line they are on. */
        int32_t side = ((player_x() - anr_x) * dive_dz - (player_z() - anr_z) * dive_dx) >> 12;
        int32_t s = side < 0 ? -1 : 1;
        dive_hit = 1;
        anzu_hurt_player(F_DIVE_DAMAGE);
        player_knockback(cam_x - s * dive_dz, cam_z + s * dive_dx, F_DIVE_KNOCK);
        ghost_t = ANZ_GHOST_FRAMES;
    }
    if (anzu_enraged_clip_done())
        anzu_enraged_play(ANR_CLIP_DIVE, ANR_DIVE_HOLD, ANR_DIVE_LAST, 1);
    if (dive_gone >= dive_len) dive_ends();
}

/* ---- The wave ---------------------------------------------------------------------------------- */
static void wave_update(void) {
    if (anzu_wave_tick(&wave)) {
        anzu_hurt_player(F_WAVE_DAMAGE);
        carry   = F_CARRY_T;
        carry_x = cam_x + 1000;             /* anywhere but here */
        carry_z = cam_z;
    }
    if (carry <= 0) return;
    /* ALL THE WAY TO THE WALL: the shove again every frame, until there is a wall
       there or something has stopped them. */
    int32_t dx = cam_x - carry_x, dz = cam_z - carry_z, near = 0x7FFFFFFF;
    int i;
    for (i = 0; i < anzu_cage_walls(); i++) {
        int32_t g = anzu_wall_gap(i, cam_x, cam_z);
        if (g < near) near = g;
    }
    carry--;
    if (game_over || near < ANZ_PLAYER_WALL + 12 || dx * dx + dz * dz < 100) { carry = 0; return; }
    carry_x = cam_x;
    carry_z = cam_z;
    player_knockback(wave.x, wave.z, F_CARRY);
}

/* ---- All of it ------------------------------------------------------------------------------------ */
static void ai_tick(void) {
    int32_t x, z, ux, uz;
    t++;
    switch (ai) {
    case F_OVER:
        /* Straight at them and over; it turns before the walls. */
        x = player_x() - anr_x; z = player_z() - anr_z;
        if (t < 20) face(player_x(), player_z(), F_TURN);
        forward(t < 30 ? (F_SPEED * t) / 30 : F_SPEED);
        climb(F_OVER_Y, F_CLIMB);
        if (anzu_unit(anr_x - ANR_X, anr_z - ANR_Z, &ux, &uz) > F_OVER_R ||
            (t > 20 && x * isin(anr_yaw) + z * icos(anr_yaw) < -(200 << 12))) enter(F_CIRCLE);
        break;

    case F_CIRCLE:
        if (anzu_enraged_clip() != ANR_CLIP_IDLE && anzu_enraged_clip_done())
            anzu_enraged_play(ANR_CLIP_IDLE, 0, ANR_IDLE_LAST, 1);
        circle_tick();
        /* Its moment, if the coin gave it one, or the first after with a clear run. */
        if (ai == F_CIRCLE && dive_at >= 0 && lap >= dive_at &&
            anzu_enraged_clip() == ANR_CLIP_IDLE && anzu_enraged_frame() == 0 && dive_aim()) {
            dive_at = -1;
            anzu_enraged_play(ANR_CLIP_DIVE, 0, ANR_DIVE_HOLD - 1, 0);
            sound_play(SFX_ROAR);           /* the warning: it dives in F_SWOOP_T */
            enter(F_SWOOP);
        }
        break;

    case F_LAND:
        perch_at(&path.x1, &path.y1, &path.z1);
        if (t > F_LAND_T / 2) face(player_x(), player_z(), 48);
        if (path_step()) enter(F_PERCH);
        break;

    case F_PERCH:
        face(player_x(), player_z(), 48);
        perch_at(&anr_x, &anr_y, &anr_z);
        /* On the idle's first frame, which is the outstretched's too. */
        if (t >= F_PERCH_T && anzu_enraged_frame() == 0) {
            anzu_enraged_play(ANR_CLIP_OUT, 0, ANR_OUT_HOLD - 1, 0);
            lit_pillar = pillar;
            enter(F_OPEN);
        }
        break;

    case F_OPEN:
        face(player_x(), player_z(), 48);
        perch_at(&anr_x, &anr_y, &anr_z);
        if (anzu_enraged_open()) enter(F_CHARGE);
        break;

    case F_CHARGE:
        if (t <= F_LOCK) face(player_x(), player_z(), 48);
        perch_at(&anr_x, &anr_y, &anr_z);
        gun_place();
        if (t == F_LOCK) beams_lock();
        if (t >= F_CHARGE_T) { sound_play(SFX_LASER); enter(F_FIRE); }
        break;

    case F_FIRE:
        perch_at(&anr_x, &anr_y, &anr_z);
        gun_place();
        beams_hit();
        if (t >= F_FIRE_T) {
            anzu_enraged_play(ANR_CLIP_OUT, ANR_OUT_HOLD, 1, 0);
            enter(F_CLOSE);
        }
        break;

    case F_CLOSE:
        perch_at(&anr_x, &anr_y, &anr_z);
        if (!anzu_enraged_clip_done()) break;
        dive_at = (rand() >> 4) & 1 ? (600 + rand() % 3000) * 16 : -1;
        if (++sets >= F_BEAM_SETS) {
            sets = 0;
            path_from_here(F_MID_T, F_MID_HUMP);
            path.x1 = ANR_X; path.y1 = F_MID_Y; path.z1 = ANR_Z;
            path.cx = (path.x0 + ANR_X) / 2;
            path.cz = (path.z0 + ANR_Z) / 2;
            anzu_enraged_play(ANR_CLIP_IDLE, 0, ANR_IDLE_LAST, 1);
            enter(F_TO_MID);
            break;
        }
        /* Down onto the ring, 40 degrees on, going its way round. */
        pillar_way(pillar, &x, &z);
        ux = (x * icos(F_LEAVE_AHEAD) - z * isin(F_LEAVE_AHEAD)) >> 12;
        uz = (z * icos(F_LEAVE_AHEAD) + x * isin(F_LEAVE_AHEAD)) >> 12;
        path_from_here(F_LEAVE_T, F_LEAVE_HUMP);
        path.x1 = ANR_X + ((ux * F_RING) >> 12);
        path.z1 = ANR_Z + ((uz * F_RING) >> 12);
        path.y1 = F_RING_Y;
        path.cx = path.x1 + ((uz * (F_SPEED * F_LEAVE_T / 2)) >> 12);
        path.cz = path.z1 - ((ux * (F_SPEED * F_LEAVE_T / 2)) >> 12);
        take_off();
        enter(F_LEAVE);
        break;

    case F_LEAVE:
        x = anr_x; z = anr_z;
        if (path_step()) { enter(F_CIRCLE); break; }
        if (anzu_unit(anr_x - x, anr_z - z, &ux, &uz)) anzu_turn(&anr_yaw, ux, uz, F_TURN);
        break;

    case F_SWOOP:
        face(player_x(), player_z(), 90);
        forward(F_SPEED / 2);
        anr_y -= F_SWOOP_RISE;
        if (t < F_SWOOP_T) break;
        if (!dive_aim()) { dive_ends(); break; }
        dive_gone = 0;
        dive_hit  = 0;
        dive_y0   = anr_y;
        sound_play(SFX_FIREBALL);           /* it catches */
        enter(F_DIVE);
        break;

    case F_DIVE:
        dive_tick();
        break;

    case F_TO_MID:
        face(player_x(), player_z(), 32);
        if (path_step()) { spin = 0; sound_play(SFX_ROAR); enter(F_SPIN_UP); }
        break;

    case F_SPIN_UP:
        spin = (F_SPIN * t) / F_SPIN_UP_T;
        if (t >= F_SPIN_UP_T && anzu_enraged_frame() == 0) {
            anzu_enraged_play(ANR_CLIP_OUT, 0, ANR_OUT_HOLD - 1, 0);
            enter(F_SPIN_OPEN);
        }
        if (spin > F_SPIN) spin = F_SPIN;
        break;

    case F_SPIN_OPEN:
        climb(F_MID_OPEN_Y, 4);
        if (anzu_enraged_open()) { sound_play(SFX_FIREBALL); enter(F_SPIN_BURN); }
        break;

    case F_SPIN_BURN:
        climb(F_MID_OPEN_Y, 4);
        fire += F_SPIN_FIRE;
        if (fire < 256) break;
        fire = 256;
        wave.t      = 1;
        wave.hit    = 0;
        wave.frames = F_WAVE_T;
        wave.start  = F_WAVE_START;
        wave.radius = F_WAVE_RADIUS;
        wave.x = anr_x;
        wave.z = anr_z;
        sound_play(SFX_SLAM_ASAG);
        enter(F_SPIN_DOWN);
        break;

    case F_SPIN_DOWN:
        spin = t >= F_SPIN_DOWN_T ? 0 : (F_SPIN * (F_SPIN_DOWN_T - t)) / F_SPIN_DOWN_T;
        if (spin == 0) {
            anzu_enraged_play(ANR_CLIP_OUT, ANR_OUT_HOLD, 1, 0);
            enter(F_RISE);
        }
        break;

    case F_RISE:
        climb(F_RING_Y, F_CLIMB);
        if (t >= F_RISE_T) { take_off(); enter(F_CIRCLE); }
        break;

    case F_DYING:
        anzu_enraged_open();
        if (path.len) path_step();
        else          perch_at(&anr_x, &anr_y, &anr_z);
        break;

    default:
        break;
    }
    if (ai >= F_SPIN_UP && ai <= F_SPIN_DOWN) anr_yaw = (anr_yaw + spin) & 4095;
}

void anzu_enraged_fight_update(void) {
    if (ai == F_OFF) return;
    anzu_fx_clock++;
    if (flash_t   > 0) flash_t--;
    if (bar_t     > 0) bar_t--;
    if (ghost_t   > 0) ghost_t--;
    if (beam_cool > 0) beam_cool--;
    if (!anzu_enraged_body()) return;       /* never loaded: an empty arena */
    ai_tick();
    if (fire > 0 && ai != F_DIVE && ai != F_SPIN_BURN) {
        fire -= F_FIRE_FADE;
        if (fire < 0) fire = 0;
    }
    wave_update();
    if (ai >= F_OPEN && ai <= F_CLOSE) { if (lit < 256) lit += 16; }
    else if (lit > 0)                  lit -= 16;
    anzu_pillars_glow(lit_pillar, lit);
    anzu_enraged_flash(flash_t > 0);
}

/* ---- Its death ---------------------------------------------------------------------------------------- */
void anzu_enraged_dies(int32_t frames) {
    int32_t ux, uz, r;
    int f = anzu_enraged_frame(), c = anzu_enraged_clip();
    int perched = ai >= F_OPEN && ai <= F_CLOSE;
    clear_attacks();
    anzu_enraged_flash(0);
    path_from_here(frames, 0);
    path.x1 = anr_x; path.y1 = -ANR_CHEST; path.z1 = anr_z;
    r = anzu_unit(anr_x - ANR_X, anr_z - ANR_Z, &ux, &uz);
    if (r > 1400) {
        path.x1 = ANR_X + ((ux * 1400) >> 12);
        path.z1 = ANR_Z + ((uz * 1400) >> 12);
    }
    path.cx = (path.x0 + path.x1) / 2;
    path.cz = (path.z0 + path.z1) / 2;
    if (perched) {
        path.len = 0;
        perch_at(&path.x1, &path.y1, &path.z1);
    }
    /* Whatever it was doing, on or back to a frame the outstretched starts on. */
    if (c == ANR_CLIP_IDLE)      anzu_enraged_play(c, f, ANR_IDLE_LAST, 0);
    else if (c == ANR_CLIP_DIVE) anzu_enraged_play(c, f < ANR_DIVE_HOLD ? f : ANR_DIVE_HOLD, 0, 0);
    else if (ai == F_CLOSE || ai == F_RISE) anzu_enraged_play(c, f, 0, 0);
    enter(F_DYING);
}

void anzu_enraged_death_place(int32_t *x, int32_t *y, int32_t *z) {
    *x = path.x1; *y = path.y1; *z = path.z1;
}

void anzu_enraged_death_face(int32_t cx, int32_t cz) { face(cx, cz, 48); }

/* ==== DRAWING =================================================================
   One beam: a ribbon that always faces the camera, hot down the middle and fading
   to nothing at its edges, the golem's colours. A straight line is straight on the
   screen too, so ONE sideways step serves its whole length.

   >>> CLIPPED TO IN FRONT OF THE EYE, AND IN PIECES. <<< The middle one is aimed AT
   the camera; end to end it always had a corner behind it and the GPU dropped it
   whole (src/golem.h). */
static void draw_beam(RenderContext *ctx, const MATRIX *view, int i) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + F_BEAM_SEGS * 20 * sizeof(uint32_t) > buf_end) return;
    int32_t ey, len = beam_end(i, &ey);
    int32_t dx = (beam_dx[i] * len) >> 12, dy = ey - gun_y, dz = (beam_dz[i] * len) >> 12;
    int32_t d0 = ((view->m[2][0] * gun_x + view->m[2][1] * gun_y + view->m[2][2] * gun_z) >> 12) + view->t[2];
    int32_t d1 = d0 + ((view->m[2][0] * dx + view->m[2][1] * dy + view->m[2][2] * dz) >> 12);
    int32_t a = 0, b = 4096;                /* what is drawn of it */
    if (d0 < F_BEAM_CLIP && d1 < F_BEAM_CLIP) return;
    if (d0 < F_BEAM_CLIP)      a = ((F_BEAM_CLIP - d0) * 4096) / (d1 - d0);
    else if (d1 < F_BEAM_CLIP) b = ((d0 - F_BEAM_CLIP) * 4096) / (d0 - d1);

    DVECTOR p[F_BEAM_SEGS + 1];
    int32_t sz[F_BEAM_SEGS + 1];
    int k;
    for (k = 0; k <= F_BEAM_SEGS; k++) {
        int32_t s = a + ((b - a) * k) / F_BEAM_SEGS;
        SVECTOR v = { (int16_t)(gun_x + ((dx * s) >> 12)), (int16_t)(gun_y + ((dy * s) >> 12)),
                      (int16_t)(gun_z + ((dz * s) >> 12)), 0 };
        gte_ldv0(&v);
        gte_rtps();
        gte_stsxy(&p[k]);
        gte_stsz(&sz[k]);
    }
    int32_t nx = 4096, ny = 0;
    anzu_unit(p[0].vy - p[F_BEAM_SEGS].vy, p[F_BEAM_SEGS].vx - p[0].vx, &nx, &ny);

    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    uint32_t *q  = (uint32_t *)ctx->next_packet;
    uint32_t hot = anzu_glow_level(255, 200, 100, t < 6 ? t * 42 : 256) | ANZU_GLOW_G4;
    for (k = 0; k < F_BEAM_SEGS; k++) {
        const DVECTOR *u = &p[k], *w = &p[k + 1];
        if (sz[k] < 32 || sz[k + 1] < 32) continue;
        if (u->vx <= -1000 || u->vx >= 1000 || u->vy <= -1000 || u->vy >= 1000 ||
            w->vx <= -1000 || w->vx >= 1000 || w->vy <= -1000 || w->vy >= 1000) continue;
        if ((u->vx < -80 && w->vx < -80) || (u->vx > SCREEN_XRES + 80 && w->vx > SCREEN_XRES + 80) ||
            (u->vy < -80 && w->vy < -80) || (u->vy > SCREEN_YRES + 80 && w->vy > SCREEN_YRES + 80)) continue;
        int32_t hu = ((24 + (30 * k) / F_BEAM_SEGS) * 256) / sz[k] + 1;
        int32_t hw = ((24 + (30 * (k + 1)) / F_BEAM_SEGS) * 256) / sz[k + 1] + 1;
        int32_t ux = (nx * hu) >> 12, uy = (ny * hu) >> 12;
        int32_t wx = (nx * hw) >> 12, wy = (ny * hw) >> 12;
        int32_t otz = ((sz[k] + sz[k + 1]) >> 3) + 36;
        int side;
        if (otz >= UW_SKY_OT) otz = UW_SKY_OT - 1;
        for (side = 1; side >= -1; side -= 2) {
            q[1] = ANZU_GLOW_TPAGE;
            q[2] = hot;                     q[3] = ANZU_XY(u->vx, u->vy);
            q[4] = hot & 0xFFFFFF;          q[5] = ANZU_XY(w->vx, w->vy);
            q[6] = 0;                       q[7] = ANZU_XY(u->vx + side * ux, u->vy + side * uy);
            q[8] = 0;                       q[9] = ANZU_XY(w->vx + side * wx, w->vy + side * wy);
            anzu_ot_link(&ot[otz], q, 9);
            q += 10;
        }
    }
    ctx->next_packet = (uint8_t *)q;
}

void anzu_enraged_fight_draw(RenderContext *ctx, const MATRIX *view) {
    const AnzuBody *b = anzu_enraged_body();
    int i;
    if (ai == F_OFF || !b) return;
    if (ai == F_CHARGE)
        anzu_flame(ctx, gun_x, gun_y, gun_z, 10 + t, 20 + t * 3, 80 + (t * 176) / F_CHARGE_T, 8, 0);
    if (ai == F_FIRE && t > 0) {
        anzu_flame(ctx, gun_x, gun_y, gun_z, 60, 160, 256, 8, 0);
        for (i = 0; i < F_BEAMS; i++) {
            int32_t y, len = beam_end(i, &y);
            draw_beam(ctx, view, i);
            anzu_flame(ctx, gun_x + ((beam_dx[i] * len) >> 12), y - 10,
                       gun_z + ((beam_dz[i] * len) >> 12), 50, 130, 230, 6, i * 700);
        }
    }
    if (fire > 0 || bar_t > 0) anzu_place_parts(b);
    if (fire > 0) {
        /* The head's as the Emergent's, and the body's with it. */
        static const int16_t burn[ANR_PARTS][3] = { { 120, 300, 230 }, { 130, 320, 180 }, { 90, 260, 130 } };
        for (i = 0; i < ANR_PARTS; i++)
            anzu_flame(ctx, anzu_px[i], (anzu_py0[i] + anzu_py1[i]) / 2, anzu_pz[i],
                       burn[i][0], burn[i][1], (fire * burn[i][2]) >> 8, i ? 8 : 12, i * 900);
    }
    if (bar_t > 0)  anzu_bar(ctx, anzu_px[0], anzu_py0[0], anzu_pz[0], health, ANR_MAX_HEALTH);
    if (wave.t > 0) anzu_wave_draw(ctx, &wave);
}
