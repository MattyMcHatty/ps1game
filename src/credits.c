/* THE END CREDITS: THE PART THAT IS ALWAYS IN RAM (src/credits.h).
   What arms them, and the loader of the rest, src/credits_ovl.c, which is on the disc until an ending is reached. */
#include <stdint.h>
#include <stddef.h>
#include <psxgpu.h>
#include "credits.h"
#include "credits_ovl.h"
#include "overlay.h"
#include "room_arena.h"
#include "texmgr.h"
#include "title.h"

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
void credits_arm(void)         { enter(CR_ARMED); }
int  credits_armed(void)       { return credits_state == CR_ARMED; }
int  credits_card_open(void)   { return credits_state == CR_CARD; }
int  credits_finished(void)    { return credits_state == CR_DONE; }

/* ---- The rest, off the disc: src/credits_ovl.c, into the room arena (overlay.h) */
void credits_start(int with_tablet) {
    int since = VSync(-1);
    /* Unreadable: straight to the title, rather than run whatever is there. */
    room_arena_clear();
    if (!overlay_load(OVL_CREDITS)) { enter(CR_DONE); return; }
    credits_ovl_start(with_tablet, since);
    enter(CR_WAIT);
}

static int running(void) { return credits_state >= CR_WAIT && credits_state < CR_DONE; }
void credits_update(void)             { if (running()) credits_ovl_update(); }
void credits_draw(RenderContext *ctx) { if (running()) credits_ovl_draw(ctx); }
