#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <psxpad.h>
#include <stdlib.h>
#include <inline_c.h>
#include "menu.h"
#include "render.h"
#include "player.h"
#include "key.h"
#include "copper_pot.h"
#include "sml_med.h"
#include "crucifaxe.h"
#include "camera.h"
#include "title.h"
#include "btn_glyph.h"
#include "sound.h"

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

/* Layout constants — all in screen pixels (320x240) */
#define MENU_BG_R           0
#define MENU_BG_G           0
#define MENU_BG_B           0

/* Two columns of icon cells. ITEMS is 3 wide x 4 tall (12 cells), WEAPONS 2
   wide x 4 tall. The ITEMS column grew from 2 wide when the Yellow Key Stone
   made a 9th item; the cell and icon both shrank to pay for the extra column,
   which is what keeps the description box its original width. Widen the cells
   again and DESC_W is what gives. (12 cells against 13 item IDs is on purpose
   — see the inventory-order note in menu.h.) */
#define ITEM_COLS            3
#define WEAPON_COLS          2
#define GRID_ROWS            4
_Static_assert(ITEM_COLS * GRID_ROWS == MENU_ITEM_CELLS,
               "MENU_ITEM_CELLS must match the drawn ITEMS grid");
#define COL_ITEMS_X          5
#define COL_WEAPONS_X      115      /* 5 + ITEM_COLS*CELL_W + 8 gap */
#define HEADER_Y            10
#define COL_Y_START         26
#define CELL_W              34      /* ICON_SIZE + 2*ICON_PADDING */
#define CELL_H              34
#define ICON_SIZE           24
#define ICON_PADDING         5

/* Description box (right side) — starts after both columns */
#define DESC_X             191      /* COL_WEAPONS_X + WEAPON_COLS*CELL_W + 8 */
#define DESC_Y              10
#define DESC_W             125      /* 320 - DESC_X - 4 */
#define DESC_H             195      /* down to the bottom control-prompt strip */

static int col_cols(int col) { return col == 0 ? ITEM_COLS : WEAPON_COLS; }

/* Control prompt, along the bottom strip the health bar used to occupy. The
   HUD panel carries health now, so the menu does not repeat it. */
#define PROMPT_X            20
#define PROMPT_Y           226

/* Cursor position — col=0/1 (items/weapons), subcol=0..col_cols(col)-1, row=0-3 */
static int cursor_col    = 0;
static int cursor_subcol = 0;
static int cursor_row    = 0;

/* ---- The ITEMS grid's contents ---------------------------------------------
   item_cell[c] is the item ID (MENU_SLOT_*) shown in grid cell c, or -1 for an
   empty cell. Cells fill in collection order (menu_inventory_sync) and the
   player rearranges them with Circle; held_cell is the cell whose item is
   currently lifted off the grid, or -1. Same take/place idiom as the Anzu
   tablet's tiles, except placing onto an occupied cell SWAPS rather than being
   refused — with a fixed 12 cells there is no need to keep one free to shuffle
   through. */
static int8_t item_cell[MENU_ITEM_CELLS] = {
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
};
static int    held_cell = -1;

/* The Use/Move box over a medipac's cell. While it is up it owns the d-pad,
   Circle and Cross; the reticule stays on the cell it was opened from. */
static int    use_open = 0;
static int    use_sel  = 0;      /* 0 = Use, 1 = Move */

/* Button state for navigation */
static int dpad_prev   = 0;

/* VRAM handles for menu icons */
static uint16_t key_tpage    = 0;
static uint16_t key_clut     = 0;
static uint8_t  key_u0, key_v0, key_u1, key_v1;
static uint16_t crfx_tpage   = 0;
static uint16_t crfx_clut    = 0;
static uint8_t  crfx_u0, crfx_v0, crfx_u1, crfx_v1;
static uint16_t grav_tpage   = 0;
static uint16_t grav_clut    = 0;
static uint8_t  grav_u0, grav_v0, grav_u1, grav_v1;
/* The Helluminator. Its art sits at VRAM y=288, i.e. Voff 32, with a height of
   64 — a V range of 32..95, inside the 0..127 that every room's 128x128 texture
   window wraps to, so like the hatch key it needs no window reset. */
static uint16_t hell_tpage   = 0;
static uint16_t hell_clut    = 0;
static uint8_t  hell_u0, hell_v0, hell_u1, hell_v1;
static uint16_t rnds_tpage   = 0;
static uint16_t rnds_clut    = 0;
static uint8_t  rnds_u0, rnds_v0, rnds_u1, rnds_v1;
static uint16_t flmr_tpage   = 0;
static uint16_t flmr_clut    = 0;
static uint8_t  flmr_u0, flmr_v0, flmr_u1, flmr_v1;
static uint16_t waxcb_tpage  = 0;
static uint16_t waxcb_clut   = 0;
static uint8_t  waxcb_u0, waxcb_v0, waxcb_u1, waxcb_v1;
static uint16_t gkst_tpage   = 0;
static uint16_t gkst_clut    = 0;
static uint8_t  gkst_u0, gkst_v0, gkst_u1, gkst_v1;
static uint16_t pnok_tpage   = 0;
static uint16_t pnok_clut    = 0;
static uint8_t  pnok_u0, pnok_v0, pnok_u1, pnok_v1;
static uint16_t bkst_tpage   = 0;
static uint16_t bkst_clut    = 0;
static uint8_t  bkst_u0, bkst_v0, bkst_u1, bkst_v1;
static uint16_t ykst_tpage   = 0;
static uint16_t ykst_clut    = 0;
static uint8_t  ykst_u0, ykst_v0, ykst_u1, ykst_v1;
/* The magenta stone. exit_door_puzzle.c keeps its own handle on the SAME TIM for
   the fixed socket on its board; both LoadImage the one permanently resident
   slot (x672 y256, Voff 0 — window-safe), so the second read is redundant
   pixels, not a second slot. */
static uint16_t mkst_tpage   = 0;
static uint16_t mkst_clut    = 0;
static uint8_t  mkst_u0, mkst_v0, mkst_u1, mkst_v1;
/* The hatch key. Its art sits at VRAM y=320, i.e. Voff 64 — the pickup band at
   Voff 0 had no 64x64 gap left. That is still window-safe: every room's texture
   window is RECT{0,0,128,128}, so a V range of 64..127 maps to itself and needs
   no reset, unlike the Voff>=128 icons the note in menu_draw is about. */
static uint16_t htky_tpage   = 0;
static uint16_t htky_clut    = 0;
static uint8_t  htky_u0, htky_v0, htky_u1, htky_v1;
/* The valve handle. Its art sits at VRAM y=288 alongside the Helluminator's,
   i.e. Voff 32 with a height of 64 - a V range of 32..95, inside the 0..127
   that every room's 128x128 window wraps to, so it needs no window reset
   either. The slot was RESERVED in both VRAM maps when the 3D prop was added,
   before there was an item to hang it on; see the note beside VLVHNDL.TIM in
   disc.xml. */
static uint16_t vlvh_tpage   = 0;
static uint16_t vlvh_clut    = 0;
static uint8_t  vlvh_u0, vlvh_v0, vlvh_u1, vlvh_v1;
/* The Blood Pearl. 32x32 4bpp at VRAM (912,64), i.e. Voff 64 — a V range of
   64..95 — and U 64..95 of its page, so the room's 128 window maps it to itself
   like the hatch key's. */
static uint16_t bprl_tpage   = 0;
static uint16_t bprl_clut    = 0;
static uint8_t  bprl_u0, bprl_v0, bprl_u1, bprl_v1;
/* The Meat Sack. 32x32 4bpp at VRAM (920,64), right beside the Blood Pearl:
   Voff 64 (V 64..95) and U 96..127 of the same page, so it too is window-safe. */
static uint16_t msck_tpage   = 0;
static uint16_t msck_clut    = 0;
static uint8_t  msck_u0, msck_v0, msck_u1, msck_v1;
/* The Gaol Key. 32x32 4bpp at VRAM (912,96), under the Blood Pearl: Voff 96
   (V 96..127) and U 64..95 of the same page — still inside the 128 window. */
static uint16_t glky_tpage   = 0;
static uint16_t glky_clut    = 0;
static uint8_t  glky_u0, glky_v0, glky_u1, glky_v1;
/* Scattershot Rounds. 32x32 4bpp at VRAM (904,64), left of the Blood Pearl:
   Voff 64 (V 64..95) and U 32..63 of the x896 page - window-safe. */
static uint16_t scat_tpage   = 0;
static uint16_t scat_clut    = 0;
static uint8_t  scat_u0, scat_v0, scat_u1, scat_v1;
/* Atomic Rounds (tools/make_atomic_icon.py). Window-safe: Voff 0, U 64..127. */
static uint16_t atmc_tpage   = 0;
static uint16_t atmc_clut    = 0;
static uint8_t  atmc_u0, atmc_v0, atmc_u1, atmc_v1;
/* Ninurta's Arm. 32x32 4bpp at VRAM (856,320): Voff 64 (V 64..95) and U
   96..127 of the x832 page, beside the flame rounds and the Helluminator -
   inside the 128 window, so window-safe like the Blood Pearl. Downscaled from
   the 64x64 art in textures/underworld/ninurtas arm.png. */
static uint16_t nnrt_tpage   = 0;
static uint16_t nnrt_clut    = 0;
static uint8_t  nnrt_u0, nnrt_v0, nnrt_u1, nnrt_v1;
/* Ninurta's Wings. 64x64 4bpp at VRAM (720,256): Voff 0, U 64..127 of the
   x704 page - window-safe. Re-stamped in every Underworld room (the art
   under it is Chapter 1-3's), so the icon is only right where it can be
   held; the tpage/clut/UVs read here at boot never move. */
static uint16_t nnwg_tpage   = 0;
static uint16_t nnwg_clut    = 0;
static uint8_t  nnwg_u0, nnwg_v0, nnwg_u1, nnwg_v1;
/* SHARUR (a WEAPON icon) and the TABLET OF DESTINIES. 64x64 8bpp on the same
   x704 page as Ninurta's Wings: Sharur at (736,256) - Voff 0, U 64..127 - and
   the Tablet at (704,320) - Voff 64, V 64..127, U 0..63. Window-safe, and
   re-stamped in every Underworld room like the Wings. */
static uint16_t shrr_tpage   = 0;
static uint16_t shrr_clut    = 0;
static uint8_t  shrr_u0, shrr_v0, shrr_u1, shrr_v1;
static uint16_t tbds_tpage   = 0;
static uint16_t tbds_clut    = 0;
static uint8_t  tbds_u0, tbds_v0, tbds_u1, tbds_v1;
static uint16_t ltbl_tpage   = 0;
static uint16_t ltbl_clut    = 0;
static uint8_t  ltbl_u0, ltbl_v0, ltbl_u1, ltbl_v1;
/* THE FAKE TABLET OF DESTINIES: 64x64 8bpp at (736,256) - Voff 0, U 64..127,
   Sharur's old slot - re-stamped in every Underworld room like the Wings. */
static uint16_t fktb_tpage   = 0;
static uint16_t fktb_clut    = 0;
static uint8_t  fktb_u0, fktb_v0, fktb_u1, fktb_v1;

/* Font handles */
static int menu_fnt    = -1;   /* description box */
static int items_fnt   = -1;   /* "ITEMS" header */
static int weapons_fnt = -1;   /* "WEAPONS" header */

/* Item descriptions — indexed by the item's grid slot */
static const char *item_descriptions[] = {
    "Front Door Key\n\nUnlocks the\nmansion's\nfront entrance",
    "Rounds\n\nAmmunition\nfor the\nGrave-olver",
    "Copper Pot\n\nAn old copper\npot found in\nthe conservatory",
    "Wax Cube\n\nI think there's\nsomething inside...",
    "Green Key Stone\n\nA green jewel\nwith a key\nprotruding from\nthe back",
    "Flame Rounds\n\nIncendiary shot.\nBurns zombies\nand tentacles",
    "Piano Key\n\nA white key\nfor a piano",
    "Blue Key Stone\n\nA blue jewel\nwith a key\nprotruding from\nthe back",
    "Yellow Key Stone\n\nA yellow jewel\nwith a key\nprotruding from\nthe back",
    "Magenta Key Stone\n\nA magenta jewel\nwith a key\nprotruding from\nthe back",
    "Hatch Key\n\nA key for the\nhatch at the back\nof the garden",
    "Valve Handle\n\nA wheel unbolted\nfrom a pipe in\nthe greenhouse\n",
    "Blood Pearl\n\nIt's a disturbing\nshade of red",
    "Meat Sack\n\nMeat bound with\ntwine. It's\nsquishy",
    "Gaol Key\n\nIt's made of\nhuman bones...",
    "Scattershot Rounds\n\nA spread of\nshot. Hits all\nin its path",
    "Ninurta's Arm\n\nA stone carving\nof Ninurta's arm\nwielding the\nlegendary mace,\nSharur",
    "Ninurta's Wings\n\nThe wings of a\ngod, carved in\nstone",
    "Tablet of Destinies\n\nHolds the\nirrevocable\ndecrees of\nfate. Its\nowner has\nsupreme\nauthority.",
    "Lightning Bolt\n\nThe life force\nof the Gods,\ncarved in\nstone.",
    /* The FAKE one: never let the word reach the screen. */
    "Tablet of Destinies\n\nThe irrevocable\ndecrees of fate,\ncarved in stone",
    "Small Medipac\n\nRestores some\nhealth",
    "Atomic Rounds\n\nSix rounds\nin one. Clears\na room",
};
_Static_assert(sizeof(item_descriptions) / sizeof(item_descriptions[0]) ==
               MENU_ITEM_SLOTS, "item_descriptions[] must match MENU_SLOT_*");

static const char *weapon_descriptions[] = {
    "Crucifaxe\n\nA crucifix\nforged into\nan axe head.\nThe quintessential\nweapon of a\nDemon Hunter",
    "Grave-olver\n\nA revolver\nforged to lay\nthe risen dead\nback in their\ngraves",
    "Helluminator\n\nA lantern to\nlight the way\nto hell. Burns\nholy anointing\noil",
    "Sharur\n\nThe mace of\nNinurta. Hold\nto gather its\nlight; release\nto unleash it",
};

/* Load TIM from disc, computing tpage/clut and the UV rect within the tpage. */
static void load_icon_tim(const char *filename,
                           uint16_t *tpage_out,
                           uint16_t *clut_out,
                           uint8_t *u0, uint8_t *v0,
                           uint8_t *u1, uint8_t *v1) {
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
        *clut_out = getClut(tim.crect->x, tim.crect->y);
    }
    *tpage_out = getTPage(tim.mode & 0x3, 0, tim.prect->x, tim.prect->y);

    /* UV within the tpage — V offset by the VRAM y within its 256-line page,
       U width scaled by pixels-per-16bit-word for the bit depth. */
    int bpp_mode = tim.mode & 3;
    int px_mult  = (bpp_mode == 0) ? 4 : (bpp_mode == 1) ? 2 : 1;
    int tex_w    = tim.prect->w * px_mult;
    int tex_h    = tim.prect->h;
    /* U0 = the texture's x offset WITHIN its 64-word tpage, so an icon that sits
       in the right half of a page (VRAM x not a multiple of 64) still maps: the
       tpage snaps to the page's left edge and U0 indexes into it. Page-aligned
       icons (key, crucifaxe) yield U0=0 as before. */
    int u_off = (tim.prect->x & 63) * px_mult;
    *u0 = (uint8_t)u_off;
    *v0 = (uint8_t)(tim.prect->y % 256);
    *u1 = (uint8_t)(u_off + tex_w - 1);
    *v1 = (uint8_t)(*v0 + tex_h - 1);

    free(buf);
}

/* Draw a filled rectangle */
static void draw_rect(RenderContext *ctx, int x, int y, int w, int h,
                       uint8_t r, uint8_t g, uint8_t b, int ot_idx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(TILE) > buf_end) return;

    TILE *t = (TILE *)ctx->next_packet;
    setTile(t);
    setXY0(t, x, y);
    setWH(t, w, h);
    setRGB0(t, r, g, b);
    addPrim(&ctx->buffers[ctx->active_buffer].ot[ot_idx], t);
    ctx->next_packet += sizeof(TILE);
}

/* Draw an outline rectangle (4 thin tiles) */
static void draw_outline(RenderContext *ctx, int x, int y, int w, int h,
                          uint8_t r, uint8_t g, uint8_t b, int ot_idx) {
    draw_rect(ctx, x,         y,         w, 1,     r, g, b, ot_idx);
    draw_rect(ctx, x,         y+h-1,     w, 1,     r, g, b, ot_idx);
    draw_rect(ctx, x,         y,         1, h,     r, g, b, ot_idx);
    draw_rect(ctx, x+w-1,     y,         1, h,     r, g, b, ot_idx);
}

/* Draw a textured icon using POLY_FT4. `bright` is the texture-modulation level
   (128 = neutral / authored brightness, 255 ≈ 2x). Most icons are dark source
   art drawn at 255; full-brightness art (e.g. the copper pot) uses 128. */
static void draw_icon(RenderContext *ctx, int x, int y, int size,
                       uint16_t tpage, uint16_t clut,
                       uint8_t u0, uint8_t v0, uint8_t u1, uint8_t v1,
                       uint8_t bright, int ot_idx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) return;

    POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(poly);
    setRGB0(poly, bright, bright, bright);

    /* Quad corners in screen space: TL, TR, BL, BR */
    poly->x0 = x;           poly->y0 = y;
    poly->x1 = x + size;    poly->y1 = y;
    poly->x2 = x;           poly->y2 = y + size;
    poly->x3 = x + size;    poly->y3 = y + size;

    /* Texture coordinates from the loaded TIM's UV rect */
    poly->u0 = u0;  poly->v0 = v0;
    poly->u1 = u1;  poly->v1 = v0;
    poly->u2 = u0;  poly->v2 = v1;
    poly->u3 = u1;  poly->v3 = v1;

    poly->tpage = tpage;
    poly->clut = clut;

    addPrim(&ctx->buffers[ctx->active_buffer].ot[ot_idx], poly);
    ctx->next_packet += sizeof(POLY_FT4);
}

/* 3x5 bitmap font for digits 0-9. Each row's low 3 bits are the pixels,
   bit2 = left column. Used for the little ammo count over the rounds icon. */
static const uint8_t digit_font[10][5] = {
    {7,5,5,5,7}, /*0*/
    {2,6,2,2,7}, /*1*/
    {7,1,7,4,7}, /*2*/
    {7,1,7,1,7}, /*3*/
    {5,5,7,1,1}, /*4*/
    {7,4,7,1,7}, /*5*/
    {7,4,7,5,7}, /*6*/
    {7,1,2,4,4}, /*7*/
    {7,5,7,5,7}, /*8*/
    {7,5,7,1,7}, /*9*/
};

/* Draw an unsigned number as scaled bitmap pixels, left-aligned so its
   left/bottom edge sits at (left_x, bottom_y). Rendered in yellow over a 1px
   black shadow for legibility against the sprite behind it. */
static void draw_number(RenderContext *ctx, int left_x, int bottom_y,
                         int value, int scale, int ot_idx) {
    char buf[8];
    int  n = 0;
    if (value < 0) value = 0;
    /* itoa into buf (no stdio dependency) */
    if (value == 0) {
        buf[n++] = 0;
    } else {
        int v = value;
        while (v > 0 && n < 7) { buf[n++] = (char)(v % 10); v /= 10; }
    }
    /* buf holds digits least-significant first. */
    int digit_w = 3 * scale;
    int gap     = scale;
    int y0      = bottom_y - 5 * scale;

    int i;
    for (i = 0; i < n; i++) {
        int digit = buf[i];                       /* i=0 is the rightmost digit */
        int x0    = left_x + (n - 1 - i) * (digit_w + gap);
        int row, col;
        for (row = 0; row < 5; row++) {
            uint8_t bits = digit_font[digit][row];
            for (col = 0; col < 3; col++) {
                if (bits & (4 >> col)) {
                    int px = x0 + col * scale;
                    int py = y0 + row * scale;
                    /* Shadow one OT step behind (higher index = drawn first), the
                       yellow glyph in front (lower index = drawn last, on top). */
                    draw_rect(ctx, px + 1, py + 1, scale, scale, 0, 0, 0, ot_idx + 1);
                    draw_rect(ctx, px,     py,     scale, scale, 255, 255, 0, ot_idx);
                }
            }
        }
    }
}

/* ---- The reserve count, shared with the puzzle boards ----------------------
   The hatch puzzle shows the SAME item icons this menu does (its USE box and its
   picker call menu_draw_item_icon), so it must be able to show the same numbers
   over them — a player holding two Hatch Keys has to be able to see that from
   inside the board, because the puzzle spends one key per keyhole and the second
   turn happens without leaving the shot.

   Both halves are exported rather than a single draw-the-cell call, because the
   board right-aligns its number in the icon where this menu left-aligns it; the
   caller needs the width to do that. WHICH slots carry a number, and from what
   counter, lives here and only here. */
int menu_item_count(int slot) {
    if (slot == MENU_SLOT_ROUNDS       && player_ammo[AMMO_STANDARD] > 0)
        return player_ammo[AMMO_STANDARD];
    if (slot == MENU_SLOT_FLAME_ROUNDS && player_ammo[AMMO_FLAME] > 0)
        return player_ammo[AMMO_FLAME];
    if (slot == MENU_SLOT_SCATTER_ROUNDS && player_ammo[AMMO_SCATTER] > 0)
        return player_ammo[AMMO_SCATTER];
    if (slot == MENU_SLOT_ATOMIC_ROUNDS && player_ammo[AMMO_ATOMIC] > 0)
        return player_ammo[AMMO_ATOMIC];
    if (slot == MENU_SLOT_MEDPACK) return player_medpacks;
    /* Hatch keys stack two to a cell. Only worth a number once there are two —
       a "1" over the icon of a thing you obviously hold once is noise, which is
       not true of ammo, where the exact reserve is the point. */
    if (slot == MENU_SLOT_HATCH_KEY    && player_hatch_keys > 1)
        return player_hatch_keys;
    /* Blood Pearls stack three to a cell, on the hatch keys' rule. */
    if (slot == MENU_SLOT_BLOOD_PEARL  && player_blood_pearls > 1)
        return player_blood_pearls;
    return 0;
}

/* The pixel width draw_number will occupy: digits 3*scale wide, one scale-wide
   gap between them and none after the last. */
int menu_count_width(int value, int scale) {
    int n = 1, v = value;
    while (v >= 10) { v /= 10; n++; }
    return n * 3 * scale + (n - 1) * scale;
}

void menu_draw_count(RenderContext *ctx, int left_x, int bottom_y, int value,
                     int scale, int ot_idx) {
    draw_number(ctx, left_x, bottom_y, value, scale, ot_idx);
}

/* ---- Shared inventory-slot accessors -------------------------------------
   The stove puzzle's item picker shows the SAME items as this column, so the
   slot table below is the single description of what lives in each grid cell
   (order matches item_descriptions[] and the draw loop's i == n cases). */
int menu_item_held(int slot) {
    switch (slot) {
        case MENU_SLOT_FRONT_DOOR_KEY: return (player_keys & (1 << KEY_FRONT_DOOR)) != 0;
        case MENU_SLOT_ROUNDS:         return player_ammo[AMMO_STANDARD] > 0;
        case MENU_SLOT_COPPER_POT:     return (player_items & (1 << ITEM_COPPER_POT)) != 0;
        case MENU_SLOT_WAX_CUBE:       return (player_items & (1 << ITEM_WAX_CUBE)) != 0;
        case MENU_SLOT_GREEN_KEY_STONE:return (player_items & (1 << ITEM_GREEN_KEY_STONE)) != 0;
        case MENU_SLOT_FLAME_ROUNDS:   return player_ammo[AMMO_FLAME] > 0;
        case MENU_SLOT_PIANO_KEY:      return (player_items & (1 << ITEM_PIANO_KEY)) != 0;
        case MENU_SLOT_BLUE_KEY_STONE: return (player_items & (1 << ITEM_BLUE_KEY_STONE)) != 0;
        case MENU_SLOT_YELLOW_KEY_STONE:
                                       return (player_items & (1 << ITEM_YELLOW_KEY_STONE)) != 0;
        case MENU_SLOT_MAGENTA_KEY_STONE:
                                       return (player_items & (1 << ITEM_MAGENTA_KEY_STONE)) != 0;
        case MENU_SLOT_HATCH_KEY:      return player_hatch_keys > 0;
        case MENU_SLOT_VALVE_HANDLE:   return (player_items & (1 << ITEM_VALVE_HANDLE)) != 0;
        case MENU_SLOT_BLOOD_PEARL:    return player_blood_pearls > 0;
        case MENU_SLOT_MEAT_SACK:      return (player_items & (1 << ITEM_MEAT_SACK)) != 0;
        case MENU_SLOT_GAOL_KEY:       return (player_items & (1 << ITEM_GAOL_KEY)) != 0;
        case MENU_SLOT_SCATTER_ROUNDS: return player_ammo[AMMO_SCATTER] > 0;
        case MENU_SLOT_ATOMIC_ROUNDS:  return player_ammo[AMMO_ATOMIC] > 0;
        case MENU_SLOT_NINURTAS_ARM:   return (player_items & (1 << ITEM_NINURTAS_ARM)) != 0;
        case MENU_SLOT_NINURTAS_WINGS: return (player_items & (1 << ITEM_NINURTAS_WINGS)) != 0;
        case MENU_SLOT_TABLET_OF_DESTINIES:
                                       return (player_items & (1 << ITEM_TABLET_OF_DESTINIES)) != 0;
        case MENU_SLOT_LIGHTNING_BOLT: return (player_items & (1 << ITEM_LIGHTNING_BOLT)) != 0;
        case MENU_SLOT_FAKE_TABLET_OF_DESTINIES:
                                       return (player_items & (1 << ITEM_FAKE_TABLET_OF_DESTINIES)) != 0;
        case MENU_SLOT_MEDPACK:        return player_medpacks > 0;
        default: return 0;
    }
}

const char *menu_item_name(int slot) {
    switch (slot) {
        case MENU_SLOT_FRONT_DOOR_KEY: return "Front Door Key";
        case MENU_SLOT_ROUNDS:         return "Rounds";
        case MENU_SLOT_COPPER_POT:     return "Copper Pot";
        case MENU_SLOT_WAX_CUBE:       return "Wax Cube";
        case MENU_SLOT_GREEN_KEY_STONE:return "Green Key Stone";
        case MENU_SLOT_FLAME_ROUNDS:   return "Flame Rounds";
        case MENU_SLOT_PIANO_KEY:      return "Piano Key";
        case MENU_SLOT_BLUE_KEY_STONE: return "Blue Key Stone";
        case MENU_SLOT_YELLOW_KEY_STONE:return "Yellow Key Stone";
        case MENU_SLOT_MAGENTA_KEY_STONE:return "Magenta Key Stone";
        case MENU_SLOT_HATCH_KEY:      return "Hatch Key";
        case MENU_SLOT_VALVE_HANDLE:   return "Valve Handle";
        case MENU_SLOT_BLOOD_PEARL:    return "Blood Pearl";
        case MENU_SLOT_MEAT_SACK:      return "Meat Sack";
        case MENU_SLOT_GAOL_KEY:       return "Gaol Key";
        case MENU_SLOT_SCATTER_ROUNDS: return "Scattershot Rounds";
        case MENU_SLOT_ATOMIC_ROUNDS:  return "Atomic Rounds";
        case MENU_SLOT_NINURTAS_ARM:   return "Ninurta's Arm";
        case MENU_SLOT_NINURTAS_WINGS: return "Ninurta's Wings";
        case MENU_SLOT_TABLET_OF_DESTINIES: return "Tablet of Destinies";
        case MENU_SLOT_LIGHTNING_BOLT: return "Lightning Bolt";
        case MENU_SLOT_FAKE_TABLET_OF_DESTINIES: return "Tablet of Destinies";
        case MENU_SLOT_MEDPACK:        return "Small Medipac";
        default: return "";
    }
}

/* ---- Inventory order (see menu.h) ---------------------------------------- */

static int cell_of_item(int item) {
    int c;
    for (c = 0; c < MENU_ITEM_CELLS; c++) if (item_cell[c] == (int8_t)item) return c;
    return -1;
}

int menu_item_at_cell(int cell) {
    if (cell < 0 || cell >= MENU_ITEM_CELLS) return -1;
    return item_cell[cell];
}

int menu_cell_of_item(int item) { return cell_of_item(item); }

void menu_inventory_reset(void) {
    int c;
    for (c = 0; c < MENU_ITEM_CELLS; c++) item_cell[c] = -1;
    held_cell = -1;
}

void menu_inventory_sync(void) {
    int c, id;

    /* Spent or consumed: the ammo counters hit zero and the puzzles clear bits
       in player_items, and neither tells us — menu_item_held is the only truth. */
    for (c = 0; c < MENU_ITEM_CELLS; c++)
        if (item_cell[c] >= 0 && !menu_item_held(item_cell[c])) item_cell[c] = -1;

    /* Newly held: first free cell. Called from the pickup path, so items landing
       in one sync are normally a single item and the order is collection order;
       a batch grant (a debug jump, a load) falls back to ID order within itself. */
    for (id = 0; id < MENU_ITEM_SLOTS; id++) {
        if (!menu_item_held(id) || cell_of_item(id) >= 0) continue;
        for (c = 0; c < MENU_ITEM_CELLS; c++)
            if (item_cell[c] < 0) { item_cell[c] = (int8_t)id; break; }
    }

    /* A pickup can land while the menu is open and an item is lifted. The lifted
       item stays in its cell until it is placed, so it cannot be overwritten —
       but if THAT item was the one consumed, stop carrying a hole. */
    if (held_cell >= 0 && item_cell[held_cell] < 0) held_cell = -1;
}

void menu_inventory_save(uint8_t *out) {
    int c;
    for (c = 0; c < MENU_ITEM_CELLS; c++)
        out[c] = (item_cell[c] >= 0) ? (uint8_t)(item_cell[c] + 1) : 0;
}

void menu_inventory_load(const uint8_t *in) {
    int c, d;
    menu_inventory_reset();
    for (c = 0; c < MENU_ITEM_CELLS; c++) {
        int id = (int)in[c] - 1;
        if (id < 0 || id >= MENU_ITEM_SLOTS) continue;   /* empty, or out of range */
        for (d = 0; d < c; d++) if (item_cell[d] == (int8_t)id) break;
        if (d < c) continue;                             /* already placed: drop the dup */
        item_cell[c] = (int8_t)id;
    }
    /* The blob is only an ARRANGEMENT. What is actually held comes from the
       inventory fields the caller has already restored, so sync has the last
       word: it adds anything the blob missed and clears anything it invented. */
    menu_inventory_sync();
}

/* Draw the icon for an inventory slot anywhere on screen (the stove puzzle's
   picker and its ingredient boxes). No-op for a slot the player doesn't hold.
   The caller is responsible for resetting the texture window first — see the
   note in menu_draw. */
void menu_draw_item_icon(RenderContext *ctx, int slot, int x, int y, int size,
                         int ot_idx) {
    if (!menu_item_held(slot)) return;
    menu_draw_item_icon_any(ctx, slot, x, y, size, ot_idx);
}

/* ...and the same icon WITHOUT the ownership test, for a box showing an item
   that has left the inventory. The Incinerator's conveyor is the case: the
   item on the belt is by definition not held, so the gated form above drew
   its box empty. */
void menu_draw_item_icon_any(RenderContext *ctx, int slot, int x, int y,
                             int size, int ot_idx) {
    switch (slot) {
        case MENU_SLOT_FRONT_DOOR_KEY:
            draw_icon(ctx, x, y, size, key_tpage, key_clut,
                      key_u0, key_v0, key_u1, key_v1, 255, ot_idx);
            break;
        case MENU_SLOT_ROUNDS:
            draw_icon(ctx, x, y, size, rnds_tpage, rnds_clut,
                      rnds_u0, rnds_v0, rnds_u1, rnds_v1, 255, ot_idx);
            break;
        case MENU_SLOT_FLAME_ROUNDS:
            draw_icon(ctx, x, y, size, flmr_tpage, flmr_clut,
                      flmr_u0, flmr_v0, flmr_u1, flmr_v1, 255, ot_idx);
            break;
        case MENU_SLOT_COPPER_POT: {
            uint16_t tp, cl; uint8_t u0, v0, u1, v1;
            copper_pot_icon(&tp, &cl, &u0, &v0, &u1, &v1);
            /* Full-brightness art — neutral 128 modulation (see draw_icon). */
            draw_icon(ctx, x, y, size, tp, cl, u0, v0, u1, v1, 128, ot_idx);
            break;
        }
        case MENU_SLOT_WAX_CUBE:
            draw_icon(ctx, x, y, size, waxcb_tpage, waxcb_clut,
                      waxcb_u0, waxcb_v0, waxcb_u1, waxcb_v1, 128, ot_idx);
            break;
        case MENU_SLOT_GREEN_KEY_STONE:
            draw_icon(ctx, x, y, size, gkst_tpage, gkst_clut,
                      gkst_u0, gkst_v0, gkst_u1, gkst_v1, 128, ot_idx);
            break;
        case MENU_SLOT_PIANO_KEY:
            draw_icon(ctx, x, y, size, pnok_tpage, pnok_clut,
                      pnok_u0, pnok_v0, pnok_u1, pnok_v1, 128, ot_idx);
            break;
        case MENU_SLOT_BLUE_KEY_STONE:
            draw_icon(ctx, x, y, size, bkst_tpage, bkst_clut,
                      bkst_u0, bkst_v0, bkst_u1, bkst_v1, 128, ot_idx);
            break;
        case MENU_SLOT_YELLOW_KEY_STONE:
            draw_icon(ctx, x, y, size, ykst_tpage, ykst_clut,
                      ykst_u0, ykst_v0, ykst_u1, ykst_v1, 128, ot_idx);
            break;
        case MENU_SLOT_MAGENTA_KEY_STONE:
            draw_icon(ctx, x, y, size, mkst_tpage, mkst_clut,
                      mkst_u0, mkst_v0, mkst_u1, mkst_v1, 128, ot_idx);
            break;
        case MENU_SLOT_HATCH_KEY:
            draw_icon(ctx, x, y, size, htky_tpage, htky_clut,
                      htky_u0, htky_v0, htky_u1, htky_v1, 128, ot_idx);
            break;
        case MENU_SLOT_VALVE_HANDLE:
            draw_icon(ctx, x, y, size, vlvh_tpage, vlvh_clut,
                      vlvh_u0, vlvh_v0, vlvh_u1, vlvh_v1, 128, ot_idx);
            break;
        case MENU_SLOT_BLOOD_PEARL:
            draw_icon(ctx, x, y, size, bprl_tpage, bprl_clut,
                      bprl_u0, bprl_v0, bprl_u1, bprl_v1, 128, ot_idx);
            break;
        case MENU_SLOT_MEAT_SACK:
            draw_icon(ctx, x, y, size, msck_tpage, msck_clut,
                      msck_u0, msck_v0, msck_u1, msck_v1, 128, ot_idx);
            break;
        case MENU_SLOT_GAOL_KEY:
            draw_icon(ctx, x, y, size, glky_tpage, glky_clut,
                      glky_u0, glky_v0, glky_u1, glky_v1, 128, ot_idx);
            break;
        case MENU_SLOT_SCATTER_ROUNDS:
            draw_icon(ctx, x, y, size, scat_tpage, scat_clut,
                      scat_u0, scat_v0, scat_u1, scat_v1, 128, ot_idx);
            break;
        case MENU_SLOT_ATOMIC_ROUNDS:
            draw_icon(ctx, x, y, size, atmc_tpage, atmc_clut,
                      atmc_u0, atmc_v0, atmc_u1, atmc_v1, 128, ot_idx);
            break;
        case MENU_SLOT_NINURTAS_ARM:
            draw_icon(ctx, x, y, size, nnrt_tpage, nnrt_clut,
                      nnrt_u0, nnrt_v0, nnrt_u1, nnrt_v1, 128, ot_idx);
            break;
        case MENU_SLOT_NINURTAS_WINGS:
            draw_icon(ctx, x, y, size, nnwg_tpage, nnwg_clut,
                      nnwg_u0, nnwg_v0, nnwg_u1, nnwg_v1, 128, ot_idx);
            break;
        case MENU_SLOT_TABLET_OF_DESTINIES:
            draw_icon(ctx, x, y, size, tbds_tpage, tbds_clut,
                      tbds_u0, tbds_v0, tbds_u1, tbds_v1, 128, ot_idx);
            break;
        case MENU_SLOT_LIGHTNING_BOLT:
            draw_icon(ctx, x, y, size, ltbl_tpage, ltbl_clut,
                      ltbl_u0, ltbl_v0, ltbl_u1, ltbl_v1, 128, ot_idx);
            break;
        case MENU_SLOT_FAKE_TABLET_OF_DESTINIES:
            draw_icon(ctx, x, y, size, fktb_tpage, fktb_clut,
                      fktb_u0, fktb_v0, fktb_u1, fktb_v1, 128, ot_idx);
            break;
        case MENU_SLOT_MEDPACK: {
            uint16_t tp, cl; uint8_t u0, v0, u1, v1;
            sml_med_icon(&tp, &cl, &u0, &v0, &u1, &v1);
            draw_icon(ctx, x, y, size, tp, cl, u0, v0, u1, v1, 128, ot_idx);
            break;
        }
        default: break;
    }
}

/* Draw a WEAPON's icon at an arbitrary screen rect — the HUD's weapon box uses
   this for whatever is currently equipped, from the same VRAM copies the menu's
   WEAPONS column draws. Unlike menu_draw_item_icon this does NOT check
   ownership: the caller already knows which weapon is in hand.
   The caller must have reset the texture window — see the note in menu_draw. */
void menu_draw_weapon_icon(RenderContext *ctx, int weapon, int x, int y, int size,
                           int ot_idx) {
    switch (weapon) {
        case WEAPON_CRUCIFAXE:
            draw_icon(ctx, x, y, size, crfx_tpage, crfx_clut,
                      crfx_u0, crfx_v0, crfx_u1, crfx_v1, 255, ot_idx);
            break;
        case WEAPON_GRAVEOLVER:
            draw_icon(ctx, x, y, size, grav_tpage, grav_clut,
                      grav_u0, grav_v0, grav_u1, grav_v1, 255, ot_idx);
            break;
        case WEAPON_HELLUMINATOR:
            draw_icon(ctx, x, y, size, hell_tpage, hell_clut,
                      hell_u0, hell_v0, hell_u1, hell_v1, 255, ot_idx);
            break;
        case WEAPON_SHARUR:
            draw_icon(ctx, x, y, size, shrr_tpage, shrr_clut,
                      shrr_u0, shrr_v0, shrr_u1, shrr_v1, 128, ot_idx);
            break;
        default: break;
    }
}

/* Public API */

void menu_init(void) {
    load_icon_tim("\\KEY.TIM;1",      &key_tpage,  &key_clut,
                  &key_u0, &key_v0, &key_u1, &key_v1);
    load_icon_tim("\\CRFXICON.TIM;1", &crfx_tpage, &crfx_clut,
                  &crfx_u0, &crfx_v0, &crfx_u1, &crfx_v1);
    load_icon_tim("\\TEX\\GRAVOLVR.TIM;1", &grav_tpage, &grav_clut,
                  &grav_u0, &grav_v0, &grav_u1, &grav_v1);
    load_icon_tim("\\TEX\\HELLUMIN.TIM;1", &hell_tpage, &hell_clut,
                  &hell_u0, &hell_v0, &hell_u1, &hell_v1);
    load_icon_tim("\\TEX\\STNDRNDS.TIM;1", &rnds_tpage, &rnds_clut,
                  &rnds_u0, &rnds_v0, &rnds_u1, &rnds_v1);
    load_icon_tim("\\TEX\\FLMRNDS.TIM;1", &flmr_tpage, &flmr_clut,
                  &flmr_u0, &flmr_v0, &flmr_u1, &flmr_v1);
    load_icon_tim("\\TEX\\WXCB.TIM;1", &waxcb_tpage, &waxcb_clut,
                  &waxcb_u0, &waxcb_v0, &waxcb_u1, &waxcb_v1);
    load_icon_tim("\\TEX\\GRNKYSTN.TIM;1", &gkst_tpage, &gkst_clut,
                  &gkst_u0, &gkst_v0, &gkst_u1, &gkst_v1);
    load_icon_tim("\\TEX\\PNOKEY.TIM;1", &pnok_tpage, &pnok_clut,
                  &pnok_u0, &pnok_v0, &pnok_u1, &pnok_v1);
    load_icon_tim("\\TEX\\YLKYSTN.TIM;1", &ykst_tpage, &ykst_clut,
                  &ykst_u0, &ykst_v0, &ykst_u1, &ykst_v1);
    load_icon_tim("\\TEX\\BLKYSTN.TIM;1", &bkst_tpage, &bkst_clut,
                  &bkst_u0, &bkst_v0, &bkst_u1, &bkst_v1);
    load_icon_tim("\\TEX\\MGNKYSTN.TIM;1", &mkst_tpage, &mkst_clut,
                  &mkst_u0, &mkst_v0, &mkst_u1, &mkst_v1);
    load_icon_tim("\\TEX\\HATCHKEY.TIM;1", &htky_tpage, &htky_clut,
                  &htky_u0, &htky_v0, &htky_u1, &htky_v1);
    load_icon_tim("\\TEX\\VLVHNDL.TIM;1", &vlvh_tpage, &vlvh_clut,
                  &vlvh_u0, &vlvh_v0, &vlvh_u1, &vlvh_v1);
    load_icon_tim("\\TEX\\BLDPRL.TIM;1", &bprl_tpage, &bprl_clut,
                  &bprl_u0, &bprl_v0, &bprl_u1, &bprl_v1);
    load_icon_tim("\\TEX\\MTSCK.TIM;1", &msck_tpage, &msck_clut,
                  &msck_u0, &msck_v0, &msck_u1, &msck_v1);
    load_icon_tim("\\TEX\\GLKY.TIM;1", &glky_tpage, &glky_clut,
                  &glky_u0, &glky_v0, &glky_u1, &glky_v1);
    load_icon_tim("\\TEX\\SCATRNDS.TIM;1", &scat_tpage, &scat_clut,
                  &scat_u0, &scat_v0, &scat_u1, &scat_v1);
    load_icon_tim("\\TEX\\ATMCRNDS.TIM;1", &atmc_tpage, &atmc_clut,
                  &atmc_u0, &atmc_v0, &atmc_u1, &atmc_v1);
    load_icon_tim("\\TEX\\NNRTARM.TIM;1", &nnrt_tpage, &nnrt_clut,
                  &nnrt_u0, &nnrt_v0, &nnrt_u1, &nnrt_v1);
    load_icon_tim("\\TEX\\NNRTWNGS.TIM;1", &nnwg_tpage, &nnwg_clut,
                  &nnwg_u0, &nnwg_v0, &nnwg_u1, &nnwg_v1);
    load_icon_tim("\\TEX\\SHARUR.TIM;1", &shrr_tpage, &shrr_clut,
                  &shrr_u0, &shrr_v0, &shrr_u1, &shrr_v1);
    load_icon_tim("\\TEX\\TBLTDST.TIM;1", &tbds_tpage, &tbds_clut,
                  &tbds_u0, &tbds_v0, &tbds_u1, &tbds_v1);
    load_icon_tim("\\TEX\\LTNGBOLT.TIM;1", &ltbl_tpage, &ltbl_clut,
                  &ltbl_u0, &ltbl_v0, &ltbl_u1, &ltbl_v1);
    load_icon_tim("\\TEX\\FKTBLDST.TIM;1", &fktb_tpage, &fktb_clut,
                  &fktb_u0, &fktb_v0, &fktb_u1, &fktb_v1);

    /* Font streams — opened after main's FntLoad so they aren't clobbered. */
    items_fnt   = FntOpen(COL_ITEMS_X,   HEADER_Y, CELL_W * ITEM_COLS,   14, 0, 64);
    weapons_fnt = FntOpen(COL_WEAPONS_X, HEADER_Y, CELL_W * WEAPON_COLS, 14, 0, 64);
    menu_fnt    = FntOpen(DESC_X + 4, DESC_Y + 4, DESC_W - 8, DESC_H - 8, 0, 512);
}

void menu_open(void) {
    cursor_col    = 0;
    cursor_subcol = 0;
    cursor_row    = 0;
    held_cell     = -1;   /* never re-enter the menu mid-carry */
    use_open      = 0;
    /* Opening is a confirmation like any other — main.c only calls this on a
       fresh Start press, never on a state restore. */
    sound_play(SFX_SELECT);
    /* Anything granted or consumed away from the pickup path — a puzzle reward,
       a crate, a debug grant, ammo spent since the last look — lands in the grid
       here. */
    menu_inventory_sync();
    /* Capture current button state so opening press doesn't close menu */
    if (pad_buff_len[0]) {
        PadResponse *pad = (PadResponse *)pad_buff[0];
        dpad_prev = ~pad->btn;
    } else {
        dpad_prev = 0;
    }
}

void menu_update(void) {
    if (!pad_buff_len[0]) return;
    PadResponse *pad = (PadResponse *)pad_buff[0];
    uint16_t btn     = ~pad->btn;
    uint16_t pressed = btn & ~dpad_prev;
    dpad_prev        = btn;

    /* Close menu on Start — return to whichever area opened it */
    if (pressed & PAD_START) {
        sound_play(SFX_BACK);
        game_state = current_area;
        return;
    }

    if (use_open) {
        int cell = cursor_row * ITEM_COLS + cursor_subcol;
        if (pressed & (PAD_UP | PAD_DOWN)) {
            use_sel = !use_sel;
            sound_play(SFX_CURSOR);
        } else if (pressed & PAD_CROSS) {
            use_open = 0;
            sound_play(SFX_BACK);
        } else if (pressed & PAD_CIRCLE) {
            use_open = 0;
            if (use_sel == 0) {
                sml_med_use();           /* has its own sound */
                menu_inventory_sync();   /* the last one empties the cell */
            } else {
                held_cell = cell;
                sound_play(SFX_SELECT);
            }
        }
        return;
    }

    /* Navigate the current column's grid; crossing its edge switches column.
       The two columns are different widths (ITEMS 3, WEAPONS 2), so the edge is
       col_cols(cursor_col) rather than a hard-coded 1.

       While carrying an item the cursor is penned into the ITEMS column: the
       WEAPONS column has nowhere to put it, so letting the reticule wander there
       would only offer a Circle that does nothing. */
    /* Where the reticule was, so the blip below can be conditioned on it having
       actually MOVED. Several of the steps here legitimately do nothing — Left
       at the ITEMS column's left edge, or any column change while carrying —
       and a blip on a press that moved nothing reads as the menu accepting
       something it did not. */
    int prev_col = cursor_col, prev_subcol = cursor_subcol, prev_row = cursor_row;

    if (pressed & PAD_LEFT) {
        if (cursor_subcol > 0) {
            cursor_subcol--;
        } else if (cursor_col > 0 && held_cell < 0) {
            cursor_col--;
            cursor_subcol = col_cols(cursor_col) - 1;
        }
    }
    if (pressed & PAD_RIGHT) {
        if (cursor_subcol < col_cols(cursor_col) - 1) {
            cursor_subcol++;
        } else if (cursor_col < 1 && held_cell < 0) {
            cursor_col++;
            cursor_subcol = 0;
        }
    }
    if (pressed & PAD_UP) {
        cursor_row--;
        if (cursor_row < 0) cursor_row = GRID_ROWS - 1;
    }
    if (pressed & PAD_DOWN) {
        cursor_row++;
        if (cursor_row > GRID_ROWS - 1) cursor_row = 0;
    }

    if (cursor_col != prev_col || cursor_subcol != prev_subcol ||
        cursor_row != prev_row)
        sound_play(SFX_CURSOR);

    /* Circle lifts the item under the reticule off the grid; Circle again drops
       it into the cell the reticule is now over — empty (a move) or occupied (a
       swap). Placing back onto the source cell is the swap with itself, so it
       cancels for free. A medipac opens its Use/Move box instead; Move is this
       same lift.

       The blip goes on the branches that DO something: lifting an empty cell,
       and Circle over the WEAPONS column, are both no-ops the player should
       hear nothing from. */
    if ((pressed & PAD_CIRCLE) && cursor_col == 0) {
        int cell = cursor_row * ITEM_COLS + cursor_subcol;
        if (held_cell < 0) {
            if (item_cell[cell] == MENU_SLOT_MEDPACK) {
                use_open = 1;
                use_sel  = 0;
                sound_play(SFX_SELECT);
            } else if (item_cell[cell] >= 0) {
                held_cell = cell;
                sound_play(SFX_SELECT);
            }
        } else {
            sound_play(SFX_SELECT);
            int8_t t             = item_cell[cell];
            item_cell[cell]      = item_cell[held_cell];
            item_cell[held_cell] = t;
            held_cell            = -1;
        }
    }
    /* Cross puts a carried item straight back where it came from. */
    if ((pressed & PAD_CROSS) && held_cell >= 0) {
        held_cell = -1;
        sound_play(SFX_BACK);
    }
}

/* OT layers — all within the menu-reserved range 0..(SCENE_OT_MIN-1) so the menu
   always renders on top of every scene/entity primitive. Lower index = on top. */
#define OT_BG        15
#define OT_BOX       12
#define OT_FILL      10
#define OT_TEXWIN     8   /* above OT_ICON: reset the texture window before icons */
#define OT_ICON       7
#define OT_COUNT      5   /* ammo count over an icon (yellow at 5, shadow at 6) */
#define OT_POPUP      4   /* the Use/Move box, over the neighbouring icons */
#define OT_RETICULE   3
#define OT_TEXT       1   /* the control prompt along the bottom */

/* ---- The carry box ---------------------------------------------------------
   Where a lifted item is shown while the reticule moves: one cell's worth of
   space in the bottom of the description panel. The Anzu board hangs the held
   tile off the reticule itself, which cannot work here — the reticule passes
   over OCCUPIED cells (that is what a swap is), and two 24px icons in one 34px
   cell is unreadable. Parking it beside the description keeps both the thing
   being carried and the thing about to be displaced legible. */
#define CARRY_X      (DESC_X + 6)
#define CARRY_Y             168      /* label at 158; the panel ends at 205 */

/* The Use/Move box, hung off the right edge of the cell it belongs to so the
   reticule and the icon stay visible. */
#define USE_W        52
#define USE_ROW_H    13
#define USE_H        (USE_ROW_H * 2 + 6)

static void draw_use_box(RenderContext *ctx) {
    static const char *const label[2] = { "Use", "Move" };
    int i;
    int x = COL_ITEMS_X + (cursor_subcol + 1) * CELL_W;
    int y = COL_Y_START + cursor_row * CELL_H + 1;

    draw_rect(ctx, x, y, USE_W, USE_H, 15, 12, 20, OT_POPUP);
    draw_outline(ctx, x, y, USE_W, USE_H, 180, 180, 255, OT_RETICULE);
    draw_rect(ctx, x + 3, y + 3 + use_sel * USE_ROW_H, USE_W - 6, USE_ROW_H,
              70, 60, 110, OT_RETICULE);
    for (i = 0; i < 2; i++)
        btn_prompt_draw(ctx, x + 8, y + 6 + i * USE_ROW_H, label[i], OT_TEXT);
}

/* One item's contents at (x,y): the icon plus, for the counted items, the
   reserve count over it. Drawn wherever the item happens to be — a cell of the
   ITEMS grid or the carry box — so the count follows the icon instead of being
   pinned to a fixed cell. -1 (an empty cell) draws nothing. */
static void draw_item_cell(RenderContext *ctx, int item, int x, int y) {
    if (item < 0) return;
    menu_draw_item_icon(ctx, item, x, y, ICON_SIZE, OT_ICON);
    /* The reserve count, yellow, tucked into the icon's bottom-left. WHICH items
       carry one is menu_item_count's business, so this column and the hatch
       puzzle's board cannot drift apart. */
    {
        int count = menu_item_count(item);
        if (count) draw_number(ctx, x, y + ICON_SIZE, count, 2, OT_COUNT);
    }
}

void menu_draw(RenderContext *ctx) {
    /* Semi-transparent background: DR_TPAGE sets abr=0 (B/2+F/2, 50% blend),
       then a semi-trans TILE darkens/tints the scene behind the menu. */
    {
        uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

        /* Add TILE first so DR_TPAGE ends up at the head (executed first by GPU). */
        if (ctx->next_packet + sizeof(TILE) <= buf_end) {
            TILE *t = (TILE *)ctx->next_packet;
            setTile(t);
            setSemiTrans(t, 1);
            setXY0(t, 0, 0);
            setWH(t, 320, 240);
            setRGB0(t, 20, 16, 28);
            addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_BG], t);
            ctx->next_packet += sizeof(TILE);
        }

        if (ctx->next_packet + sizeof(DR_TPAGE) <= buf_end) {
            DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;
            setDrawTPage(dp, 0, 0, getTPage(0, 0, 0, 0)); /* abr=0 = 50% blend */
            addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_BG], dp);
            ctx->next_packet += sizeof(DR_TPAGE);
        }
    }

    /* Reset the texture window before the icons. The menu draws over the live
       area, and kitchen/reception sort a 128x128 texture window at OT_LENGTH-1
       that (being at the top of the OT) stays active down into the menu. That
       window wraps the icons' UVs mod-128, so the crucifaxe/key icons — whose
       texture sits at VRAM y>=384 (V offset 128 within its page) — sample the
       texture ABOVE them instead (red_crpt in the kitchen, frnt_dr in reception,
       hence a different corruption per room; delivery sets no window so it's
       fine). RECT{0,0,0,0} = full page, no masking. Sorted at OT_TEXWIN (>OT_ICON)
       so the GPU applies it before the icons. */
    {
        uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
        if (ctx->next_packet + sizeof(DR_TWIN) <= buf_end) {
            RECT full = {0, 0, 0, 0};
            DR_TWIN *tw = (DR_TWIN *)ctx->next_packet;
            setTexWindow(tw, &full);
            addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_TEXWIN], tw);
            ctx->next_packet += sizeof(DR_TWIN);
        }
    }

    /* Column header text */
    if (items_fnt >= 0)   { FntPrint(items_fnt, "ITEMS");     FntFlush(items_fnt); }
    if (weapons_fnt >= 0) { FntPrint(weapons_fnt, "WEAPONS"); FntFlush(weapons_fnt); }

    /* Column header dividers */
    draw_rect(ctx, COL_ITEMS_X,   HEADER_Y + 12, CELL_W * ITEM_COLS,   1, 80, 80, 80, OT_FILL);
    draw_rect(ctx, COL_WEAPONS_X, HEADER_Y + 12, CELL_W * WEAPON_COLS, 1, 80, 80, 80, OT_FILL);

    /* Items column — MENU_ITEM_CELLS cells, each showing whatever item_cell says
       it holds. The icons come from menu_draw_item_icon, the same accessor the
       stove and Anzu pickers use, so a new item only ever has to be described in
       ONE place. The cell a carried item came from draws EMPTY: the item itself
       is shown in the carry box beside the description. */
    {
        int i;
        for (i = 0; i < MENU_ITEM_CELLS; i++) {
            int row = i / ITEM_COLS;
            int sc  = i % ITEM_COLS;
            int ix = COL_ITEMS_X + sc * CELL_W + ICON_PADDING;
            int iy = COL_Y_START + row * CELL_H + ICON_PADDING;
            draw_rect(ctx, ix - ICON_PADDING, iy - ICON_PADDING,
                      CELL_W, CELL_H, 35, 30, 45, OT_BOX);
            draw_outline(ctx, ix - ICON_PADDING, iy - ICON_PADDING,
                         CELL_W, CELL_H, 80, 70, 100, OT_FILL);
            if (i == held_cell) continue;
            draw_item_cell(ctx, item_cell[i], ix, iy);
        }
    }

    /* Weapons column — WEAPON_COLS x GRID_ROWS grid */
    {
        int i;
        for (i = 0; i < WEAPON_COLS * GRID_ROWS; i++) {
            int row = i / WEAPON_COLS;
            int sc  = i % WEAPON_COLS;
            int wx = COL_WEAPONS_X + sc * CELL_W + ICON_PADDING;
            int wy = COL_Y_START + row * CELL_H + ICON_PADDING;
            draw_rect(ctx, wx - ICON_PADDING, wy - ICON_PADDING,
                      CELL_W, CELL_H, 35, 30, 45, OT_BOX);
            draw_outline(ctx, wx - ICON_PADDING, wy - ICON_PADDING,
                         CELL_W, CELL_H, 80, 70, 100, OT_FILL);
            if (i == 0) {
                draw_icon(ctx, wx, wy, ICON_SIZE, crfx_tpage, crfx_clut,
                          crfx_u0, crfx_v0, crfx_u1, crfx_v1, 255, OT_ICON);
            }
            if (i == 1 && (player_weapons & (1 << WEAPON_GRAVEOLVER))) {
                draw_icon(ctx, wx, wy, ICON_SIZE, grav_tpage, grav_clut,
                          grav_u0, grav_v0, grav_u1, grav_v1, 255, OT_ICON);
                /* Loaded-round count, yellow, tucked into the icon's bottom-right
                   (single digit: cylinder holds at most GRAVEOLVER_CAPACITY). */
                draw_number(ctx, wx + ICON_SIZE - 3 * 2, wy + ICON_SIZE,
                            graveolver_loaded, 2, OT_COUNT);
            }
            if (i == 2 && (player_weapons & (1 << WEAPON_HELLUMINATOR))) {
                draw_icon(ctx, wx, wy, ICON_SIZE, hell_tpage, hell_clut,
                          hell_u0, hell_v0, hell_u1, hell_v1, 255, OT_ICON);
                /* OIL, which runs to THREE digits where the cylinder count is
                   one — so it is right-aligned off its own width rather than off
                   a single glyph, or a full 100 would hang off the icon. */
                {
                    int n = player_oil >= 100 ? 3 : (player_oil >= 10 ? 2 : 1);
                    draw_number(ctx, wx + ICON_SIZE - n * 3 * 2, wy + ICON_SIZE,
                                player_oil, 2, OT_COUNT);
                }
            }
            if (i == 3 && (player_weapons & (1 << WEAPON_SHARUR)))
                menu_draw_weapon_icon(ctx, WEAPON_SHARUR, wx, wy, ICON_SIZE, OT_ICON);
        }
    }

    /* Cursor reticule (frontmost). It turns amber while an item is being carried
       — the one tell that Circle will now PLACE rather than take. */
    {
        int col_x = cursor_col == 0 ? COL_ITEMS_X : COL_WEAPONS_X;
        int cx = col_x + cursor_subcol * CELL_W + ICON_PADDING - 2;
        int cy = COL_Y_START + cursor_row * CELL_H + ICON_PADDING - 2;
        int cs = ICON_SIZE + 4;
        int carry = held_cell >= 0;
        uint8_t or_ = carry ? 200 : 80,  og = carry ? 120 : 80,  ob = carry ?  20 : 200;
        uint8_t ir  = carry ? 255 : 180, ig = carry ? 210 : 180, ib = carry ?  90 : 255;
        uint8_t kr  = 255,               kg = carry ? 230 : 255, kb = carry ? 120 : 255;

        draw_outline(ctx, cx - 2, cy - 2, cs + 4, cs + 4, or_, og, ob, OT_RETICULE);
        draw_outline(ctx, cx, cy, cs, cs, ir, ig, ib, OT_RETICULE);

        draw_rect(ctx, cx,        cy,        3, 3, kr, kg, kb, OT_RETICULE);
        draw_rect(ctx, cx+cs-3,   cy,        3, 3, kr, kg, kb, OT_RETICULE);
        draw_rect(ctx, cx,        cy+cs-3,   3, 3, kr, kg, kb, OT_RETICULE);
        draw_rect(ctx, cx+cs-3,   cy+cs-3,   3, 3, kr, kg, kb, OT_RETICULE);
    }

    /* Description box */
    draw_outline(ctx, DESC_X, DESC_Y, DESC_W, DESC_H, 80, 80, 80, OT_FILL);
    draw_rect(ctx, DESC_X + 1, DESC_Y + 1, DESC_W - 2, DESC_H - 2, 15, 12, 20, OT_BOX);

    if (menu_fnt >= 0) {
        int slot = cursor_row * col_cols(cursor_col) + cursor_subcol;
        const char *desc = "Empty";
        if (cursor_col == 0) {
            /* item_descriptions[] is indexed by item ID, so the cell's CONTENTS
               are the index — not the cell number, which no longer says anything
               about which item is in it. The cell the carried item came from
               reads "Empty", which is exactly what it is right now. */
            int item = (slot == held_cell) ? -1 : item_cell[slot];
            if (item >= 0) desc = item_descriptions[item];
        } else {
            if (slot == 0)
                desc = weapon_descriptions[0];
            else if (slot == 1 && (player_weapons & (1 << WEAPON_GRAVEOLVER)))
                desc = weapon_descriptions[1];
            else if (slot == 2 && (player_weapons & (1 << WEAPON_HELLUMINATOR)))
                desc = weapon_descriptions[2];
            else if (slot == 3 && (player_weapons & (1 << WEAPON_SHARUR)))
                desc = weapon_descriptions[3];
        }
        FntPrint(menu_fnt, desc);
        FntFlush(menu_fnt);
    }

    /* Carry box — only while something is lifted, so the panel is unchanged in
       the ordinary case. Its own cell, in the description panel's bottom. */
    if (held_cell >= 0) {
        btn_prompt_draw(ctx, CARRY_X, CARRY_Y - 10, "CARRYING", OT_TEXT);
        draw_rect(ctx, CARRY_X, CARRY_Y, CELL_W, CELL_H, 60, 45, 20, OT_BOX);
        draw_outline(ctx, CARRY_X, CARRY_Y, CELL_W, CELL_H, 200, 160, 60, OT_FILL);
        draw_item_cell(ctx, item_cell[held_cell],
                       CARRY_X + ICON_PADDING, CARRY_Y + ICON_PADDING);
    }

    if (use_open) draw_use_box(ctx);

    /* Control prompt along the bottom. Only the ITEMS column can be
       rearranged, so nothing is advertised over an empty cell or the WEAPONS
       column — the line appears exactly when there is a button to press. */
    if (cursor_col == 0) {
        int cell = cursor_row * ITEM_COLS + cursor_subcol;
        const char *prompt = 0;
        if (use_open)                  prompt = BTN_CIRCLE " Select  " BTN_CROSS " Cancel";
        else if (held_cell >= 0)       prompt = BTN_CIRCLE " Place/Swap  " BTN_CROSS " Cancel";
        else if (item_cell[cell] == MENU_SLOT_MEDPACK) prompt = BTN_CIRCLE " Use/Move item";
        else if (item_cell[cell] >= 0) prompt = BTN_CIRCLE " Move item";
        if (prompt) btn_prompt_draw(ctx, PROMPT_X, PROMPT_Y, prompt, OT_TEXT);
    }
}
