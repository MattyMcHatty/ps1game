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
#include "anzu.h"

/* ANZU EMERGENT - see anzu.h. The model half of src/lamashtu.c, cut down to a
   placed, looping, fogged body: no fade, no glow, no attacks yet. */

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

/* ---- THE SHOW: every clip in turn, forever. A TEST, until the encounter
   decides what plays. Each turn runs `first` to `last` INCLUSIVE, `times` over;
   first > last plays backwards, which is how the breath stands up again out of
   its crouch without a recovery clip. */
typedef struct { int8_t clip, first, last, times; } AnzTurn;
static const AnzTurn anz_show[] = {
    { ANZ_CLIP_IDLE,   0,                  15, 2 },
    { ANZ_CLIP_RUN,    0,                  11, 4 },
    { ANZ_CLIP_BREATH, 0, ANZ_BREATH_HOLD - 1, 1 },   /* down into the crouch */
    { ANZ_CLIP_BREATH, ANZ_BREATH_HOLD,    14, 3 },   /* the hold             */
    { ANZ_CLIP_BREATH, ANZ_BREATH_HOLD,     0, 1 },   /* and up again         */
    { ANZ_CLIP_SLAM,   0,                  21, 1 },
};
#define ANZ_TURNS ((int)(sizeof anz_show / sizeof anz_show[0]))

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
static SVECTOR *pose_buf;       /* this frame, in WORLD space                 */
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
static int16_t  pose_key = -1;  /* clip << 8 | frame in pose_buf; -1 = none   */
static int      model_loaded = 0;

/* ---- Playback ------------------------------------------------------------- */
static int16_t anim_turn;       /* index into anz_show                        */
static int16_t anim_rep;        /* how many times this turn has played        */
static int16_t anim_frame;
static int16_t anim_tick;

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

void anzu_reset(void) {
    anim_turn  = 0;
    anim_rep   = 0;
    anim_frame = anz_show[0].first;
    anim_tick  = 0;
}

static int anz_here(void) {
    return current_area == STATE_BIRD_CAGE && model_loaded && mesh_smd && pose_buf;
}

void anzu_update(void) {
    if (!anz_here()) return;
    const AnzTurn *t = &anz_show[anim_turn];
    if (++anim_tick < clip_ticks[t->clip]) return;
    anim_tick = 0;
    if (anim_frame != t->last) {
        anim_frame += (t->last > t->first) ? 1 : -1;
        return;
    }
    if (++anim_rep >= t->times) {
        anim_rep = 0;
        /* The next turn whose clip loaded, at most once round the show. */
        for (int i = 0; i < ANZ_TURNS; i++) {
            if (++anim_turn >= ANZ_TURNS) anim_turn = 0;
            if (clips[anz_show[anim_turn].clip].count > 0) break;
        }
    }
    anim_frame = anz_show[anim_turn].first;
}

/* ---- The pose ------------------------------------------------------------------
   This frame's clip frame, unpacked AND turned AND placed (anzu.h's transform)
   into pose_buf - the loop has to exist to expand PVA2's triples anyway. Falls
   back to the .smd's bind pose when the clip is absent. ANZ_FOOT_OFF is
   applied HERE AND NOWHERE ELSE (tools/ADDING_A_3D_ENEMY.txt mistake 2).

   >>> CACHED ON THE CLIP FRAME INDEX (tools/DIAGNOSING_FRAME_RATE.txt STEP
   3G, the Rabisu's rbs_verts). <<< A 10 fps clip advances one frame every 6
   game frames, so five rebuilds in six made a pose byte for byte identical to the one already in the buffer - 440 vertices turned
   and placed, ~8 hblanks a frame, measured. The output depends only on the
   clip and its frame (the placement is constant), so they are the whole key. When
   the encounter moves or turns the Anzu, add the placement to the key. */
static SVECTOR *body_verts(void) {
    int nv = mesh_smd->n_verts;
    int16_t *src;
    int      stride;
    int      key = -2;                  /* the bind pose's key */
    int      c   = anz_show[anim_turn].clip;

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

    const int32_t fx = ANZ_FACE_X, fz = ANZ_FACE_Z;
    const int32_t by = ANZ_FLOOR_Y + ANZ_FOOT_OFF;
    SVECTOR *d = pose_buf;
    for (int v = 0; v < nv; v++) {
        int32_t lx = *src++;
        int32_t ly = *src++;
        int32_t lz = *src++;
        if (stride == 4) src++;
        d[v].vx  = (int16_t)(ANZ_X - ((lx * fz + lz * fx) >> 12));
        d[v].vy  = (int16_t)(by + ly);
        d[v].vz  = (int16_t)(ANZ_Z + ((lx * fx - lz * fz) >> 12));
        d[v].pad = 0;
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
    int32_t r0 = 0x7FFFFFFF, r1 = -0x7FFFFFFF, d0 = r0, d1 = r1, y0 = r0, y1 = r1;
    for (int k = anz_part_first[i]; k < anz_part_first[i + 1]; k++) {
        const SVECTOR *q = &v[anz_part_vert[k]];
        int32_t dx = q->vx - ANZ_X, dz = q->vz - ANZ_Z, y = q->vy;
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
    p->x     = ANZ_X + ((r * cs + d * sn) >> 12);
    p->z     = ANZ_Z + ((d * cs - r * sn) >> 12);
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

static int32_t anz_isqrt(int32_t n) {
    int32_t r = 0, b = 1 << 30;
    while (b > n) b >>= 2;
    while (b) {
        if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}

/* Each part's middle on the ground and its height, once per pose. */
static int16_t part_key = -3;
static int32_t part_x[ANZ_SOLID_PARTS], part_z[ANZ_SOLID_PARTS],
               part_y0[ANZ_SOLID_PARTS], part_y1[ANZ_SOLID_PARTS];
static void part_centres(void) {
    const SVECTOR *v = body_verts();
    if (part_key == pose_key) return;
    part_key = pose_key;
    for (int i = 0; i < ANZ_SOLID_PARTS; i++) {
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
        part_x[i]  = (x0 + x1) / 2;
        part_z[i]  = (z0 + z1) / 2;
        part_y0[i] = y0;
        part_y1[i] = y1;
    }
}

/* rabisus_collide's radial push, once per part and twice over, since leaving one
   circle can enter the next. No height gate: nothing here can be walked under. */
void anzu_collide(int32_t *px, int32_t *pz, int32_t radius) {
    if (!anz_here()) return;
    int32_t ax = *px - ANZ_X, az = *pz - ANZ_Z;
    if (ax > 700 || ax < -700 || az > 700 || az < -700) return;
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

void anzu_damage(int dmg) {
    (void)dmg;      /* no health yet (anzu.h) */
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

/* ---- The draw: src/lamashtu.c's prim loop on the world-space pose, with the
   PLAIN view matrix the room already loaded (nothing to restore). The SMD's
   prims are FLAT textured triangles: colour +16, UVs +20 (tools/export_anzu.py
   exports flat for exactly this layout). */
void anzu_draw(RenderContext *ctx) {
    if (!anz_here()) return;
    SMD *smd = mesh_smd;

    /* Well behind the camera: nothing of it can be on screen. */
    int32_t cdx = ANZ_X - cam_x, cdz = ANZ_Z - cam_z;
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
