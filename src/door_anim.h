#ifndef DOOR_ANIM_H
#define DOOR_ANIM_H

#include "render.h"

/* Resident-Evil-style level-transition screen. When the player activates a door
 * to change levels, the screen cuts to black showing a closed double door; one
 * leaf swings open while the door sound plays, the whole thing fades to black,
 * then the destination level loads (via STATE_LOADING).
 *
 * Usage:
 *   door_anim_load_assets()  - STARTUP only (LoadImage), like fatdoors_load_assets
 *   door_anim_start(variant) - begin the transition (plays SFX_DOOR)
 *   then set game_state = STATE_DOOR_ANIM and, each frame in that state:
 *     door_anim_update(); door_anim_draw(ctx);
 *     if (door_anim_finished()) game_state = STATE_LOADING;
 *
 * `variant` selects which door texture the panel is drawn with: */
#define DOOR_PANEL_OUTER  0   /* double_door, one half per leaf — standard door
                                 (default)                                       */
#define DOOR_PANEL_INNER  1   /* inr_dbl_dr, one half per leaf — interior door
                                 (-> reception)                                  */
#define DOOR_PANEL_WOOD   2   /* wd_dr — SINGLE wooden door (reception west wall);
                                 one leaf, the whole door swings open            */
#define DOOR_PANEL_EXIT   3   /* xt_dr_lft_hlf + xt_dr_rt_hlf — the Attic Exit's
                                 unlocked exit door onto the Garden Stairs. Unlike
                                 the two above, BOTH leaves swing away from the
                                 camera, and each has its OWN texture rather than
                                 one leaf image used twice. It is also WIDER than
                                 a house door — sized to the proportions of the
                                 450x467 xt_dr panel the player walks up to in
                                 the Attic Exit. Also plays Garden Stairs ->
                                 Garden Courtyard.                                */
#define DOOR_PANEL_GATE   4   /* grdn_gte, one half per leaf — the wrought-iron
                                 garden gate between the Garden Courtyard and
                                 Fountain Square. Only the LEFT leaf swings; the right stays shut. It is
                                 also the one variant that does NOT play SFX_DOOR:
                                 it plays SFX_GATE, and its swing is cut to that
                                 clip's length so the leaf stops when the hinge
                                 stops creaking. The art is see-through (alpha in
                                 the PNG becomes CLUT 0), so the black behind
                                 shows through the bars.                          */
#define DOOR_PANEL_GREENHOUSE 5 /* greenhouse door — the door between the Stables
                                 and the Greenhouse. A SINGLE leaf, like
                                 DOOR_PANEL_WOOD, on the shared clock and with
                                 SFX_DOOR; it differs in the width, and in
                                 swinging about its LEFT edge where the wooden
                                 door swings about its right (the artwork itself
                                 is NOT mirrored to match). A greenhouse door is
                                 a broader thing than a house door, so the panel
                                 is 96 rather than 80 — the same 20% widening,
                                 and for the same reason, as the garden gate's.

                                 IT IS ALSO THE ONE PANEL THAT IS NOT READ OFF
                                 THE CD HERE. Its texture is room art (greenhouse
                                 door.tim at x320 y256) on a page three mansion
                                 textures also use, so a startup LoadImage would
                                 be undone the first time the player walked into
                                 Reception. It does not need one: both ends of
                                 this transition are in the garden-west VRAM bank
                                 and BOTH upload it on entry, so the pixels are
                                 always in VRAM when the panel is drawn. See
                                 door_anim_load_assets.                           */
#define DOOR_PANEL_FALL       6 /* >>> NOT A DOOR AT ALL. <<< The 1200-unit drop
                                 down the pit in The Hatch's yard into Asag's
                                 arena. There is no door on that transition and
                                 there never was one: it used to borrow
                                 DOOR_PANEL_GATE, so falling down a shaft played
                                 a garden gate creaking open, which is the wrong
                                 picture and the wrong sound.

                                 WHAT IT DRAWS instead is a flat 2x2 square of
                                 four mud quads, far off down the view axis, with
                                 the camera accelerating at them and fading to
                                 black before it arrives: the ground coming up at
                                 a falling player. It carries straight on from the
                                 in-room fall hatch_puzzle.c has already played
                                 (its HP_FALL runs y on t^2 for the same reason
                                 this runs z on t^2).

                                 IT IS SILENT, unlike every other variant. The
                                 drop in the yard is silent too, and the brief
                                 asks for the rush of the plane and nothing else.

                                 ITS TEXTURE IS THE ARENA'S OWN MUD, and it is
                                 not in VRAM when this starts - a transition draws
                                 BEFORE STATE_LOADING, so the destination room's
                                 upload has not run and The Hatch's art is still
                                 up. This is the one variant that reads its
                                 texture off the CD AT START TIME rather than at
                                 startup or not at all; door_anim_start calls
                                 asag_arena_upload_mud() for it. See there, and
                                 see door_anim_draw's fall branch for the
                                 projection.                                      */
#define DOOR_PANEL_CATACOMB   7 /* catacomb inner door — the doors INSIDE Chapter
                                 3, starting with the Catacombs Entry's burial
                                 hall <-> the Up Down Maze. A SINGLE leaf hinged
                                 on its right edge, like DOOR_PANEL_WOOD, and
                                 differing from it in four things.

                                 IT RUNS ON ITS OWN CLOCK, the third in this
                                 file after the gate's and the fall's, and the
                                 brief set every number in it: the door is held
                                 SHUT for 1 SECOND, the leaf then opens over 3
                                 SECONDS, the SOUND kicks in at 1 second, and
                                 where the leaf stops — 4 seconds in — the screen
                                 begins its fade to black. 5 seconds end to end,
                                 the longest transition in the game. There is no
                                 hold open at the end; the shared clock has one
                                 and the brief takes it out.

                                 AND ITS DOLLY IS HALF SPEED. Every other variant
                                 pushes the image 1.0x -> 1.4x over its final two
                                 seconds; this one goes 1.0x -> 1.2x over the
                                 same window, so the camera closes on the door at
                                 half the rate. See CAT_ZOOM_MAX, which also says
                                 why the travel was halved rather than the window
                                 stretched — both halve the speed and they are
                                 not the same picture.

                                 ITS SOUND IS SFX_CTCMBDR, not SFX_DOOR: a stone
                                 door in a catacomb, banked in SND_BANK_CATACOMBS
                                 (src/sound.h). Both ends of every transition
                                 this panel plays are inside Chapter 3, which is
                                 the only bank that can be loaded when it fires.

                                 AND ITS TEXTURE IS ROOM ART, like the greenhouse
                                 door's and NOT like the four reserved panels
                                 above: catacomb inner door.tim is the Catacombs
                                 Entry's own slot 2, 8bpp at VRAM x832 y0 — the
                                 opn_drwr page, which half the mansion and the
                                 garden stream over. So it is NOT read off the CD
                                 by door_anim_load_assets; it does not need to be,
                                 because both rooms this transition joins upload
                                 it on entry and a tpage/clut is a compile-time
                                 constant. See there.                             */
#define DOOR_PANEL_GAOL       8 /* gaol door — the barred door between the Gaol
                                 Entry and the Gaol Cells. DOOR_PANEL_CATACOMB's
                                 transition — its own clock (1 s shut, 3 s
                                 swing, fade), SFX_CTCMBDR at 1 s, the half-
                                 speed dolly, one leaf swinging — differing in
                                 three things.

                                 IT IS TWICE AS WIDE: 200 to the catacomb door's
                                 100, at the same height. The gaol door in the
                                 mesh is a broad 400 x 400 barred gate, not a
                                 narrow catacomb slot.

                                 IT IS HINGED ON ITS LEFT EDGE, where the
                                 catacomb door is hinged on its right (the
                                 greenhouse door's hinge_sign; the art is not
                                 mirrored).

                                 AND ITS TEXTURE IS ROOM ART, on the catacomb
                                 door's argument: gaol door.tim is the Gaol
                                 Entry's own slot 3, 4bpp at x640 y0, and BOTH
                                 rooms this transition joins upload it on entry
                                 (the Cells through gaol_entry_upload_gaol_door).
                                 Its see-through texels are CLUT 0, so the black
                                 shows between the bars, like the garden gate. */
#define DOOR_PANEL_DESTINY    9 /* DESTINY'S DOOR - between Hero's Plinth's
                                 frame and the Chamber of Destiny, BOTH WAYS
                                 (the door on either side is Destiny's Door).
                                 The double door's transition with two
                                 differences, both the user's (Nov 2026):

                                 BOTH LEAVES SWING OPEN, each about its outer
                                 hinge and away from the camera, the left half
                                 of destinys door.tim on the left leaf and the
                                 right half on the right.

                                 AND IT TAKES THREE TIMES AS LONG: every stage
                                 of the shared clock x3 - 3 s up from black,
                                 1.5 s shut, a 6 s swing, 1.5 s open, 3 s to
                                 black (15 s), the dolly over the last 6 s.

                                 THREE SOUNDS OF ITS OWN, never SFX_DOOR:
                                 DESTINY1 as it appears, DESTINY2 as it opens,
                                 DESTINY3 once the camera is through (see
                                 DST_SFX1..3_FRAME in door_anim.c). The panel is
                                 4:3, the door's own shape in the Chamber.

                                 ITS TEXTURE IS ROOM ART, on the catacomb
                                 door's argument: destinys door.tim (8bpp x768
                                 y0) is uploaded on entry by Hero's Plinth (its
                                 owner) and the Chamber of Destiny (through
                                 heros_plinth_upload_destiny_door), the only
                                 two rooms this transition joins. */
#define DOOR_PANEL_GAOL_UW   10 /* THE GAOL DOOR, IN THE UNDERWORLD - the Lava
                                 Maze's west door, out to Ribcage. A REQUEST
                                 id, not a variant of its own: door_anim_start
                                 plays DOOR_PANEL_GAOL (same clock, geometry
                                 and sound) on the Lava Maze's copy of the art,
                                 GAOLDRUW.TIM at x576 y0 - the original's x640
                                 y0 and CLUT line are the chapter sky's hell bg.
                                 The Lava Maze uploads the copy on entry, so
                                 it is in VRAM when the panel draws. */
#define DOOR_PANEL_HEAVEN    11 /* THE GOLD GATE - between Heavens Gate and
                                 Stairway to Heaven, BOTH WAYS (the user's,
                                 Nov 2026). Destiny's Door's transition - a
                                 double gate whose BOTH leaves swing inwards,
                                 away from the camera, each about its outer
                                 hinge - with three differences:

                                 EACH LEAF IS ITS OWN TEXTURE, as the exit
                                 door's are: heavens gate left (HVNGTL, x576
                                 y0) on the left leaf and heavens gate right
                                 (HVNGTR, x704 y0) on the right, each laid as
                                 Heavens Gate lays it - U 0 at the left edge
                                 as seen from the lawn, V 0 at the top.

                                 ITS CLOCK IS THE SHARED ONE x2 ("open
                                 inwards slowly") - 2 s up from black, 1 s
                                 shut, a 4 s swing, then the camera moves
                                 through: the dolly starts only once the
                                 leaves are fully open and runs to the end of
                                 the 2 s fade (10 s end to end).

                                 ITS SOUND is SFX_GATE as the leaves begin to
                                 move (SND_BANK_UNDERWORLD has it, for
                                 Lightnings Edge). The panel is square leaves,
                                 2:1 overall, the gate's own shape.

                                 ITS TEXTURE IS ROOM ART, on the catacomb
                                 door's argument: Heavens Gate owns both
                                 leaves and Stairway to Heaven uploads them
                                 too (heavens_gate_upload_stairway_art), the
                                 only two rooms this transition joins.

                                 THIS ID IS THE WAY DOWN (Stairway -> Heavens
                                 Gate, after the heaven stairs' descent): the
                                 leaves open AWAY from the camera. */
#define DOOR_PANEL_HEAVEN_TOWARD 12 /* THE GOLD GATE, THE WAY UP (Heavens Gate ->
                                 Stairway, before the heaven stairs' climb):
                                 DOOR_PANEL_HEAVEN in every respect but one -
                                 the leaves open TOWARDS the camera, growing
                                 as their free edges come near and swinging
                                 out past the sides of the screen (the user's,
                                 Nov 2026). A request id like
                                 DOOR_PANEL_GAOL_UW: door_anim_start turns it
                                 into DOOR_PANEL_HEAVEN plus a flag. */
#define DOOR_PANEL_ANZU      13 /* THE ANZU GATE - Stairway to Heaven -> the Bird
                                 Cage, ONE WAY (the user's, Dec 2026: "from here
                                 on out there will be no turning back"). A
                                 single-door transition - one leaf, hinged on
                                 its LEFT edge like DOOR_PANEL_GREENHOUSE (the
                                 user's), swinging away from the camera - on a LARGE plane: the
                                 gate's own 2:3 shape (800 x 1200 in the room),
                                 144 x 216 on screen, nearly the full height.

                                 TWO TEXTURES ON THE ONE LEAF, stacked as the
                                 room stacks them: anzu gate top (ANZUGTT, 8bpp
                                 x896 y256) on its upper half and anzu gate
                                 bottom (ANZUGTB, 8bpp x320 y256) on its lower,
                                 each U 0..127 left to right and V 0..127 top
                                 to bottom as the player sees it from the lawn.

                                 ITS SOUND AND CLOCK ARE THE GATES': SFX_GATE,
                                 the gold gate's sound in Heavens Gate (and in
                                 SND_BANK_UNDERWORLD, Stairway's bank - a
                                 door's sound is the bank of the room being
                                 LEFT), on DOOR_PANEL_GATE's clock, whose swing
                                 is cut to that clip so the leaf stops when the
                                 creak does.

                                 ITS TEXTURE IS ROOM ART, on the catacomb
                                 door's argument: Stairway to Heaven owns both
                                 halves and uploads them on entry, and that is
                                 the room this transition plays FROM. */

void door_anim_load_assets(void);   /* load the panel TIMs into VRAM (startup) */

/* ---- Lending three panel halves to Chapter 3 -------------------------------
   dbl_dr_hlf, grdngtl and the two xt_dr halves sit in the two VRAM pages the
   Lumberer's sheet takes (src/lumberer.h). A borrower calls
   door_anim_panels_taken() when it overwrites them; main.c calls
   door_anim_restore_panels() on entry to any room outside TEXBANK_CATACOMBS,
   which re-reads them off the disc and clears the flag. Both are no-ops until
   something actually borrows, so no ordinary door pays for this. The long
   version, including why this re-reads rather than holding a texmgr copy, is in
   src/door_anim.c beside the flag. */
void door_anim_panels_taken(void);
void door_anim_restore_panels(void);
void door_anim_start(int variant);  /* begin the animation; plays the sound */
void door_anim_update(void);        /* advance one frame */
void door_anim_draw(RenderContext *ctx);
int  door_anim_finished(void);      /* 1 once the transition has fully faded out */
/* 1 from the frame door_anim_start() runs until the transition ends. Its one
   use is the tail of update_current_area: the door-trigger branches are NOT the
   last thing in that function, so the shared entity updates below them still run
   once on the trigger frame — after world_silence_monsters() has already cut
   every sound. Anything that would restart a sound (or worse, a CD-DA track)
   from that tail has to ask this first. See update_hadads(). */
int  door_anim_active(void);

#endif
