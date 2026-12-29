#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "collision.h"     /* DEBUG_CULL_DIST */
#include "cdaudio.h"       /* the bracket around the entry-time reads */
#include "texmgr.h"
#include "title.h"         /* STATE_BIRD_CAGE, current_area */
#include "underworld.h"    /* the chapter's fog */
#include "underworld_sky.h"/* UW_SKY_OT */
#include "crucifaxe.h"     /* SWING_RANGE, melee_damage */
#include "weapon.h"        /* weapon_aim_in_box */
#include "player.h"        /* player_hurt, game_over */
#include "sound.h"
#include "rabisu.h"        /* rbs_glow_pulse: the bosses' fire colours */
#include "gte_matrix.h"    /* gte_load_matrix */
#include "tim_slots.h"
#include "anzu_model.h"
#include "anzu_fx.h"
#include "anzu.h"

/* ANZU EMERGENT - see anzu.h: the body, its clips and its fight. The opening
   scene is src/anzu_boss.c's. The model half is src/lamashtu.c's. */

#define ANZ_MESH_FILE  "\\TEXUNDW\\ANZUEMRG.SMD;1"

/* Indexed by AnzuClip. All four are read at the door and held (anzu.h, MEMORY). */
static const char *const clip_file[ANZ_CLIP_COUNT] = {
    /* IDLE   */ "\\TEXUNDW\\ANZIDLE.PVA;1",
    /* RUN    */ "\\TEXUNDW\\ANZRUN.PVA;1",
    /* BREATH */ "\\TEXUNDW\\ANZBRTH.PVA;1",
    /* SLAM   */ "\\TEXUNDW\\ANZSLAM.PVA;1",
};
static const int8_t clip_ticks[ANZ_CLIP_COUNT] = {
    /* IDLE   */ ANZ_IDLE_TICKS,
    /* RUN    */ ANZ_RUN_TICKS,
    /* BREATH */ ANZ_BREATH_TICKS,
    /* SLAM   */ ANZ_SLAM_TICKS,
};

/* ---- The skin: texmgr. -1 until registered, and the draw then falls back to
   flat polys rather than sampling tpage 0. ----------------------------------- */
static int anz_tex = -1;

/* ---- Loaded state - ALL OF IT FREED BY anzus_free_model() ----------------- */
static AnzuModel body;          /* src/anzu_model.h                           */
static AnzuClip3 *clips[ANZ_CLIP_COUNT];   /* NULL: absent, its turn is skipped */
/* What body.pose holds (body_verts). */
static int16_t  pose_key = -1;  /* clip << 8 | frame; -1 = nothing            */
static uint32_t pose_serial;    /* bumped by every rebuild                    */
static int      model_loaded = 0;

/* ---- Playback: one SEGMENT of a clip, `seg_first` to `seg_last` inclusive,
   backwards when first > last. It loops, or holds its last frame and raises
   anim_done. The clock runs whether or not the clip loaded, so nothing that
   waits on it can hang. */
static int8_t  cur_clip;
static int8_t  seg_loop, anim_done;
static int16_t seg_first, seg_last;
static int16_t anim_frame;
static int16_t anim_tick;       /* in half game frames: the rush adds 3 for 2 */

/* ---- Where it is and what it is doing -------------------------------------- */
typedef enum {
    AI_DORMANT = 0,             /* the director's (src/anzu_boss.c)           */
    AI_CIRCLE,                  /* running the ring, counting down to a stop  */
    AI_STOP,                    /* the 1 s idle before every attack           */
    AI_RUSH,
    AI_SLAM,
    AI_POISE_DOWN,              /* the fireballs: into the crouch ...         */
    AI_POISE_FIRE,              /* ... six of them out of it ...              */
    AI_POISE_UP,                /* ... and up again                           */
} AnzAi;
typedef enum { ATK_RUSH = 0, ATK_SLAM, ATK_FIRE, ATK_COUNT } AnzAttack;

static AnzAi   ai;
static int32_t ai_t;            /* frames left, or frames in (POISE_FIRE)     */
static int8_t  next_atk, last_atk = -1;
static int32_t anz_x, anz_z, anz_yaw;     /* yaw: cam_rot's own convention    */
static int16_t anz_health, anz_flash, bar_t;

static int32_t rush_dx, rush_dz;          /* unit, locked as it sets off      */
static int32_t rush_len, rush_gone;       /* how far to the wall, how far run */
static int8_t  rush_hit;
static int32_t fire_level;                /* the fire round the head, 0..256  */
static int16_t touch_t;                   /* frames until contact hurts again */
static int16_t ghost_t;                   /* frames the push-out is off for   */

static AnzuWave wave;

typedef struct { int32_t x, y, z, vx, vy, vz, ty; int16_t life; } AnzBall;
static AnzBall balls[ANZ_FB_COUNT];
static int32_t fb_yaw;                    /* where the next ball goes         */
static int32_t fb_step;                   /* signed: which way the arc sweeps */
static int8_t  fb_left;

/* The death's (anzu_death_look), and the room's light. */
static int8_t  frozen;
static int16_t burn, fade = 256, shake, glow, room_light = 256;

/* ---- read_file, src/lamashtu.c's (itself src/asag.c's): exact-size buffer,
   the tail sector through one shared scratch, and the $sp guard - a read that
   would cross the stack is REFUSED, and the Anzu stands in its bind pose (or,
   for the mesh, is not drawn) rather than the room going black. Read the notes
   in src/asag.c before changing it. */
#define ANZ_STACK_MARGIN 2048
static uint8_t *tail_scratch;

void anzu_read_begin(void) {
    cdaudio_suspend();
    tail_scratch = (uint8_t *)malloc(2048);
}

void anzu_read_end(void) {
    if (tail_scratch) { free(tail_scratch); tail_scratch = NULL; }
    cdaudio_resume();
}

void *anzu_read_file(const char *name) {
    CdlFILE file;
    if (!CdSearchFile(&file, (char *)name)) return NULL;
    int size  = (int)file.size;
    if (size <= 0) return NULL;
    int whole = size / 2048;
    int tail  = size - whole * 2048;
    int alloc = (size + 3) & ~3;

    if (tail > 0 && !tail_scratch) return NULL;

    void *buf = malloc(alloc);
    if (!buf) return NULL;

    uint32_t sp;
    __asm__ volatile("move %0, $sp" : "=r"(sp));
    if ((uint32_t)buf + (uint32_t)alloc + ANZ_STACK_MARGIN > sp) {
        free(buf);
        return NULL;
    }

    if (whole > 0) {
        CdControl(CdlSetloc, &file.pos, NULL);
        CdRead(whole, (uint32_t *)buf, CdlModeSpeed);
        CdReadSync(0, NULL);
    }
    if (tail > 0) {
        CdlLOC pos;
        CdIntToPos(CdPosToInt(&file.pos) + whole, &pos);
        CdControl(CdlSetloc, &pos, NULL);
        CdRead(1, (uint32_t *)tail_scratch, CdlModeSpeed);
        CdReadSync(0, NULL);
        memcpy((uint8_t *)buf + whole * 2048, tail_scratch, tail);
    }
    return buf;
}

/* A clip whose vertex count is not the mesh's is refused: a stale bake then
   leaves a motionless lion rather than exploded garbage
   (tools/ANIMATING_A_3D_MODEL.txt mistake 5). */
void anzus_load_model(void) {
    if (model_loaded) return;
    anzu_read_begin();
    pose_key = -1;                  /* a fresh pose holds no clip's frame */
    if (anzu_model_load(&body, ANZ_MESH_FILE, TIM_TPAGE_ANZUEMRG, TIM_CLUT_ANZUEMRG))
        for (int c = 0; c < ANZ_CLIP_COUNT; c++) clips[c] = anzu_clip_load(&body, clip_file[c]);
    anzu_read_end();
    model_loaded = 1;
}

void anzus_free_model(void) {
    anzu_model_free(&body);
    pose_key = -1;
    for (int c = 0; c < ANZ_CLIP_COUNT; c++) {
        if (clips[c]) free(clips[c]);
        clips[c] = NULL;
    }
    model_loaded = 0;
}

void anzu_load_assets(void) {
    /* BANK: drawn in the Bird Cage alone (py tools/check_tex_banks.py). */
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    anz_tex = texmgr_register("\\TEXUNDW\\ANZUEMRG.TIM;1");
}

void anzu_upload_texture(void) {
    if (anz_tex >= 0) texmgr_upload(anz_tex);
}

static void play_seg(int clip, int first, int last, int loop) {
    cur_clip   = (int8_t)clip;
    seg_first  = (int16_t)first;
    seg_last   = (int16_t)last;
    seg_loop   = (int8_t)loop;
    anim_done  = 0;
    anim_frame = (int16_t)first;
    anim_tick  = 0;
}

static void attacks_clear(void) {
    int i;
    wave.t = 0;
    fire_level = 0;
    for (i = 0; i < ANZ_FB_COUNT; i++) balls[i].life = 0;
}

/* The opening's first picture: at the far end, facing the gate, in the poise. */
void anzu_reset(void) {
    ai         = AI_DORMANT;
    anz_x      = ANZ_START_X;
    anz_z      = ANZ_START_Z;
    anz_yaw    = ANZ_START_YAW;
    anz_health = ANZ_MAX_HEALTH;
    anz_flash  = 0;
    bar_t      = 0;
    touch_t    = 0;
    ghost_t    = 0;
    last_atk   = -1;
    frozen     = 0;
    burn = shake = glow = 0;
    fade = room_light = 256;
    attacks_clear();
    anzu_play_poise();
}

int anzu_model_loaded(void) { return body.block != NULL; }

static int anz_here(void) {
    return current_area == STATE_BIRD_CAGE && anzu_model_loaded();
}

/* ---- The director's API (anzu.h) -------------------------------------------- */
void anzu_play_poise(void) { play_seg(ANZ_CLIP_BREATH, ANZ_BREATH_HOLD, 14, 1); }
/* Backwards from wherever the hold is: 14..5 and 5..0 are both continuous. */
void anzu_play_rise(void)  { play_seg(ANZ_CLIP_BREATH, anim_frame, 0, 0); }
void anzu_play_slam(void)  { play_seg(ANZ_CLIP_SLAM, 0, 21, 0); }
void anzu_play_idle(void)  { play_seg(ANZ_CLIP_IDLE, 0, 15, 1); }
int  anzu_clip_done(void)  { return anim_done; }
int  anzu_slam_landed(void) {
    return cur_clip == ANZ_CLIP_SLAM && anim_frame >= ANZ_SLAM_HIT;
}
int  anzu_health(void)     { return anz_health; }

static void begin_circle(void) {
    ai   = AI_CIRCLE;
    ai_t = ANZ_CIRCLE_MIN + rand() % (ANZ_CIRCLE_MAX - ANZ_CIRCLE_MIN + 1);
    play_seg(ANZ_CLIP_RUN, 0, 11, 1);
}

/* The fight OPENS WITH A RUSH, straight from where the scene left it, and only
   then takes up the ring (the user's brief). */
static int rush_begin(void);
void anzu_fight_begin(void) {
    anz_health = ANZ_MAX_HEALTH;
    if (rush_begin()) last_atk = ATK_RUSH;
    else              begin_circle();
}

void anzu_death_begin(void) {
    ai     = AI_DORMANT;
    frozen = 1;
    bar_t  = 0;
    attacks_clear();
}

void anzu_death_look(int32_t b, int32_t f, int32_t s, int32_t g) {
    burn = (int16_t)b; fade = (int16_t)f; shake = (int16_t)s; glow = (int16_t)g;
}

void anzu_set_room_light(int32_t light) { room_light = (int16_t)light; }

void anzu_where(int32_t *x, int32_t *z, int32_t *yaw) {
    *x = anz_x; *z = anz_z; *yaw = anz_yaw;
}

/* ---- The pose ------------------------------------------------------------------
   This clip frame, unpacked into body.pose in the body's own space - the loop
   has to exist to expand PVA3's packed words anyway. Falls back to the mesh's bind
   pose when the clip is absent. ANZ_FOOT_OFF is applied HERE AND NOWHERE ELSE
   (tools/ADDING_A_3D_ENEMY.txt mistake 2).

   >>> CACHED ON THE CLIP FRAME ALONE; THE GTE DOES THE TURNING. <<< It was
   built in WORLD space at first, so a running Anzu paid to turn and place 440
   vertices on the CPU on every frame, 14-19 hblanks of a rush (STEP 3J, third
   fix). draw_body now folds the placement into its matrix, and whoever wants a
   point in the world asks anzu_place_parts. */
static SVECTOR *body_verts(void) {
    const AnzuClip3 *p = clips[cur_clip];
    int f   = p && anim_frame >= 0 && anim_frame < p->n_frames ? anim_frame : 0;
    int key = p ? (cur_clip << 8) | f : -2;         /* -2: the bind pose's */
    if (pose_key != key) {
        pose_key = (int16_t)key;
        pose_serial++;
        anzu_clip_pose(&body, p, f, ANZ_FLOOR_Y + ANZ_FOOT_OFF);
    }
    return body.pose;
}

/* ---- The body (anzu.h) ------------------------------------------------------- */
#include "anzu_hit_parts.h"
static const int16_t part_radius[ANZ_SOLID_PARTS] = ANZ_PART_RADII;

/* This stage as something to hit (src/anzu_fx.h); NULL when it is not here. */
const AnzuBody *anzu_body(void) {
    static AnzuBody b;
    if (!anz_here()) return NULL;
    b.v      = body_verts();
    b.serial = pose_serial;
    b.x = anz_x; b.y = 0; b.z = anz_z; b.yaw = anz_yaw;
    b.first  = anz_part_first;
    b.vert   = anz_part_vert;
    b.radius = part_radius;
    b.parts  = ANZ_PARTS;
    b.solid  = ANZ_SOLID_PARTS;
    b.ghost  = ghost_t > 0;
    return &b;
}

static void part_centres(void) { anzu_place_parts(anzu_body()); }

/* EVERY weapon's hit (anzu_damage), in swing units; the numbers are in anzu.h.
   The director sees the health reach 0 and removes the body. */
void anzu_emergent_damage(int dmg) {
    if (ai == AI_DORMANT || anz_health <= 0) return;
    anz_health -= dmg;
    if (anz_health < 0) anz_health = 0;
    anz_flash = ANZ_FLASH_FRAMES;
    bar_t     = ANZ_BAR_FRAMES;
    sound_play(SFX_AXEHIT);
}

/* ==== THE FIGHT ================================================================
   EVERYTHING HERE TARGETS player_x/y/z(), never cam_* (camera.h); only the
   shoves move the camera, through player_knockback. */

static int touching_player(void) { return anzu_touching(anzu_body(), 8); }

static void step_forward(int32_t speed) {
    anz_x += (isin(anz_yaw) * speed) / 4096;
    anz_z += (icos(anz_yaw) * speed) / 4096;
}

/* The ring: steer along its tangent, leaning in or out by how far off the
   radius it is. Counter-clockwise from above, +X right and +Z up: at (ux, uz)
   from the centre the tangent is (-uz, ux). */
static void circle_tick(void) {
    int32_t ux = 4096, uz = 0, wx, wz;
    int32_t r    = anzu_unit(anz_x - ANZ_X, anz_z - ANZ_Z, &ux, &uz);
    int32_t lean = (ANZ_RING_RADIUS - r) * ANZ_RING_PULL;
    if (lean >  4096) lean =  4096;
    if (lean < -4096) lean = -4096;
    anzu_unit(-uz + (ux * lean) / 4096, ux + (uz * lean) / 4096, &wx, &wz);
    /* >>> A BIG TURN GOES THROUGH THE MIDDLE OF THE CAGE. <<< A rush that ends
       pointing the wrong way round the ring has the bars on its short side:
       turning that way put 205 units of lion through them (measured). So more
       than 100 degrees out AND FACING THE BARS, it first turns to the centre.
       Facing inward already, the short way round is clear of them: without
       that test it ran for the middle from anywhere inside the ring. And it
       slows: half pace past 45 degrees, a third past 90, which tightens the
       turn. */
    int32_t cs = (isin(anz_yaw) * wx + icos(anz_yaw) * wz) >> 12;
    int32_t out = (isin(anz_yaw) * ux + icos(anz_yaw) * uz) >> 12;
    if (cs < -711 && out > -512) anzu_turn(&anz_yaw, -ux, -uz, ANZ_TURN_RUN);
    else                         anzu_turn(&anz_yaw, wx, wz, ANZ_TURN_RUN);
    step_forward(cs >= 2896 ? ANZ_RUN_SPEED : cs >= 0 ? ANZ_RUN_SPEED / 2 : ANZ_RUN_SPEED / 3);

    if (touch_t == 0 && !game_over && touching_player()) {
        /* Knocked toward the CENTRE, whichever side they were on - so the body
           has to let them through for a moment (ghost_t). player_knockback
           pushes away from a point: the one as far behind them. */
        anzu_hurt_player(ANZ_TOUCH_DAMAGE);
        player_knockback(2 * cam_x - ANZ_X, 2 * cam_z - ANZ_Z, ANZ_TOUCH_KNOCK);
        touch_t = ANZ_TOUCH_AGAIN;
        ghost_t = ANZ_GHOST_FRAMES;
    }
}

/* Aim at the player, once, and measure the run: the first wall along the line,
   less the nose. 0 when there is no room for one (nose already at the bars). */
static int rush_begin(void) {
    rush_dx = isin(anz_yaw);
    rush_dz = icos(anz_yaw);
    anzu_unit(player_x() - anz_x, player_z() - anz_z, &rush_dx, &rush_dz);
    int32_t best = 0x7FFFFFFF;
    for (int i = 0; i < anzu_cage_walls(); i++) {
        const Wall *w = &current_collision_room.walls[i];
        int32_t in = -((rush_dx * w->nx + rush_dz * w->nz) >> 12);
        if (in <= 64) continue;                 /* along it or away from it */
        int32_t gap = anzu_wall_gap(i, anz_x, anz_z) - ANZ_RUSH_CLEAR;
        int32_t len = (gap * 4096) / in - ANZ_HALF_LEN;
        if (len < best) best = len;
    }
    if (best == 0x7FFFFFFF || best < ANZ_RUSH_MIN) return 0;
    rush_len  = best;
    rush_gone = 0;
    rush_hit  = 0;
    ai = AI_RUSH;
    play_seg(ANZ_CLIP_RUN, 0, 11, 1);
    sound_play(SFX_FIREBALL);                   /* the head catching */
    return 1;
}

static void rush_tick(void) {
    anzu_turn(&anz_yaw, rush_dx, rush_dz, ANZ_TURN_RUSH);
    anz_x += (rush_dx * ANZ_RUSH_SPEED) / 4096;
    anz_z += (rush_dz * ANZ_RUSH_SPEED) / 4096;
    rush_gone += ANZ_RUSH_SPEED;

    /* From nothing at the start to full at half way, then held. */
    fire_level = (rush_gone * 512) / rush_len;
    if (fire_level > 256) fire_level = 256;

    if (!rush_hit && !game_over && touching_player()) {
        /* Thrown clear to whichever side of the line they are on, or it would
           carry them into the bars on its nose. Dead centre: the inside. */
        int32_t side = ((player_x() - anz_x) * rush_dz - (player_z() - anz_z) * rush_dx) >> 12;
        if (side > -8 && side < 8)
            side = (ANZ_X - anz_x) * rush_dz / 4096 - (ANZ_Z - anz_z) * rush_dx / 4096;
        int32_t s = side < 0 ? -1 : 1;
        rush_hit = 1;
        anzu_hurt_player(ANZ_RUSH_DAMAGE);
        player_knockback(cam_x - s * rush_dz, cam_z + s * rush_dx, ANZ_RUSH_KNOCK);
        ghost_t = ANZ_GHOST_FRAMES;
        touch_t = ANZ_TOUCH_AGAIN;
    }
    if (rush_gone >= rush_len) begin_circle();
}

static void ball_fire(void) {
    AnzBall *b = 0;
    int i;
    for (i = 0; i < ANZ_FB_COUNT; i++) if (balls[i].life <= 0) { b = &balls[i]; break; }
    if (!b) return;
    part_centres();
    int32_t fx = isin(anz_yaw), fz = icos(anz_yaw);
    b->x  = anzu_px[0] + (fx * ANZ_FB_MOUTH) / 4096;
    b->z  = anzu_pz[0] + (fz * ANZ_FB_MOUTH) / 4096;
    b->y  = (anzu_py0[0] + anzu_py1[0]) / 2;
    b->vx = (isin(fb_yaw & 4095) * ANZ_FB_SPEED) / 4096;
    b->vz = (icos(fb_yaw & 4095) * ANZ_FB_SPEED) / 4096;
    /* Down (or up) to the player's chest by the time it is as far out as they
       are, then level: six balls at one height, none into the hay. */
    b->ty = player_y() + ANZ_FB_AIM_DROP;
    int32_t dx = player_x() - b->x, dz = player_z() - b->z;
    int32_t n  = anzu_isqrt(dx * dx + dz * dz) / ANZ_FB_SPEED;
    if (n < 6) n = 6;
    b->vy = (b->ty - b->y) / n;
    if (b->vy == 0) b->y = b->ty;
    b->life = ANZ_FB_LIFE;
    sound_play(SFX_FIREBALL);
}

static void balls_tick(void) {
    int i;
    for (i = 0; i < ANZ_FB_COUNT; i++) {
        AnzBall *b = &balls[i];
        if (b->life <= 0) continue;
        b->life--;
        int32_t ox = b->x, oy = b->y, oz = b->z;
        b->x += b->vx;
        b->y += b->vy;
        b->z += b->vz;
        if ((b->vy > 0 && b->y > b->ty) || (b->vy < 0 && b->y < b->ty)) {
            b->y  = b->ty;
            b->vy = 0;
        }
        if (collision_segment_blocked(ox, oy, oz, b->x, b->y, b->z)) { b->life = 0; continue; }
        if (game_over) continue;
        int32_t hx = player_x() - b->x, hz = player_z() - b->z;
        int32_t hy = player_y() + ANZ_FB_AIM_DROP - b->y;
        if (hx > 400 || hx < -400 || hz > 400 || hz < -400) continue;
        if (hx * hx + hy * hy + hz * hz > ANZ_FB_HIT_RADIUS * ANZ_FB_HIT_RADIUS) continue;
        b->life = 0;
        anzu_hurt_player(ANZ_FB_DAMAGE);
    }
}

/* The front paws' landing: ANZ_SLAM_HIT, in the opening as in the fight. Only
   the fight's lets the wave out. */
static void slam_lands(void) {
    sound_play(SFX_SLAM_ASAG);
    if (ai != AI_SLAM) return;
    wave.t = 1;
    wave.hit = 0;
    wave.frames = ANZ_WAVE_FRAMES;
    wave.start  = ANZ_WAVE_START;
    wave.radius = ANZ_WAVE_RADIUS;
    wave.x = anz_x + (isin(anz_yaw) * ANZ_WAVE_AHEAD) / 4096;
    wave.z = anz_z + (icos(anz_yaw) * ANZ_WAVE_AHEAD) / 4096;
}

/* Ticked whatever the body has gone on to do: a wave let out is let out. */
static void wave_tick(void) {
    if (!anzu_wave_tick(&wave)) return;
    anzu_hurt_player(ANZ_WAVE_DAMAGE);
    player_knockback(wave.x, wave.z, ANZ_WAVE_KNOCK);
}

static void attack_begin(void) {
    int a = rand() % ATK_COUNT;
    if (a == last_atk) a = (a + 1 + rand() % (ATK_COUNT - 1)) % ATK_COUNT;
    if (a == ATK_RUSH && !rush_begin()) a = ATK_SLAM;
    if (a == ATK_SLAM) {
        ai = AI_SLAM;
        anzu_play_slam();
    } else if (a == ATK_FIRE) {
        ai = AI_POISE_DOWN;
        play_seg(ANZ_CLIP_BREATH, 0, ANZ_BREATH_HOLD - 1, 0);
    }
    last_atk = (int8_t)a;
}

static void face_player(void) {
    int32_t ux, uz;
    if (anzu_unit(player_x() - anz_x, player_z() - anz_z, &ux, &uz))
        anzu_turn(&anz_yaw, ux, uz, ANZ_TURN_IDLE);
}

static void ai_tick(void) {
    switch (ai) {
    case AI_CIRCLE:
        circle_tick();
        if (--ai_t <= 0) {
            ai   = AI_STOP;
            ai_t = ANZ_STOP_FRAMES;
            anzu_play_idle();
        }
        break;

    case AI_STOP:
        face_player();
        if (--ai_t <= 0) attack_begin();
        break;

    case AI_RUSH:
        rush_tick();
        break;

    case AI_SLAM:
        if (anim_done) begin_circle();
        break;

    case AI_POISE_DOWN:
        face_player();
        if (anim_done) {
            /* The arc's six directions are 24 degrees apart, so centred on the
               player it would pass either side of anyone who stood still. One
               of the middle two is laid ON them instead. */
            fb_step = (rand() & 1) ? ANZ_FB_STEP : -ANZ_FB_STEP;
            fb_yaw  = anz_yaw - fb_step * (2 + (rand() & 1));
            fb_left = ANZ_FB_COUNT;
            ai_t    = 0;
            ai      = AI_POISE_FIRE;
            anzu_play_poise();
        }
        break;

    case AI_POISE_FIRE:
        if (ai_t-- > 0) break;
        ai_t = ANZ_FB_GAP - 1;
        if (fb_left > 0) {
            ball_fire();
            fb_yaw += fb_step;
            fb_left--;
        } else {
            ai = AI_POISE_UP;
            anzu_play_rise();
        }
        break;

    case AI_POISE_UP:
        if (anim_done) begin_circle();
        break;

    default:
        break;
    }
}

static void clip_tick(void) {
    anim_tick += (ai == AI_RUSH) ? 3 : 2;       /* the rush's 1.5x, in the legs */
    if (anim_tick < clip_ticks[cur_clip] * 2) return;
    anim_tick = 0;
    if (anim_frame == seg_last) {
        if (seg_loop) anim_frame = seg_first;
        else          anim_done  = 1;
        return;
    }
    anim_frame += (seg_last > seg_first) ? 1 : -1;
    if (cur_clip == ANZ_CLIP_SLAM && anim_frame == ANZ_SLAM_HIT) slam_lands();
}

void anzu_update(void) {
    if (!anz_here()) return;
    anzu_fx_clock++;
    if (anz_flash > 0) anz_flash--;
    if (bar_t     > 0) bar_t--;
    if (touch_t   > 0) touch_t--;
    if (ghost_t   > 0) ghost_t--;
    if (frozen) return;             /* dying: the director has it from here */
    clip_tick();
    ai_tick();
    if (ai != AI_RUSH && fire_level > 0) {
        fire_level -= ANZ_FIRE_FADE;
        if (fire_level < 0) fire_level = 0;
    }
    wave_tick();
    balls_tick();
}

/* The body's own space straight to the camera's: `view` after the body's place. */
static void load_body_matrix(const MATRIX *view) {
    MATRIX  m;
    int32_t fx = isin(anz_yaw), fz = icos(anz_yaw);
    int32_t ax = anz_x, az = anz_z;
    if (shake > 0) {
        ax += rand() % (2 * shake + 1) - shake;
        az += rand() % (2 * shake + 1) - shake;
    }
    for (int i = 0; i < 3; i++) {
        int32_t a = view->m[i][0], c = view->m[i][2];
        m.m[i][0] = (int16_t)((c * fx - a * fz) >> 12);
        m.m[i][1] = view->m[i][1];
        m.m[i][2] = (int16_t)(-(a * fx + c * fz) >> 12);
        m.t[i]    = view->t[i] + ((a * ax + c * az) >> 12);
    }
    gte_load_matrix(&m);
}

/* ---- The draw, under load_body_matrix; anzu_draw puts the room's view back. */
/* The body's one shade: 128, the bake's, fogged by ff, then whatever is being
   done to it. The death: red, by lifting red and dropping the others; then
   everything down to black. */
static uint32_t body_rgb(int32_t ff) {
    static const uint8_t fog[3] = { UW_FOG_R, UW_FOG_G, UW_FOG_B };
    int32_t c[3];
    for (int i = 0; i < 3; i++)
        c[i] = (128 * ff + ((fog[i] * room_light) >> 8) * (256 - ff)) >> 8;
    /* Hit: red, by dropping green and blue to a quarter (Lamashtu's). */
    if (anz_flash > 0) { c[1] >>= 2; c[2] >>= 2; }
    if (burn > 0) {
        c[0] += ((255 - c[0]) * burn) >> 8;
        c[1] -= (c[1] * burn * 7) >> 11;
        c[2] -= (c[2] * burn * 7) >> 11;
    }
    if (fade < 256) for (int i = 0; i < 3; i++) c[i] = (c[i] * fade) >> 8;
    return (uint32_t)c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16;
}

static void draw_body(RenderContext *ctx, const MATRIX *view) {
    if (fade <= 0) return;

    /* Well behind the camera: nothing of it can be on screen. */
    int32_t cdx = anz_x - cam_x, cdz = anz_z - cam_z;
    int32_t sn = isin(cam_rot), cs = icos(cam_rot);
    if (cdx * sn + cdz * cs < -(1300 << 12)) return;

    /* >>> AND OFF EITHER SIDE OF THE SCREEN: NOTHING EITHER. <<< The cage's
       side-plane test (draw_bc_smd, itself Hell Hath No Fury's) on the whole
       body as one sphere about its centre. Without it a turn that put the
       Anzu just off screen still projected all 434 of its triangles to throw
       them away one by one - lag with nothing of it in view (measured by the
       user in DuckStation, Dec 2026). */
    if (DEBUG_EXPERIMENT() != DBG_EXP_NO_FRUSTUM) {
        int32_t pc = icos(cam_pitch);
        if (pc >= 0) {
            int32_t f  = cdx * sn + cdz * cs;
            int32_t sd = cdx * cs - cdz * sn;
            if (cam_pitch != 0) {
                int32_t ps   = isin(cam_pitch);
                int32_t dylo = (ANZ_FLOOR_Y - ANZ_HEIGHT) - cam_y;
                int32_t dyhi = ANZ_FLOOR_Y - cam_y;
                if (ps   < 0) ps   = -ps;
                if (dylo < 0) dylo = -dylo;
                if (dyhi < 0) dyhi = -dyhi;
                f = (((f >> 8) * pc) >> 4) + ps * (dylo > dyhi ? dylo : dyhi) + 512;
            }
            f = f * 5 + (8 << 12) + ((ANZ_CULL_RADIUS * 10) << 12);
            if (sd * 8 > f || -sd * 8 > f) return;
        }
    }

    /* THE CHAPTER'S FOG, ONCE PER MODEL (tools/ADDING_A_3D_ENEMY.txt STEP 5),
       by the cage's own measure: Manhattan, UW_FOG_NEAR..the cull distance. */
    int32_t cull = DEBUG_CULL_DIST();
    if (!cull) cull = UW_FOG_FAR;
    int32_t fog_start = UW_FOG_NEAR < cull ? UW_FOG_NEAR : cull / 2;
    int32_t dist = (cdx < 0 ? -cdx : cdx) + (cdz < 0 ? -cdz : cdz);
    int32_t fog  = dist < fog_start ? fog_start : (dist > cull ? cull : dist);
    int32_t ff   = ((cull - fog) << 8) / (cull - fog_start);   /* 256 = clear */
    if (ff <= 0) return;                                       /* all fog     */

    body_verts();
    load_body_matrix(view);
    anzu_model_draw(ctx, &body, body_rgb(ff) | (0x24u << 24), NULL);
}

/* ==== THE FIRE AND THE WAVE ====================================================
   Additive (ABR=1) and GOURAUD, so an edge can fade to black, which adds
   nothing: the bosses' fire (rbs_glow_pulse) without a hard outline. Packets
   are written a word at a time, several primitives to one OT node (never more
   than the GPU FIFO's 16 words). */
/* THE FIRE ROUND THE HEAD: one of those through the middle of the head - so the
   face stands in front of it and the mane burns - and two smaller, dimmer ones
   streaming back over the shoulders. */
static void draw_fire(RenderContext *ctx) {
    static const int16_t puff[3][4] = {     /* back, core, edge, brightness */
        {   0, 130, 330, 230 },
        { 130, 100, 270, 130 },
        { 270,  70, 210,  80 },
    };
    part_centres();
    int32_t fx = isin(anz_yaw), fz = icos(anz_yaw);
    int32_t hy = (anzu_py0[0] + anzu_py1[0]) / 2;
    int i;
    for (i = 0; i < 3; i++)
        anzu_flame(ctx, anzu_px[0] - (fx * puff[i][0]) / 4096, hy,
                   anzu_pz[0] - (fz * puff[i][0]) / 4096, puff[i][1], puff[i][2],
                   (fire_level * puff[i][3]) >> 8, i ? 8 : 12, i * 900);
}

void anzu_draw(RenderContext *ctx, const MATRIX *view) {
    int i;
    if (!anz_here()) return;
    draw_body(ctx, view);
    gte_load_matrix(view);
    if (bar_t > 0)      { part_centres(); anzu_bar(ctx, anzu_px[0], anzu_py0[0], anzu_pz[0], anz_health, ANZ_MAX_HEALTH); }
    if (fire_level > 0) draw_fire(ctx);
    if (wave.t > 0)     anzu_wave_draw(ctx, &wave);
    if (glow > 0) {
        /* The death's lights: a flame in each part, growing with it. Not the
           other bosses' rbs_glow_point: its squares, soft enough in a lit room,
           are hard boxes against this one's black. */
        part_centres();
        for (i = 0; i < ANZ_PARTS; i++)
            anzu_flame(ctx, anzu_px[i], (anzu_py0[i] + anzu_py1[i]) / 2, anzu_pz[i],
                       40 + (glow * 90) / 256, 120 + (glow * 230) / 256,
                       (glow * 200) >> 8, 12, i * 900);
    }
    for (i = 0; i < ANZ_FB_COUNT; i++)
        if (balls[i].life > 0)
            anzu_flame(ctx, balls[i].x, balls[i].y, balls[i].z,
                       ANZ_FB_CORE, ANZ_FB_EDGE, 256, 8, i * 700);
}
