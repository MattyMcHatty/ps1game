#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "player.h"
#include "collision.h"
#include "crate.h"
#include "particles.h"
#include "demondog.h"
#include "sound.h"
#include "title.h"   /* game_state — conservatory dogs use a shorter wake range */
#include "cdaudio.h" /* suspend/resume around the sheet's entry-time read */
#include "bars.h"    /* the Kennels' cell gates hold a dog in */

DemonDog demon_dogs[MAX_DEMON_DOGS];
int      demon_dog_count = 0;

static DemonDog ddog_defaults[MAX_DEMON_DOGS];
static int      ddog_default_count = 0;

/* Texture window the current area expects, restored around each dog sprite/
   shadow (their VRAM sits at Voff 128/160/192, so a room's 128x128 window would
   wrap them to the wrong texels). Set by demon_dogs_set_texwindow(); inactive by
   default (the delivery area uses no window). Mirrors zombie.c. */
static RECT ddog_tw_restore;
static int  ddog_tw_active = 0;

void demon_dogs_set_texwindow(const RECT *tw) {
    if (tw) { ddog_tw_restore = *tw; ddog_tw_active = 1; }
    else    { ddog_tw_active = 0; }
}

/* Add an already-filled POLY_FT4 to ot[otz], bracketing it with a full/unmasked
   window and the area's restore window when one is active, so the sprite samples
   its true VRAM region. addPrim prepends, so this yields draw order
   disable -> poly -> restore. The poly's packet space must already be reserved. */
static void add_ddog_ft4_windowed(RenderContext *ctx, int32_t otz, POLY_FT4 *poly) {
    uint8_t  *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    uint32_t *ot      = ctx->buffers[ctx->active_buffer].ot;

    if (ddog_tw_active && ctx->next_packet + 2 * sizeof(DR_TWIN) <= buf_end) {
        DR_TWIN *restore = (DR_TWIN *)ctx->next_packet;
        setTexWindow(restore, &ddog_tw_restore);
        addPrim(&ot[otz], restore);
        ctx->next_packet += sizeof(DR_TWIN);

        addPrim(&ot[otz], poly);

        RECT full = { 0, 0, 0, 0 };
        DR_TWIN *disable = (DR_TWIN *)ctx->next_packet;
        setTexWindow(disable, &full);
        addPrim(&ot[otz], disable);
        ctx->next_packet += sizeof(DR_TWIN);
    } else {
        addPrim(&ot[otz], poly);
    }
}

/* One texture's draw handles. u0/v0 are its origin WITHIN its tpage, derived
   from the TIM's own VRAM rect rather than hardcoded (anzu_tex.c's load_tile
   derivation; a hardcoded u once sampled the Rabisu's corner). */
typedef struct {
    uint16_t tpage, clut;
    uint8_t  u0, v0;
} DDogTex;

static DDogTex ddog_sheet_tex, ddog_shadow_tex;

/* ---- THE SHEET -------------------------------------------------------------
   ONE TEXTURE, "demon dog". AUTHORED as 128x128 with a 64x64 frame in each
   corner (textures/demon dog.png):

     top-left     ACTIVE, frame 1      top-right    ACTIVE, frame 2
     bottom-left  IDLE                 bottom-right unused

   LOADED as a 192x64 strip of the three it uses, in that order (8bpp,
   textures/demon_dog.tim, made by tools/pack_demon_dog.py). The square as
   authored would be 64 VRAM words wide, and at the only place it can go that
   runs into the CLUT band at x672 y480 - the tool's docstring has the detail.

   It was three TIMs (DDSLEEP, DDALERT, DDALRT2) LoadImage'd at startup and held
   in VRAM for the run. Now it is STREAMED: read off the disc into a scratch
   buffer on entry to a room that has dogs, LoadImage'd, freed - nothing is
   resident in RAM anywhere and it is in no texture bank. That is the
   Greenhouse's pattern 2 (tools/heap_budget.py), and the choice was forced: free
   at rest is under the 128 KB line below which tools/HEAP_BUDGET.txt says not
   to add a registration, and even its 14 KB of sectors in the MANSION bank would have made
   that bank the peak.

   THE ROOMS: the Delivery Area and the Conservatory in the mansion, the Kennels
   in the Catacombs. main.c calls demon_dogs_upload_texture() on entry to each,
   and on the New Game path, which does not pass through STATE_LOADING.

   THE SLOT is x[640,736) y[384,448) with its CLUT at (0,483) - inside where the
   three old frames were - and it is the SAME slot in both chapters: nothing in the
   Catacombs touches that block either (tools/VRAM_MAP_CATACOMBS.txt). Voff 128,
   so every frame is drawn bracketed by add_ddog_ft4_windowed. The handles are
   derived from the TIM's rect, so moving the slot is a re-convert of
   textures/demon_dog.tim and nothing here. */
#define DDOG_SHEET_FILE   "\\DDOG.TIM;1"
#define DDOG_SHEET_BYTES  (7 * 2048)   /* demon_dog.tim is 12,832 bytes */

/* Each frame's corner within the strip. */
#define DDOG_ACTIVE1_U     0
#define DDOG_ACTIVE1_V     0
#define DDOG_ACTIVE2_U    64
#define DDOG_ACTIVE2_V     0
#define DDOG_IDLE_U      128
#define DDOG_IDLE_V        0

/* LoadImage a TIM already in `buf` and fill `out`'s handles from its rects. */
static void ddog_tim_to_vram(uint32_t *buf, DDogTex *out) {
    TIM_IMAGE tim;
    GetTimInfo(buf, &tim);
    LoadImage(tim.prect, tim.paddr);
    DrawSync(0);
    if (tim.mode & 0x8) {
        LoadImage(tim.crect, tim.caddr);
        DrawSync(0);
    }
    out->tpage = getTPage(tim.mode & 0x3, 0, tim.prect->x, tim.prect->y);
    out->clut  = getClut(tim.crect->x, tim.crect->y);

    int bpp_mode = tim.mode & 3;
    int px_mult  = (bpp_mode == 0) ? 4 : (bpp_mode == 1) ? 2 : 1;  /* px per word */
    out->u0 = (uint8_t)((tim.prect->x & 63) * px_mult);
    out->v0 = (uint8_t)(tim.prect->y % 256);
}

/* Room entry, inside STATE_LOADING (or the New Game path): one 7-sector read,
   bracketed by cdaudio_suspend/resume as every mid-game CdRead must be. */
void demon_dogs_upload_texture(void) {
    CdlFILE file;
    uint8_t *buf;
    int sectors;
    if (!CdSearchFile(&file, DDOG_SHEET_FILE)) return;
    sectors = (file.size + 2047) / 2048;
    if (sectors * 2048 > DDOG_SHEET_BYTES) return;   /* too big for the scratch */
    buf = malloc(DDOG_SHEET_BYTES);
    if (!buf) return;   /* draw last visit's pixels rather than crash */
    cdaudio_suspend();
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)buf, CdlModeSpeed);
    CdReadSync(0, NULL);
    cdaudio_resume();
    ddog_tim_to_vram((uint32_t *)buf, &ddog_sheet_tex);
    free(buf);
}

static void load_tim(const char *filename, DDogTex *out) {
    CdlFILE file;
    if (!CdSearchFile(&file, filename)) return;
    int sectors = (file.size + 2047) / 2048;
    void *buf = malloc(sectors * 2048);
    if (!buf) return;
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)buf, CdlModeSpeed);
    CdReadSync(0, NULL);
    ddog_tim_to_vram((uint32_t *)buf, out);
    free(buf);
}

void demon_dogs_init(void) {
    /* The shadow only, for the run: the dog's own sheet is streamed per room. */
    load_tim("\\SHADOW.TIM;1",  &ddog_shadow_tex);

    int i = 0;

    demon_dogs[i].x = -3824; demon_dogs[i].y = 0; demon_dogs[i].z = 3800;
    demon_dogs[i].health = DDOG_MAX_HEALTH; demon_dogs[i].state = DDOG_DORMANT; demon_dogs[i].active = 1; i++;

    demon_dogs[i].x = -3824; demon_dogs[i].y = 0; demon_dogs[i].z = 4300;
    demon_dogs[i].health = DDOG_MAX_HEALTH; demon_dogs[i].state = DDOG_DORMANT; demon_dogs[i].active = 1; i++;

    demon_dogs[i].x = -3824; demon_dogs[i].y = 0; demon_dogs[i].z = 4700;
    demon_dogs[i].health = DDOG_MAX_HEALTH; demon_dogs[i].state = DDOG_DORMANT; demon_dogs[i].active = 1; i++;

    demon_dog_count = i;

    /* Record each dog's own spawn so demon_dogs_rest() returns it there (these are
       the delivery-area dogs; other rooms set spawn_* where they seed theirs). */
    for (int k = 0; k < demon_dog_count; k++) {
        demon_dogs[k].spawn_x = demon_dogs[k].x;
        demon_dogs[k].spawn_y = demon_dogs[k].y;
        demon_dogs[k].spawn_z = demon_dogs[k].z;
    }

    int j;
    for (j = 0; j < demon_dog_count; j++)
        ddog_defaults[j] = demon_dogs[j];
    ddog_default_count = demon_dog_count;
}

/* Restore the DELIVERY AREA's three dogs, count included. The count is restated
   rather than assumed live because world_seed_room() clears the array to zero
   before rebuilding a room from a save delta. */
void demon_dogs_reset(void) {
    int i;
    for (i = 0; i < ddog_default_count; i++) {
        demon_dogs[i] = ddog_defaults[i];
        demon_dogs[i].health = DDOG_MAX_HEALTH;   /* the difficulty's, not boot's */
    }
    demon_dog_count = ddog_default_count;
}

/* Holy fire at 2x: the Helluminator ticks a dog for 2 a second, so 3 HP is two
   seconds of burn. Add a { DMG_*, percent } line for another (damage.h). */
static const Weakness demon_dog_weakness[] = {
    { DMG_HOLY, 200 },
};

/* Ranged damage. Moved here from a static in graveolver.c when the Helluminator
   became a second thing that hurts a dog from a distance — see demondog.h. */
void demon_dog_damage(DemonDog *d, int32_t dmg) {
    if (!d->active || d->state == DDOG_DEAD) return;
    d->health   -= dmg;
    d->hit_timer = DDOG_BAR_TIMER_MAX;
    if (d->health <= 0) {
        d->state = DDOG_DEAD;
        spawn_blood_burst(d->x, d->y, d->z);
        sound_play(SFX_DOGDIE);
    } else {
        sound_play(SFX_AXEHIT);
    }
}

int32_t demon_dog_scale_damage(int32_t base, DamageType type) {
    return damage_scale(base, type, demon_dog_weakness,
                        WEAKNESS_COUNT(demon_dog_weakness));
}

void demon_dog_wake(int i) {
    DemonDog *d;
    if (i < 0 || i >= demon_dog_count) return;
    d = &demon_dogs[i];
    if (!d->active || d->state != DDOG_DORMANT) return;
    d->state      = DDOG_ALERT;
    d->bark_timer = DDOG_BARK_INTERVAL;
    sound_play(SFX_DOGBARK);
}

void demon_dogs_rest(void) {
    int i;
    for (i = 0; i < demon_dog_count; i++) {
        DemonDog *d = &demon_dogs[i];
        if (!d->active || d->state == DDOG_DEAD) continue;
        /* Rebuild at THIS dog's recorded spawn (not a global default — the
           conservatory's dogs live at different coords than the delivery
           defaults, and using ddog_defaults[i] teleported them out of the room
           so they vanished on return). Mirrors zombies_rest(). */
        int32_t sx = d->spawn_x, sy = d->spawn_y, sz = d->spawn_z;
        *d = (DemonDog){0};
        d->x = sx; d->y = sy; d->z = sz;
        d->spawn_x = sx; d->spawn_y = sy; d->spawn_z = sz;
        d->health = DDOG_MAX_HEALTH;
        d->state  = DDOG_DORMANT;
        d->active = 1;
    }
}

void update_demon_dogs(void) {
    static int hurt_sfx_cooldown = 0;
    int i;
    if (hurt_sfx_cooldown > 0) hurt_sfx_cooldown--;
    for (i = 0; i < demon_dog_count; i++) {
        DemonDog *d = &demon_dogs[i];
        if (!d->active || d->state == DDOG_DEAD) continue;

        if (d->hit_timer    > 0) d->hit_timer--;
        if (d->damage_timer > 0) d->damage_timer--;
        if (d->state == DDOG_ALERT) d->anim_tick++;

        apply_ddog_height(&d->x, &d->y, &d->z, &d->vy,
                          &d->on_upper_floor, &d->on_ramp);

        if (d->kb_vx != 0 || d->kb_vz != 0) {
            d->lunging = 0;   /* knocked back off the player's face */
            d->x += d->kb_vx;
            d->z += d->kb_vz;
            apply_ddog_collision(&d->x, &d->z, d->on_upper_floor, d->on_ramp);
            crates_collide(&d->x, d->y, &d->z, 80);
            bars_collide(&d->x, d->y, &d->z, 80);
            if (d->kb_vx > 0) d->kb_vx =  (  d->kb_vx * 7) >> 3;
            else               d->kb_vx = -((-d->kb_vx * 7) >> 3);
            if (d->kb_vz > 0) d->kb_vz =  (  d->kb_vz * 7) >> 3;
            else               d->kb_vz = -((-d->kb_vz * 7) >> 3);
            continue;
        }

        int32_t dx     = cam_x - d->x;
        int32_t dy     = cam_y - d->y;
        int32_t dz     = cam_z - d->z;
        int32_t dist2d = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);

        /* Release the bite latch once the player retreats out of catch range
           (matches where the dog stops advancing, so it resumes the chase). */
        if (d->lunging && dist2d >= DDOG_CATCH_DIST) d->lunging = 0;

        if (d->state == DDOG_DORMANT) {
            /* THE KENNELS' DOGS ARE CAGED: they lie idle however close the
               player comes, and only the puzzle wakes them, when their cell's
               gate starts to lift (demon_dog_wake, src/kennels_puzzle.c). */
            if (current_area == STATE_KENNELS) continue;
            int32_t wake = (current_area == STATE_CONSERVATORY)
                           ? DDOG_WAKE_RADIUS_CONS : DDOG_WAKE_RADIUS;
            if (dist2d < wake) {
                d->state      = DDOG_ALERT;
                d->bark_timer = DDOG_BARK_INTERVAL;
                sound_play(SFX_DOGBARK);
            } else {
                continue;
            }
        }

        /* Keep barking on an interval while alert and alive. */
        if (d->state == DDOG_ALERT) {
            if (--d->bark_timer <= 0) {
                d->bark_timer = DDOG_BARK_INTERVAL;
                sound_play(SFX_DOGBARK);
            }
        }

        /* Gate damage on horizontal and vertical proximity SEPARATELY, not as a
           combined |dx|+|dz|+|dy| budget: the player's eye rides 40 units above
           the floor (apply_height's standoff) while the dog's body is on it, so
           that vertical term kept the sum over DDOG_CATCH_DIST even when the dog
           had stopped right next to the player — it could close in but never bite.
           |dy| < DDOG_CATCH_DIST still blocks a dog biting across a floor gap.
           (Same fix as the zombie's damage check.) */
        if (!game_over && dist2d < DDOG_CATCH_DIST &&
            (dy < 0 ? -dy : dy) < DDOG_CATCH_DIST && d->damage_timer == 0) {
            d->damage_timer = DDOG_DAMAGE_COOLDOWN;
            d->lunging      = 1;   /* latch into the player's face */
            player_hurt(DDOG_DAMAGE_AMOUNT);
            if (hurt_sfx_cooldown == 0) {
                sound_play(SFX_HURT);
                hurt_sfx_cooldown = 30;
            }
            if (player_health <= 0) {
                player_health = 0;
                game_over     = 1;
                flash_timer   = 90;
            }
        }

        if (dist2d < DDOG_CATCH_DIST) continue;

        /* --- Separation: soft push away from nearby dogs --- */
        int32_t sep_x = 0, sep_z = 0;
        int j;
        for (j = 0; j < demon_dog_count; j++) {
            if (j == i) continue;
            DemonDog *other = &demon_dogs[j];
            if (!other->active || other->state == DDOG_DEAD) continue;
            int32_t odx   = d->x - other->x;
            int32_t odz   = d->z - other->z;
            int32_t odist = (odx < 0 ? -odx : odx) + (odz < 0 ? -odz : odz);
            if (odist < DDOG_SEP_RADIUS && odist > 0) {
                int32_t push = DDOG_SEP_RADIUS - odist;   /* stronger when closer */
                sep_x += (odx * push) / odist;
                sep_z += (odz * push) / odist;
            }
        }

        /* --- Desired direction: toward player, biased by separation --- */
        int32_t desired_x = dx + sep_x * DDOG_SEP_WEIGHT;
        int32_t desired_z = dz + sep_z * DDOG_SEP_WEIGHT;
        int32_t desired_dist = (desired_x < 0 ? -desired_x : desired_x) +
                               (desired_z < 0 ? -desired_z : desired_z);
        if (desired_dist == 0) desired_dist = 1;

        /* --- Obstacle feeler: probe ahead in the desired direction --- */
        int32_t feeler_x = d->x + (desired_x * DDOG_FEELER_LEN) / desired_dist;
        int32_t feeler_z = d->z + (desired_z * DDOG_FEELER_LEN) / desired_dist;
        int32_t fx = feeler_x, fz = feeler_z;
        crates_collide(&fx, d->y, &fz, 80);
        bars_collide(&fx, d->y, &fz, 80);
        apply_ddog_collision(&fx, &fz, d->on_upper_floor, d->on_ramp);
        int blocked = (fx != feeler_x || fz != feeler_z);

        /* Perpendiculars to the player direction — the two ways to slide
           along a wall. */
        int32_t pl_x = -dz, pl_z =  dx;   /* left  */
        int32_t pr_x =  dz, pr_z = -dx;   /* right */

        if (blocked && d->steer_timer <= 0) {
            /* Newly blocked: probe BOTH sides and commit to one for a while so
               the dog follows the wall consistently instead of flip-flopping
               and drifting off (which sent it up the ramp before). */
            int32_t pl_dist = (pl_x < 0 ? -pl_x : pl_x) + (pl_z < 0 ? -pl_z : pl_z);
            int32_t pr_dist = (pr_x < 0 ? -pr_x : pr_x) + (pr_z < 0 ? -pr_z : pr_z);
            if (pl_dist == 0) pl_dist = 1;
            if (pr_dist == 0) pr_dist = 1;

            int32_t lx = d->x + (pl_x * DDOG_FEELER_LEN) / pl_dist;
            int32_t lz = d->z + (pl_z * DDOG_FEELER_LEN) / pl_dist;
            int32_t rx = d->x + (pr_x * DDOG_FEELER_LEN) / pr_dist;
            int32_t rz = d->z + (pr_z * DDOG_FEELER_LEN) / pr_dist;

            int32_t tlx = lx, tlz = lz;
            crates_collide(&tlx, d->y, &tlz, 80);
            bars_collide(&tlx, d->y, &tlz, 80);
            apply_ddog_collision(&tlx, &tlz, d->on_upper_floor, d->on_ramp);
            int left_blocked = (tlx != lx || tlz != lz);

            int32_t trx = rx, trz = rz;
            crates_collide(&trx, d->y, &trz, 80);
            bars_collide(&trx, d->y, &trz, 80);
            apply_ddog_collision(&trx, &trz, d->on_upper_floor, d->on_ramp);
            int right_blocked = (trx != rx || trz != rz);

            if (left_blocked && !right_blocked) {
                d->steer_dir = +1;
            } else if (right_blocked && !left_blocked) {
                d->steer_dir = -1;
            } else {
                /* Both open (or both blocked): pick the side whose probe ends
                   closer to the player, so the dog hugs the wall toward the
                   opening rather than away from it. */
                int32_t ld = (cam_x - lx < 0 ? lx - cam_x : cam_x - lx) +
                             (cam_z - lz < 0 ? lz - cam_z : cam_z - lz);
                int32_t rd = (cam_x - rx < 0 ? rx - cam_x : cam_x - rx) +
                             (cam_z - rz < 0 ? rz - cam_z : cam_z - rz);
                d->steer_dir = (ld <= rd) ? -1 : +1;
            }
            d->steer_timer = DDOG_STEER_COMMIT;
        }

        /* While committed, follow the chosen wall side regardless of small
           changes, so the dog slides past corners cleanly. */
        if (d->steer_timer > 0) {
            if (d->steer_dir < 0) { desired_x = pl_x; desired_z = pl_z; }
            else                  { desired_x = pr_x; desired_z = pr_z; }
            desired_dist = (desired_x < 0 ? -desired_x : desired_x) +
                           (desired_z < 0 ? -desired_z : desired_z);
            if (desired_dist == 0) desired_dist = 1;
            d->steer_timer--;
        }

        /* --- Smooth turning: blend new direction with previous (in facing) --- */
        int32_t move_x = (desired_x * DDOG_SPEED) / desired_dist;
        int32_t move_z = (desired_z * DDOG_SPEED) / desired_dist;
        int32_t prev_mx = (int16_t)(d->facing >> 16);
        int32_t prev_mz = (int16_t)(d->facing & 0xFFFF);
        int32_t blend_x = (prev_mx * (8 - DDOG_TURN_RATE) + move_x * DDOG_TURN_RATE) >> 3;
        int32_t blend_z = (prev_mz * (8 - DDOG_TURN_RATE) + move_z * DDOG_TURN_RATE) >> 3;
        d->facing = ((int32_t)(int16_t)blend_x << 16) | (uint16_t)(int16_t)blend_z;

        d->x += blend_x;
        d->z += blend_z;
        apply_ddog_collision(&d->x, &d->z, d->on_upper_floor, d->on_ramp);
        crates_collide(&d->x, d->y, &d->z, 80);
        bars_collide(&d->x, d->y, &d->z, 80);
    }

    /* --- Dog vs dog hard collision (after every dog has moved) --- */
    int a, b;
    for (a = 0; a < demon_dog_count; a++) {
        DemonDog *da = &demon_dogs[a];
        if (!da->active || da->state == DDOG_DEAD) continue;
        for (b = a + 1; b < demon_dog_count; b++) {
            DemonDog *db = &demon_dogs[b];
            if (!db->active || db->state == DDOG_DEAD) continue;
            int32_t cdx  = da->x - db->x;
            int32_t cdz  = da->z - db->z;
            int32_t dist = (cdx < 0 ? -cdx : cdx) + (cdz < 0 ? -cdz : cdz);
            int32_t min_dist = DDOG_BODY_RADIUS * 2;
            if (dist < min_dist && dist > 0) {
                int32_t push    = (min_dist - dist) / 2;
                int32_t push_ax = (cdx * push) / dist;
                int32_t push_az = (cdz * push) / dist;
                da->x += push_ax; da->z += push_az;
                db->x -= push_ax; db->z -= push_az;
            }
        }
    }
}

static void draw_ddog_shadow(RenderContext *ctx, DemonDog *d) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(DR_TPAGE) + sizeof(POLY_FT4) > buf_end) return;

    int32_t rx  = icos(cam_rot);
    int32_t rz  = -isin(cam_rot);
    int16_t dwx = (int16_t)((DDOG_SHADOW_W * rx) >> 12);
    int16_t dwz = (int16_t)((DDOG_SHADOW_W * rz) >> 12);

    int32_t fx  = isin(cam_rot);
    int32_t fz  = icos(cam_rot);
    int16_t ddx = (int16_t)((DDOG_SHADOW_D * fx) >> 12);
    int16_t ddz = (int16_t)((DDOG_SHADOW_D * fz) >> 12);

    int32_t shadow_y = d->y + DDOG_Y_OFFSET + DDOG_HALF_H - 2;

    SVECTOR sv[4];
    sv[0].vx = (int16_t)(d->x - dwx - ddx); sv[0].vy = (int16_t)shadow_y; sv[0].vz = (int16_t)(d->z - dwz - ddz); sv[0].pad = 0;
    sv[1].vx = (int16_t)(d->x + dwx - ddx); sv[1].vy = (int16_t)shadow_y; sv[1].vz = (int16_t)(d->z + dwz - ddz); sv[1].pad = 0;
    sv[2].vx = (int16_t)(d->x - dwx + ddx); sv[2].vy = (int16_t)shadow_y; sv[2].vz = (int16_t)(d->z - dwz + ddz); sv[2].pad = 0;
    sv[3].vx = (int16_t)(d->x + dwx + ddx); sv[3].vy = (int16_t)shadow_y; sv[3].vz = (int16_t)(d->z + dwz + ddz); sv[3].pad = 0;

    DVECTOR ssv[4];
    int32_t otz;

    gte_ldv0(&sv[0]); gte_rtps(); gte_stsxy(&ssv[0]);
    gte_ldv0(&sv[1]); gte_rtps(); gte_stsxy(&ssv[1]);
    gte_ldv0(&sv[2]); gte_rtps(); gte_stsxy(&ssv[2]);
    gte_ldv0(&sv[3]); gte_rtps(); gte_stsxy(&ssv[3]);

    gte_avsz4();
    gte_stotz(&otz);

    if (otz <= 0 || otz >= OT_LENGTH) return;
    if (otz < SCENE_OT_MIN) otz = SCENE_OT_MIN;

    int32_t shadow_otz = otz + 2 < OT_LENGTH ? otz + 2 : OT_LENGTH - 1;

    DR_TPAGE *tp = (DR_TPAGE *)ctx->next_packet;
    setDrawTPage(tp, 0, 1, ddog_shadow_tex.tpage);
    addPrim(&ctx->buffers[ctx->active_buffer].ot[shadow_otz + 1], tp);
    ctx->next_packet += sizeof(DR_TPAGE);

    POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(poly);
    setRGB0(poly, 128, 128, 128);

    poly->x0 = ssv[0].vx; poly->y0 = ssv[0].vy;
    poly->x1 = ssv[1].vx; poly->y1 = ssv[1].vy;
    poly->x2 = ssv[2].vx; poly->y2 = ssv[2].vy;
    poly->x3 = ssv[3].vx; poly->y3 = ssv[3].vy;

    /* 64x32 patch at the TIM's own origin within its tpage (VRAM 640,160 -> u 0, v 160). */
    uint8_t su = ddog_shadow_tex.u0, sv0 = ddog_shadow_tex.v0;
    poly->u0 = su;      poly->v0 = sv0;
    poly->u1 = su + 63; poly->v1 = sv0;
    poly->u2 = su;      poly->v2 = sv0 + 31;
    poly->u3 = su + 63; poly->v3 = sv0 + 31;

    poly->clut  = ddog_shadow_tex.clut;
    poly->tpage = ddog_shadow_tex.tpage;

    /* Reserve the poly before the window bracket may allocate DR_TWINs. */
    ctx->next_packet += sizeof(POLY_FT4);
    add_ddog_ft4_windowed(ctx, shadow_otz, poly);
}

/* (fu, fv): the frame's corner within the sheet - DDOG_ACTIVE1_U and kin. */
static void draw_ddog_sprite(RenderContext *ctx, DemonDog *d,
                              int fu, int fv, int flip) {
    const DDogTex *tex = &ddog_sheet_tex;
    int32_t rx  = icos(cam_rot);
    int32_t rz  = -isin(cam_rot);

    /* During a bite, ignore the position/walk-cycle facing and show a fixed side
       so the player always sees the dog's face, not its rear. */
    if (d->lunging) flip = DDOG_LUNGE_FLIP;

    /* Bite lunge: while latched, snap the sprite to a fixed spot in front of the
       camera (DIST), sized by LUNGE_HALF_W/H and framed by SIDE (along the view's
       right axis rx/rz) and DROP (down in world Y). Holds until update_demon_dogs
       clears d->lunging. Purely visual — d->x/y/z are untouched. */
    int32_t hw = DDOG_HALF_W, hh = DDOG_HALF_H;
    int32_t cx = d->x, cz = d->z, cy = d->y + DDOG_Y_OFFSET;
    if (d->lunging) {
        hw = DDOG_LUNGE_HALF_W;
        hh = DDOG_LUNGE_HALF_H;
        cx = cam_x + ((isin(cam_rot) * DDOG_LUNGE_DIST) >> 12)
                   + ((rx * DDOG_LUNGE_SIDE) >> 12);
        cz = cam_z + ((icos(cam_rot) * DDOG_LUNGE_DIST) >> 12)
                   + ((rz * DDOG_LUNGE_SIDE) >> 12);
        cy = cam_y + DDOG_LUNGE_DROP;
    }

    int16_t dwx = (int16_t)((hw * rx) >> 12);
    int16_t dwz = (int16_t)((hw * rz) >> 12);
    int16_t vy_top = (int16_t)(cy - hh);
    int16_t vy_bot = (int16_t)(cy + hh);

    SVECTOR v[4];
    v[0].vx = cx - dwx; v[0].vy = vy_top; v[0].vz = cz - dwz; v[0].pad = 0;
    v[1].vx = cx + dwx; v[1].vy = vy_top; v[1].vz = cz + dwz; v[1].pad = 0;
    v[2].vx = cx + dwx; v[2].vy = vy_bot; v[2].vz = cz + dwz; v[2].pad = 0;
    v[3].vx = cx - dwx; v[3].vy = vy_bot; v[3].vz = cz - dwz; v[3].pad = 0;

    DVECTOR sv[4];
    int32_t sz[4];
    int32_t otz, nclip;

    gte_ldv3(&v[0], &v[1], &v[2]);
    gte_rtpt();
    gte_stsxy3c(sv);

    gte_nclip();
    gte_stopz(&nclip);
    if (nclip <= 0) return;

    gte_ldv0(&v[3]);
    gte_rtps();
    gte_stsxy(&sv[3]);

    gte_stsz4c(sz);
    if (!sz[0] || !sz[1] || !sz[2] || !sz[3]) return;

    gte_avsz4();
    gte_stotz(&otz);
    /* Sort on the raw average depth (same scale as the room mesh and the zombie
       sprites) so dogs interleave correctly with zombies and are occluded by
       walls between them and the camera — previously an otz>>2 pinned dogs to a
       tiny OT index that always drew on top of everything, including zombies. */
    if (otz <= 0) return;
    if (otz < SCENE_OT_MIN) otz = SCENE_OT_MIN;
    if (otz >= OT_LENGTH - 1) otz = OT_LENGTH - 2;
    /* A bite is a foreground overlay: draw it in front of all room geometry so
       nearby walls/props can't occlude the in-your-face sprite. */
    if (d->lunging) otz = SCENE_OT_MIN;

    int32_t fdx        = d->x - cam_x;
    int32_t fdz        = d->z - cam_z;
    int32_t dist       = (fdx < 0 ? -fdx : fdx) + (fdz < 0 ? -fdz : fdz);
    /* Fog with the room mesh (was a private 500..3000 mismatched with the area
       fog); cull past fog_far except while lunging (a fixed foreground overlay). */
    if (!d->lunging && dist >= g_fog_far) return;
    int32_t fs   = render_fog_scale(dist);
    uint8_t fog8 = fs > 255 ? 255 : (uint8_t)fs;

    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) return;

    POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(poly);
    setRGB0(poly, fog8, fog8, fog8);

    poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
    poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
    poly->x2 = sv[3].vx; poly->y2 = sv[3].vy;
    poly->x3 = sv[2].vx; poly->y3 = sv[2].vy;

    uint8_t u0      = (uint8_t)(tex->u0 + fu);
    uint8_t u_left  = flip ? u0 + 63 : u0;
    uint8_t u_right = flip ? u0      : u0 + 63;
    uint8_t v_start = (uint8_t)(tex->v0 + fv);
    poly->u0 = u_left;  poly->v0 = v_start;
    poly->u1 = u_right; poly->v1 = v_start;
    poly->u2 = u_left;  poly->v2 = v_start + 63;
    poly->u3 = u_right; poly->v3 = v_start + 63;

    poly->tpage = tex->tpage;
    poly->clut  = tex->clut;

    /* Reserve the sprite before the window bracket may allocate DR_TWINs (its
       V 128..255 wraps under a room's 128 window without the bracket). */
    ctx->next_packet += sizeof(POLY_FT4);
    add_ddog_ft4_windowed(ctx, otz, poly);

    if (d->hit_timer <= 0) return;

    int16_t bar_cx  = (sv[0].vx + sv[1].vx) / 2;
    int16_t bar_top = (sv[0].vy < sv[1].vy ? sv[0].vy : sv[1].vy) - 8;
    int16_t bar_x   = bar_cx - 20;
    int32_t bar_otz = otz > 0 ? otz - 1 : 0;

    if (ctx->next_packet + sizeof(TILE) <= buf_end) {
        TILE *bg = (TILE *)ctx->next_packet;
        setTile(bg);
        setRGB0(bg, 40, 40, 40);
        setXY0(bg, bar_x, bar_top);
        setWH(bg, 40, 5);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[bar_otz + 1], bg);
        ctx->next_packet += sizeof(TILE);
    }

    int16_t fill_w = (int16_t)((d->health * 40) / DDOG_MAX_HEALTH);
    if (fill_w > 0 && ctx->next_packet + sizeof(TILE) <= buf_end) {
        TILE *fill = (TILE *)ctx->next_packet;
        setTile(fill);
        setRGB0(fill, 200, 20, 20);
        setXY0(fill, bar_x, bar_top);
        setWH(fill, fill_w, 5);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[bar_otz], fill);
        ctx->next_packet += sizeof(TILE);
    }
}

/* NOTE: the dog strip (VRAM Voff 128..191) and shadow (Voff 160) all sit past
   Voff 128, so every one of them goes through add_ddog_ft4_windowed — without
   that bracket a room's 128x128 texture window wraps their V and they sample the
   wrong texels. A room that places dogs must call demon_dogs_set_texwindow() with
   its own window. See tools/VRAM_MAP.txt. */
void draw_demon_dogs(RenderContext *ctx) {
    int i;
    for (i = 0; i < demon_dog_count; i++) {
        DemonDog *d = &demon_dogs[i];
        if (!d->active || d->state == DDOG_DEAD) continue;

        int32_t dx = d->x - cam_x;
        int32_t dz = d->z - cam_z;
        if ((dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) > 4000) continue;

        draw_ddog_shadow(ctx, d);

        if (d->state == DDOG_DORMANT) {
            draw_ddog_sprite(ctx, d, DDOG_IDLE_U, DDOG_IDLE_V, 0);
        } else {
            /* Flip the sprite when the dog is to the player's right so it
               always faces toward the player. Camera right vector = (icos, -isin). */
            int32_t dot = ((dx >> 4) * (icos(cam_rot) >> 4))
                        - ((dz >> 4) * (isin(cam_rot) >> 4));
            int flip = dot <= 0;
            /* The sheet's two top frames, alternating every 25 frames. */
            if ((d->anim_tick / 25) & 1)
                draw_ddog_sprite(ctx, d, DDOG_ACTIVE2_U, DDOG_ACTIVE2_V, flip);
            else
                draw_ddog_sprite(ctx, d, DDOG_ACTIVE1_U, DDOG_ACTIVE1_V, flip);
        }
    }
}
