#include <stdint.h>
#include <psxgpu.h>
#include <psxpad.h>
#include "render.h"
#include "intro.h"
#include "title.h"
#include "cdaudio.h"
#include "sound.h"
#include "btn_glyph.h"

/* ============================================================================
   OPENING SEQUENCE
   ============================================================================
   Runs between "NEW GAME" on the title screen and the opening video. One frame
   counter, `t`:

     t = 0                 the title's menu text has already vanished (main.c
                           simply stops calling draw_title), leaving the title
                           over the purple background. The screen flashes white
                           and the Order of Ninurta line plays
     .. F_VOICE            the title sits under the burning-off flash while the
                           line plays out
     .. F_TITLE_FADE       the title and background fade together to black
     T_END                 done -> main.c plays \FMV\INTRO.STR (src/fmv.h), then
                           the Delivery Area

   The story itself - text, seal, mansion, music, voices - is the video: see
   tools/FMV_NOTES.txt. START here skips the lot, video included.

   THE BACKGROUND IS THE FRAMEBUFFER CLEAR COLOUR, not a drawn tile (same as the
   title screen - see title.h). intro_draw writes it into both draw_envs every
   frame, which is what makes the 3-second title fade possible at all.

   TEXT (for the credits and Descent to Hell) is drawn as 1x1..5x1 TILEs from the
   5x7 bitmaps below, one primitive per horizontal run of lit pixels. That is the
   only way to get a smooth fade: the SDK's font streams (FntPrint/FntSort) draw at
   a fixed brightness with no per-primitive colour, so they cannot be faded at all. */

/* ------------------------------------------------------------------- timing */
#define F_FLASH_OPAQUE     4   /* frames of PURE white - the pop                */
#define F_FLASH_DECAY     26   /* frames the wash burns off over                */
#define F_VOICE          300   /* 5.0s: the Ninurta line (4.82s) plays out over
                                  the held title                                */
#define F_TITLE_FADE     180   /* 3.0s title + background -> black              */
#define SKIP_ARM         120   /* 2.0s before Start is allowed to skip          */

#define T_FADE (F_VOICE)                       /* when the title starts to go   */
#define T_END  (T_FADE + F_TITLE_FADE + 2)     /* two frames of black, one in each
                                                  framebuffer                   */

/* ------------------------------------------------------------------- layout */
#define TEXT_R           235   /* full-brightness text colour (bone white)      */
#define TEXT_G           230
#define TEXT_B           215

#define GLYPH_W            5
#define GLYPH_H            7
#define ADV_LETTER         6   /* 5px cell + 1px gap                            */
#define ADV_SPACE          4   /* narrower than a letter: the longest line only
                                  fits inside 320px because of this             */
#define ADV_DOT            3   /* so "..." reads as an ellipsis, not three stops */
#define OT_FLASH           0   /* drawn last, over the logo (title.c: index 1)  */

/* ------------------------------------------------------------ the 5x7 font */
/* One byte per row, top row first, bit 0 = leftmost column (same convention as
   src/btn_glyph.c's button glyphs). Uppercase only, plus the two punctuation
   marks the script uses; anything else renders as a blank cell. */
static const uint8_t FONT[26][GLYPH_H] = {
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, /* A */
    {0x0F,0x11,0x11,0x0F,0x11,0x11,0x0F}, /* B */
    {0x0E,0x11,0x01,0x01,0x01,0x11,0x0E}, /* C */
    {0x0F,0x11,0x11,0x11,0x11,0x11,0x0F}, /* D */
    {0x1F,0x01,0x01,0x0F,0x01,0x01,0x1F}, /* E */
    {0x1F,0x01,0x01,0x0F,0x01,0x01,0x01}, /* F */
    {0x0E,0x11,0x01,0x1D,0x11,0x11,0x0E}, /* G */
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, /* H */
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x1F}, /* I */
    {0x1C,0x08,0x08,0x08,0x08,0x09,0x06}, /* J */
    {0x11,0x09,0x05,0x03,0x05,0x09,0x11}, /* K */
    {0x01,0x01,0x01,0x01,0x01,0x01,0x1F}, /* L */
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, /* M */
    {0x11,0x13,0x15,0x19,0x11,0x11,0x11}, /* N */
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, /* O */
    {0x0F,0x11,0x11,0x0F,0x01,0x01,0x01}, /* P */
    {0x0E,0x11,0x11,0x11,0x15,0x09,0x16}, /* Q */
    {0x0F,0x11,0x11,0x0F,0x05,0x09,0x11}, /* R */
    {0x1E,0x01,0x01,0x0E,0x10,0x10,0x0F}, /* S */
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, /* T */
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, /* U */
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, /* V */
    {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, /* W */
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, /* X */
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, /* Y */
    {0x1F,0x10,0x08,0x04,0x02,0x01,0x1F}, /* Z */
};

static const uint8_t GLYPH_COMMA[GLYPH_H] = {0,0,0,0,0x04,0x04,0x02};
static const uint8_t GLYPH_DOT[GLYPH_H]   = {0,0,0,0,0,0x01,0x01};
/* The rest of the punctuation is the end credits' (src/credits.c); the opening
   sequence itself uses none of it. Same convention: bit 0 is the left column. */
static const uint8_t GLYPH_AT[GLYPH_H]    = {0x0E,0x11,0x1D,0x15,0x1D,0x01,0x0E};
static const uint8_t GLYPH_APOS[GLYPH_H]  = {0x04,0x04,0x02,0,0,0,0};
static const uint8_t GLYPH_BANG[GLYPH_H]  = {0x04,0x04,0x04,0x04,0x04,0,0x04};
static const uint8_t GLYPH_ASK[GLYPH_H]   = {0x0E,0x11,0x10,0x08,0x04,0,0x04};
static const uint8_t GLYPH_SLASH[GLYPH_H] = {0x10,0x10,0x08,0x04,0x02,0x01,0x01};
static const uint8_t GLYPH_OPEN[GLYPH_H]  = {0x08,0x04,0x02,0x02,0x02,0x04,0x08};
static const uint8_t GLYPH_CLOSE[GLYPH_H] = {0x02,0x04,0x08,0x08,0x08,0x04,0x02};
static const uint8_t GLYPH_DASH[GLYPH_H]  = {0,0,0,0x0E,0,0,0};
static const uint8_t GLYPH_COLON[GLYPH_H] = {0,0x04,0x04,0,0x04,0x04,0};
static const uint8_t GLYPH_UNDER[GLYPH_H] = {0,0,0,0,0,0,0x1F};

/* Digits. Same 5x7 cell, same convention: bit 0 is the left column. */
static const uint8_t DIGITS[10][GLYPH_H] = {
    {0x0E,0x11,0x19,0x15,0x13,0x11,0x0E}, /* 0 */
    {0x04,0x06,0x04,0x04,0x04,0x04,0x0E}, /* 1 */
    {0x0E,0x11,0x10,0x08,0x04,0x02,0x1F}, /* 2 */
    {0x1F,0x08,0x04,0x08,0x10,0x11,0x0E}, /* 3 */
    {0x08,0x0C,0x0A,0x09,0x1F,0x08,0x08}, /* 4 */
    {0x1F,0x01,0x0F,0x10,0x10,0x11,0x0E}, /* 5 */
    {0x0C,0x02,0x01,0x0F,0x11,0x11,0x0E}, /* 6 */
    {0x1F,0x10,0x08,0x04,0x02,0x02,0x02}, /* 7 */
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, /* 8 */
    {0x0E,0x11,0x11,0x1E,0x10,0x08,0x06}, /* 9 */
};

static const uint8_t *glyph_for(char c) {
    if (c >= 'A' && c <= 'Z') return FONT[c - 'A'];
    if (c >= '0' && c <= '9') return DIGITS[c - '0'];
    if (c == ',')             return GLYPH_COMMA;
    if (c == '.')             return GLYPH_DOT;
    if (c == '@')             return GLYPH_AT;
    if (c == '\'')            return GLYPH_APOS;
    if (c == '!')             return GLYPH_BANG;
    if (c == '?')             return GLYPH_ASK;
    if (c == '/')             return GLYPH_SLASH;
    if (c == '(')             return GLYPH_OPEN;
    if (c == ')')             return GLYPH_CLOSE;
    if (c == '-')             return GLYPH_DASH;
    if (c == ':')             return GLYPH_COLON;
    if (c == '_')             return GLYPH_UNDER;
    if (c >= BTN_CIRCLE_CH && c <= BTN_TRIANGLE_CH) {
        uint8_t r, g, b;       /* the caller colours it (btn_glyph.h) */
        return btn_glyph_lookup(c, &r, &g, &b);
    }
    return 0;                  /* space, and anything unmapped */
}

static int advance_for(char c) {
    if (c == ' ')  return ADV_SPACE;
    if (c == '.')  return ADV_DOT;
    if (c == '\'') return ADV_DOT + 1;   /* narrow, but not as tight as a stop */
    if (c == '!')  return ADV_SPACE;
    return ADV_LETTER;
}

/* ------------------------------------------------------------------- state */
static int32_t  t          = 0;
static int      active     = 0;
static int      skipped    = 0;
static uint16_t prev_held  = 0;   /* pad edge state for the Start skip */

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

/* ------------------------------------------------------------ state machine */
void intro_start(void) {
    t         = 0;
    active    = 1;
    skipped   = 0;
    prev_held = 0xFFFF;   /* whatever is held on the first frame is not an edge */

    /* The voice lives in a bank of its own. This is normally a no-op — the
       title screen already holds SND_BANK_INTRO, loaded at startup by
       sound_init and put back by main.c whenever the game returns to the title
       — so the flash lands on the frame the button is pressed rather than
       behind a quarter-second of drive time. It is called anyway so the voice
       cannot be silently missing if some future path reaches the title with
       another bank in. */
    sound_bank_select(SND_BANK_INTRO);
    sound_play(SFX_NINURTA);
}

/* End the sequence: cut the voice, which on a skip is still mid-sentence, and leave
   the drive silent for the read that comes next. */
static void intro_end(void) {
    sound_stop(SFX_NINURTA);
    cdaudio_stop();
    active = 0;
    t      = T_END;
}

void intro_update(void) {
    if (!active) return;
    t++;

    /* Start skips, but only once the title fade has had its two seconds — long
       enough that a player still holding the pad from the menu cannot lose the
       opening by accident. */
    if (pad_buff_len[0]) {
        PadResponse *pad = (PadResponse *)pad_buff[0];
        uint16_t held    = ~pad->btn;
        uint16_t pressed = held & ~prev_held;
        prev_held        = held;
        if (t >= SKIP_ARM && (pressed & PAD_START)) {
            skipped = 1;
            intro_end();
            return;
        }
    }

    if (t >= T_END) intro_end();
}

int intro_finished(void) {
    if (!active && t >= T_END) {
        t = T_END + 1;   /* report finished exactly once */
        return 1;
    }
    return 0;
}

int intro_skipped(void) { return skipped; }

/* ------------------------------------------------------------------ drawing */
static void tile_run(RenderContext *ctx, int x, int y, int w, int h,
                     uint8_t r, uint8_t g, uint8_t b, int ot, int semi) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(TILE) > buf_end) return;
    TILE *tl = (TILE *)ctx->next_packet;
    setTile(tl);
    if (semi) setSemiTrans(tl, 1);
    setXY0(tl, x, y);
    setWH(tl, w, h);
    setRGB0(tl, r, g, b);
    addPrim(&ctx->buffers[ctx->active_buffer].ot[ot], tl);
    ctx->next_packet += sizeof(TILE);
}

int intro_text_width(const char *s) {
    int w = 0;
    while (*s) w += advance_for(*s++);
    return w ? w - 1 : 0;   /* the trailing 1px inter-letter gap is not width */
}

/* One line, horizontally centred, at brightness `level` (0-255), into OT bucket
   `ot`. Each glyph row is emitted as horizontal RUNS of lit pixels rather than
   one TILE per pixel, which roughly halves the primitive count for a screenful
   of text.

   PUBLIC because the end credits (src/credits.c) fade text on in exactly
   the same way and for the same reason the opening sequence does: the SDK's font
   streams draw at a fixed brightness, so they cannot be faded at all. */
void intro_text_draw(RenderContext *ctx, const char *s, int y, int level, int ot) {
    if (level <= 0) return;
    intro_text_draw_at(ctx, s, (SCREEN_XRES - intro_text_width(s)) / 2, y,
                       (uint8_t)(TEXT_R * level / 255),
                       (uint8_t)(TEXT_G * level / 255),
                       (uint8_t)(TEXT_B * level / 255), ot, 0);
}

/* The same glyphs at a stated left edge and colour. `semi` sets the semi-trans
   bit on every run, which with an ADDITIVE DR_TPAGE (ABR=1) sorted after them
   in the same OT slot is a true fade over any picture - the caller owns that
   DR_TPAGE, because it owns the slot. Added for Descent to Hell's lines
   (src/descent_to_hell.c), which sit at the screen's edges and corners. */
void intro_text_draw_at(RenderContext *ctx, const char *s, int x, int y,
                        uint8_t r, uint8_t g, uint8_t b, int ot, int semi) {
    intro_text_draw_scaled(ctx, s, x, y, 1, r, g, b, ot, semi);
}

/* ...and at `scale` times the size, for the credits' headings. */
void intro_text_draw_scaled(RenderContext *ctx, const char *s, int x, int y, int scale,
                            uint8_t r, uint8_t g, uint8_t b, int ot, int semi) {
    for (; *s; s++) {
        const uint8_t *gl = glyph_for(*s);
        if (gl) {
            int row;
            for (row = 0; row < GLYPH_H; row++) {
                uint8_t bits = gl[row];
                int col = 0;
                while (col < GLYPH_W) {
                    if (!(bits & (1 << col))) { col++; continue; }
                    int start = col;
                    while (col < GLYPH_W && (bits & (1 << col))) col++;
                    tile_run(ctx, x + start * scale, y + row * scale,
                             (col - start) * scale, scale, r, g, b, ot, semi);
                }
            }
        }
        x += advance_for(*s) * scale;
    }
}

void intro_draw(RenderContext *ctx) {
    /* Background: the title's purple for the first three seconds, easing to
       black, and black for the rest. Written into BOTH draw_envs because either
       may be the next one drawn into. */
    {
        /* Full purple until T_FADE (the title is simply held while the voice
           plays), then down to black over F_TITLE_FADE. */
        int32_t ft = t - T_FADE;
        int32_t k  = (ft < 0)             ? F_TITLE_FADE
                   : (ft < F_TITLE_FADE)  ? F_TITLE_FADE - ft
                                          : 0;
        uint8_t r = (uint8_t)(TITLE_BG_R * k / F_TITLE_FADE);
        uint8_t g = (uint8_t)(TITLE_BG_G * k / F_TITLE_FADE);
        uint8_t b = (uint8_t)(TITLE_BG_B * k / F_TITLE_FADE);
        setRGB0(&ctx->buffers[0].draw_env, r, g, b);
        setRGB0(&ctx->buffers[1].draw_env, r, g, b);

        /* The logo fades with it, by the same fraction (see title_draw_logo). */
        if (ft < F_TITLE_FADE)
            title_draw_logo(ctx, (int)(TITLE_LOGO_FULL * k / F_TITLE_FADE));
    }

    /* The opening white flash, over everything. Modelled on the Grave-olver's
       muzzle flash (src/graveolver.c): a semi-transparent wash whose TILE is
       added BEFORE the DR_TPAGE that selects 50% blending, because the OT node
       is LIFO and the GPU must see the blend mode first. The difference is the
       front end — four frames of OPAQUE white, so it reads as a camera flash
       rather than a haze, before the wash burns off underneath it. */
    if (t <= F_FLASH_OPAQUE + F_FLASH_DECAY) {
        uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
        int opaque = (t <= F_FLASH_OPAQUE);
        int32_t v  = 255;
        if (!opaque) {
            v = 255 - (t - F_FLASH_OPAQUE) * 255 / F_FLASH_DECAY;
            if (v < 0) v = 0;
        }
        if (v > 0 && ctx->next_packet + sizeof(TILE) <= buf_end) {
            TILE *tl = (TILE *)ctx->next_packet;
            setTile(tl);
            if (!opaque) setSemiTrans(tl, 1);
            setRGB0(tl, (uint8_t)v, (uint8_t)v, (uint8_t)v);
            setXY0(tl, 0, 0);
            setWH(tl, SCREEN_XRES, SCREEN_YRES);
            addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_FLASH], tl);
            ctx->next_packet += sizeof(TILE);
        }
        if (!opaque && ctx->next_packet + sizeof(DR_TPAGE) <= buf_end) {
            DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;
            setDrawTPage(dp, 0, 0, getTPage(0, 0, 0, 0));   /* abr 0 = 50% */
            addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_FLASH], dp);
            ctx->next_packet += sizeof(DR_TPAGE);
        }
    }
}
