#include <stdint.h>
#include <stddef.h>
#include <psxcd.h>
#include "cdaudio.h"
#include "room_arena.h"
#include "room_arena_size.h"
#include "room_data.h"
#include "overlay.h"

/* The arena. 16-byte aligned because CdRead DMAs into it as uint32_t* and the
   SMD structures smdInitData builds on top expect at least word alignment;
   16 costs nothing in BSS and is the safe side of every DMA rule on this
   machine. Sized by tools/gen_room_arena.py from the largest mesh on the disc. */
/* A SECTION OF ITS OWN because ldscripts/game.ld.in links the overlays to run here
   (src/overlay.h), so it has to know the address. */
static uint8_t arena[ROOM_ARENA_BYTES]
    __attribute__((aligned(16), section(".bss.room_arena")));

static int arena_used = 0;
static int arena_top = ROOM_ARENA_BYTES;   /* an overlay, if there is one, is above */
static int arena_file_size = 0;   /* exact bytes of the file last loaded */
static int arena_gen = 0;         /* room_arena_generation()             */

void room_arena_clear(void) {
    arena_used = 0;
    arena_top = ROOM_ARENA_BYTES;
    overlay_now = OVL_NONE;   /* its code is in the bytes about to go */
    overlay_missing = 0;
    arena_file_size = 0;
    arena_gen++;          /* every extra read into the old room is now stale */
    room_data_unbind();   /* the bound block is in the bytes about to go */
}

void *room_arena_load(const char *filename) {
    CdlFILE file;

    room_arena_clear();
    if (!CdSearchFile(&file, (char *)filename)) return NULL;

    int sectors = (file.size + 2047) / 2048;

    /* Refuse rather than overrun. This fires only if a mesh grew past the arena
       and tools/gen_room_arena.py was not re-run; the room draws empty, which
       is loud, instead of the read walking off the end into BSS, which is not
       and would corrupt whatever the linker happened to place next. */
    if (sectors > ROOM_ARENA_SECTORS) return NULL;

    /* The drive cannot serve a data read and CD-DA at the same time — it hangs
       (tools/TEXTURE_STREAMING_DEBUG.txt). Suspend/resume are no-ops when
       nothing is playing, which is the usual case here: every transition except
       the delivery <-> kitchen pair stops the music at the door trigger. That
       pair is why cdaudio_resume restores the playback POSITION rather than
       restarting the track. */
    cdaudio_suspend();
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)arena, CdlModeSpeed);
    CdReadSync(0, NULL);
    cdaudio_resume();

    arena_used = sectors * 2048;
    arena_file_size = file.size;
    return arena;
}

int room_arena_used(void) { return arena_used; }
int room_arena_file_size(void) { return arena_file_size; }
void *room_arena_base(void) { return arena; }
int room_arena_generation(void) { return arena_gen; }

void *room_arena_load_extra(const char *filename) {
    CdlFILE file;
    uint8_t *dst;
    int sectors;
    if (arena_used <= 0) return NULL;          /* no room to sit behind */
    if (!CdSearchFile(&file, (char *)filename)) return NULL;
    sectors = (file.size + 2047) / 2048;
    if (arena_used + sectors * 2048 > arena_top) return NULL;

    dst = arena + arena_used;                  /* sector-aligned: arena_used is */
    cdaudio_suspend();
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)dst, CdlModeSpeed);
    CdReadSync(0, NULL);
    cdaudio_resume();

    arena_used += sectors * 2048;
    return dst;
}

int room_arena_load_at(const char *filename, void *at) {
    CdlFILE file;
    int offset = (int)((uint8_t *)at - arena), sectors, ok;
    if (offset < arena_used) return 0;         /* the room's mesh is in the way */
    if (!CdSearchFile(&file, (char *)filename)) return 0;
    sectors = (file.size + 2047) / 2048;
    if (offset + sectors * 2048 > ROOM_ARENA_BYTES) return 0;

    cdaudio_suspend();
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)at, CdlModeSpeed);
    ok = CdReadSync(0, NULL) >= 0;
    cdaudio_resume();

    if (ok && offset < arena_top) arena_top = offset;
    return ok;
}
