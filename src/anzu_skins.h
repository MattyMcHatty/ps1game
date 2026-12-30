#ifndef ANZU_SKINS_H
#define ANZU_SKINS_H

/* THE SKINS OF THE ANZU'S THREE STAGES (textures/anzu/). Registered at startup, so
   not in the stages' own files: those are overlays (src/overlay.h), and are not there
   yet. Each is streamed by its room's _upload_textures(). -1: the draw falls back to
   flat polys. */
extern int anz_tex, anr_tex, anl_tex;   /* Emergent, Enraged, Enlightened */

void anzu_load_assets(void);
void anzu_upload_texture(void);
void anzu_enraged_load_assets(void);
void anzu_enraged_upload_texture(void);
void anzu_enlightened_load_assets(void);
void anzu_enlightened_upload_texture(void);

#endif
