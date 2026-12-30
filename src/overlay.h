#ifndef OVERLAY_H
#define OVERLAY_H

/* CODE THAT IS ON THE DISC UNTIL ITS ROOM IS ENTERED (tools/ADDING_AN_OVERLAY.txt).
   A boss's code and variables are read into the room arena behind its room's mesh,
   at the address tools/gen_overlay_ld.py gives them, and are gone when the next room
   is read. NOTHING OUTSIDE AN OVERLAY MAY CALL INTO IT, except through
   src/overlay_gates.c; the link fails if anything does. */
typedef enum {
    OVL_NONE = 0,
    OVL_CREDITS,      /* src/credits_ovl.c, in STATE_CREDITS, with no room        */
    OVL_ASAG,         /* asag.c, asag_fight.c, asag_boss.c, in his arena          */
    OVL_RABISU,       /* rabisu.c, rabisu_boss.c, in the Garden Courtyard         */
    OVL_GULA,         /* gula.c, gula_death.c, in the Kennels                     */
    OVL_ANZU,         /* not to be loaded: "any of the three", for a gate. The part
                         they share: anzu_cam.c, anzu_fx.c, anzu_light.c,
                         anzu_model.c                                            */
    OVL_ANZU1,        /* ...and anzu.c, anzu_boss.c, in the Bird Cage             */
    OVL_ANZU2,        /* ...and anzu_enraged*.c, anzu_pillars.c, anzu_boss2.c, in
                         the Caged Pillars                                       */
    OVL_ANZU3,        /* ...and anzu_enlightened*.c, anzu_boss3.c, in the Sky     */
    OVL_COUNT
} OverlayId;

extern int overlay_now;          /* the one in the arena                          */

/* 1 if the room just loaded is without its overlay. main.c gives up on the room and
   goes to the title: a boss's room has no way out but its boss. */
extern int overlay_missing;      /* room_arena_clear() clears both                */

/* From the room's _load_geometry(), straight after its room_arena_load() and before
   anything else goes in the arena. 0 if it cannot be read, or does not fit behind
   the mesh; its gates then stay shut and overlay_missing is 1. A CD read. */
int overlay_load(OverlayId id);

#endif
