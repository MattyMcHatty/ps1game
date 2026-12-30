/* THE END CREDITS: THE PART THAT IS ALWAYS IN RAM (src/credits.h).
   All a room can need of them - the fade, which plays over one - and the loader of
   the rest, src/credits_ovl.c, which is on the disc until an ending is reached. */
#include <stdint.h>
#include <stddef.h>
#include <psxgpu.h>
#include <psxapi.h>
#include "credits.h"
#include "credits_ovl.h"
#include "room_arena.h"
#include "texmgr.h"
#include "title.h"

#define CR_T_FADE      240   /* vblanks: the room to the title's purple          */
#define CR_OT_WASH       1

int     credits_state = CR_OFF;
int32_t credits_t;
int     credits_tex[T_COUNT] = { -1, -1, -1, -1 };

static const char *const new_tex[T_COUNT] = {
    "\\TEXCRED\\CRLOGOA.TIM;1", "\\TEXCRED\\CRLOGOB.TIM;1",
    "\\TEXCRED\\CRERLOGO.TIM;1", "\\TEXCRED\\CRATOMIC.TIM;1",
};

void credits_load_assets(void) {
    int i;
    texmgr_set_bank(TEXBANK_CREDITS);
    for (i = 0; i < T_COUNT; i++) credits_tex[i] = texmgr_register(new_tex[i]);
}

void credits_upload_textures(void) {
    int i;
    for (i = 0; i < T_COUNT; i++) texmgr_upload(credits_tex[i]);
    /* After every TIM is in: the palettes go where no TIM of the bank's is. */
    if (credits_state == CR_WAIT) credits_ovl_palettes();
}

static void enter(int s) { credits_state = s; credits_t = 0; }

void credits_reset(void)       { credits_state = CR_OFF; }
void credits_fade_start(void)  { enter(CR_FADE); }
int  credits_fading(void)      { return credits_state == CR_FADE; }
int  credits_fade_done(void)   { return credits_state == CR_FADE && credits_t > CR_T_FADE; }
void credits_fade_update(void) { credits_t++; }
int  credits_card_open(void)   { return credits_state == CR_CARD; }
int  credits_finished(void)    { return credits_state == CR_DONE; }

/* ---- The fade ----------------------------------------------------------------
   Two full-screen tiles on one counter: grey subtracted off the scene (ABR 2) takes
   it to black, and the purple added back (ABR 1) brings the colour up. At the end
   the screen is exactly TITLE_BG_*, so the change to the clear colour does not show.
   Each DR_TPAGE goes in after its tile, and the four go in backwards: LIFO. */
static int room_for(RenderContext *ctx, size_t bytes) {
    return ctx->next_packet + bytes <=
           ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
}

static void wash(RenderContext *ctx, int abr, int r, int g, int b) {
    uint32_t *ot = &ctx->buffers[ctx->active_buffer].ot[CR_OT_WASH];
    if (!room_for(ctx, sizeof(TILE) + sizeof(DR_TPAGE))) return;
    TILE *tl = (TILE *)ctx->next_packet;
    setTile(tl);
    setSemiTrans(tl, 1);
    setRGB0(tl, r, g, b);
    setXY0(tl, 0, 0);
    setWH(tl, SCREEN_XRES, SCREEN_YRES);
    addPrim(ot, tl);
    ctx->next_packet += sizeof(TILE);
    DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;
    setDrawTPage(dp, 0, 0, getTPage(0, abr, 0, 0));
    addPrim(ot, dp);
    ctx->next_packet += sizeof(DR_TPAGE);
}

void credits_fade_draw(RenderContext *ctx) {
    int k = credits_t >= CR_T_FADE ? 255 : credits_t * 255 / CR_T_FADE;
    wash(ctx, 1, TITLE_BG_R * k / 255, TITLE_BG_G * k / 255, TITLE_BG_B * k / 255);
    wash(ctx, 2, k, k, k);
}

/* ---- The rest, off the disc ---------------------------------------------------
   INTO THE ROOM ARENA, the address ldscripts/game.ld links it for: no room is
   loaded in STATE_CREDITS, and the next one to be loaded overwrites it. So nothing
   of it may be called outside CR_WAIT..CR_CARD. */
static int load_overlay(void) {
    int tries;
    for (tries = 0; tries < 3; tries++) {
        if (!room_arena_load("\\TEXCRED\\CREDITS.OVL;1")) continue;
        EnterCriticalSection();
        FlushCache();              /* the CPU may hold the arena's old bytes as code */
        ExitCriticalSection();
        if (*(volatile const uint32_t *)&credits_ovl_head == CREDITS_OVL_TAG &&
            *(volatile const uint32_t *)&credits_ovl_tail == CREDITS_OVL_TAG) return 1;
    }
    return 0;
}

void credits_start(int with_tablet) {
    int since = VSync(-1);
    /* Unreadable: straight to the title, rather than run whatever is there. */
    if (!load_overlay()) { enter(CR_DONE); return; }
    credits_ovl_start(with_tablet, since);
    enter(CR_WAIT);
}

static int running(void) { return credits_state >= CR_WAIT && credits_state < CR_DONE; }
void credits_update(void)             { if (running()) credits_ovl_update(); }
void credits_draw(RenderContext *ctx) { if (running()) credits_ovl_draw(ctx); }
