#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "player.h"
#include "sml_med.h"
#include "sound.h"
#include "menu.h"           /* menu_inventory_sync on collect */

SmlMed sml_meds[MAX_SML_MEDS];
int    sml_med_count = 0;

#define SML_MED_FLOAT_Y    50   /* units below crate origin so it sits above the floor */
#define SML_MED_BOB_RATE   16
#define SML_MED_BOB_AMP    18
#define SML_MED_WORLD_HALF 80   /* half-size in world units for depth scaling */
/* Forward OT bias (subtracted from true depth). Crates sort at true depth
   (zoff=0), so an unbiased pickup spawned at a crate's centre z-fights with
   and loses to neighbouring crates. A small forward nudge pulls the pickup in
   front of co-located crates. Kept well under the doors' +40 bias so a
   fat_door genuinely in front of the pickup still occludes it. */
#define SML_MED_OT_BIAS    24

/* Green screen flash on USE — same mechanism as the grave-olver muzzle flash
   (a brief semi-transparent full-screen wash at a front OT layer). */
#define MED_FLASH_FRAMES   4
#define OT_MED_FLASH       2   /* front overlay: HUD owns 0/1, scene is >=16 */
static int med_flash = 0;

static uint16_t sml_med_tpage = 0;
static uint16_t sml_med_clut  = 0;
static uint8_t  sml_med_u0, sml_med_v0, sml_med_u1, sml_med_v1;

void sml_meds_init(void) {
    sml_meds_reset();

    CdlFILE file;
    if (!CdSearchFile(&file, "\\SML_MED.TIM;1")) return;

    int   sectors = (file.size + 2047) / 2048;
    void *buf     = malloc(sectors * 2048);
    if (!buf) return;

    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)buf, CdlModeSpeed);
    CdReadSync(0, NULL);

    TIM_IMAGE tim;
    GetTimInfo((uint32_t *)buf, &tim);

    LoadImage(tim.prect, tim.paddr);
    DrawSync(0);

    if (tim.mode & 8) {
        LoadImage(tim.crect, tim.caddr);
        DrawSync(0);
        sml_med_clut = getClut(tim.crect->x, tim.crect->y);
    }

    sml_med_tpage = getTPage(tim.mode & 3, 0, tim.prect->x, tim.prect->y);

    int bpp_mode = tim.mode & 3;
    int px_mult  = (bpp_mode == 0) ? 4 : (bpp_mode == 1) ? 2 : 1;
    int tex_w    = tim.prect->w * px_mult;
    int tex_h    = tim.prect->h;
    sml_med_u0 = 0;
    sml_med_v0 = (uint8_t)(tim.prect->y % 256);
    sml_med_u1 = (uint8_t)(tex_w - 1);
    sml_med_v1 = (uint8_t)(sml_med_v0 + tex_h - 1);

    free(buf);
}

void sml_meds_reset(void) {
    int i;
    for (i = 0; i < MAX_SML_MEDS; i++)
        sml_meds[i].active = 0;
    sml_med_count = 0;
    med_flash = 0;
}

void sml_med_spawn(int32_t x, int32_t y, int32_t z) {
    int i;
    for (i = 0; i < MAX_SML_MEDS; i++) {
        if (!sml_meds[i].active) {
            sml_meds[i].x         = x;
            sml_meds[i].y         = y + SML_MED_FLOAT_Y;
            sml_meds[i].z         = z;
            sml_meds[i].bob_angle = 0;
            sml_meds[i].active    = 1;
            if (i >= sml_med_count) sml_med_count = i + 1;
            return;
        }
    }
}

void sml_meds_update(void) {
    int i;
    for (i = 0; i < sml_med_count; i++) {
        SmlMed *m = &sml_meds[i];
        if (!m->active) continue;

        m->bob_angle = (m->bob_angle + SML_MED_BOB_RATE) & 4095;

        /* Vertical gate. SML_MED_PICKUP_HEIGHT (300) has to sit between two
           real numbers, which is why it is neither generous nor tiny:
             - it must EXCEED 127, the largest legitimate eye-to-medipac gap —
               the one dropped by a smashed crate (crate y=37, so the medipac
               lands at 87, while the player's eye on that floor is at -40);
             - it must FALL SHORT of 690, the gap to the Garden Stairs landing
               one flight above a floor-level medipac (eye -789 vs y -99).
           A floor-level medipac on the player's own level reads 90. */
        int32_t dy   = m->y - cam_y;
        if ((dy < 0 ? -dy : dy) >= SML_MED_PICKUP_HEIGHT) continue;

        int32_t dx   = m->x - cam_x;
        int32_t dz   = m->z - cam_z;
        int32_t dist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
        if (dist < SML_MED_PICKUP_RADIUS) {
            m->active = 0;
            if (player_medpacks < MEDPACKS_MAX) player_medpacks++;
            sound_play(SFX_PICKUP);
            show_pickup_msg("Small Medipac");
            menu_inventory_sync();   /* into the grid in collection order */
        }
    }
}

int sml_med_use(void) {
    if (player_medpacks <= 0) return 0;
    player_medpacks--;
    player_health += MAX_HEALTH / 4;
    if (player_health > MAX_HEALTH)
        player_health = MAX_HEALTH;
    sound_play(SFX_PICKUP);
    med_flash = MED_FLASH_FRAMES;
    return 1;
}

void sml_med_icon(uint16_t *tpage, uint16_t *clut,
                  uint8_t *u0, uint8_t *v0, uint8_t *u1, uint8_t *v1) {
    *tpage = sml_med_tpage; *clut = sml_med_clut;
    *u0 = sml_med_u0; *v0 = sml_med_v0;
    *u1 = sml_med_u1; *v1 = sml_med_v1;
}

void sml_med_flash_draw(RenderContext *ctx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    /* Green heal flash: a brief semi-transparent green wash over the whole
       screen (TILE added first, DR_TPAGE with abr=0/50% blend last, so the GPU
       applies the blend mode before the tile — LIFO within the OT node). Same
       as the grave-olver muzzle flash but green. */
    if (med_flash > 0) {
        if (ctx->next_packet + sizeof(TILE) <= buf_end) {
            TILE *t = (TILE *)ctx->next_packet;
            setTile(t);
            setSemiTrans(t, 1);
            setRGB0(t, 30, 220, 30);
            setXY0(t, 0, 0);
            setWH(t, SCREEN_XRES, SCREEN_YRES);
            addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_MED_FLASH], t);
            ctx->next_packet += sizeof(TILE);
        }
        if (ctx->next_packet + sizeof(DR_TPAGE) <= buf_end) {
            DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;
            setDrawTPage(dp, 0, 0, getTPage(0, 0, 0, 0));
            addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_MED_FLASH], dp);
            ctx->next_packet += sizeof(DR_TPAGE);
        }
        med_flash--;
    }
}

void sml_meds_draw(RenderContext *ctx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    if (!sml_med_tpage) return;

    int i;
    for (i = 0; i < sml_med_count; i++) {
        SmlMed *m = &sml_meds[i];
        if (!m->active) continue;

        int32_t dx = m->x - cam_x;
        int32_t dz = m->z - cam_z;
        if ((dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) >= g_fog_far) continue;

        int32_t bob = (isin(m->bob_angle) * SML_MED_BOB_AMP) >> 12;
        SVECTOR sv  = {(int16_t)m->x, (int16_t)(m->y + bob), (int16_t)m->z, 0};

        DVECTOR screen;
        int32_t otz;

        gte_ldv0(&sv); gte_rtps();
        gte_ldv0(&sv); gte_rtps();
        gte_ldv0(&sv); gte_rtps();
        gte_stsxy(&screen);
        gte_avsz3();
        gte_stotz(&otz);
        /* Sort at true scene depth so the pickup is occluded by walls/doors in
           front of it (e.g. the kitchen fat_doors). World geometry is biased
           +40 into the OT, so an unbiased pickup still draws over the floor /
           surface it floats above without z-fighting. */
        /* otz == 0 means the point projected at/behind the camera's near
           plane. Without this reject the clamp below would force a sprite
           that's behind the player up to the front of the OT, drawing it
           through the floor in front of the camera. Mirrors the behind-camera
           cull in the demondog/crucifaxe billboards. */
        if (otz <= 0) continue;
        otz -= SML_MED_OT_BIAS;   /* draw in front of co-located crates */
        if (otz < SCENE_OT_MIN)   otz = SCENE_OT_MIN;
        if (otz >= OT_LENGTH - 1) otz = OT_LENGTH - 2;
        if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) continue;

        int32_t wdist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
        if (wdist < 1) wdist = 1;
        int32_t half = (SML_MED_WORLD_HALF * 256) / wdist;
        if (half < 4)  half = 4;
        if (half > 80) half = 80;

        POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
        setPolyFT4(poly);
        {   /* distance fog to match the room mesh */
            uint8_t fc = (uint8_t)((128 * render_fog_scale(wdist)) >> 8);
            setRGB0(poly, fc, fc, fc);
        }

        poly->x0 = (int16_t)(screen.vx - half); poly->y0 = (int16_t)(screen.vy - half);
        poly->x1 = (int16_t)(screen.vx + half); poly->y1 = (int16_t)(screen.vy - half);
        poly->x2 = (int16_t)(screen.vx - half); poly->y2 = (int16_t)(screen.vy + half);
        poly->x3 = (int16_t)(screen.vx + half); poly->y3 = (int16_t)(screen.vy + half);

        poly->u0 = sml_med_u0; poly->v0 = sml_med_v0;
        poly->u1 = sml_med_u1; poly->v1 = sml_med_v0;
        poly->u2 = sml_med_u0; poly->v2 = sml_med_v1;
        poly->u3 = sml_med_u1; poly->v3 = sml_med_v1;
        poly->clut  = sml_med_clut;
        poly->tpage = sml_med_tpage;

        ctx->next_packet += sizeof(POLY_FT4);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
    }
}
