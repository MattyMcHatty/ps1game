#include <stdint.h>
#include <stddef.h>
#include <psxgpu.h>
#include <psxpad.h>
#include "anzu_gate_menu.h"
#include "render.h"
#include "btn_glyph.h"
#include "door.h"
#include "sound.h"

/* The anzu gate's prompt - see anzu_gate_menu.h. Drawn with the save menu's
   primitives and layout (src/save_menu.c): the same dimmed backdrop, panel,
   frame colours, highlight bar and OT layers, so the two read as one family. */

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

/* ---- Panel layout (screen pixels, 320x240) - save_menu.c's panel ---------- */
#define PANEL_X    10
#define PANEL_Y    45
#define PANEL_W   300
#define PANEL_H   150

/* The question: three centred lines of the small 5x7 font (door.h), which is
   the one screen font that takes a colour, and so can fade. */
#define Q_Y0      (PANEL_Y + 20)
#define Q_DY       13
/* The two options, in the save menu's font, centred under it. */
#define OPT_Y0    (PANEL_Y + 82)
#define OPT_DY     16
#define OPT_HILITE_W 80

/* OT layers within the menu-reserved range (< SCENE_OT_MIN); lower = on top.
   The save menu's. */
#define OT_DIM     15
#define OT_PANEL   12
#define OT_FRAME   10
#define OT_HILITE   8
#define OT_TEXT     4

/* "FADE IN SLOWLY": 2.5 s from the panel's own colour to the text's, then
   the options appear and input is taken. */
#define Q_FADE_FRAMES  150

/* The panel fill, which the question fades up from, and the colour it ends at. */
#define PANEL_R  24
#define PANEL_G  20
#define PANEL_B  34
#define TEXT_R  220
#define TEXT_G  220
#define TEXT_B  220

#define CURSOR_YES 0
#define CURSOR_NO  1

static const char *const question[3] = {
    "FROM HERE ON OUT THERE WILL BE",
    "NO TURNING BACK.",
    "ARE YOU SURE YOU WANT TO ENTER?",
};

static int agm_timer;
static int agm_cursor;
static int agm_btn_prev;

/* Seed the edge detector from the pad as it is now, so the Circle that opened
   the prompt is not read as an answer. */
static void seed_buttons(void) {
    if (pad_buff_len[0]) {
        PadResponse *pad = (PadResponse *)pad_buff[0];
        agm_btn_prev = (uint16_t)~pad->btn;
    } else {
        agm_btn_prev = 0;
    }
}

void anzu_gate_menu_open(void) {
    agm_timer  = 0;
    agm_cursor = CURSOR_NO;   /* NO highlighted first, by the brief */
    seed_buttons();
    sound_play(SFX_SELECT);
}

int anzu_gate_menu_update(void) {
    uint16_t btn = 0, pressed;

    if (pad_buff_len[0]) {
        PadResponse *pad = (PadResponse *)pad_buff[0];
        btn = (uint16_t)~pad->btn;
    }
    pressed      = btn & (uint16_t)~agm_btn_prev;
    agm_btn_prev = btn;

    if (agm_timer < Q_FADE_FRAMES) {
        agm_timer++;
        return ANZU_GATE_MENU_OPEN;   /* still fading in: no answer yet */
    }

    if (pressed & (PAD_UP | PAD_DOWN)) {
        agm_cursor ^= 1;
        sound_play(SFX_CURSOR);
    }
    if (pressed & (PAD_CROSS | PAD_START)) {
        sound_play(SFX_BACK);
        return ANZU_GATE_MENU_NO;
    }
    if (pressed & PAD_CIRCLE) {
        if (agm_cursor == CURSOR_YES) {
            sound_play(SFX_SELECT);
            return ANZU_GATE_MENU_YES;
        }
        sound_play(SFX_BACK);
        return ANZU_GATE_MENU_NO;
    }
    return ANZU_GATE_MENU_OPEN;
}

/* ---- Small draw helpers (save_menu.c's) ------------------------------------ */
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

static void draw_outline(RenderContext *ctx, int x, int y, int w, int h,
                         uint8_t r, uint8_t g, uint8_t b, int ot_idx) {
    draw_rect(ctx, x,       y,       w, 1, r, g, b, ot_idx);
    draw_rect(ctx, x,       y+h-1,   w, 1, r, g, b, ot_idx);
    draw_rect(ctx, x,       y,       1, h, r, g, b, ot_idx);
    draw_rect(ctx, x+w-1,   y,       1, h, r, g, b, ot_idx);
}

static void draw_text(RenderContext *ctx, int x, int y, const char *s) {
    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    ctx->next_packet = FntSort(&ot[OT_TEXT], ctx->next_packet, x, y, s);
}

/* panel -> text over the fade, f in 0..256. */
static uint8_t fade_ch(int from, int to, int f) {
    return (uint8_t)(from + ((to - from) * f) / 256);
}

void anzu_gate_menu_draw(RenderContext *ctx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    int i;

    /* Dimmed, semi-transparent backdrop over the frozen room (the save menu's). */
    if (ctx->next_packet + sizeof(TILE) <= buf_end) {
        TILE *t = (TILE *)ctx->next_packet;
        setTile(t);
        setSemiTrans(t, 1);
        setXY0(t, 0, 0);
        setWH(t, 320, 240);
        setRGB0(t, 18, 14, 24);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_DIM], t);
        ctx->next_packet += sizeof(TILE);
    }
    if (ctx->next_packet + sizeof(DR_TPAGE) <= buf_end) {
        DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;
        setDrawTPage(dp, 0, 0, getTPage(0, 0, 0, 0));   /* abr=0 = 50% blend */
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_DIM], dp);
        ctx->next_packet += sizeof(DR_TPAGE);
    }

    /* Panel */
    draw_rect(ctx, PANEL_X, PANEL_Y, PANEL_W, PANEL_H, PANEL_R, PANEL_G, PANEL_B, OT_PANEL);
    draw_outline(ctx, PANEL_X, PANEL_Y, PANEL_W, PANEL_H, 120, 90, 170, OT_FRAME);

    /* The question, fading up out of the panel. */
    {
        int f = agm_timer * 256 / Q_FADE_FRAMES;
        if (f > 256) f = 256;
        uint8_t r = fade_ch(PANEL_R, TEXT_R, f);
        uint8_t g = fade_ch(PANEL_G, TEXT_G, f);
        uint8_t b = fade_ch(PANEL_B, TEXT_B, f);
        for (i = 0; i < 3; i++) {
            int w = door_small_text_width(question[i]);
            door_draw_string_2d(ctx, question[i], PANEL_X + (PANEL_W - w) / 2,
                                Q_Y0 + i * Q_DY, r, g, b, OT_TEXT);
        }
    }

    /* The options, once the question is all there. */
    if (agm_timer >= Q_FADE_FRAMES) {
        static const char *const opts[2] = { "YES", "NO" };
        draw_rect(ctx, PANEL_X + 8, OPT_Y0 - 8, PANEL_W - 16, 1, 90, 70, 120, OT_FRAME);
        for (i = 0; i < 2; i++) {
            int y = OPT_Y0 + i * OPT_DY;
            int w = 0;
            while (opts[i][w]) w++;
            w *= 8;                                   /* the debug font's cell */
            if (i == agm_cursor)
                draw_rect(ctx, PANEL_X + (PANEL_W - OPT_HILITE_W) / 2, y - 2,
                          OPT_HILITE_W, 12, 70, 55, 110, OT_HILITE);
            draw_text(ctx, PANEL_X + (PANEL_W - w) / 2, y, opts[i]);
        }
        btn_prompt_draw(ctx, PANEL_X + 10, PANEL_Y + PANEL_H - 14,
                        BTN_CIRCLE " SELECT   " BTN_CROSS " BACK", OT_TEXT);
    }
}
