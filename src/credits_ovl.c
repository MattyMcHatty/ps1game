#include <stdint.h>
#include <stddef.h>
#include <psxgpu.h>
#include <psxpad.h>
#include "render.h"
#include "title.h"        /* TITLE_BG_*, the background throughout */
#include "intro.h"        /* the 5x7 font */
#include "btn_glyph.h"
#include "cdaudio.h"
#include "sound.h"
#include "texmgr.h"
#include "save_menu.h"
#include "credits.h"
#include "credits_ovl.h"

/* The end credits. See credits.h for the beats. */

/* ------------------------------------------------------------------- timing */
#define CR_T_FADE      240   /* the room -> the title's purple                   */
#define CR_T_WAIT      180   /* 3 s of silence, in vblanks: the load is inside it */
#define CR_SCROLL_DIV    2   /* vblanks a pixel                                  */
#define CR_T_HOLD      240   /* the Electric Reload logo, still                  */
#define CR_T_OUT       180   /* it and the music, out                            */
#define CR_T_PAGE       30   /* a page in, and out again                         */

/* ------------------------------------------------------------------- layout */
/* Brightness runs 0..FULL, from the background's colour to the thing's own. The
   credits come in over the band above the bottom of the screen, a step a row. */
#define CR_FULL         32
#define CR_BAND_BOT    228
#define CR_BAND_TOP    (CR_BAND_BOT - CR_FULL)

#define CR_LOGO_H      144
#define CR_ER_H        128
#define CR_ER_REST    ((SCREEN_YRES - CR_ER_H) / 2)

/* Nothing else is drawn in this state but the save menu, which owns 0..15. */
#define CR_OT_WASH       1
#define CR_OT          100
#define CR_OT_TWIN     200

typedef struct { uint8_t r, g, b; } Rgb;
static const Rgb BONE = { 235, 230, 215 };
static const Rgb DIM  = { 160, 140, 190 };
static const Rgb GOLD = { 240, 200,  90 };

/* ---- TEXTURES ---------------------------------------------------------------
   The bank is TEXBANK_CREDITS and its files are in \TEXCRED\. The two logos are the
   title's and the boot splash's own TIMs, at the size and place those draw them from.

   THE CREDITS' VRAM. No room is loaded and none is coming back, so every page that
   rooms fill on entry is free here - and only those are, because what is loaded
   once at boot is not put back:
     x[512,576) y[0,128), x[64,128) y[484,500)   the title logo, as on the title
     x[672,704) y[128,256)                       the Electric Reload logo
     x[640,896) y[0,32)                          the title logo's fade palettes
     x[640,672) y[32,64)                         the other two's
     x[672,688) y32, x[704,720) y[64,128)        the Atomic Rounds
     FREE: the rest of x[640,896) y[32,128), and x[320,448) y[256,384)

   A PICTURE FADES BY ITS PALETTE. Dimming one would take it to black, not to the
   purple, so each has CR_FULL palettes, one a row, from the background's colour to
   its own; a strip of picture is drawn through whichever its height on the screen
   asks for. They are built from the TIM's own as it loads.

   TO ADD ONE: the TIM in disc.xml's TEXCRED, a row in TEX and its name in credits.c. */
static const struct {
    uint8_t u, v;            /* where it is in its page                  */
    int16_t w, h;
    int16_t pal_x, pal_y;    /* its first fade palette                   */
    int16_t colours;         /* 0: it shares the one before it's         */
} TEX[T_COUNT] = {
    {   0,   0, 128, 128, 640,  0, 256 },
    {   0, 228, 128,  16, 640,  0,   0 },
    { 128, 128, 128, 128, 640, 32,  16 },
    {   0,  64,  64,  64, 656, 32,  16 },
};
/* ---- THE CREDITS ------------------------------------------------------------
   `gap` is the space above. The font is capitals only. */
enum { R_TEXT, R_BY, R_HEAD, R_LOGO, R_ER };
typedef struct { uint8_t kind, gap; const char *s; } Row;

#define SONG(name, by) { R_TEXT, 18, name }, { R_BY, 5, by }

static const Row ROWS[] = {
    { R_TEXT,  0, "CONGRATULATIONS ON COMPLETING" },
    { R_LOGO, 16, 0 },
    { R_HEAD, 48, "CREDITS" },
    { R_TEXT, 24, "CREATED BY MATTHEW ARTHUR / @ELECTRICRELOAD" },
    { R_HEAD, 48, "MUSIC" },
    { R_TEXT, 24, "AMBIENT DARK MUSIC" },
    { R_BY,    5, "BY YURASOOP" },
    SONG("DARK SUSPENSE THRILLER",            "BY ALEX MORGAN"),
    SONG("EERIE HORROR CINEMATIC BACKGROUND", "BY UNIVERSFIELD"),
    SONG("MINIMAL PIANO UNDERSCORE",          "BY FARRAN_EZ"),
    { R_TEXT, 18, "THE VAMPIRE'S MONSTER (MENU GAMES)" },
    SONG("EERIE AMBIENT 10",                  "BY ARTIFYSTUDIO"),
    SONG("CREEPY",                            "BY LEBERCH"),
    SONG("HORROR CREEPY",                     "BY LEBERCH"),
    SONG("DARK SYNTHWAVE",                    "BY KULAKOVKA"),
    SONG("CINEMATIC HEAVEN",                  "BY MEGIS MUSIC"),
    SONG("THE FINAL HOUR",                    "BY JOHNNYBACON156"),
    SONG("THE UNMADE",                        "BY U_WB2932WT65"),
    { R_HEAD, 64, "THANKS FOR PLAYING!" },
    { R_ER,   20, 0 },                        /* LAST: the scroll stops on it */
};
#define ROW_COUNT ((int)(sizeof ROWS / sizeof ROWS[0]))

static int row_h(int kind) {
    return kind == R_LOGO ? CR_LOGO_H : kind == R_ER ? CR_ER_H
         : kind == R_HEAD ? 14 : 7;
}

/* ---- THE PAGES --------------------------------------------------------------- */
enum { P_UNLOCK, P_FAILED, P_SAVE, P_SURE, P_CARD, P_TITLE };
typedef struct { int16_t y; uint8_t kind; const char *s; } Line;

#define CONTINUE { 212, R_BY, "PRESS " BTN_CIRCLE " TO CONTINUE" }

#define ATOMIC_Y 72
static const Line UNLOCK[] = {
    {  20, R_HEAD, "CONGRATULATIONS" },
    {  42, R_TEXT, "YOU HAVE UNLOCKED ATOMIC ROUNDS" },
    {  54, R_TEXT, "FOR THE GRAVEOLVER" },
    { 146, R_TEXT, "SAVE YOUR GAME AND START NEW GAME PLUS" },
    { 158, R_TEXT, "TO USE THEM." },
    { 170, R_TEXT, "TRADE 6 STANDARD ROUNDS FOR 1 ATOMIC ROUND" },
    { 182, R_TEXT, "AT THE SAVE POINT." },
    { 194, R_TEXT, "KILL ANY MONSTER IN 1 HIT!" },
    CONTINUE, { 0, 0, 0 }
};
static const Line FAILED[] = {
    {  62, R_TEXT, "YOU FAILED TO SAVE THE WORLD." },
    {  86, R_TEXT, "TO SAVE THE WORLD FROM ANZU'S WRATH" },
    {  98, R_TEXT, "SEEK AND DEFEAT THE THREE HEROES." },
    { 122, R_HEAD, "ADAPA, HADAD AND GULA." },
    CONTINUE, { 0, 0, 0 }
};
#define CHOOSE { 212, R_BY, BTN_CIRCLE " SELECT" }
static const Line SAVE[] = { { 96, R_TEXT, "DO YOU WISH TO SAVE?" }, CHOOSE, { 0, 0, 0 } };
static const Line SURE[] = { { 96, R_TEXT, "ARE YOU SURE?" },        CHOOSE, { 0, 0, 0 } };
static const Line *const PAGES[] = { UNLOCK, FAILED, SAVE, SURE };
#define YES_X   124
#define NO_X    180
#define CHOICE_Y 120

/* -------------------------------------------------------------------- state */
static int      began;            /* the vblank STATE_CREDITS was entered on */
static int      tablet;
static int      page, next_page;  /* next_page != page: going out            */
static int      choice;           /* 0 yes, 1 no                             */
static uint16_t prev_held;

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

#define state credits_state
#define t     credits_t
static void enter(int s) { state = s; t = 0; }

/* The loader's proof of a whole file (credits.c): these are linked first and last. */
const uint32_t credits_ovl_head __attribute__((section(".ovl_head"))) = CREDITS_OVL_TAG;
const uint32_t credits_ovl_tail __attribute__((section(".ovl_tail"))) = CREDITS_OVL_TAG;

/* ---------------------------------------------------------------- textures */
static int mix(int from, int to, int level) {
    return from + (to - from) * level / CR_FULL;
}

static void build_palettes(int i) {
    static const int bg[3] = { TITLE_BG_R >> 3, TITLE_BG_G >> 3, TITLE_BG_B >> 3 };
    uint16_t clut = texmgr_clut(credits_tex[i]), src[256], out[256];
    RECT r = { (clut & 63) << 4, clut >> 6, 256, 1 };
    int level, n, c;
    if (credits_tex[i] < 0) return;
    StoreImage(&r, (uint32_t *)src);
    DrawSync(0);
    for (level = 1; level <= CR_FULL; level++) {
        for (n = 0; n < TEX[i].colours; n++) {
            out[n] = 0;                    /* 0x0000 is the transparent one */
            if (!src[n]) continue;
            for (c = 0; c < 3; c++)
                out[n] |= mix(bg[c], (src[n] >> (c * 5)) & 31, level) << (c * 5);
            if (!out[n]) out[n] = 0x8000;  /* black that is drawn */
        }
        setRECT(&r, TEX[i].pal_x, TEX[i].pal_y + level - 1, TEX[i].colours, 1);
        LoadImage(&r, (uint32_t *)out);
        DrawSync(0);                       /* before `out` changes under it */
    }
}

void credits_ovl_palettes(void) {
    int i;
    for (i = 0; i < T_COUNT; i++) if (TEX[i].colours) build_palettes(i);
}

/* ----------------------------------------------------------------- drawing */
/* How far in a row of the screen is, while the credits scroll. */
static int band(int y) {
    int l = CR_BAND_BOT - y;
    return l < 0 ? 0 : l > CR_FULL ? CR_FULL : l;
}

static int room_for(RenderContext *ctx, size_t bytes) {
    return ctx->next_packet + bytes <=
           ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
}

/* One picture, `level` in; `banded`, through the band as well. */
static void draw_tex(RenderContext *ctx, int i, int x, int y, int level, int banded) {
    uint32_t *ot = &ctx->buffers[ctx->active_buffer].ot[CR_OT];
    int row = 0;
    if (credits_tex[i] < 0) return;
    while (row < TEX[i].h) {
        int sy = y + row, n = TEX[i].h - row, l = level;
        if (banded) {
            if (sy < CR_BAND_TOP) {
                if (n > CR_BAND_TOP - sy) n = CR_BAND_TOP - sy;
            } else {
                l = band(sy) * level / CR_FULL;
                n = 1;
            }
        }
        if (sy >= SCREEN_YRES) break;
        if (l > 0 && sy + n > 0) {
            if (!room_for(ctx, sizeof(SPRT))) return;
            SPRT *s = (SPRT *)ctx->next_packet;
            setSprt(s);
            setShadeTex(s, 1);
            setXY0(s, x, sy);
            setWH(s, TEX[i].w, n);
            setUV0(s, TEX[i].u, TEX[i].v + row);
            s->clut = getClut(TEX[i].pal_x, TEX[i].pal_y + l - 1);
            addPrim(ot, s);
            ctx->next_packet += sizeof(SPRT);
        }
        row += n;
    }
    /* A SPRT has no page of its own. After them: an OT node is LIFO. */
    if (!room_for(ctx, sizeof(DR_TPAGE))) return;
    DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;
    setDrawTPage(dp, 0, 0, texmgr_tpage(credits_tex[i]));
    addPrim(ot, dp);
    ctx->next_packet += sizeof(DR_TPAGE);
}

static void draw_text(RenderContext *ctx, const char *s, int x, int y, int scale,
                      Rgb c, int level) {
    char one[2] = { 0, 0 };
    if (level <= 0) return;
    for (; *s; s++) {
        Rgb k = c;
        one[0] = *s;
        btn_glyph_lookup(*s, &k.r, &k.g, &k.b);   /* a button keeps its colour */
        intro_text_draw_scaled(ctx, one, x, y, scale,
                               (uint8_t)mix(TITLE_BG_R, k.r, level),
                               (uint8_t)mix(TITLE_BG_G, k.g, level),
                               (uint8_t)mix(TITLE_BG_B, k.b, level), CR_OT, 0);
        x += (intro_text_width(one) + 1) * scale;
    }
}

static void draw_line(RenderContext *ctx, int kind, const char *s, int y, int level) {
    int scale = kind == R_HEAD ? 2 : 1;
    draw_text(ctx, s, (SCREEN_XRES - intro_text_width(s) * scale) / 2, y, scale,
              kind == R_HEAD ? GOLD : kind == R_BY ? DIM : BONE, level);
}

/* The credits, `up` pixels on from the first row being just off the bottom. */
static void draw_rows(RenderContext *ctx, int up, int level) {
    int i, y = SCREEN_YRES - up;
    for (i = 0; i < ROW_COUNT; i++) {
        int h = row_h(ROWS[i].kind);
        y += ROWS[i].gap;
        if (y >= CR_BAND_BOT) return;
        if (y + h > 0) {
            if (ROWS[i].kind == R_LOGO) {
                draw_tex(ctx, T_LOGO_A, (SCREEN_XRES - 128) / 2, y,       level, 1);
                draw_tex(ctx, T_LOGO_B, (SCREEN_XRES - 128) / 2, y + 128, level, 1);
            } else if (ROWS[i].kind == R_ER) {
                draw_tex(ctx, T_ER, (SCREEN_XRES - 128) / 2, y, level, 1);
            } else {
                draw_line(ctx, ROWS[i].kind, ROWS[i].s, y,
                          band(y + h / 2) * level / CR_FULL);
            }
        }
        y += h;
    }
}

/* `up` with the last row, the Electric Reload logo, in the middle. */
static int scroll_end(void) {
    int i, y = SCREEN_YRES - CR_ER_REST;
    for (i = 0; i < ROW_COUNT; i++) y += ROWS[i].gap + row_h(ROWS[i].kind);
    return y - CR_ER_H;
}

/* A page's brightness: `t` runs up as it comes in and back down as it goes. */
static void draw_page(RenderContext *ctx) {
    int level = t >= CR_T_PAGE ? CR_FULL : t * CR_FULL / CR_T_PAGE;
    const Line *l;
    for (l = PAGES[page]; l->s; l++) draw_line(ctx, l->kind, l->s, l->y, level);
    if (page == P_UNLOCK)
        draw_tex(ctx, T_ATOMIC, (SCREEN_XRES - 64) / 2, ATOMIC_Y, level, 0);
    if (page == P_SAVE || page == P_SURE) {
        draw_text(ctx, choice ? "YES" : "- YES -", YES_X - (choice ? 0 : 10),
                  CHOICE_Y, 1, choice ? DIM : GOLD, level);
        draw_text(ctx, choice ? "- NO -" : "NO", NO_X - (choice ? 10 : 0),
                  CHOICE_Y, 1, choice ? GOLD : DIM, level);
    }
}

void credits_ovl_draw(RenderContext *ctx) {
    /* The background is the framebuffer's clear colour, as on the title. */
    render_set_clear_colour(ctx, TITLE_BG_R, TITLE_BG_G, TITLE_BG_B);

    switch (state) {
    case CR_SCROLL: draw_rows(ctx, t / CR_SCROLL_DIV, CR_FULL); break;
    case CR_HOLD:   draw_rows(ctx, scroll_end(), CR_FULL);      break;
    case CR_OUT:    draw_rows(ctx, scroll_end(),
                              (CR_T_OUT - t) * CR_FULL / CR_T_OUT); break;
    case CR_PAGE:   draw_page(ctx);                             break;
    case CR_CARD:   save_menu_draw(ctx);                        return;
    default:        return;
    }
    /* Whatever texture window the last room left would wrap the pictures. */
    if (room_for(ctx, sizeof(DR_TWIN))) {
        RECT     full = { 0, 0, 0, 0 };
        DR_TWIN *tw   = (DR_TWIN *)ctx->next_packet;
        setTexWindow(tw, &full);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[CR_OT_TWIN], tw);
        ctx->next_packet += sizeof(DR_TWIN);
    }
}

/* ------------------------------------------------------------------ update */
void credits_ovl_start(int with_tablet, int since) {
    tablet = with_tablet;
    began  = since;
}

static void open_page(int p) {
    page = next_page = p;
    choice = p == P_SURE;            /* "are you sure" opens on NO */
    prev_held = 0xFFFF;              /* a button held into a page is not a press */
    enter(CR_PAGE);
}

/* Circle on a page: which comes next. */
static int page_after(void) {
    switch (page) {
    case P_UNLOCK: return tablet ? P_SAVE : P_FAILED;
    case P_FAILED: return P_SAVE;
    case P_SAVE:   return choice ? P_SURE : P_CARD;
    default:       return choice ? P_SAVE : P_TITLE;
    }
}

static void page_update(void) {
    uint16_t held, pressed;

    if (next_page != page) {                          /* going out */
        if (--t > 0) return;
        if (next_page == P_TITLE)     enter(CR_DONE);
        else if (next_page == P_CARD) { save_menu_open_new_game_plus(); enter(CR_CARD); }
        else                          open_page(next_page);
        return;
    }
    if (t < CR_T_PAGE) { t++; return; }               /* coming in */

    if (!pad_buff_len[0]) return;
    held      = ~((PadResponse *)pad_buff[0])->btn;
    pressed   = held & ~prev_held;
    prev_held = held;
    if ((page == P_SAVE || page == P_SURE) &&
        (pressed & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT))) {
        choice ^= 1;
        sound_play(SFX_CURSOR);
    }
    if (pressed & PAD_CIRCLE) {
        sound_play(SFX_SELECT);
        next_page = page_after();
    }
}

void credits_ovl_update(void) {
    switch (state) {
    case CR_WAIT:
        if (VSync(-1) - began < CR_T_WAIT) break;
        /* At full level, not the fight's: that one is held down under the fight's
           own sound effects, and there are none here. */
        cdaudio_play(CDAUDIO_ENRAGED_TRACK, 1);
        cdaudio_set_mix(cdaudio_mix_full());
        enter(CR_SCROLL);
        began = VSync(-1);
        break;
    case CR_SCROLL:
        /* By the clock, not a count of frames: the music's position poll costs
           a frame three times a second, and counted that is a visible hitch. */
        t = VSync(-1) - began;
        if (t >= scroll_end() * CR_SCROLL_DIV) enter(CR_HOLD);
        break;
    case CR_HOLD:
        if (++t >= CR_T_HOLD) enter(CR_OUT);
        break;
    case CR_OUT:
        if (++t < CR_T_OUT) {
            cdaudio_set_mix(cdaudio_mix_full() * (CR_T_OUT - t) / CR_T_OUT);
            break;
        }
        cdaudio_stop();
        open_page(P_UNLOCK);
        break;
    case CR_PAGE:
        page_update();
        break;
    case CR_CARD:
        save_menu_update();
        if (save_menu_closed()) enter(CR_DONE);
        break;
    default:
        break;
    }
}
