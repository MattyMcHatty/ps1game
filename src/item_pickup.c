#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "player.h"
#include "item_pickup.h"
#include "menu.h"            /* menu_inventory_sync on collect */
#include "sound.h"
#include "meat_plant.h"      /* the maggot ambush the Meat Sack sets off */

ItemPickup item_pickups[MAX_ITEM_PICKUPS];
int        item_pickup_count = 0;

#define IP_FLOAT_Y     50   /* units above the spawn point — floats above ground */
#define IP_BOB_RATE    16   /* vertical bob speed */
#define IP_BOB_AMP     18   /* bob amplitude in world units */
/* Default half-size in world units: ITEM_PICKUP_WORLD_HALF in the header, so
   a per-pickup override can be documented next to the field that carries it. */

/* Per-kind VRAM sprite handle, filled at startup. */
typedef struct {
    uint16_t tpage, clut;
    uint8_t  u0, v0, u1, v1;
} Sprite;

static Sprite sprites[PICKUP_KIND_COUNT];

/* Disc paths + display names, indexed by PickupKind. */
static const char * const kind_tim[PICKUP_KIND_COUNT] = {
    "\\TEX\\GRAVOLVR.TIM;1",   /* PICKUP_GRAVEOLVER   */
    "\\TEX\\STNDRNDS.TIM;1",   /* PICKUP_ROUNDS       */
    "\\TEX\\FLMRNDS.TIM;1",    /* PICKUP_FLAME_ROUNDS   */
    "\\TEX\\PNOKEY.TIM;1",     /* PICKUP_PIANO_KEY      */
    "\\TEX\\BLKYSTN.TIM;1",    /* PICKUP_BLUE_KEY_STONE   */
    "\\TEX\\YLKYSTN.TIM;1",    /* PICKUP_YELLOW_KEY_STONE */
    "\\TEX\\MGNKYSTN.TIM;1",   /* PICKUP_MAGENTA_KEY_STONE */
    "\\TEX\\HATCHKEY.TIM;1",   /* PICKUP_HATCH_KEY         */
    "\\TEX\\HELLUMIN.TIM;1",   /* PICKUP_HELLUMINATOR      */
    "\\TEX\\BLDPRL.TIM;1",     /* PICKUP_BLOOD_PEARL       */
    "\\TEX\\MTSCK.TIM;1",      /* PICKUP_MEAT_SACK         */
    "\\TEX\\GLKY.TIM;1",       /* PICKUP_GAOL_KEY          */
    "\\TEX\\SCATRNDS.TIM;1",   /* PICKUP_SCATTER_ROUNDS    */
    "\\TEX\\NNRTARM.TIM;1",    /* PICKUP_NINURTAS_ARM      */
    "\\TEX\\NNRTWNGS.TIM;1",   /* PICKUP_NINURTAS_WINGS    */
    "\\TEX\\TBLTDST.TIM;1",    /* PICKUP_TABLET_OF_DESTINIES */
    "\\TEX\\LTNGBOLT.TIM;1",   /* PICKUP_LIGHTNING_BOLT    */
    "\\TEX\\FKTBLDST.TIM;1",   /* PICKUP_FAKE_TABLET_OF_DESTINIES */
};
static const char * const kind_name[PICKUP_KIND_COUNT] = {
    "Grave-olver",             /* PICKUP_GRAVEOLVER     */
    "Rounds",                  /* PICKUP_ROUNDS         */
    "Flame Rounds",            /* PICKUP_FLAME_ROUNDS   */
    "Piano Key",               /* PICKUP_PIANO_KEY      */
    "Blue Key Stone",          /* PICKUP_BLUE_KEY_STONE   */
    "Yellow Key Stone",        /* PICKUP_YELLOW_KEY_STONE */
    "Magenta Key Stone",       /* PICKUP_MAGENTA_KEY_STONE */
    "Hatch Key",               /* PICKUP_HATCH_KEY         */
    "Helluminator",            /* PICKUP_HELLUMINATOR      */
    "Blood Pearl",             /* PICKUP_BLOOD_PEARL       */
    "Meat Sack",               /* PICKUP_MEAT_SACK         */
    "Gaol Key",                /* PICKUP_GAOL_KEY          */
    "Scattershot Rounds",      /* PICKUP_SCATTER_ROUNDS    */
    "Ninurta's Arm",           /* PICKUP_NINURTAS_ARM      */
    "Ninurta's Wings",         /* PICKUP_NINURTAS_WINGS    */
    "Tablet of Destinies",     /* PICKUP_TABLET_OF_DESTINIES */
    "Lightning Bolt",          /* PICKUP_LIGHTNING_BOLT    */
    "Tablet of Destinies",     /* PICKUP_FAKE_TABLET_OF_DESTINIES - never "Fake" */
};
_Static_assert(sizeof(kind_tim) / sizeof(kind_tim[0]) == PICKUP_KIND_COUNT &&
               sizeof(kind_name) / sizeof(kind_name[0]) == PICKUP_KIND_COUNT,
               "kind_tim[] / kind_name[] must match PickupKind");

/* Load one TIM into VRAM and record its tpage/clut and UV rect. The UV's U0 is
   derived from the texture's x WITHIN its 64-word tpage, so a sprite may sit in
   the right half of a page (VRAM x not a multiple of 64) and still map correctly
   — the tpage snaps to the page's left edge and U0 offsets into it. */
static void load_sprite(const char *filename, Sprite *s) {
    CdlFILE file;
    if (!CdSearchFile(&file, filename)) return;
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
    if (tim.mode & 0x8) {
        LoadImage(tim.crect, tim.caddr);
        DrawSync(0);
        s->clut = getClut(tim.crect->x, tim.crect->y);
    }
    s->tpage = getTPage(tim.mode & 0x3, 0, tim.prect->x, tim.prect->y);

    int bpp_mode = tim.mode & 3;
    int px_mult  = (bpp_mode == 0) ? 4 : (bpp_mode == 1) ? 2 : 1;  /* px per 16-bit word */
    int tex_w    = tim.prect->w * px_mult;
    int tex_h    = tim.prect->h;
    int u_off    = (tim.prect->x & 63) * px_mult;  /* x offset within the 64-word page */
    s->u0 = (uint8_t)u_off;
    s->v0 = (uint8_t)(tim.prect->y % 256);
    s->u1 = (uint8_t)(u_off + tex_w - 1);
    s->v1 = (uint8_t)(s->v0 + tex_h - 1);

    free(buf);
}

void item_pickups_load_textures(void) {
    int k;
    for (k = 0; k < PICKUP_KIND_COUNT; k++)
        load_sprite(kind_tim[k], &sprites[k]);
}

/* ---- CHAPTER-SCOPED ITEM ART ------------------------------------------------
   Every item above is uploaded once, at boot, and most own their slot for the
   whole run. NINURTA'S ARM DOES NOT: it is 64x64 4bpp at x704 y256 (CLUT
   1008,502), on a page Chapters 1-3 use for room art (the Rabisu's sheet, the
   Incinerator, the ladder, the vines - each re-uploaded by its own rooms on
   entry). The arm can only ever be held in the Underworld, so it only has to
   be THERE in the Underworld: underworld_sky_upload_textures() - which every
   Underworld room but the Descent calls, i.e. every room the arm can be held
   in - calls item_pickups_upload_underworld() on entry. The boot upload still
   sets the sprite's and the menu icon's tpage/clut/UVs, which never move.
   tools/ADDING_AN_ITEM.txt STEP 2-0 is the rule; this is its first user.
   NINURTA'S WINGS is the second, on the same terms: 64x64 4bpp at x720 y256
   (the right half of the arm's strip of the page, u 64..127), CLUT
   (1008,503). */
#include "texmgr.h"
static int nnrt_tex = -1;
static int nnwg_tex = -1;
/* The TABLET OF DESTINIES is the fourth, on the rest of the same page: 64x64
   8bpp at x704 y320 (Voff 64), CLUT (272,483).
   SHARUR's icon was the third (x736 y256) until Nov 2026, when it stopped
   being chapter-scoped: New Game+ carries Sharur into every room, and the
   Garden Courtyard's Rabisu streamed straight over it. It now has a slot no
   texture in any chapter touches - x864 y256 (u 64..127 of the page the
   Helluminator and Flame Rounds icons already hold resident in every
   chapter, so it cost no bank a page), CLUT (272,482) - so menu_init's
   boot upload is the only one it needs and it is not re-stamped here. Every
   chapter map lists it RESERVED; tools/vram_map.py fails on anything that
   lands on it. */
static int tbds_tex = -1;
/* THE LIGHTNING BOLT (src/lightning_tablet.h) is the fifth: 64x64 8bpp at
   x736 y320 (Voff 64, u 64..127 - beside the Tablet of Destinies), CLUT
   (272,485), a genuinely free run. */
static int ltbl_tex = -1;
/* THE FAKE TABLET OF DESTINIES (src/destiny_tablet.h) is the sixth: 64x64
   8bpp at x736 y256 (Voff 0, u 64..127 - Sharur's old chapter-scoped slot,
   over Rabisu's sheet), CLUT (272,489), a genuinely free run. */
static int fktb_tex = -1;

void item_pickups_register_textures(void) {
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    nnrt_tex = texmgr_register("\\TEX\\NNRTARM.TIM;1");
    nnwg_tex = texmgr_register("\\TEX\\NNRTWNGS.TIM;1");
    tbds_tex = texmgr_register("\\TEX\\TBLTDST.TIM;1");
    ltbl_tex = texmgr_register("\\TEX\\LTNGBOLT.TIM;1");
    fktb_tex = texmgr_register("\\TEX\\FKTBLDST.TIM;1");
}

void item_pickups_upload_underworld(void) {
    if (nnrt_tex >= 0) texmgr_upload(nnrt_tex);
    if (nnwg_tex >= 0) texmgr_upload(nnwg_tex);
    if (tbds_tex >= 0) texmgr_upload(tbds_tex);
    if (ltbl_tex >= 0) texmgr_upload(ltbl_tex);
    if (fktb_tex >= 0) texmgr_upload(fktb_tex);
}

void item_pickups_reset(void) {
    int i;
    for (i = 0; i < MAX_ITEM_PICKUPS; i++)
        item_pickups[i].active = 0;
    item_pickup_count = 0;
    player_weapons = (1 << WEAPON_CRUCIFAXE);
    {
        int a;
        for (a = 0; a < MAX_AMMO_TYPES; a++) player_ammo[a] = 0;
    }
    graveolver_ammo   = AMMO_STANDARD;
    graveolver_loaded = GRAVEOLVER_CAPACITY;
    current_weapon = WEAPON_CRUCIFAXE;
    /* The flag items this module grants from a pickup with no other owner.
       Cleared here (this runs on a new game via crates_reset) or they survive
       into a fresh playthrough. (The yellow stone is not in this list: the Anzu
       puzzle is what awards it, and that module clears it.) */
    player_items &= ~((1 << ITEM_PIANO_KEY) | (1 << ITEM_BLUE_KEY_STONE) |
                      (1 << ITEM_MAGENTA_KEY_STONE) |
                      (1 << ITEM_MEAT_SACK) | (1 << ITEM_GAOL_KEY) |
                      (1 << ITEM_NINURTAS_ARM) | (1 << ITEM_NINURTAS_WINGS) |
                      (1 << ITEM_TABLET_OF_DESTINIES) |
                      (1 << ITEM_LIGHTNING_BOLT) |
                      (1 << ITEM_FAKE_TABLET_OF_DESTINIES));
    player_hatch_keys   = 0;
    player_blood_pearls = 0;
    player_medpacks     = 0;
    player_oil        = 0;   /* a new game holds no lantern and no oil */
}

int item_pickup_spawn_range(int32_t x, int32_t y, int32_t z, PickupKind kind,
                            int32_t amount, int32_t radius) {
    return item_pickup_spawn_from(0, x, y, z, kind, amount, radius);
}

int item_pickup_spawn_from(int first, int32_t x, int32_t y, int32_t z,
                           PickupKind kind, int32_t amount, int32_t radius) {
    int i;
    for (i = (first < 0 ? 0 : first); i < MAX_ITEM_PICKUPS; i++) {
        if (!item_pickups[i].active) {
            item_pickups[i].x         = x;
            item_pickups[i].y         = y - IP_FLOAT_Y;   /* -Y is up */
            item_pickups[i].z         = z;
            item_pickups[i].bob_angle = 0;
            item_pickups[i].kind      = kind;
            item_pickups[i].amount    = amount;
            item_pickups[i].radius    = radius;
            item_pickups[i].world_half = 0;   /* ITEM_PICKUP_WORLD_HALF */
            item_pickups[i].otz_bias   = 0;   /* sort in front of ties  */
            item_pickups[i].active    = 1;
            if (i >= item_pickup_count) item_pickup_count = i + 1;
            return i;
        }
    }
    return -1;
}

void item_pickup_set_display(int index, int32_t world_half, int32_t otz_bias) {
    /* A negative index is what a spawn into a full array returns, so swallowing
       it here means a caller never has to guard the call. */
    if (index < 0 || index >= MAX_ITEM_PICKUPS) return;
    item_pickups[index].world_half = world_half;
    item_pickups[index].otz_bias   = otz_bias;
}

int item_pickup_spawn_amount(int32_t x, int32_t y, int32_t z, PickupKind kind,
                             int32_t amount) {
    return item_pickup_spawn_range(x, y, z, kind, amount, 0);
}

int item_pickup_spawn(int32_t x, int32_t y, int32_t z, PickupKind kind) {
    return item_pickup_spawn_amount(x, y, z, kind, ROUNDS_PER_PICKUP);
}

static void collect(ItemPickup *p) {
    switch (p->kind) {
        case PICKUP_GRAVEOLVER:
            player_weapons |= (1 << WEAPON_GRAVEOLVER);
            current_weapon  = WEAPON_GRAVEOLVER;   /* auto-equip on pickup */
            break;
        case PICKUP_ROUNDS:       player_ammo[AMMO_STANDARD] += p->amount;  break;
        case PICKUP_FLAME_ROUNDS: player_ammo[AMMO_FLAME]    += p->amount;  break;
        case PICKUP_SCATTER_ROUNDS: player_ammo[AMMO_SCATTER] += p->amount; break;
        /* Flag items: one bit each in player_items, like the copper pot and the
           green key stone. Both are puzzle inputs; nothing consumes them yet. */
        case PICKUP_PIANO_KEY:      player_items |= (1 << ITEM_PIANO_KEY);      break;
        case PICKUP_BLUE_KEY_STONE: player_items |= (1 << ITEM_BLUE_KEY_STONE); break;
        case PICKUP_YELLOW_KEY_STONE: player_items |= (1 << ITEM_YELLOW_KEY_STONE); break;
        case PICKUP_MAGENTA_KEY_STONE: player_items |= (1 << ITEM_MAGENTA_KEY_STONE); break;
        /* Counted, but not ammo: the garden has two hatches to unlock and both
           keys share one inventory slot, so this is a small counter rather than
           a bit. Clamped so a duplicate spawn (a reward catch-up firing twice)
           cannot push it past the number of hatches that exist. */
        case PICKUP_HATCH_KEY:
            player_hatch_keys += p->amount;
            if (player_hatch_keys > HATCH_KEYS_MAX) player_hatch_keys = HATCH_KEYS_MAX;
            break;
        /* The lantern arrives FULL, and auto-equips the way the Grave-olver
           does. player_oil_refill() rather than an assignment so the one place
           that knows what "full" means stays player.c — the refill points that
           come later call the same function. */
        case PICKUP_HELLUMINATOR:
            player_weapons |= (1 << WEAPON_HELLUMINATOR);
            current_weapon  = WEAPON_HELLUMINATOR;
            player_oil_refill();
            break;
        /* Counted like the hatch keys, and clamped the same way: three pearls
           exist, so a duplicate spawn cannot push the count past them. Each
           grants one whatever `amount` says. */
        case PICKUP_BLOOD_PEARL:
            if (player_blood_pearls < BLOOD_PEARLS_MAX) player_blood_pearls++;
            break;
        /* Taking the sack springs the Meat Plant's ambush: five Maggots out of
           the pile (meat_plant.h). Once per playthrough because this collect
           is — the pickup is persisted and never respawns. */
        case PICKUP_MEAT_SACK:    player_items |= (1 << ITEM_MEAT_SACK);
                                  meat_plant_release_maggots();            break;
        case PICKUP_GAOL_KEY:     player_items |= (1 << ITEM_GAOL_KEY);    break;
        /* The carving under Sharur's Tablet. The TAKEN flag as well as the
           bit: it is what stops sharur_tablet_apply_flags() laying it out
           again, and unlike the bit it survives the arm being spent. */
        case PICKUP_NINURTAS_ARM: player_items |= (1 << ITEM_NINURTAS_ARM);
                                  game_flag_set(FLAG_NINURTAS_ARM_TAKEN);  break;
        /* ...and the Wings Tablet's, on the same terms. */
        case PICKUP_NINURTAS_WINGS: player_items |= (1 << ITEM_NINURTAS_WINGS);
                                    game_flag_set(FLAG_NINURTAS_WINGS_TAKEN); break;
        /* Never spawned (the plinth ceremony grants it directly), but a kind
           that exists must not collect as nothing. */
        case PICKUP_TABLET_OF_DESTINIES:
            player_items |= (1 << ITEM_TABLET_OF_DESTINIES);
            game_flag_set(FLAG_TABLET_OF_DESTINIES_TAKEN);
            break;
        /* ...and the Lightning Tablet's, on the Wings' terms. */
        case PICKUP_LIGHTNING_BOLT: player_items |= (1 << ITEM_LIGHTNING_BOLT);
                                    game_flag_set(FLAG_LIGHTNING_BOLT_TAKEN); break;
        /* ...and the Destiny Tablet's, on the same terms. */
        case PICKUP_FAKE_TABLET_OF_DESTINIES:
            player_items |= (1 << ITEM_FAKE_TABLET_OF_DESTINIES);
            game_flag_set(FLAG_FAKE_TABLET_TAKEN);
            break;
        default: break;
    }
    sound_play(SFX_PICKUP);
    show_pickup_msg(kind_name[p->kind]);
    /* Drop it into the inventory grid's first free cell NOW, so the grid fills in
       the order things were collected rather than in item-ID order the next time
       the menu is opened. */
    menu_inventory_sync();
}

void item_pickups_update(void) {
    int i;
    for (i = 0; i < item_pickup_count; i++) {
        ItemPickup *p = &item_pickups[i];
        if (!p->active) continue;

        p->bob_angle = (p->bob_angle + IP_BOB_RATE) & 4095;

        int32_t dx   = p->x - cam_x;
        int32_t dz   = p->z - cam_z;
        int32_t dy   = cam_y - p->y;
        int32_t dist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
        /* This pickup's own reach if it was given one, else the global default.
           Only the X/Z test widens — the vertical one stays ITEM_PICKUP_HEIGHT so
           a long-reach pickup still cannot be taken from another floor. */
        int32_t reach = p->radius > 0 ? p->radius : ITEM_PICKUP_RADIUS;
        if (dist < reach &&
            (dy < 0 ? -dy : dy) < ITEM_PICKUP_HEIGHT) {
            p->active = 0;
            collect(p);
        }
    }
}

void item_pickups_draw(RenderContext *ctx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    int i;
    for (i = 0; i < item_pickup_count; i++) {
        ItemPickup *p = &item_pickups[i];
        if (!p->active) continue;

        Sprite *s = &sprites[p->kind];
        if (!s->tpage) continue;

        int32_t dx = p->x - cam_x;
        int32_t dz = p->z - cam_z;
        int32_t wdist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
        /* Cull with the room fog: past fog_far the sprite is fully fogged
           (invisible) anyway, and drawing it there is what let it show through a
           fogged-out wall. */
        if (wdist >= g_fog_far) continue;

        /* Reject pickups behind the camera. Without this the GTE projects a
           behind-camera point mirrored to the front and the OTZ clamp below
           forces it into view, so it appears floating in front of you. */
        if (((dx * isin(cam_rot) + dz * icos(cam_rot)) >> 12) <= 0) continue;

        int32_t bob = (isin(p->bob_angle) * IP_BOB_AMP) >> 12;
        SVECTOR sv = {(int16_t)p->x, (int16_t)(p->y + bob), (int16_t)p->z, 0};

        /* Project the sprite centre three times so SZ0..2 are all this point's
           depth, then average to its true OTZ. Sorting at the real depth (same
           scale the room SMD and fat door use) lets nearer geometry — a wall or
           the fat door — occlude the pickup instead of it drawing on top. The
           room geometry biases itself +40 back, so a pickup at the same depth as
           the floor beneath it still shows above the floor. */
        DVECTOR screen;
        int32_t otz;
        gte_ldv0(&sv); gte_rtps();
        gte_ldv0(&sv); gte_rtps();
        gte_ldv0(&sv); gte_rtps();
        gte_stsxy(&screen);
        gte_avsz3();
        gte_stotz(&otz);
        /* This pickup's own depth bias, if it was given one. Zero — the default —
           leaves the sprite in front of any room prim at the same true depth,
           which is what stops the floor beneath a pickup swallowing it. A bias
           of ITEM_PICKUP_ROOM_BIAS instead puts it on the SAME footing as the
           room mesh, so a wall, a bar or a plinth genuinely nearer than the
           sprite occludes it. See the note in item_pickup.h. */
        otz += p->otz_bias;
        if (otz < SCENE_OT_MIN)     otz = SCENE_OT_MIN;
        if (otz > OT_LENGTH - 2)    otz = OT_LENGTH - 2;
        if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) continue;

        if (wdist < 1) wdist = 1;
        int32_t world_half = p->world_half > 0 ? p->world_half
                                               : ITEM_PICKUP_WORLD_HALF;
        int32_t half = (world_half * 256) / wdist;
        if (half < 4)  half = 4;
        if (half > 70) half = 70;

        POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
        setPolyFT4(poly);
        /* Distance fog: fade to dark with the room (128 = full brightness). */
        uint8_t fc = (uint8_t)((128 * render_fog_scale(wdist)) >> 8);
        setRGB0(poly, fc, fc, fc);

        poly->x0 = (int16_t)(screen.vx - half); poly->y0 = (int16_t)(screen.vy - half);
        poly->x1 = (int16_t)(screen.vx + half); poly->y1 = (int16_t)(screen.vy - half);
        poly->x2 = (int16_t)(screen.vx - half); poly->y2 = (int16_t)(screen.vy + half);
        poly->x3 = (int16_t)(screen.vx + half); poly->y3 = (int16_t)(screen.vy + half);

        poly->u0 = s->u0; poly->v0 = s->v0;
        poly->u1 = s->u1; poly->v1 = s->v0;
        poly->u2 = s->u0; poly->v2 = s->v1;
        poly->u3 = s->u1; poly->v3 = s->v1;
        poly->clut  = s->clut;
        poly->tpage = s->tpage;

        ctx->next_packet += sizeof(POLY_FT4);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
    }
}

/* A sprite with no pickup behind it: see item_pickup.h. item_pickups_draw()'s
   quad, with the size taken from the GTE's own depth (SZ, against the 256 of
   gte_SetGeomScreen) so it scales correctly in a close-up. */
void item_pickup_draw_fixed(RenderContext *ctx, PickupKind kind,
                            int32_t x, int32_t y, int32_t z,
                            int32_t world_half, int32_t otz_bias) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    Sprite  *s;
    SVECTOR  sv;
    DVECTOR  screen;
    int32_t  sz, otz, half, dx, dz, wdist;
    POLY_FT4 *poly;
    uint8_t  fc;

    if ((unsigned)kind >= PICKUP_KIND_COUNT) return;
    s = &sprites[kind];
    if (!s->tpage) return;

    dx = x - cam_x; dz = z - cam_z;
    wdist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    if (wdist >= g_fog_far) return;

    sv.vx = (int16_t)x; sv.vy = (int16_t)y; sv.vz = (int16_t)z; sv.pad = 0;
    gte_ldv0(&sv);
    gte_rtps();
    gte_stsxy(&screen);
    gte_stsz(&sz);
    if (sz <= 0) return;                         /* behind the camera */
    if (screen.vx <= -1023 || screen.vx >= 1023 ||
        screen.vy <= -1023 || screen.vy >= 1023) return;

    otz = (sz >> 2) + otz_bias;                  /* the AVSZ3 scale of one point */
    if (otz < SCENE_OT_MIN)  otz = SCENE_OT_MIN;
    if (otz > OT_LENGTH - 2) otz = OT_LENGTH - 2;
    if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) return;

    half = (world_half * 256) / sz;
    if (half < 2)   half = 2;
    if (half > 120) half = 120;

    poly = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(poly);
    fc = (uint8_t)((128 * render_fog_scale(wdist)) >> 8);
    setRGB0(poly, fc, fc, fc);
    poly->x0 = (int16_t)(screen.vx - half); poly->y0 = (int16_t)(screen.vy - half);
    poly->x1 = (int16_t)(screen.vx + half); poly->y1 = (int16_t)(screen.vy - half);
    poly->x2 = (int16_t)(screen.vx - half); poly->y2 = (int16_t)(screen.vy + half);
    poly->x3 = (int16_t)(screen.vx + half); poly->y3 = (int16_t)(screen.vy + half);
    poly->u0 = s->u0; poly->v0 = s->v0;
    poly->u1 = s->u1; poly->v1 = s->v0;
    poly->u2 = s->u0; poly->v2 = s->v1;
    poly->u3 = s->u1; poly->v3 = s->v1;
    poly->clut  = s->clut;
    poly->tpage = s->tpage;
    ctx->next_packet += sizeof(POLY_FT4);
    addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
}
