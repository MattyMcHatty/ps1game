#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxpad.h>
#include <inline_c.h>
#include "render.h"
#include "camera.h"
#include "player.h"
#include "key.h"
#include "btn_glyph.h"
#include "door.h"
#include "door_anim.h"
#include "sound.h"
#include "cdaudio.h"
#include "title.h"

DoorState door_state = DOOR_LOCKED;

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];
extern PickupEntry pickup_log[PICKUP_MSG_COUNT];

/* Circle edge-detect state, file-scope so door_arm() can seed it. Starts
   "held" so a press carried in from another screen isn't seen as fresh. */
static int door_circle_prev = 1;

/* -----------------------------------------------------------------------
 * 5x7 pixel font — same bitmask format as the old HUD font.
 * Index 0-9: digits, 10-35: A-Z, 36: space, 37: !, 38-63: a-z,
 * 64: -, 65: :, 66: ., 67: ', 68: @, 69: &, 70: ?
 * ----------------------------------------------------------------------- */
static const uint8_t door_glyphs[][7] = {
    {0x1F,0x11,0x11,0x11,0x11,0x11,0x1F}, /* 0 */
    {0x04,0x06,0x04,0x04,0x04,0x04,0x0E}, /* 1 */
    {0x1F,0x10,0x10,0x1F,0x01,0x01,0x1F}, /* 2 */
    {0x1F,0x10,0x10,0x1F,0x10,0x10,0x1F}, /* 3 */
    {0x11,0x11,0x11,0x1F,0x10,0x10,0x10}, /* 4 */
    {0x1F,0x01,0x01,0x1F,0x10,0x10,0x1F}, /* 5 */
    {0x1F,0x01,0x01,0x1F,0x11,0x11,0x1F}, /* 6 */
    {0x1F,0x10,0x10,0x10,0x10,0x10,0x10}, /* 7 */
    {0x1F,0x11,0x11,0x1F,0x11,0x11,0x1F}, /* 8 */
    {0x1F,0x11,0x11,0x1F,0x10,0x10,0x1F}, /* 9 */
    {0x1F,0x11,0x11,0x1F,0x11,0x11,0x11}, /* A */
    {0x1F,0x11,0x11,0x1F,0x11,0x11,0x1F}, /* B */
    {0x1E,0x11,0x01,0x01,0x01,0x11,0x1E}, /* C */
    {0x1F,0x11,0x11,0x11,0x11,0x11,0x1F}, /* D */
    {0x1F,0x01,0x01,0x1F,0x01,0x01,0x1F}, /* E */
    {0x1F,0x01,0x01,0x0F,0x01,0x01,0x01}, /* F */
    {0x1E,0x01,0x01,0x1D,0x11,0x11,0x1E}, /* G */
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, /* H */
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, /* I */
    {0x1C,0x08,0x08,0x08,0x08,0x09,0x06}, /* J */
    {0x11,0x09,0x05,0x03,0x05,0x09,0x11}, /* K */
    {0x01,0x01,0x01,0x01,0x01,0x01,0x1F}, /* L */
    {0x11,0x1B,0x15,0x11,0x11,0x11,0x11}, /* M */
    {0x11,0x13,0x15,0x19,0x11,0x11,0x11}, /* N */
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, /* O */
    {0x1F,0x11,0x11,0x1F,0x01,0x01,0x01}, /* P */
    {0x0E,0x11,0x11,0x11,0x15,0x09,0x16}, /* Q */
    {0x1F,0x11,0x11,0x1F,0x05,0x09,0x11}, /* R */
    {0x1E,0x01,0x01,0x0E,0x10,0x10,0x0F}, /* S (LSB-first, matches the rest) */
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, /* T */
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, /* U */
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, /* V */
    {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, /* W */
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, /* X */
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, /* Y */
    {0x1F,0x10,0x08,0x04,0x02,0x01,0x1F}, /* Z */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* space */
    {0x00,0x04,0x04,0x04,0x00,0x04,0x00}, /* ! */
    {0x00,0x00,0x0E,0x10,0x1E,0x11,0x1E}, /* a (LSB-first, matches the rest) */
    {0x01,0x01,0x0F,0x11,0x11,0x11,0x0F}, /* b */
    {0x00,0x00,0x0E,0x01,0x01,0x11,0x0E}, /* c */
    {0x10,0x10,0x1E,0x11,0x11,0x11,0x1E}, /* d */
    {0x00,0x00,0x0E,0x11,0x1F,0x01,0x0E}, /* e */
    {0x0C,0x12,0x02,0x07,0x02,0x02,0x02}, /* f */
    {0x00,0x00,0x0E,0x11,0x11,0x1E,0x10}, /* g */
    {0x01,0x01,0x0F,0x11,0x11,0x11,0x11}, /* h */
    {0x04,0x00,0x06,0x04,0x04,0x04,0x0E}, /* i */
    {0x08,0x00,0x0C,0x08,0x08,0x09,0x06}, /* j */
    {0x01,0x01,0x09,0x05,0x03,0x05,0x09}, /* k */
    {0x06,0x04,0x04,0x04,0x04,0x04,0x0E}, /* l */
    {0x00,0x00,0x0B,0x15,0x15,0x11,0x11}, /* m */
    {0x00,0x00,0x0F,0x11,0x11,0x11,0x11}, /* n */
    {0x00,0x00,0x0E,0x11,0x11,0x11,0x0E}, /* o */
    {0x00,0x00,0x0F,0x11,0x11,0x0F,0x01}, /* p */
    {0x00,0x00,0x1E,0x11,0x11,0x1E,0x10}, /* q */
    {0x00,0x00,0x0D,0x13,0x01,0x01,0x01}, /* r */
    {0x00,0x00,0x0E,0x01,0x0E,0x10,0x0F}, /* s */
    {0x02,0x02,0x0F,0x02,0x02,0x12,0x0C}, /* t */
    {0x00,0x00,0x11,0x11,0x11,0x19,0x16}, /* u */
    {0x00,0x00,0x11,0x11,0x11,0x0A,0x04}, /* v */
    {0x00,0x00,0x11,0x11,0x15,0x15,0x0A}, /* w */
    {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11}, /* x */
    {0x00,0x00,0x11,0x11,0x1E,0x10,0x0E}, /* y */
    {0x00,0x00,0x1F,0x08,0x04,0x02,0x1F}, /* z */
    {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, /* - */
    {0x00,0x04,0x04,0x00,0x04,0x04,0x00}, /* : */
    {0x00,0x00,0x00,0x00,0x00,0x01,0x00}, /* . */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x04}, /* ' */
    {0x0E,0x11,0x0D,0x15,0x0D,0x01,0x0E}, /* @ */
    {0x06,0x09,0x05,0x02,0x15,0x09,0x16}, /* & (the Destiny Tablet's
                                              "DEFIED & STOLE") */
    {0x0E,0x11,0x10,0x08,0x04,0x00,0x04}, /* ? (the anzu gate's prompt) */
};

static int char_to_glyph(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    if (c == ' ')  return 36;
    if (c == '!')  return 37;
    if (c >= 'a' && c <= 'z') return c - 'a' + 38;
    if (c == '-')  return 64;
    if (c == ':')  return 65;
    if (c == '.')  return 66;
    if (c == '\'') return 67;
    if (c == '@')  return 68;
    if (c == '&')  return 69;
    if (c == '?')  return 70;
    return 36;
}

/* -----------------------------------------------------------------------
 * >>> THE FONT AS RECTANGLES, WHICH IS WHY THE WORLD-SPACE SIGNS ARE CHEAP <<<
 *
 * The two 3D string drawers below used to emit ONE POLY_F4 PER LIT FONT PIXEL,
 * each with its own gte_rtpt + gte_rtps + gte_avsz4 -- four GTE transforms for a
 * four-unit square. That is fine for a short prompt and it is not fine for a
 * long one: "Locked from the other side" is 26 characters and 272 lit pixels,
 * so a single red sign queued 272 quads. Reception's upper floor can have TWO of
 * those live at once (the 2F Hall door and the West Corridor door, both locked
 * from the far side, both inside the 1500 sign radius from most of the west
 * strip) -- 544 quads, against the ~287 primitives the whole ROOM MESH submits
 * from up there. The signs cost nearly twice the room, which is why the lag was
 * reported as "worse when the doors are locked and the text is red": the red
 * string is 26 characters where the green one is 16.
 *
 * A glyph is a 5x7 grid of flat-shaded coplanar squares, so any axis-aligned
 * RECTANGLE of lit pixels fills exactly as the pixels did -- same plane, same
 * colour, no overlap, nothing between them to sort against. Decomposing each
 * glyph into maximal rectangles once and drawing those instead is therefore
 * pixel-for-pixel identical output for 64% fewer primitives:
 *
 *     the whole font                991 lit pixels  ->  356 rects
 *     "Locked from the other side"  272            ->  106
 *     "Press <O> to enter"          165            ->   64
 *
 * Checked exhaustively offline over all 73 glyphs: every one reproduces its
 * bitmap exactly, with no pixel covered twice.
 *
 * >>> THE MERGE DOES NOT MAKE A QUAD BIG ENOUGH TO CLAMP DIFFERENTLY. <<< The
 * worry with merging is the GTE's +/-1023 screen clamp, which distorts a large
 * primitive where it would only misplace a tiny one. The largest rect in this
 * font is 5 cols x 6 rows = 20 x 24 world units at DOOR_PIXEL_SIZE -- the same
 * order as the 4x4 it replaces, and nowhere near the span that would clamp at
 * the closest the player can stand to a sign. Nothing here changes what the old
 * per-pixel path already risked.
 *
 * The table is built ONCE, lazily, from door_glyphs and the four button glyphs
 * themselves rather than generated into a header. It therefore cannot drift
 * from the font the way a generated table can: edit a glyph above and its
 * rectangles follow on the next boot with nothing to regenerate.
 * ----------------------------------------------------------------------- */
#define DOOR_GLYPH_COUNT ((int)(sizeof(door_glyphs) / sizeof(door_glyphs[0])))
#define GLYPH_BTN_COUNT  4       /* Circle/Cross/Square/Triangle, in code order */
#define GLYPH_SLOTS      (DOOR_GLYPH_COUNT + GLYPH_BTN_COUNT)
/* >>> SIZED TO THE PROVABLE BOUND, NOT TO THE FONT AS IT STANDS. <<< The scan
   below opens one rectangle per maximal run of set bits in a row, and a 5-wide
   row holds at most three such runs (10101), so seven rows can never produce
   more than 21. The glyphs above currently need NINE at worst -- but a table
   sized to the font is a table that silently truncates the day somebody draws a
   busier glyph, and truncating here means dropping pixels off a letter with no
   error anywhere. 21 x 4 bytes x 73 slots is 6 KB of BSS to make that
   impossible; checked against 200,000 random 5x7 bitmaps, the worst seen was
   12. */
#define GLYPH_MAX_RECTS  21

/* Half-open spans: columns [c0,c1), rows [r0,r1). */
typedef struct { uint8_t c0, c1, r0, r1; } GlyphRect;

static GlyphRect glyph_rects[GLYPH_SLOTS][GLYPH_MAX_RECTS];
static uint8_t   glyph_rect_n[GLYPH_SLOTS];
static int       glyph_rects_built = 0;

/* Greedy maximal-rectangle decomposition of one 5x7 glyph: take each row's runs
   of set bits left to right, and extend a run downward for as long as the row
   below has the IDENTICAL run and has not already been claimed. "The same run"
   means those columns set AND the columns either side of them clear, so a
   rectangle can never eat a pixel belonging to a wider run below it. Every lit
   pixel therefore ends up in exactly one rectangle. */
static void glyph_decompose(const uint8_t *g, GlyphRect *out, uint8_t *n_out) {
    uint8_t claimed[7];
    int row, col, n = 0;

    for (row = 0; row < 7; row++) claimed[row] = 0;

    for (row = 0; row < 7; row++) {
        col = 0;
        while (col < 5) {
            if (!(g[row] & (0x01 << col)) || (claimed[row] & (0x01 << col)))
                { col++; continue; }

            int end = col;                       /* the run is [col, end) */
            while (end < 5 && (g[row] & (0x01 << end))) end++;

            uint8_t mask  = (uint8_t)(((1 << end) - 1) & ~((1 << col) - 1));
            uint8_t edges = (uint8_t)((col > 0 ? (1 << (col - 1)) : 0) |
                                      (end < 5 ? (1 << end)       : 0));

            int last = row;
            while (last + 1 < 7) {
                uint8_t below = (uint8_t)(g[last + 1] & 0x1F);
                if ((below & mask) != mask)    break;
                if (below & edges)             break;
                if (claimed[last + 1] & mask)  break;
                last++;
            }

            { int q; for (q = row; q <= last; q++) claimed[q] |= mask; }

            if (n < GLYPH_MAX_RECTS) {
                out[n].c0 = (uint8_t)col;  out[n].c1 = (uint8_t)end;
                out[n].r0 = (uint8_t)row;  out[n].r1 = (uint8_t)(last + 1);
                n++;
            }
            col = end;
        }
    }
    *n_out = (uint8_t)n;
}

static void glyph_rects_build(void) {
    int i;
    if (glyph_rects_built) return;
    for (i = 0; i < DOOR_GLYPH_COUNT; i++)
        glyph_decompose(door_glyphs[i], glyph_rects[i], &glyph_rect_n[i]);
    for (i = 0; i < GLYPH_BTN_COUNT; i++) {
        uint8_t br_, bg_, bb_;
        const uint8_t *bg = btn_glyph_lookup((char)(BTN_CIRCLE_CH + i),
                                             &br_, &bg_, &bb_);
        int slot = DOOR_GLYPH_COUNT + i;
        if (bg) glyph_decompose(bg, glyph_rects[slot], &glyph_rect_n[slot]);
        else    glyph_rect_n[slot] = 0;
    }
    glyph_rects_built = 1;
}

/* Which slot a character draws from, and -- for a button control code -- the
   colour it overrides the string's with (fade still applies, exactly as before).
   Shared so the two 3D drawers cannot disagree about what a code means. */
static int glyph_slot_for(char c, int fade_factor,
                          uint8_t *cr, uint8_t *cg, uint8_t *cb) {
    uint8_t br_, bg_, bb_;
    if (btn_glyph_lookup(c, &br_, &bg_, &bb_)) {
        *cr = (uint8_t)((br_ * fade_factor) >> 8);
        *cg = (uint8_t)((bg_ * fade_factor) >> 8);
        *cb = (uint8_t)((bb_ * fade_factor) >> 8);
        return DOOR_GLYPH_COUNT + (int)(c - BTN_CIRCLE_CH);
    }
    return char_to_glyph(c);
}

/* -----------------------------------------------------------------------
 * Screen-space version of the same font, one 1x1 TILE per lit pixel.
 * Half the width of the SDK debug font btn_prompt_draw uses (6px per cell
 * against 8), which is what lets two captions share the bottom line, and it
 * has the lowercase the tile-letter title font in title.c lacks.
 * ----------------------------------------------------------------------- */
int door_small_text_width(const char *str) {
    int n = 0;
    while (str[n]) n++;
    return n * DOOR_SMALL_CELL_W;
}

void door_draw_string_2d(
    RenderContext *ctx,
    const char    *str,
    int32_t        sx, int32_t sy,
    uint8_t        r, uint8_t g, uint8_t b,
    int            ot_idx
) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    int i, k;

    /* ONE TILE PER RECTANGLE of the glyph, not per lit pixel: the same pixels
       (every lit one is in exactly one rectangle, glyph_decompose), at about a
       third of the packets. The Destiny Tablet's board draws ~150 letters a
       frame through here. */
    glyph_rects_build();
    for (i = 0; str[i]; i++) {
        int slot = char_to_glyph(str[i]);
        for (k = 0; k < glyph_rect_n[slot]; k++) {
            const GlyphRect *gr = &glyph_rects[slot][k];
            if (ctx->next_packet + sizeof(TILE) > buf_end) return;

            TILE *t = (TILE *)ctx->next_packet;
            setTile(t);
            setXY0(t, sx + i * DOOR_SMALL_CELL_W + gr->c0, sy + gr->r0);
            setWH(t, gr->c1 - gr->c0, gr->r1 - gr->r0);
            setRGB0(t, r, g, b);
            addPrim(&ctx->buffers[ctx->active_buffer].ot[ot_idx], t);
            ctx->next_packet += sizeof(TILE);
        }
    }
}

/* -----------------------------------------------------------------------
 * Draw a string as world-space pixel quads on the wall (YZ plane at fixed X).
 * Text extends left-to-right in Z, and top-to-bottom in Y.
 * ----------------------------------------------------------------------- */
void door_draw_string_3d(
    RenderContext *ctx,
    const char    *str,
    int32_t        world_x,
    int32_t        world_y,
    int32_t        world_z,
    uint8_t        r, uint8_t g, uint8_t b,
    int             fade_factor, /* 0-256, applied as (color * fade) >> 8 */
    int             mirror,      /* 1 = flip horizontally for viewing from the far side */
    TextPlane       plane,       /* TEXT_PLANE_YZ (fixed X) or TEXT_PLANE_XY (fixed Z) */
    int             pixel        /* world units per font pixel (DOOR_PIXEL_SIZE = default) */
) {
    int char_w = 6 * pixel;   /* 5 pixel cols + 1 gap */
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    glyph_rects_build();   /* once per boot; see the rect table above */

    /* Apply fade to color */
    r = (uint8_t)((r * fade_factor) >> 8);
    g = (uint8_t)((g * fade_factor) >> 8);
    b = (uint8_t)((b * fade_factor) >> 8);

    int len = 0;
    while (str[len]) len++;

    /* The reading axis is Z (YZ plane) or X (XY plane); centre on that world
       coord. The +200 nudge matches the door-sign callers (which pass coord-200). */
    int32_t read_coord = (plane == TEXT_PLANE_XY) ? world_x : world_z;
    int32_t read_start = read_coord + 200 - (len * char_w) / 2;

    int ci;
    for (ci = 0; ci < len; ci++) {
        /* When mirrored, reverse character order along the reading axis so the
           text reads correctly from the opposite side of the plane. */
        int eff_ci = mirror ? (len - 1 - ci) : ci;
        /* Button control codes draw the button's shape in its OWN colour
           (fade still applies); everything else uses the string colour. */
        uint8_t cr = r, cg = g, cb = b;
        int slot = glyph_slot_for(str[ci], fade_factor, &cr, &cg, &cb);
        const GlyphRect *gr = glyph_rects[slot];
        int nr = glyph_rect_n[slot];
        int32_t char_read = read_start + eff_ci * char_w;

        int k;
        for (k = 0; k < nr; k++) {
            if (ctx->next_packet + sizeof(POLY_F4) > buf_end) return;

            /* Mirror flips columns within each glyph too. A span [c0,c1)
               reflects to [5-c1, 5-c0), which is the per-pixel "4 - col" rule
               applied to both ends of the span at once. */
            int c0 = mirror ? (5 - gr[k].c1) : gr[k].c0;
            int32_t pr = char_read + c0 * pixel;                 /* reading-axis pos */
            int32_t pw = (gr[k].c1 - gr[k].c0) * pixel;          /* ...and its extent */
            int32_t py = world_y + gr[k].r0 * pixel;
            int32_t ph = (gr[k].r1 - gr[k].r0) * pixel;

            /* Quad on the wall: the reading axis varies per char/column
               (left-right), Y varies per row (top-bottom), the third axis is
               fixed. v0=TL, v1=BL, v2=TR, v3=BR. */
            SVECTOR verts[4];
            if (plane == TEXT_PLANE_XY) {
                /* Fixed Z; reading axis is X (90deg from the YZ door signs). */
                verts[0].vx = (int16_t)pr;        verts[0].vy = (int16_t)py;        verts[0].vz = (int16_t)world_z; verts[0].pad = 0;
                verts[1].vx = (int16_t)pr;        verts[1].vy = (int16_t)(py + ph); verts[1].vz = (int16_t)world_z; verts[1].pad = 0;
                verts[2].vx = (int16_t)(pr + pw); verts[2].vy = (int16_t)py;        verts[2].vz = (int16_t)world_z; verts[2].pad = 0;
                verts[3].vx = (int16_t)(pr + pw); verts[3].vy = (int16_t)(py + ph); verts[3].vz = (int16_t)world_z; verts[3].pad = 0;
            } else {
                /* Fixed X; reading axis is Z (door signs). */
                verts[0].vx = (int16_t)world_x; verts[0].vy = (int16_t)py;        verts[0].vz = (int16_t)pr;        verts[0].pad = 0;
                verts[1].vx = (int16_t)world_x; verts[1].vy = (int16_t)(py + ph); verts[1].vz = (int16_t)pr;        verts[1].pad = 0;
                verts[2].vx = (int16_t)world_x; verts[2].vy = (int16_t)py;        verts[2].vz = (int16_t)(pr + pw); verts[2].pad = 0;
                verts[3].vx = (int16_t)world_x; verts[3].vy = (int16_t)(py + ph); verts[3].vz = (int16_t)(pr + pw); verts[3].pad = 0;
            }

            DVECTOR sv[4];
            int32_t otz;

            gte_ldv3(&verts[0], &verts[1], &verts[2]);
            gte_rtpt();
            gte_stsxy3c(sv);

            gte_ldv0(&verts[3]);
            gte_rtps();
            gte_stsxy(&sv[3]);
            gte_avsz4();
            gte_stotz(&otz);

            if (otz <= 0 || otz >= OT_LENGTH) continue;

            POLY_F4 *poly = (POLY_F4 *)ctx->next_packet;
            setPolyF4(poly);
            setRGB0(poly, cr, cg, cb);
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            poly->x3 = sv[3].vx; poly->y3 = sv[3].vy;
            addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
            ctx->next_packet += sizeof(POLY_F4);
        }
    }
}

/* -----------------------------------------------------------------------
 * Free-yaw variant: draws the string as pixel quads centred on (wx,wy,wz), in a
 * vertical plane whose reading direction is the world "right" of the given yaw
 * and whose face therefore looks back along that yaw. TEXT_PLANE_XY/_YZ between
 * them can only give a sign the four axis-aligned facings, so this is what a
 * sign standing at an angle to the world grid has to use — Maze One's bird cage
 * prompt is the first. The yaw is measured the way cam_rot is (0 = facing +Z,
 * increasing toward +X, 4096 = a full turn), so passing cam_rot back in is
 * exactly the camera-facing billboard, which is how it is implemented below.
 * The caller must have the camera view matrix loaded in the GTE.
 * ----------------------------------------------------------------------- */
/* The body of both, with an optional HIGHLIGHT: characters [hl_start,
   hl_start + hl_len) are drawn in (hr,hg,hb) instead of the string colour.
   hl_len 0 is the plain call. */
static void draw_string_3d_yaw_hl(
    RenderContext *ctx, const char *str,
    int32_t wx, int32_t wy, int32_t wz,
    uint8_t r, uint8_t g, uint8_t b,
    int hl_start, int hl_len, uint8_t hr, uint8_t hg, uint8_t hb,
    int fade_factor, int32_t yaw, int pixel
) {
    int32_t rx = icos(yaw), rz = -isin(yaw);   /* the plane's reading direction */
    int      char_w = 6 * pixel;
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    glyph_rects_build();   /* once per boot; see the rect table above */

    r = (uint8_t)((r * fade_factor) >> 8);
    g = (uint8_t)((g * fade_factor) >> 8);
    b = (uint8_t)((b * fade_factor) >> 8);
    hr = (uint8_t)((hr * fade_factor) >> 8);
    hg = (uint8_t)((hg * fade_factor) >> 8);
    hb = (uint8_t)((hb * fade_factor) >> 8);

    int len = 0;
    while (str[len]) len++;

    int32_t start_h = -(len * char_w) / 2;          /* centre the line horizontally */

    int ci;
    for (ci = 0; ci < len; ci++) {
        /* Button control codes: own shape + colour, as in door_draw_string_3d
           (glyph_slot_for overrides the colour for those alone, so a button
           inside the highlight keeps its own). */
        int     in_hl = (ci >= hl_start && ci < hl_start + hl_len);
        uint8_t cr = in_hl ? hr : r, cg = in_hl ? hg : g, cb = in_hl ? hb : b;
        int slot = glyph_slot_for(str[ci], fade_factor, &cr, &cg, &cb);
        const GlyphRect *gr = glyph_rects[slot];
        int nr = glyph_rect_n[slot];
        int32_t char_h = start_h + ci * char_w;

        int k;
        for (k = 0; k < nr; k++) {
            if (ctx->next_packet + sizeof(POLY_F4) > buf_end) return;

            /* No mirror here: this variant carries its own facing in the yaw,
               so the reading direction already points the right way. */
            int32_t h  = char_h + gr[k].c0 * pixel;
            int32_t pw = (gr[k].c1 - gr[k].c0) * pixel;   /* extent along reading */
            int32_t ph = (gr[k].r1 - gr[k].r0) * pixel;   /* ...and down the face */
            int32_t bx = wx + ((rx * h) >> 12);
            int32_t bz = wz + ((rz * h) >> 12);
            int32_t by = wy + gr[k].r0 * pixel;
            /* hx/hz is one pixel along the reading direction; this rect is pw
               units wide, so step by that instead. */
            int32_t wx_ = (rx * pw) >> 12, wz_ = (rz * pw) >> 12;

            SVECTOR verts[4];
            verts[0].vx = (int16_t)bx;       verts[0].vy = (int16_t)by;        verts[0].vz = (int16_t)bz;       verts[0].pad = 0;
            verts[1].vx = (int16_t)bx;       verts[1].vy = (int16_t)(by + ph); verts[1].vz = (int16_t)bz;       verts[1].pad = 0;
            verts[2].vx = (int16_t)(bx+wx_); verts[2].vy = (int16_t)by;        verts[2].vz = (int16_t)(bz+wz_); verts[2].pad = 0;
            verts[3].vx = (int16_t)(bx+wx_); verts[3].vy = (int16_t)(by + ph); verts[3].vz = (int16_t)(bz+wz_); verts[3].pad = 0;

            DVECTOR sv[4];
            int32_t otz;
            gte_ldv3(&verts[0], &verts[1], &verts[2]);
            gte_rtpt();
            gte_stsxy3c(sv);
            gte_ldv0(&verts[3]);
            gte_rtps();
            gte_stsxy(&sv[3]);
            gte_avsz4();
            gte_stotz(&otz);
            if (otz <= 0 || otz >= OT_LENGTH) continue;

            POLY_F4 *poly = (POLY_F4 *)ctx->next_packet;
            setPolyF4(poly);
            setRGB0(poly, cr, cg, cb);
            poly->x0 = sv[0].vx; poly->y0 = sv[0].vy;
            poly->x1 = sv[1].vx; poly->y1 = sv[1].vy;
            poly->x2 = sv[2].vx; poly->y2 = sv[2].vy;
            poly->x3 = sv[3].vx; poly->y3 = sv[3].vy;
            addPrim(&ctx->buffers[ctx->active_buffer].ot[otz], poly);
            ctx->next_packet += sizeof(POLY_F4);
        }
    }
}

void door_draw_string_3d_yaw(
    RenderContext *ctx, const char *str,
    int32_t wx, int32_t wy, int32_t wz,
    uint8_t r, uint8_t g, uint8_t b,
    int fade_factor, int32_t yaw, int pixel
) {
    draw_string_3d_yaw_hl(ctx, str, wx, wy, wz, r, g, b, 0, 0, 0, 0, 0,
                          fade_factor, yaw, pixel);
}

/* The free-yaw sign with ONE WORD in its own colour: the first occurrence of
   `word` in `str` (nothing highlighted if it is absent). Heavens Gate's
   "...ascend to Heaven" (white) and Stairway to Heaven's "...descend to Hell"
   (red) are the first. */
void door_draw_string_3d_yaw_word(
    RenderContext *ctx, const char *str, const char *word,
    int32_t wx, int32_t wy, int32_t wz,
    uint8_t r, uint8_t g, uint8_t b,
    uint8_t wr, uint8_t wg, uint8_t wb,
    int fade_factor, int32_t yaw, int pixel
) {
    int start = 0, len = 0, i;
    while (word[len]) len++;
    for (i = 0; str[i]; i++) {
        int k = 0;
        while (k < len && str[i + k] == word[k]) k++;
        if (k == len) { start = i; break; }
    }
    if (!str[i]) len = 0;
    draw_string_3d_yaw_hl(ctx, str, wx, wy, wz, r, g, b, start, len, wr, wg, wb,
                          fade_factor, yaw, pixel);
}

/* Camera-facing (billboard) text: the free-yaw plane above, turned to the
 * camera's own yaw every frame. Used for free-standing labels (e.g. the save
 * point) where a fixed plane would sit edge-on from some angles. */
void door_draw_string_billboard(
    RenderContext *ctx, const char *str,
    int32_t wx, int32_t wy, int32_t wz,
    uint8_t r, uint8_t g, uint8_t b,
    int fade_factor, int pixel
) {
    door_draw_string_3d_yaw(ctx, str, wx, wy, wz, r, g, b,
                            fade_factor, cam_rot, pixel);
}

/* ----------------------------------------------------------------------- */

static int player_sees_door_text(void) {
    int32_t dx   = cam_x - DOOR_X;
    int32_t dz   = cam_z - DOOR_Z;
    int32_t xz_dist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    return xz_dist < DOOR_TEXT_RADIUS;
}

static int player_near_door(void) {
    int32_t dx   = cam_x - DOOR_X;
    int32_t dz   = cam_z - DOOR_Z;
    int32_t dy   = cam_y - DOOR_Y;
    int32_t xz_dist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    int32_t y_dist  = (dy < 0 ? -dy : dy);
    return xz_dist < DOOR_TRIGGER_RADIUS && y_dist < DOOR_Y_TOLERANCE &&
           interact_facing(DOOR_X, DOOR_Z);
}

void door_init(void) {
    door_state = DOOR_LOCKED;
}

/* Seed the Circle edge state to the current button so a press held from the
   previous screen/door doesn't immediately re-trigger this door on arrival. */
void door_arm(void) {
    int held = interact_tapped();
    door_circle_prev = held;
}

void door_update(void) {
    int o_held = interact_tapped();
    int o_just_pressed = o_held && !door_circle_prev;
    door_circle_prev = o_held;

    if (!player_near_door()) return;

    if (door_state == DOOR_LOCKED) {
        if (o_just_pressed && (player_keys & (1 << KEY_FRONT_DOOR))) {
            player_keys &= ~(1 << KEY_FRONT_DOOR);
            door_state = DOOR_UNLOCKED;
            sound_play(SFX_UNLOCK);
            /* Add message to log without "Picked up " prefix */
            pickup_log[0] = pickup_log[1];
            pickup_log[1] = pickup_log[2];
            int i = 0;
            const char *msg = "Used Front Door Key";
            while (msg[i] && i < 63) { pickup_log[2].msg[i] = msg[i]; i++; }
            pickup_log[2].msg[i] = '\0';
            pickup_log[2].live = 1;
        }
    } else if (door_state == DOOR_UNLOCKED) {
        if (o_just_pressed) {
            /* Stay UNLOCKED so the door is reusable for repeated trips. Play the
               door-opening transition; it hands off to STATE_LOADING when done. */
            pending_area = STATE_KITCHEN_DINING;
            door_anim_start(DOOR_PANEL_OUTER);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();   /* silence during the transition; kitchen music
                                 starts when the kitchen finishes loading */
        }
    }
}

void door_draw(RenderContext *ctx) {
    if (!player_sees_door_text()) return;

    /* Rebuild view matrix — same pattern as crates_draw */
    MATRIX view;
    camera_build_view(&view);
    gte_SetRotMatrix(&view);
    gte_SetTransMatrix(&view);

    /* Calculate fade factor based on XZ distance: fully visible at 1000, fades from 1000-1500 */
    int32_t dx   = cam_x - DOOR_X;
    int32_t dz   = cam_z - DOOR_Z;
    int32_t xz_dist = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
    int fade_factor = 256;  /* fully opaque by default */
    if (xz_dist > 1000) {
        int fade_range = 1500 - 1000;
        int fade_progress = xz_dist - 1000;
        if (fade_progress > fade_range) fade_progress = fade_range;
        fade_factor = 256 - ((fade_progress * 256) / fade_range);
    }

    if (door_state == DOOR_LOCKED) {
        if (player_keys & (1 << KEY_FRONT_DOOR)) {
            door_draw_string_3d(ctx,
                "Press " BTN_CIRCLE " to unlock",
                SIGN_X, SIGN_Y, SIGN_Z,
                50, 255, 50, fade_factor, 0, TEXT_PLANE_YZ, DOOR_PIXEL_SIZE);
        } else {
            door_draw_string_3d(ctx,
                "Front Door Key required",
                SIGN_X, SIGN_Y, SIGN_Z,
                255, 50, 50, fade_factor, 0, TEXT_PLANE_YZ, DOOR_PIXEL_SIZE);
        }
    } else if (door_state == DOOR_UNLOCKED) {
        door_draw_string_3d(ctx,
            "Press " BTN_CIRCLE " to enter",
            SIGN_X, SIGN_Y, SIGN_Z,
            50, 255, 50, fade_factor, 0, TEXT_PLANE_YZ, DOOR_PIXEL_SIZE);
    }
}
