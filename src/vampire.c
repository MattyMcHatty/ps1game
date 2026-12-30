#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "player.h"
#include "vampire.h"
#include "collision.h"
#include "crate.h"

int32_t vampire_x         = 1200;
int32_t vampire_y         = 0;
int32_t vampire_vy        = 0;
int32_t vampire_z         = 1200;
int     vampire_health;               /* reset_game() fills it */
int32_t vampire_kb_vx     = 0;
int32_t vampire_kb_vz     = 0;
int     vampire_hit_timer = 0;

/* No weaknesses yet — add a { DMG_*, percent } line to give it one (damage.h). */
static const Weakness vampire_weakness[] = {
    { DMG_KINETIC, 100 },   /* placeholder: 100% = no change. Replace or append. */
};

int32_t vampire_scale_damage(int32_t base, DamageType type) {
    return damage_scale(base, type, vampire_weakness,
                        WEAKNESS_COUNT(vampire_weakness));
}

void update_vampire(void) {
    if (vampire_hit_timer > 0) vampire_hit_timer--;
    if (vampire_health <= 0) return;

    if (vampire_kb_vx != 0 || vampire_kb_vz != 0) {
        vampire_x += vampire_kb_vx;
        vampire_z += vampire_kb_vz;
        apply_vampire_collision();
        /* Arithmetic right shift rounds toward -inf, so negative velocities
           never reach 0 with (v*7)>>3. Negate, decay, re-negate instead. */
        if (vampire_kb_vx > 0) vampire_kb_vx =  (  vampire_kb_vx  * 7) >> 3;
        else                   vampire_kb_vx = -((-vampire_kb_vx  * 7) >> 3);
        if (vampire_kb_vz > 0) vampire_kb_vz =  (  vampire_kb_vz  * 7) >> 3;
        else                   vampire_kb_vz = -((-vampire_kb_vz  * 7) >> 3);
        damage_timer = 0;
        return;
    }

    int32_t dx     = cam_x - vampire_x;
    int32_t dy     = cam_y - vampire_y;
    int32_t dz     = cam_z - vampire_z;
    int32_t dist2d = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    int32_t dist3d = dist2d + (dy < 0 ? -dy : dy);
    if (!game_over && dist3d < CATCH_DIST) {
        if (++damage_timer >= DAMAGE_INTERVAL) {
            damage_timer = 0;
            player_hurt(1);
            if (player_health <= 0) {
                player_health = 0;
                game_over   = 1;
                flash_timer = 90;
            }
        }
    } else {
        damage_timer = 0;
    }
    if (dist2d < VAMPIRE_SPEED) return;
    vampire_x += (dx * VAMPIRE_SPEED) / dist2d;
    vampire_z += (dz * VAMPIRE_SPEED) / dist2d;
    apply_vampire_collision();
    crates_collide(&vampire_x, vampire_y, &vampire_z, 100);
}

void draw_vampire(RenderContext *ctx) {
    if (vampire_health <= 0) return;
    int32_t rx  = icos(cam_rot);
    int32_t rz  = -isin(cam_rot);
    int16_t dwx = (int16_t)((VAMPIRE_HALF_W * rx) >> 12);
    int16_t dwz = (int16_t)((VAMPIRE_HALF_W * rz) >> 12);

    SVECTOR v[4];
    int16_t vy_top = (int16_t)(vampire_y + VAMPIRE_Y - VAMPIRE_HALF_H);
    int16_t vy_bot = (int16_t)(vampire_y + VAMPIRE_Y + VAMPIRE_HALF_H);
    v[0].vx = vampire_x - dwx; v[0].vy = vy_top; v[0].vz = vampire_z - dwz; v[0].pad = 0;
    v[1].vx = vampire_x + dwx; v[1].vy = vy_top; v[1].vz = vampire_z + dwz; v[1].pad = 0;
    v[2].vx = vampire_x + dwx; v[2].vy = vy_bot; v[2].vz = vampire_z + dwz; v[2].pad = 0;
    v[3].vx = vampire_x - dwx; v[3].vy = vy_bot; v[3].vz = vampire_z - dwz; v[3].pad = 0;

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
    otz -= 3;

    if (otz <= 0 || otz >= OT_LENGTH) return;

    int32_t dx   = vampire_x - cam_x;
    int32_t dz   = vampire_z - cam_z;
    int32_t dist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    int32_t fog_start  = 500;
    int32_t fog_end    = 3000;
    int32_t fog        = dist < fog_start ? fog_start : dist > fog_end ? fog_end : dist;
    int32_t fog_factor = ((fog_end - fog) << 8) / (fog_end - fog_start);

    uint8_t r = (uint8_t)((60 * fog_factor) >> 8);
    uint8_t g = (uint8_t)(( 5 * fog_factor) >> 8);
    uint8_t b = (uint8_t)(( 5 * fog_factor) >> 8);

    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(POLY_F4) > buf_end) return;

    POLY_F4 *poly = (POLY_F4 *)ctx->next_packet;
    setPolyF4(poly);
    setRGB0(poly, r, g, b);

    poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
    poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
    poly->x2 = sv[3].vx; poly->y2 = sv[3].vy;
    poly->x3 = sv[2].vx; poly->y3 = sv[2].vy;

    addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
    ctx->next_packet += sizeof(POLY_F4);

    if (vampire_hit_timer <= 0) return;

    int16_t bar_cx  = (sv[0].vx + sv[1].vx) / 2;
    int16_t bar_top = (sv[0].vy < sv[1].vy ? sv[0].vy : sv[1].vy) - 8;
    int16_t bar_x   = bar_cx - 25;
    int32_t bar_otz = otz > 0 ? otz - 1 : 0;

    if (ctx->next_packet + sizeof(TILE) <= buf_end) {
        TILE *bg = (TILE *)ctx->next_packet;
        setTile(bg);
        setRGB0(bg, 40, 40, 40);
        setXY0(bg, bar_x, bar_top);
        setWH(bg, 50, 5);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[bar_otz + 1], bg);
        ctx->next_packet += sizeof(TILE);
    }

    int16_t fill_w = (int16_t)((vampire_health * 50) / VAMPIRE_MAX_HEALTH);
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
