#ifndef BIRD_CAGE_H
#define BIRD_CAGE_H

#include <stdint.h>
#include "render.h"

/* =========================================================================
   BIRD CAGE - Chapter 4's fifteenth room, the ANZU's arena
   =========================================================================
   Behind Stairway to Heaven's ANZU GATE. Pressing Circle at the gate opens a
   prompt (src/anzu_gate_menu.h): "From here on out there will be no turning
   back. Are you sure you want to enter?", YES / NO, NO highlighted first. YES
   plays DOOR_PANEL_ANZU (the anzu gate's two halves on one tall leaf,
   swinging open to SFX_GATE) and loads this room.

   THE SHAPE. An octagon of bars, x[0,4800] z[0,4800] with its corners cut at
   800, a hay floor at y=0 and bars up to y=-1600. The anzu gate stands in the
   south side, x[2000,2800], y[-1200,0], in the plane z=0, facing into the
   cage. ONE floor zone, the hay; eight proxy walls, the octagon's sides.

   NO WAY OUT. The gate is the way in only: no trigger, no sign, and no save
   point (a sealed arena is only sealed if a save/reload is not an exit).

   THE ARRIVAL. One: just inside the gate, facing north into the cage
   (bird_cage_spawn_gate, the init's spawn and where a debug jump lands).

   THE MUSIC is the bosses' (CDAUDIO_COURTYARD_TRACK, the Rabisu's, Asag's
   and Lamashtu's). The room loads SILENT; the Anzu's opening starts it.

   THE SOUND BANK is its own, SND_BANK_ANZU (src/sound.h), shared
   with Caged Pillars: only the
   fight's clips, since everything the player makes a noise with is resident.

   Textures: four, one owned - see bird_cage.c. Chapter rules (the fog, the
   sky): src/underworld.h. THE BOSS: the Anzu Emergent, src/anzu.h (the body
   and its fight) and src/anzu_boss.h (the opening and the death, which leads on
   to CAGED PILLARS, src/caged_pillars.h). */

void bird_cage_load_assets(void);     /* startup: one registration + TIM_SLOTs */
void bird_cage_load_geometry(void);   /* ROOM ENTRY: mesh + the sky            */
void bird_cage_upload_textures(void); /* room entry: pure LoadImage            */
void bird_cage_init(void);            /* collision, floor, spawn               */
void bird_cage_draw(RenderContext *ctx);

/* The arrival through the anzu gate: just inside it, facing north. */
void bird_cage_spawn_gate(void);

#endif
