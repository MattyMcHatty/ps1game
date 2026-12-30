#include <stdint.h>
#include <stddef.h>
#include <psxapi.h>
#include "overlay.h"
#include "room_arena.h"

/* See overlay.h. */

int overlay_now, overlay_missing;

/* From build/game.ld (tools/gen_overlay_ld.py). Each file starts and ends with a word holding where this
   build's program ends, so half a file, or another build's, is not taken for it. */
#define OVL(name) extern uint32_t __ovl_##name[], __ovl_##name##_end[];
OVL(credits) OVL(asag) OVL(rabisu) OVL(gula) OVL(anzu) OVL(anzu1) OVL(anzu2) OVL(anzu3)
extern uint8_t _end[];

typedef struct { const char *file; uint32_t *start, *end; } Part;
#define PART(file, name) { file, __ovl_##name, __ovl_##name##_end }

static const Part PARTS[OVL_COUNT] = {
    [OVL_CREDITS] = PART("\\TEXCRED\\CREDITS.OVL;1", credits),
    [OVL_ASAG]    = PART("\\TEXASAG\\ASAG.OVL;1",    asag),
    [OVL_RABISU]  = PART("\\TEX\\RABISU.OVL;1",      rabisu),
    [OVL_GULA]    = PART("\\TEXCTCMB\\GULA.OVL;1",   gula),
    [OVL_ANZU]    = PART("\\TEXUNDW\\ANZU.OVL;1",    anzu),
    [OVL_ANZU1]   = PART("\\TEXUNDW\\ANZU1.OVL;1",   anzu1),
    [OVL_ANZU2]   = PART("\\TEXUNDW\\ANZU2.OVL;1",   anzu2),
    [OVL_ANZU3]   = PART("\\TEXUNDW\\ANZU3.OVL;1",   anzu3),
};

static int read_part(const Part *p) {
    volatile uint32_t *first = p->start, *last = p->end - 1;
    int tries;
    for (tries = 0; tries < 4; tries++) {
        *first = 0;
        if (!room_arena_load_at(p->file, p->start)) continue;
        if (*first == (uint32_t)_end && *last == (uint32_t)_end) return 1;
    }
    return 0;
}

int overlay_load(OverlayId id) {
    overlay_now     = OVL_NONE;
    overlay_missing = (id > OVL_ANZU && !read_part(&PARTS[OVL_ANZU])) ||
                      !read_part(&PARTS[id]);
    if (overlay_missing) return 0;
    EnterCriticalSection();
    FlushCache();            /* the CPU may hold the arena's old bytes as code */
    ExitCriticalSection();
    overlay_now = id;
    return 1;
}
