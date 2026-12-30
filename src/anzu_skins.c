#include "texmgr.h"
#include "anzu_skins.h"

/* See anzu_skins.h. */

int anz_tex = -1, anr_tex = -1, anl_tex = -1;

void anzu_load_assets(void) {
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    anz_tex = texmgr_register("\\TEXUNDW\\ANZUEMRG.TIM;1");
}
void anzu_upload_texture(void) { if (anz_tex >= 0) texmgr_upload(anz_tex); }

void anzu_enraged_load_assets(void) {
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    anr_tex = texmgr_register("\\TEXUNDW\\ANZUENRG.TIM;1");
}
void anzu_enraged_upload_texture(void) { if (anr_tex >= 0) texmgr_upload(anr_tex); }

void anzu_enlightened_load_assets(void) {
    texmgr_set_bank(TEXBANK_UNDERWORLD);
    anl_tex = texmgr_register("\\TEXUNDW\\ANZUENLT.TIM;1");
}
void anzu_enlightened_upload_texture(void) { if (anl_tex >= 0) texmgr_upload(anl_tex); }
