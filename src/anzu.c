#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include <smd/smd.h>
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

#define PVA_HEADER_SIZE  12

/* ---- The skin: texmgr. -1 until registered, and the draw then falls back to
   flat polys rather than sampling tpage 0. ----------------------------------- */
static int anz_tex = -1;

/* ---- Loaded state - ALL OF IT FREED BY anzus_free_model() ----------------- */
static void    *mesh_buff;
static SMD     *mesh_smd;
static struct {
    void    *buff;
    int16_t *data;              /* first vertex of frame 0                    */
    int8_t   stride;            /* int16s per vertex: 4 (PVA1) or 3 (PVA2)    */
    int16_t  count;             /* 0 = rejected or absent: its turn is skipped */
} clips[ANZ_CLIP_COUNT];
static SVECTOR *pose_buf;       /* this clip frame, in the body's OWN space   */
static int      pose_n3;        /* n_verts rounded up to a multiple of 3      */
static uint32_t *scr_xy;        /* each vertex projected once: SXY ...        */
static int32_t  *scr_z;         /* ... and SZ, 0 = unusable (see anzu_draw)   */

/* ---- THE PACKETS, BUILT ONCE (anzu_draw's fast path) ------------------------
   One POLY_FT3 per triangle per frame buffer, with the code, UVs, tpage and
   CLUT filled in at load: none of them ever changes. A frame writes only the
   colour, the three screen points and the OT link of each triangle it keeps.
   Two sets, one per buffer, as the packet buffer is two - the GPU may still be
   reading last frame's set while this frame's is written. NULL (the generic
   loop draws) when any prim is not a textured triangle. The tpage and CLUT
   are re-stamped whenever texmgr's answer differs from the one they hold. */
static POLY_FT3 *pk_set[2];
static uint16_t *pk_idx;        /* 3 vertex indices per triangle, same block  */
static int32_t   pk_col[3];     /* the one source colour every prim shares    */
static uint16_t  pk_tpage, pk_clut;
/* What pose_buf holds (body_verts). */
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
static int8_t  visible;
static int32_t anz_x, anz_z, anz_yaw;     /* yaw: cam_rot's own convention    */
static int16_t anz_health, anz_flash, bar_t;

static int32_t rush_dx, rush_dz;          /* unit, locked as it sets off      */
static int32_t rush_len, rush_gone;       /* how far to the wall, how far run */
static int8_t  rush_hit;
static int32_t fire_level;                /* the fire round the head, 0..256  */
static int16_t touch_t;                   /* frames until contact hurts again */
static int16_t ghost_t;                   /* frames the push-out is off for   */
static int32_t fx_clock;

static int16_t wave_t;                    /* 0 = none                         */
static int8_t  wave_hit;
static int32_t wave_x, wave_z;

typedef struct { int32_t x, y, z, vx, vy, vz, ty; int16_t life; } AnzBall;
static AnzBall balls[ANZ_FB_COUNT];
static int32_t fb_yaw;                    /* where the next ball goes         */
static int32_t fb_step;                   /* signed: which way the arc sweeps */
static int8_t  fb_left;

/* ---- read_file, src/lamashtu.c's (itself src/asag.c's): exact-size buffer,
   the tail sector through one shared scratch, and the $sp guard - a read that
   would cross the stack is REFUSED, and the Anzu stands in its bind pose (or,
   for the mesh, is not drawn) rather than the room going black. Read the notes
   in src/asag.c before changing it. */
#define ANZ_STACK_MARGIN 2048
static uint8_t *tail_scratch;

static void *read_file(const char *name) {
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

/* Refuses a clip whose vertex count is not the mesh's: a stale bake then
   leaves a motionless lion rather than exploded garbage
   (tools/ANIMATING_A_3D_MODEL.txt mistake 5). */
static void load_clip(int c) {
    if (!mesh_smd) return;
    uint8_t *p = (uint8_t *)read_file(clip_file[c]);
    if (!p) return;
    int stride;
    if (p[0] == 'P' && p[1] == 'V' && p[2] == 'A' && p[3] == '1')      stride = 4;
    else if (p[0] == 'P' && p[1] == 'V' && p[2] == 'A' && p[3] == '2') stride = 3;
    else { free(p); return; }
    int n_verts  = p[4] | (p[5] << 8);
    int n_frames = p[6] | (p[7] << 8);
    if (n_verts != mesh_smd->n_verts || n_frames <= 0) { free(p); return; }
    clips[c].buff   = p;
    clips[c].data   = (int16_t *)(p + PVA_HEADER_SIZE);
    clips[c].stride = (int8_t)stride;
    clips[c].count  = (int16_t)n_frames;
}

/* See pk_set. One allocation for both sets and the index list; refused
   (pk_set stays NULL and the generic loop draws) for a mesh with any quad,
   Gouraud, untextured or no-cull prim, or with more than one source colour -
   the fast path assumes all of those away. */
static void build_packets(void) {
    if (!mesh_smd) return;
    int n = mesh_smd->n_prims;
    if (n <= 0) return;
    uint8_t *p = (uint8_t *)mesh_smd->p_prims;
    for (int k = 0; k < n; k++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        if (pt->type >= 2 || pt->c_type || !pt->texture || pt->nocull) return;
        if (p[16] != ((uint8_t *)mesh_smd->p_prims)[16] ||
            p[17] != ((uint8_t *)mesh_smd->p_prims)[17] ||
            p[18] != ((uint8_t *)mesh_smd->p_prims)[18]) return;
        p += pt->len;
    }
    POLY_FT3 *set = (POLY_FT3 *)malloc(2 * n * sizeof(POLY_FT3) + n * 3 * sizeof(uint16_t));
    if (!set) return;
    pk_idx = (uint16_t *)(set + 2 * n);
    p = (uint8_t *)mesh_smd->p_prims;
    pk_col[0] = p[16];
    pk_col[1] = p[17];
    pk_col[2] = p[18];
    for (int k = 0; k < n; k++) {
        uint16_t *vi = (uint16_t *)(p + 4);
        pk_idx[k * 3 + 0] = vi[0];
        pk_idx[k * 3 + 1] = vi[1];
        pk_idx[k * 3 + 2] = vi[2];
        p += ((SMD_PRI_TYPE *)p)->len;
    }
    pk_tpage = 0;
    pk_clut  = 0;
    for (int b = 0; b < 2; b++) {
        POLY_FT3 *q = set + b * n;
        p = (uint8_t *)mesh_smd->p_prims;
        for (int k = 0; k < n; k++, q++) {
            uint8_t *uv = p + 20;
            setPolyFT3(q);
            q->u0 = uv[0]; q->v0 = uv[1];
            q->u1 = uv[2]; q->v1 = uv[3];
            q->u2 = uv[4]; q->v2 = uv[5];
            q->tpage = 0;
            q->clut  = 0;
            q->pad   = 0;
            p += ((SMD_PRI_TYPE *)p)->len;
        }
    }
    pk_set[0] = set;
    pk_set[1] = set + n;
}

void anzus_load_model(void) {
    if (model_loaded) return;
    cdaudio_suspend();
    tail_scratch = (uint8_t *)malloc(2048);
    mesh_buff = read_file(ANZ_MESH_FILE);
    mesh_smd  = mesh_buff ? smdInitData(mesh_buff) : NULL;
    if (mesh_smd) {
        /* ONE BLOCK: the pose, then its screen points, then their depths,
           each n3 long so RTPT can take the vertices three at a time (the
           pad vertices are zeroed, projected, and never indexed). */
        pose_n3  = (mesh_smd->n_verts + 2) / 3 * 3;
        pose_buf = (SVECTOR *)malloc(pose_n3 * (sizeof(SVECTOR) + 8));
        if (pose_buf) {
            memset(pose_buf, 0, pose_n3 * sizeof(SVECTOR));
            scr_xy = (uint32_t *)(pose_buf + pose_n3);
            scr_z  = (int32_t *)(scr_xy + pose_n3);
        }
        pose_key = -1;              /* a fresh buffer holds nothing */
        /* The packets BEFORE the clips: build_packets has no $sp guard and
           read_file does, so if the heap ever runs out it is a clip that is
           refused, not a packet block handed out over the stack. */
        build_packets();
        for (int c = 0; c < ANZ_CLIP_COUNT; c++) load_clip(c);
    }
    if (tail_scratch) { free(tail_scratch); tail_scratch = NULL; }
    cdaudio_resume();
    model_loaded = 1;
}

void anzus_free_model(void) {
    if (mesh_buff) { free(mesh_buff); mesh_buff = NULL; }
    mesh_smd = NULL;
    if (pose_buf) { free(pose_buf); pose_buf = NULL; }
    scr_xy  = NULL;
    scr_z   = NULL;
    pose_n3 = 0;
    if (pk_set[0]) { free(pk_set[0]); pk_set[0] = pk_set[1] = NULL; pk_idx = NULL; }
    pose_key = -1;
    for (int c = 0; c < ANZ_CLIP_COUNT; c++) {
        if (clips[c].buff) free(clips[c].buff);
        memset(&clips[c], 0, sizeof clips[c]);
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
    wave_t = 0;
    fire_level = 0;
    for (i = 0; i < ANZ_FB_COUNT; i++) balls[i].life = 0;
}

/* The opening's first picture: at the far end, facing the gate, in the poise. */
void anzu_reset(void) {
    ai         = AI_DORMANT;
    visible    = 1;
    anz_x      = ANZ_START_X;
    anz_z      = ANZ_START_Z;
    anz_yaw    = ANZ_START_YAW;
    anz_health = ANZ_MAX_HEALTH;
    anz_flash  = 0;
    bar_t      = 0;
    touch_t    = 0;
    ghost_t    = 0;
    last_atk   = -1;
    attacks_clear();
    anzu_play_poise();
}

int anzu_model_loaded(void) { return model_loaded && mesh_smd && pose_buf; }

static int anz_here(void) {
    return current_area == STATE_BIRD_CAGE && visible && anzu_model_loaded();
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

void anzu_remove(void) {
    ai      = AI_DORMANT;
    visible = 0;
    attacks_clear();
}

/* ---- Small sums ---------------------------------------------------------------- */
static int32_t anz_isqrt(int32_t n) {
    int32_t r = 0, b = 1 << 30;
    while (b > n) b >>= 2;
    while (b) {
        if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}

/* (dx, dz) to a 4096 unit vector; returns its length, 0 if it had none. */
static int32_t unit(int32_t dx, int32_t dz, int32_t *ux, int32_t *uz) {
    int32_t d = anz_isqrt(dx * dx + dz * dz);
    if (d <= 0) return 0;
    *ux = (dx * 4096) / d;
    *uz = (dz * 4096) / d;
    return d;
}

/* Turn the yaw toward the unit vector (ux, uz) by at most `rate`, and return
   the cosine (4096ths) of what was left BEFORE the turn. No arctangent in
   this SDK: the cross product gives the side and, for a small error, the angle
   itself (4096 / 2pi = 652). */
static int32_t turn_toward(int32_t ux, int32_t uz, int32_t rate) {
    int32_t fx = isin(anz_yaw), fz = icos(anz_yaw);
    int32_t sn = (ux * fz - uz * fx) >> 12;
    int32_t cs = (ux * fx + uz * fz) >> 12;
    if (cs <= 0 || sn > isin(rate) || sn < -isin(rate))
        anz_yaw += (sn < 0) ? -rate : rate;
    else
        anz_yaw += (sn * 652) / 4096;
    anz_yaw &= 4095;
    return cs;
}

/* How far inside wall i's plane a point is. The cage is convex, so "inside
   every plane" is "inside the cage". */
static int32_t wall_gap(int i, int32_t x, int32_t z) {
    const Wall *w = &current_collision_room.walls[i];
    return ((x - w->x1) * w->nx + (z - w->z1) * w->nz) >> 12;
}

/* ---- The pose ------------------------------------------------------------------
   This clip frame, unpacked into pose_buf in the body's own space - the loop
   has to exist to expand PVA2's triples anyway. Falls back to the .smd's bind
   pose when the clip is absent. ANZ_FOOT_OFF is applied HERE AND NOWHERE ELSE
   (tools/ADDING_A_3D_ENEMY.txt mistake 2).

   >>> CACHED ON THE CLIP FRAME ALONE; THE GTE DOES THE TURNING. <<< It was
   built in WORLD space at first, so a running Anzu paid to turn and place 440
   vertices on the CPU on every frame, 14-19 hblanks of a rush (STEP 3J, third
   fix). draw_body now folds the placement into its matrix, and whoever wants a
   point in the world asks to_world. */
static void to_world(int32_t lx, int32_t lz, int32_t fx, int32_t fz,
                     int32_t *x, int32_t *z) {
    *x = anz_x - ((lx * fz + lz * fx) >> 12);
    *z = anz_z + ((lx * fx - lz * fz) >> 12);
}

static SVECTOR *body_verts(void) {
    int nv = mesh_smd->n_verts;
    int16_t *src;
    int      stride;
    int      key = -2;                  /* the bind pose's key */
    int      c   = cur_clip;

    if (clips[c].count > 0) {
        int f = anim_frame;
        if (f < 0 || f >= clips[c].count) f = 0;
        key    = (c << 8) | f;
        stride = clips[c].stride;
        src    = clips[c].data + (int32_t)f * nv * stride;
    } else {
        src    = (int16_t *)mesh_smd->p_verts;
        stride = 4;
    }
    if (pose_key == key) return pose_buf;
    pose_key = (int16_t)key;
    pose_serial++;

    SVECTOR *d = pose_buf;
    for (int v = 0; v < nv; v++, d++) {
        d->vx = src[0];
        d->vy = (int16_t)(ANZ_FLOOR_Y + ANZ_FOOT_OFF + src[1]);
        d->vz = src[2];
        src += stride;
    }
    return pose_buf;
}

/* ---- The body (anzu.h) ------------------------------------------------------- */
#include "anzu_hit_parts.h"
static const int16_t part_radius[ANZ_SOLID_PARTS] = ANZ_PART_RADII;

int anzu_part(int i, AnzuPart *p) {
    if (!anz_here()) return 0;
    const SVECTOR *v = body_verts();
    int32_t sn = isin(cam_rot), cs = icos(cam_rot);
    int32_t fx = isin(anz_yaw), fz = icos(anz_yaw);
    int32_t r0 = 0x7FFFFFFF, r1 = -0x7FFFFFFF, d0 = r0, d1 = r1, y0 = r0, y1 = r1;
    for (int k = anz_part_first[i]; k < anz_part_first[i + 1]; k++) {
        const SVECTOR *q = &v[anz_part_vert[k]];
        int32_t dx, dz, y = q->vy;
        to_world(q->vx, q->vz, fx, fz, &dx, &dz);
        dx -= anz_x;
        dz -= anz_z;
        int32_t r = dx * cs - dz * sn, d = dx * sn + dz * cs;    /* across, along */
        if (r < r0) r0 = r;
        if (r > r1) r1 = r;
        if (d < d0) d0 = d;
        if (d > d1) d1 = d;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    r0 >>= 12; r1 >>= 12; d0 >>= 12; d1 >>= 12;
    int32_t r = (r0 + r1) / 2, d = (d0 + d1) / 2;
    p->x     = anz_x + ((r * cs + d * sn) >> 12);
    p->z     = anz_z + ((d * cs - r * sn) >> 12);
    p->cy    = (y0 + y1) / 2;
    p->hw    = ((r1 - r0) * (128 - ANZ_HIT_INSET)) >> 8;
    p->hh    = ((y1 - y0) * (128 - ANZ_HIT_INSET)) >> 8;
    p->front = (d1 - d0) / 2;
    return 1;
}

int anzu_aim_part(int32_t fx, int32_t fz, int32_t rx, int32_t ry,
                  int32_t range, AnzuPart *out) {
    int32_t best = 0x7FFFFFFF;
    for (int i = 0; i < ANZ_PARTS; i++) {
        AnzuPart p;
        int32_t depth;
        if (!anzu_part(i, &p)) return 0;
        if (!weapon_aim_in_box(p.x, p.cy, p.z, p.hw, p.hh, fx, fz, rx, ry,
                               range, &depth) || depth >= best) continue;
        best = depth;
        /* To the near side ALONG THE LINE FROM THE EYE, the rectangle shrunk to
           match, so it covers the same pixels there and the caller's own test of
           it agrees with this one. Never past halfway to the camera. */
        int32_t keep = depth - (p.front < depth / 2 ? p.front : depth / 2);
        p.x  = cam_x + ((p.x  - cam_x) * keep) / depth;
        p.cy = cam_y + ((p.cy - cam_y) * keep) / depth;
        p.z  = cam_z + ((p.z  - cam_z) * keep) / depth;
        p.hw = (p.hw * keep) / depth;
        p.hh = (p.hh * keep) / depth;
        *out = p;
    }
    return best != 0x7FFFFFFF;
}

/* Each part's middle on the ground and its height: the box measured in the
   body's own space once per clip frame, its middle placed whenever it moves. */
static uint32_t part_serial;    /* the pose_serial these were read off */
static int32_t part_lx[ANZ_SOLID_PARTS], part_lz[ANZ_SOLID_PARTS];
static int32_t part_x[ANZ_SOLID_PARTS], part_z[ANZ_SOLID_PARTS],
               part_y0[ANZ_SOLID_PARTS], part_y1[ANZ_SOLID_PARTS];
static void part_centres(void) {
    const SVECTOR *v = body_verts();
    int32_t fx = isin(anz_yaw), fz = icos(anz_yaw);
    int i;
    if (part_serial != pose_serial) {
        part_serial = pose_serial;
        for (i = 0; i < ANZ_SOLID_PARTS; i++) {
            int32_t x0 = 32767, x1 = -32768, z0 = x0, z1 = x1, y0 = x0, y1 = x1;
            for (int k = anz_part_first[i]; k < anz_part_first[i + 1]; k++) {
                const SVECTOR *q = &v[anz_part_vert[k]];
                if (q->vx < x0) x0 = q->vx;
                if (q->vx > x1) x1 = q->vx;
                if (q->vy < y0) y0 = q->vy;
                if (q->vy > y1) y1 = q->vy;
                if (q->vz < z0) z0 = q->vz;
                if (q->vz > z1) z1 = q->vz;
            }
            part_lx[i] = (x0 + x1) / 2;
            part_lz[i] = (z0 + z1) / 2;
            part_y0[i] = y0;
            part_y1[i] = y1;
        }
    }
    for (i = 0; i < ANZ_SOLID_PARTS; i++)
        to_world(part_lx[i], part_lz[i], fx, fz, &part_x[i], &part_z[i]);
}

/* rabisus_collide's radial push, once per part and twice over, since leaving one
   circle can enter the next. No height gate: nothing here can be walked under.

   >>> THEN BACK INSIDE THE CAGE. <<< The wall test ran before this and only
   pushes from a wall's front, so a player shoved through the bars by the body
   would be out for good. The cage is convex: eight plane tests settle it. */
void anzu_collide(int32_t *px, int32_t *pz, int32_t radius) {
    if (!anz_here()) return;
    int32_t ax = *px - anz_x, az = *pz - anz_z;
    if (ghost_t <= 0 && ax <= 700 && ax >= -700 && az <= 700 && az >= -700) {
        part_centres();
        for (int n = 0; n < 2 * ANZ_SOLID_PARTS; n++) {
            int i = n % ANZ_SOLID_PARTS;
            int32_t need = part_radius[i] + radius + ANZ_PUSH_MARGIN;
            int32_t dx = *px - part_x[i], dz = *pz - part_z[i];
            if (dx >= need || -dx >= need || dz >= need || -dz >= need) continue;
            int32_t d = anz_isqrt(dx * dx + dz * dz);
            if (d >= need) continue;
            if (d == 0) { *px = part_x[i] + need; continue; }
            *px = part_x[i] + (dx * need) / d;
            *pz = part_z[i] + (dz * need) / d;
        }
    }
    for (int i = 0; i < current_collision_room.wall_count; i++) {
        int32_t in = ANZ_PLAYER_WALL - wall_gap(i, *px, *pz);
        if (in <= 0) continue;
        *px += (current_collision_room.walls[i].nx * in) / 4096;
        *pz += (current_collision_room.walls[i].nz * in) / 4096;
    }
}

/* EVERY weapon lands here with its own damage in swing units; the numbers are
   in anzu.h. The director sees the health reach 0 and removes the body. */
void anzu_damage(int dmg) {
    if (dmg <= 0 || ai == AI_DORMANT || anz_health <= 0) return;
    anz_health -= dmg;
    if (anz_health < 0) anz_health = 0;
    anz_flash = ANZ_FLASH_FRAMES;
    bar_t     = ANZ_BAR_FRAMES;
    sound_play(SFX_AXEHIT);
}

/* The axe: the gap to a part's SURFACE, the same circles the push uses
   (tools/ADDING_A_3D_ENEMY.txt STEP 7). */
int anzu_try_hit(void) {
    if (!anz_here()) return 0;
    part_centres();
    for (int i = 0; i < ANZ_PARTS; i++) {
        int32_t dx = part_x[i] - cam_x, dz = part_z[i] - cam_z;
        if (dx > 700 || dx < -700 || dz > 700 || dz < -700) continue;
        int32_t gh = anz_isqrt(dx * dx + dz * dz) - part_radius[i], gv = 0;
        if (gh < 0) gh = 0;
        if (cam_y < part_y0[i]) gv = part_y0[i] - cam_y;
        if (cam_y > part_y1[i]) gv = cam_y - part_y1[i];
        if (gh + gv >= SWING_RANGE) continue;
        if (dx * isin(cam_rot) + dz * icos(cam_rot) <= 0) continue;
        anzu_damage(melee_damage);
        return 1;
    }
    return 0;
}

/* ==== THE FIGHT ================================================================
   EVERYTHING HERE TARGETS player_x/y/z(), never cam_* (camera.h); only the
   shoves move the camera, through player_knockback. */

static void hurt_player(int dmg) {
    player_hurt(dmg);
    sound_play(SFX_HURT);
    if (player_health <= 0) {
        player_health = 0;
        game_over     = 1;
        flash_timer   = 90;
        sound_play(SFX_DIE);
    }
}

/* Is the player against the body? The push-out's own circles, so what stops
   the player is what hits them, plus a little for the rounding. */
static int touching_player(void) {
    int32_t px = player_x(), pz = player_z();
    int32_t ax = px - anz_x, az = pz - anz_z;
    if (ax > 700 || ax < -700 || az > 700 || az < -700) return 0;
    part_centres();
    for (int i = 0; i < ANZ_SOLID_PARTS; i++) {
        int32_t need = part_radius[i] + ANZ_COLLIDE_RADIUS + ANZ_PUSH_MARGIN + 8;
        int32_t dx = px - part_x[i], dz = pz - part_z[i];
        if (dx * dx + dz * dz < need * need) return 1;
    }
    return 0;
}

static void step_forward(int32_t speed) {
    anz_x += (isin(anz_yaw) * speed) / 4096;
    anz_z += (icos(anz_yaw) * speed) / 4096;
}

/* The ring: steer along its tangent, leaning in or out by how far off the
   radius it is. Counter-clockwise from above, +X right and +Z up: at (ux, uz)
   from the centre the tangent is (-uz, ux). */
static void circle_tick(void) {
    int32_t ux = 4096, uz = 0, wx, wz;
    int32_t r    = unit(anz_x - ANZ_X, anz_z - ANZ_Z, &ux, &uz);
    int32_t lean = (ANZ_RING_RADIUS - r) * ANZ_RING_PULL;
    if (lean >  4096) lean =  4096;
    if (lean < -4096) lean = -4096;
    unit(-uz + (ux * lean) / 4096, ux + (uz * lean) / 4096, &wx, &wz);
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
    if (cs < -711 && out > -512) turn_toward(-ux, -uz, ANZ_TURN_RUN);
    else                         turn_toward(wx, wz, ANZ_TURN_RUN);
    step_forward(cs >= 2896 ? ANZ_RUN_SPEED : cs >= 0 ? ANZ_RUN_SPEED / 2 : ANZ_RUN_SPEED / 3);

    if (touch_t == 0 && !game_over && touching_player()) {
        /* Knocked toward the CENTRE, whichever side they were on - so the body
           has to let them through for a moment (ghost_t). player_knockback
           pushes away from a point: the one as far behind them. */
        hurt_player(ANZ_TOUCH_DAMAGE);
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
    unit(player_x() - anz_x, player_z() - anz_z, &rush_dx, &rush_dz);
    int32_t best = 0x7FFFFFFF;
    for (int i = 0; i < current_collision_room.wall_count; i++) {
        const Wall *w = &current_collision_room.walls[i];
        int32_t in = -((rush_dx * w->nx + rush_dz * w->nz) >> 12);
        if (in <= 64) continue;                 /* along it or away from it */
        int32_t gap = wall_gap(i, anz_x, anz_z) - ANZ_RUSH_CLEAR;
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
    turn_toward(rush_dx, rush_dz, ANZ_TURN_RUSH);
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
        hurt_player(ANZ_RUSH_DAMAGE);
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
    b->x  = part_x[0] + (fx * ANZ_FB_MOUTH) / 4096;
    b->z  = part_z[0] + (fz * ANZ_FB_MOUTH) / 4096;
    b->y  = (part_y0[0] + part_y1[0]) / 2;
    b->vx = (isin(fb_yaw & 4095) * ANZ_FB_SPEED) / 4096;
    b->vz = (icos(fb_yaw & 4095) * ANZ_FB_SPEED) / 4096;
    /* Down (or up) to the player's chest by the time it is as far out as they
       are, then level: six balls at one height, none into the hay. */
    b->ty = player_y() + ANZ_FB_AIM_DROP;
    int32_t dx = player_x() - b->x, dz = player_z() - b->z;
    int32_t n  = anz_isqrt(dx * dx + dz * dz) / ANZ_FB_SPEED;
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
        hurt_player(ANZ_FB_DAMAGE);
    }
}

static int32_t wave_reach(void) {
    return ANZ_WAVE_START + ((ANZ_WAVE_RADIUS - ANZ_WAVE_START) * wave_t) / ANZ_WAVE_FRAMES;
}

/* The front paws' landing: ANZ_SLAM_HIT, in the opening as in the fight. Only
   the fight's lets the wave out. */
static void slam_lands(void) {
    sound_play(SFX_SLAM_ASAG);
    if (ai != AI_SLAM) return;
    wave_t   = 1;
    wave_hit = 0;
    wave_x   = anz_x + (isin(anz_yaw) * ANZ_WAVE_AHEAD) / 4096;
    wave_z   = anz_z + (icos(anz_yaw) * ANZ_WAVE_AHEAD) / 4096;
}

/* Ticked whatever the body has gone on to do: a wave let out is let out. */
static void wave_tick(void) {
    if (wave_t <= 0) return;
    if (++wave_t > ANZ_WAVE_FRAMES) { wave_t = 0; return; }
    if (wave_hit || game_over) return;
    int32_t dx = player_x() - wave_x, dz = player_z() - wave_z;
    int32_t d  = anz_isqrt(dx * dx + dz * dz), reach = wave_reach();
    if (d > reach || d < reach - ANZ_WAVE_HIT_BAND) return;
    wave_hit = 1;
    hurt_player(ANZ_WAVE_DAMAGE);
    player_knockback(wave_x, wave_z, ANZ_WAVE_KNOCK);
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
    if (unit(player_x() - anz_x, player_z() - anz_z, &ux, &uz))
        turn_toward(ux, uz, ANZ_TURN_IDLE);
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
    fx_clock++;
    if (anz_flash > 0) anz_flash--;
    if (bar_t     > 0) bar_t--;
    if (touch_t   > 0) touch_t--;
    if (ghost_t   > 0) ghost_t--;
    clip_tick();
    ai_tick();
    if (ai != AI_RUSH && fire_level > 0) {
        fire_level -= ANZ_FIRE_FADE;
        if (fire_level < 0) fire_level = 0;
    }
    wave_tick();
    balls_tick();
}

/* gte_SetRotMatrix/gte_SetTransMatrix, saying what they really overwrite: the
   SDK's leave $t0 and $t1 out of their clobber lists. */
static void load_matrix(const MATRIX *m) {
    __asm__ volatile (
        "lw $8, 0(%0);  lw $9, 4(%0);  ctc2 $8, $0; ctc2 $9, $1;"
        "lw $8, 8(%0);  lw $9, 12(%0); lhu $10, 16(%0); nop;"
        "ctc2 $8, $2; ctc2 $9, $3; ctc2 $10, $4;"
        "lw $8, 20(%0); lw $9, 24(%0); lw $10, 28(%0); nop;"
        "ctc2 $8, $5; ctc2 $9, $6; ctc2 $10, $7; nop;"
        : : "r"(m) : "$8", "$9", "$10", "memory");
}

/* The body's own space straight to the camera's: `view` after to_world. */
static void load_body_matrix(const MATRIX *view) {
    MATRIX  m;
    int32_t fx = isin(anz_yaw), fz = icos(anz_yaw);
    for (int i = 0; i < 3; i++) {
        int32_t a = view->m[i][0], c = view->m[i][2];
        m.m[i][0] = (int16_t)((c * fx - a * fz) >> 12);
        m.m[i][1] = view->m[i][1];
        m.m[i][2] = (int16_t)(-(a * fx + c * fz) >> 12);
        m.t[i]    = view->t[i] + ((a * anz_x + c * anz_z) >> 12);
    }
    load_matrix(&m);
}

/* ---- The draw: src/lamashtu.c's prim loop on the body's own pose, under
   load_body_matrix; anzu_draw puts the room's view back. The SMD's
   prims are FLAT textured triangles: colour +16, UVs +20 (tools/export_anzu.py
   exports flat for exactly this layout). */
static void draw_body(RenderContext *ctx, const MATRIX *view) {
    SMD *smd = mesh_smd;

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

    SVECTOR *vp = body_verts();
    load_body_matrix(view);

    /* >>> EVERY VERTEX PROJECTED ONCE, NOT ONCE PER TRIANGLE THAT USES IT. <<<
       434 triangles share 440 vertices, and the room loops' per-triangle RTPT
       projected each vertex about three times: 1302 projections and 2604
       vertex-word loads a frame, for 440 points. Projected here three at a
       time (147 RTPTs) into scr_xy/scr_z; the triangle loop then only gathers
       them and hands them back to the GTE for NCLIP and AVSZ3.
       A vertex past the +-1023 guard, or with no depth, gets scr_z 0, which
       the loop's sz==0 rejection drops - the edge guard paid once per vertex,
       not once per corner.
       >>> AND ONLY ON A TRIPLE THE GTE SAYS OVERFLOWED. <<< A separate pass
       testing all 441 points measured 9 hblanks, twice the projection itself.
       RTPT raises FLAG bits 14/13 (SX2/SY2 saturated to -1024..1023) when
       any of its three points leaves the range, so a clean triple - nearly
       all of them, with the Anzu across a room - skips the test. A clean
       point can still sit at -1024/-1023/1023, which the old per-corner guard
       refused: one pixel inside the GPU's limit, and harmless to draw. */
    {
        SVECTOR  *s3 = vp;
        uint32_t *xy = scr_xy;
        int32_t  *zz = scr_z;
        for (int v = 0; v < pose_n3; v += 3) {
            uint32_t flg;
            gte_ldv3c(s3);
            gte_rtpt();
            gte_stsxy3c(xy);
            gte_stsz3c(zz);
            __asm__ volatile ("cfc2 %0, $31\n\tnop" : "=r"(flg));
            if (flg & ((1u << 14) | (1u << 13))) {
                DVECTOR *d = (DVECTOR *)xy;
                for (int j = 0; j < 3; j++)
                    if (d[j].vx <= -1023 || d[j].vx >= 1023 ||
                        d[j].vy <= -1023 || d[j].vy >= 1023) zz[j] = 0;
            }
            s3 += 3; xy += 3; zz += 3;
        }
    }

    /* ---- THE FAST PATH: the packets built once (pk_set). Same tests, same
       order, same depth as the generic loop below, less the floor far-sort
       (a body has no floors) and every per-packet write that never changes.
       These packets live outside the frame's packet buffer, so the perf
       meter's B/p no longer counts the Anzu. */
    if (pk_set[0]) {
        uint16_t tp = texmgr_tpage(anz_tex), cl = texmgr_clut(anz_tex);
        if (tp != pk_tpage || cl != pk_clut) {
            POLY_FT3 *q = pk_set[0];
            for (int k = 0; k < 2 * smd->n_prims; k++, q++) { q->tpage = tp; q->clut = cl; }
            pk_tpage = tp;
            pk_clut  = cl;
        }
        uint32_t rgbc = (uint32_t)((pk_col[0] * ff + UW_FOG_R * (256 - ff)) >> 8)
                      | (uint32_t)((pk_col[1] * ff + UW_FOG_G * (256 - ff)) >> 8) << 8
                      | (uint32_t)((pk_col[2] * ff + UW_FOG_B * (256 - ff)) >> 8) << 16
                      | (0x24u << 24);
        /* Hit: red, by dropping green and blue to a quarter (Lamashtu's). */
        if (anz_flash > 0)
            rgbc = (rgbc & 0xFF0000FFu) | ((rgbc >> 2) & 0x003F3F00u);
        uint32_t       *ot = ctx->buffers[ctx->active_buffer].ot;
        uint32_t       *q  = (uint32_t *)pk_set[ctx->active_buffer];
        const uint16_t *ix = pk_idx;
        const uint32_t *sxy = scr_xy;
        const int32_t  *szz = scr_z;
        int n = smd->n_prims;
        for (int k = 0; k < n; k++, q += 8, ix += 3) {
            int i0 = ix[0], i1 = ix[1], i2 = ix[2];
            uint32_t xy0 = sxy[i0], xy1 = sxy[i1], xy2 = sxy[i2];
            int32_t nclip, otz;
            gte_ldsxy3(xy0, xy1, xy2);
            gte_nclip();
            gte_stopz(&nclip);
            if (nclip <= 0) continue;
            int32_t z0 = szz[i0], z1 = szz[i1], z2 = szz[i2];
            if (z0 == 0 || z1 == 0 || z2 == 0) continue;
            gte_ldsz3(z0, z1, z2);
            gte_avsz3();
            gte_stotz(&otz);
            if (otz <= 0) continue;
            otz += 38;   /* two nearer than the room's +40: Asag's tie-break */
            if (otz >= UW_SKY_OT) otz = UW_SKY_OT - 1;
            q[1] = rgbc;
            q[2] = xy0;
            q[4] = xy1;
            q[6] = xy2;
            uint32_t link = ot[otz];
            q[0]    = (7u << 24) | (link & 0x00FFFFFF);
            ot[otz] = (link & 0xFF000000) | ((uint32_t)q & 0x00FFFFFF);
        }
        return;
    }

    int      textured = anz_tex >= 0;
    uint16_t tpage    = textured ? texmgr_tpage(anz_tex) : 0;
    uint16_t clut     = textured ? texmgr_clut(anz_tex)  : 0;

    uint8_t  *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    uint32_t *ot      = ctx->buffers[ctx->active_buffer].ot;
    uint8_t  *p       = (uint8_t *)smd->p_prims;
    int n = smd->n_prims;

    /* >>> THE SHADE, ONCE PER COLOUR, NOT ONCE PER POLYGON (STEP 3G, the
       Rabisu's draw_rbs_model). <<< Every term but the source colour is fixed
       for the frame, and the source colour is 128,128,128 on every prim of
       this skinned model, so the blend below arrived at the same three bytes
       434 times. Keyed on the source colour, so a prim of another colour just
       misses and pays what it always paid. -1 is no colour: the first misses. */
    int32_t fog_r = UW_FOG_R * (256 - ff);
    int32_t fog_g = UW_FOG_G * (256 - ff);
    int32_t fog_b = UW_FOG_B * (256 - ff);
    int32_t shade_key = -1;
    uint8_t r = 0, g = 0, b = 0;

    for (int k = 0; k < n; k++) {
        SMD_PRI_TYPE *pt = (SMD_PRI_TYPE *)p;
        int is_quad = (pt->type >= 2);
        int stride  = pt->len;

        uint16_t *vi = (uint16_t *)(p + 4);
        int i0 = vi[0], i1 = vi[1], i2 = vi[2];
        uint32_t xy0 = scr_xy[i0], xy1 = scr_xy[i1], xy2 = scr_xy[i2];

        int32_t otz, nclip;

        /* KEEP THE BACKFACE CULL: the welded body is closed and consistently
           wound (check_model_winding.py --weld). The points are already
           projected (above), so NCLIP just takes them back: about 250 of the
           434 face away on any frame and stop here, before their depths are
           even read. */
        if (!pt->nocull) {
            gte_ldsxy3(xy0, xy1, xy2);
            gte_nclip();
            gte_stopz(&nclip);
            if (nclip <= 0) { p += stride; continue; }
        }

        /* scr_z 0 = no depth OR past the +-1023 edge guard (see above). */
        int32_t z0 = scr_z[i0], z1 = scr_z[i1], z2 = scr_z[i2], z3 = 0;
        if (z0 == 0 || z1 == 0 || z2 == 0) { p += stride; continue; }

        DVECTOR sv[4];
        *(uint32_t *)&sv[0] = xy0;
        *(uint32_t *)&sv[1] = xy1;
        *(uint32_t *)&sv[2] = xy2;

        SVECTOR *v3 = 0;
        if (is_quad) {
            int i3 = vi[3];
            z3 = scr_z[i3];
            if (z3 == 0) { p += stride; continue; }
            *(uint32_t *)&sv[3] = scr_xy[i3];
            v3 = &vp[i3];
            gte_ldsz4(z0, z1, z2, z3);
            gte_avsz4();
        } else {
            gte_ldsz3(z0, z1, z2);
            gte_avsz3();
        }

        gte_stotz(&otz);
        if (poly_is_flat_y(&vp[i0], &vp[i1], &vp[i2], v3))
            otz = is_quad ? otz_far4(z0, z1, z2, z3)
                          : otz_far3(z0, z1, z2);
        if (otz <= 0) { p += stride; continue; }
        otz += 38;   /* two nearer than the room's +40: Asag's tie-break */
        if (otz >= UW_SKY_OT) otz = UW_SKY_OT - 1;   /* in front of the sky */

        uint8_t *col = p + 16;
        int32_t ckey = ((int32_t)col[0] << 16) | ((int32_t)col[1] << 8) | col[2];
        if (ckey != shade_key) {
            r = (uint8_t)(((int32_t)col[0] * ff + fog_r) >> 8);
            g = (uint8_t)(((int32_t)col[1] * ff + fog_g) >> 8);
            b = (uint8_t)(((int32_t)col[2] * ff + fog_b) >> 8);
            if (anz_flash > 0) { g >>= 2; b >>= 2; }
            shade_key = ckey;
        }

        uint8_t *uv = p + 20;
        if (textured && is_quad) {
            if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) { p += stride; continue; }
            POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
            setPolyFT4(poly);
            setRGB0(poly, r, g, b);
            poly->tpage = tpage;
            poly->clut  = clut;
            poly->u0 = uv[0]; poly->v0 = uv[1];
            poly->u1 = uv[2]; poly->v1 = uv[3];
            poly->u2 = uv[4]; poly->v2 = uv[5];
            poly->u3 = uv[6]; poly->v3 = uv[7];
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            poly->x3 = sv[3].vx; poly->y3 = sv[3].vy;
            addPrim(&ot[otz], poly);
            ctx->next_packet += sizeof(POLY_FT4);
        } else if (textured) {
            if (ctx->next_packet + sizeof(POLY_FT3) > buf_end) { p += stride; continue; }
            POLY_FT3 *poly = (POLY_FT3 *)ctx->next_packet;
            setPolyFT3(poly);
            setRGB0(poly, r, g, b);
            poly->tpage = tpage;
            poly->clut  = clut;
            poly->u0 = uv[0]; poly->v0 = uv[1];
            poly->u1 = uv[2]; poly->v1 = uv[3];
            poly->u2 = uv[4]; poly->v2 = uv[5];
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            addPrim(&ot[otz], poly);
            ctx->next_packet += sizeof(POLY_FT3);
        } else if (is_quad) {
            if (ctx->next_packet + sizeof(POLY_F4) > buf_end) { p += stride; continue; }
            POLY_F4 *poly = (POLY_F4 *)ctx->next_packet;
            setPolyF4(poly);
            setRGB0(poly, r, g, b);
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            poly->x3 = sv[3].vx; poly->y3 = sv[3].vy;
            addPrim(&ot[otz], poly);
            ctx->next_packet += sizeof(POLY_F4);
        } else {
            if (ctx->next_packet + sizeof(POLY_F3) > buf_end) { p += stride; continue; }
            POLY_F3 *poly = (POLY_F3 *)ctx->next_packet;
            setPolyF3(poly);
            setRGB0(poly, r, g, b);
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            addPrim(&ot[otz], poly);
            ctx->next_packet += sizeof(POLY_F3);
        }
        p += stride;
    }
}

/* ==== THE FIRE AND THE WAVE ====================================================
   Additive (ABR=1) and GOURAUD, so an edge can fade to black, which adds
   nothing: the bosses' fire (rbs_glow_pulse) without a hard outline. Packets
   are written a word at a time, several primitives to one OT node (never more
   than the GPU FIFO's 16 words). */
#define GLOW_TPAGE  (0xE1000000u | getTPage(0, 1 /* ABR=1: additive */, 320, 0))
#define GLOW_G3     (0x32u << 24)
#define GLOW_G4     (0x3Au << 24)
#define XY(x, y)    (((uint32_t)(x) & 0xFFFF) | (uint32_t)(y) << 16)

static inline void ot_link(uint32_t *ot, uint32_t *q, uint32_t words) {
    uint32_t link = *ot;
    q[0] = words << 24 | (link & 0x00FFFFFF);
    *ot  = (link & 0xFF000000) | ((uint32_t)q & 0x00FFFFFF);
}

/* The unit circle, in the steps a flame's 8 or 12 points and the wave's 36
   need: the SDK's isin/icos are calls, and these were most of both draws. */
static int16_t circ24[25][2], circ36[ANZ_WAVE_SEGS + 1][2];     /* sin, cos */
static void circles_build(void) {
    int i;
    if (circ24[0][1]) return;
    for (i = 0; i <= 24; i++) {
        circ24[i][0] = (int16_t)isin((i * 4096) / 24);
        circ24[i][1] = (int16_t)icos((i * 4096) / 24);
    }
    for (i = 0; i <= ANZ_WAVE_SEGS; i++) {
        circ36[i][0] = (int16_t)isin((i * 4096) / ANZ_WAVE_SEGS);
        circ36[i][1] = (int16_t)icos((i * 4096) / ANZ_WAVE_SEGS);
    }
}

static uint32_t glow_rgb(int32_t clock, int32_t level) {
    uint8_t r, g, b;
    rbs_glow_pulse(clock, level, &r, &g, &b);
    return r | (uint32_t)g << 8 | (uint32_t)b << 16;
}

static uint32_t glow_level(int32_t r, int32_t g, int32_t b, int32_t level) {
    return (uint32_t)((r * level) >> 8) | (uint32_t)((g * level) >> 8) << 8 |
           (uint32_t)((b * level) >> 8) << 16;
}

/* FIRE: a disc facing the camera at one point, hot in the middle, orange at
   `core` and out to nothing at `edge`, whose rim is tongues - each point of it
   on its own clock, the upper ones licking higher. No outline from any side.

   >>> ONE POINT PROJECTED, THE REST IS SCREEN ARITHMETIC. <<< It faces the
   camera, so it is a flat figure scaled by 256 / depth. Built as world quads
   through glow_quad first, the head's three cost the rush its frame rate (184
   frames in 186 took two vblanks). One blend-mode packet serves them all, for
   being one OT slot: added LAST, so drawn first. */
static void draw_flame(RenderContext *ctx, int32_t x, int32_t y, int32_t z,
                       int32_t core, int32_t edge, int32_t level, int segs, int32_t seed) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + segs * (sizeof(POLY_G3) + sizeof(POLY_G4)) + sizeof(DR_TPAGE)
        > buf_end) return;
    circles_build();

    SVECTOR at = { (int16_t)x, (int16_t)y, (int16_t)z, 0 };
    DVECTOR c;
    int32_t sz;
    gte_ldv0(&at);
    gte_rtps();
    gte_stsxy(&c);
    gte_stsz(&sz);
    if (sz < 64 || c.vx <= -600 || c.vx >= 600 || c.vy <= -600 || c.vy >= 600) return;
    int32_t otz = (sz >> 2) + 36;           /* just nearer than the body's 38 */
    if (otz <= SCENE_OT_MIN) otz = SCENE_OT_MIN;
    if (otz >= UW_SKY_OT) otz = UW_SKY_OT - 1;
    uint32_t *ot = &ctx->buffers[ctx->active_buffer].ot[otz];

    core = (core * 256) / sz;               /* gte_SetGeomScreen(256) */
    edge = (edge * 256) / sz;
    if (edge > 300) { core = (core * 300) / edge; edge = 300; }
    if (edge < 2) return;

    uint32_t hot = glow_level(255, 190, 90, level), mid = glow_level(210, 70, 8, level);
    uint32_t  mid4 = mid | GLOW_G4, hot3 = hot | GLOW_G3, cc = XY(c.vx, c.vy);
    uint32_t  in0 = 0, out0 = 0;
    uint32_t *q = (uint32_t *)ctx->next_packet;
    int32_t   low = edge - edge / 5;
    int s, step = 24 / segs;
    for (s = 0; s <= segs; s++) {
        int     k  = s == segs ? 0 : s;     /* the last closes on the first */
        int32_t sa = circ24[k * step][0], ca = circ24[k * step][1];
        int32_t fl = isin((fx_clock * (150 + (k % 3) * 45) + k * 1337 + seed) & 4095);
        int32_t r  = low + (edge * fl) / 20480;                   /* 0.6 .. 1 */
        if (sa > 0) r += (edge * sa) / 10240;                     /* +0.4 up  */
        uint32_t in  = XY(c.vx + ((ca * core) >> 12), c.vy - ((sa * core) >> 12));
        uint32_t out = XY(c.vx + ((ca * r) >> 12),    c.vy - ((sa * r) >> 12));
        if (s > 0) {
            /* The hot wedge and the tongue outside it, one node. */
            q[1]  = hot3; q[2]  = cc;
            q[3]  = mid;  q[4]  = in0;
            q[5]  = mid;  q[6]  = in;
            q[7]  = mid4; q[8]  = in0;
            q[9]  = mid;  q[10] = in;
            q[11] = 0;    q[12] = out0;
            q[13] = 0;    q[14] = out;
            ot_link(ot, q, 14);
            q += 15;
        }
        in0 = in; out0 = out;
    }
    q[1] = GLOW_TPAGE;
    ot_link(ot, q, 1);
    ctx->next_packet = (uint8_t *)(q + 2);
}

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
    int32_t hy = (part_y0[0] + part_y1[0]) / 2;
    int i;
    for (i = 0; i < 3; i++)
        draw_flame(ctx, part_x[0] - (fx * puff[i][0]) / 4096, hy,
                   part_z[0] - (fz * puff[i][0]) / 4096, puff[i][1], puff[i][2],
                   (fire_level * puff[i][3]) >> 8, i ? 8 : 12, i * 900);
}

/* THE WAVE: a band on the hay, bright at its leading edge, and a skirt standing
   on that edge - the part seen coming at eye level (Lamashtu's, Gouraud). Stops
   at the bars.

   Each of the ring's 37 spokes is ONE RTPT (inner edge, leading edge, top of
   the skirt), shared by the segments either side; and only the bars the wave
   has reached are tested. As two world quads a segment, projected and tested
   against all eight walls apiece, it took 45 hblanks. */
static void draw_wave(RenderContext *ctx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + ANZ_WAVE_SEGS * 20 * sizeof(uint32_t) > buf_end) return;
    circles_build();

    int32_t reach = wave_reach(), inner = reach - ANZ_WAVE_BAND;
    if (inner < 0) inner = 0;
    int32_t lvl = 256 - (wave_t * 170) / ANZ_WAVE_FRAMES;
    uint32_t lead = glow_rgb(20, lvl), skirt = glow_rgb(26, (lvl * 220) >> 8);
    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    uint32_t *q  = (uint32_t *)ctx->next_packet;

    int near_wall[8], walls = 0, seg, i;
    for (i = 0; i < current_collision_room.wall_count && walls < 8; i++)
        if (wall_gap(i, wave_x, wave_z) <= reach) near_wall[walls++] = i;

    SVECTOR  v[3];
    uint32_t xy[2][3];
    int32_t  sz[2][3];
    int      ok[2] = { 0, 0 };
    v[0].vy = v[1].vy = ANZ_FLOOR_Y - 4;
    v[2].vy = ANZ_FLOOR_Y - 4 - ANZ_WAVE_WALL_H;
    for (seg = 0; seg <= ANZ_WAVE_SEGS; seg++) {
        int       n = seg & 1, w = n ^ 1;
        uint32_t *a = xy[w], *b = xy[n], flg;
        int32_t   sn = circ36[seg][0], cs = circ36[seg][1];
        v[0].vx = (int16_t)(wave_x + ((sn * inner) >> 12));
        v[0].vz = (int16_t)(wave_z + ((cs * inner) >> 12));
        v[1].vx = v[2].vx = (int16_t)(wave_x + ((sn * reach) >> 12));
        v[1].vz = v[2].vz = (int16_t)(wave_z + ((cs * reach) >> 12));
        gte_ldv3c(v);
        gte_rtpt();
        gte_stsxy3c(b);
        gte_stsz3c(sz[n]);
        __asm__ volatile ("cfc2 %0, $31\n\tnop" : "=r"(flg));
        /* 18: behind the eye. 14/13: past the GPU's coordinates. */
        ok[n] = !(flg & ((1u << 18) | (1u << 14) | (1u << 13)));
        if (seg == 0 || !ok[0] || !ok[1]) continue;

        /* Off one side of the screen: nothing. */
        int32_t x0 = (int16_t)a[0], x1 = (int16_t)a[1], x2 = (int16_t)b[0], x3 = (int16_t)b[1];
        if (x0 < 0 && x1 < 0 && x2 < 0 && x3 < 0) continue;
        if (x0 >= SCREEN_XRES && x1 >= SCREEN_XRES && x2 >= SCREEN_XRES && x3 >= SCREEN_XRES) continue;

        if (walls) {
            int32_t mx = wave_x + (((circ36[seg - 1][0] + sn) * reach) >> 13);
            int32_t mz = wave_z + (((circ36[seg - 1][1] + cs) * reach) >> 13);
            for (i = 0; i < walls; i++) if (wall_gap(near_wall[i], mx, mz) < 0) break;
            if (i < walls) continue;
        }

        /* The mean depth / 4, as AVSZ4 has it, just nearer than the body's 38. */
        int32_t lz = sz[w][1] + sz[n][1];
        int32_t zb = ((sz[w][0] + sz[n][0] + lz) >> 4) + 36;
        int32_t zw = ((sz[w][2] + sz[n][2] + lz) >> 4) + 36;
        if (zb >= UW_SKY_OT) zb = UW_SKY_OT - 1;
        if (zw >= UW_SKY_OT) zw = UW_SKY_OT - 1;
        q[1] = GLOW_TPAGE;
        q[2] = GLOW_G4;      q[3] = a[0];
        q[4] = 0;            q[5] = b[0];
        q[6] = lead;         q[7] = a[1];
        q[8] = lead;         q[9] = b[1];
        ot_link(&ot[zb], q, 9);
        q += 10;
        q[1] = GLOW_TPAGE;
        q[2] = GLOW_G4;      q[3] = a[2];
        q[4] = 0;            q[5] = b[2];
        q[6] = skirt;        q[7] = a[1];
        q[8] = skirt;        q[9] = b[1];
        ot_link(&ot[zw], q, 9);
        q += 10;
    }
    ctx->next_packet = (uint8_t *)q;
}

/* THE HEALTH BAR, for a while after each hit: draw_rbs_bar's (src/rabisu.c),
   but over the HEAD, which is well forward of the middle and rears up in the
   slam. Up close the head's top is off the screen, so the bar stops at the top
   edge. Wants the plain view matrix. */
static void bar_tile(RenderContext *ctx, int x, int y, int w, int h,
                     uint32_t rgb, int slot) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(TILE) > buf_end) return;
    TILE *t = (TILE *)ctx->next_packet;
    *(uint32_t *)&t->r0 = rgb;
    setTile(t);
    setXY0(t, x, y);
    setWH(t, w, h);
    addPrim(&ctx->buffers[ctx->active_buffer].ot[slot], t);
    ctx->next_packet += sizeof(TILE);
}

static void draw_bar(RenderContext *ctx) {
    DVECTOR sv;
    int32_t sz;
    part_centres();
    SVECTOR top = { (int16_t)part_x[0], (int16_t)(part_y0[0] - ANZ_BAR_CLEAR),
                    (int16_t)part_z[0], 0 };
    gte_ldv0(&top);
    gte_rtps();
    gte_stsxy(&sv);
    gte_stsz(&sz);
    if (sz == 0 || sv.vx <= -1023 || sv.vx >= 1023) return;
    int y = sv.vy < ANZ_BAR_TOP ? ANZ_BAR_TOP : sv.vy;
    int w = (anz_health * 60) / ANZ_MAX_HEALTH;
    /* The black edge is this room's: the red alone is lost on the red sky. */
    bar_tile(ctx, sv.vx - 31, y - 1, 62, 8, 0, SCENE_OT_MIN + 2);
    bar_tile(ctx, sv.vx - 30, y, 60, 6, 40 | 40 << 8 | 40 << 16, SCENE_OT_MIN + 1);
    if (w > 0) bar_tile(ctx, sv.vx - 30, y, w, 6, 200 | 20 << 8 | 20 << 16, SCENE_OT_MIN);
}

void anzu_draw(RenderContext *ctx, const MATRIX *view) {
    int i;
    if (!anz_here()) return;
    draw_body(ctx, view);
    load_matrix(view);
    if (bar_t > 0)      draw_bar(ctx);
    if (fire_level > 0) draw_fire(ctx);
    if (wave_t > 0)     draw_wave(ctx);
    for (i = 0; i < ANZ_FB_COUNT; i++)
        if (balls[i].life > 0)
            draw_flame(ctx, balls[i].x, balls[i].y, balls[i].z,
                       ANZ_FB_CORE, ANZ_FB_EDGE, 256, 8, i * 700);
}
