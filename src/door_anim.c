#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include "door_anim.h"
#include "tim_slots.h"   /* TIM_TPAGE_GRNHSDR / TIM_CLUT_GRNHSDR, and the
                            catacomb inner door pair - both of those are
                            ROOM ART, so both are headers here rather
                            than CD reads */
#include "sound.h"
#include "world.h"   /* world_silence_monsters */
/* DOOR_PANEL_FALL borrows Asag's arena for two things and only two: the mud
   TIM's VRAM rect, and the CD read that puts it there. See that variant's note
   in door_anim.h. */
#include "asag_arena.h"

/* ------------------------------------------------------------------ timing */
/* All in frames @ 60fps. The door fades in from black, holds closed briefly,
 * swings open, holds open, then the whole screen fades to black before the level
 * loads. Total = 300 frames = 5.0s, matching the door sound (which starts at the
 * fade-in). Over the final ZOOM_FRAMES the door scales up, as if the camera is
 * dollying toward it / through the opening. */
#define FADE_IN_FRAMES       60   /* 1.0s door fades up from black (closed)  */
#define HOLD_CLOSED_FRAMES   30   /* 0.5s closed while the sound builds       */
#define SWING_FRAMES        120   /* 2.0s to swing the leaf fully open        */
#define HOLD_OPEN_FRAMES     30   /* 0.5s held wide open                      */
#define FADE_FRAMES          60   /* 1.0s fade to black                       */
#define SWING_START          (FADE_IN_FRAMES + HOLD_CLOSED_FRAMES)
#define SWING_END            (SWING_START + SWING_FRAMES)
#define FADE_START           (SWING_END + HOLD_OPEN_FRAMES)
#define TOTAL_FRAMES         (FADE_START + FADE_FRAMES)

/* DOOR_PANEL_GATE runs on its own clock. Its sound is not SFX_DOOR but SFX_GATE
 * — 2.90 s of iron hinge, where DROPEN is 5.07 s — and the brief says the leaf
 * should open over the course of it. So the swing STARTS on the frame the sound
 * does (rather than after the usual half-second hold) and lasts exactly as long
 * as the clip, and everything after it slides out to match. If SFX_GATE is ever
 * retrimmed, GATE_SWING_FRAMES is the number to change: 60 * seconds. */
#define GATE_SWING_START     FADE_IN_FRAMES              /* 60: the sfx frame   */
#define GATE_SWING_FRAMES    174                         /* 2.90 s @ 60fps      */
#define GATE_SWING_END       (GATE_SWING_START + GATE_SWING_FRAMES)
#define GATE_FADE_START      (GATE_SWING_END + HOLD_OPEN_FRAMES)
#define GATE_TOTAL_FRAMES    (GATE_FADE_START + FADE_FRAMES)

/* DOOR_PANEL_CATACOMB runs on the THIRD clock, and every number in it is from
 * the brief rather than derived: the door is held SHUT for 1 SECOND, the leaf
 * then opens over 3 SECONDS, the SOUND starts at 1 SECOND, and when the leaf
 * stops the screen begins its fade to black. So, at 60fps:
 *
 *     frame   0   screen starts fading up from black, door SHUT and still
 *     frame  30   screen fully up, door still shut
 *     frame  60   SFX_CTCMBDR, and the leaf starts to move
 *     frame 240   leaf wide open; fade to black begins
 *     frame 300   black; STATE_LOADING takes over
 *
 * >>> THE SOUND AND THE SWING NOW START ON THE SAME FRAME, AND THAT IS WHERE
 * THE PAUSE PUT THEM RATHER THAN A DECISION TO SYNC THEM. <<< The sound was
 * always at 1 second — an absolute offset from the start of the transition, per
 * the original brief — and the pause added afterwards is also 1 second, so the
 * two landed together. Nothing depends on that coincidence: CAT_SFX_FRAME and
 * CAT_HOLD_CLOSED_FRAMES are separate numbers and moving either one apart from
 * the other is a one-line change.
 *
 * WHAT IS NOT IN THE BRIEF AND HAD TO BE CHOSEN IS THE FADE-IN. It was a
 * judgement before the pause existed and the pause has made it an easy one: the
 * door has to be VISIBLY shut and still for the pause to read as a pause, so the
 * fade-in must finish inside it. 30 frames spends the first half of the second
 * coming up out of black and leaves the second half on a lit, motionless door,
 * which is the beat the brief asks for. At the shared 60 the whole pause would
 * be spent fading up and the door would appear to start moving the instant it
 * became visible — i.e. no pause at all, just a slower fade.
 *
 * (Before the pause, this fade-in was solving a different problem and the note
 * here said so: the swing started at frame 0, so a 60-frame fade-in would have
 * had the door already 41% open by the time it was visible — swing_angle() is
 * an ease-OUT, so most of the travel is in the first third. 30 put it at 22%.
 * That argument is now moot; the swing does not start until frame 60.)
 *
 * THERE IS STILL NO HOLD AT THE END, which is the one way this differs from the
 * shared clock's shape now: no HOLD_OPEN after the swing. The brief puts the
 * fade where the leaf stops. */
#define CAT_FADE_IN_FRAMES     30  /* 0.5 s up from black, door SHUT and still */
#define CAT_SFX_FRAME          60  /* 1.0 s: the sound, per the brief          */
#define CAT_HOLD_CLOSED_FRAMES 60  /* 1.0 s shut and motionless before it moves */
#define CAT_SWING_START       CAT_HOLD_CLOSED_FRAMES                /*  60 */
#define CAT_SWING_FRAMES      180  /* 3.0 s to swing the leaf fully open       */
#define CAT_FADE_START       (CAT_SWING_START + CAT_SWING_FRAMES)   /* 240 */
#define CAT_TOTAL_FRAMES     (CAT_FADE_START + FADE_FRAMES)         /* 300 */

/* AND ITS DOLLY IS HALF THE SPEED OF EVERY OTHER VARIANT'S. The shared ZOOM_MAX
 * pushes the image 1.0x -> 1.4x over the final ZOOM_FRAMES; this one goes
 * 1.0x -> 1.2x over the same window, so the camera closes on the door at half
 * the rate. 307 is 256 + (358 - 256) / 2, i.e. exactly half the travel in
 * exactly the same time, which is what halving a speed means when the window it
 * happens in is fixed.
 *
 * >>> IT IS THE TRAVEL THAT WAS HALVED, NOT THE WINDOW STRETCHED, and the two
 * are not the same picture even though both halve the rate. <<< Doubling
 * ZOOM_FRAMES to 240 would also give half the speed and would still reach 1.4x,
 * but the dolly would then begin on frame 60 — the same frame the door starts to
 * move — and the camera would be drifting forward through the whole of the
 * swing rather than pushing in over the last stretch of it. Every other variant
 * in this file holds still and then moves; keeping that shape and shortening the
 * move is the smaller change and the one that leaves ZOOM_FRAMES' "the dolly
 * always lands on the fade-out" invariant alone. If the wanted feel turns out to
 * be the longer, further push instead, that is a per-variant zoom_frames()
 * beside zoom_max() below and nothing else. */
#define CAT_ZOOM_MAX         307   /* ~1.2x, half of ZOOM_MAX's travel         */

/* Slow camera dolly toward the door over the last ZOOM_FRAMES: the door image
 * scales from 1.0x up to ZOOM_MAX/256 about screen centre. */
#define ZOOM_FRAMES         120   /* final 2.0s */
#define ZOOM_MAX            358   /* ~1.4x (256 = 1.0x) */

/* ------------------------------------------------------ on-screen geometry */
/* 320x240 screen. The double door is centred; each leaf is PANEL_W wide. The
 * left leaf is static, the right leaf swings about its outer (right) hinge. */
#define DOOR_CENTER_X   160
#define DOOR_CENTER_Y   120
#define PANEL_W          80     /* width of one leaf on screen */
#define DOOR_HALF_H     100     /* half the door height on screen */
#define PERSP_D         220     /* fake-perspective focal distance (bigger = flatter) */

/* The house double doors draw from the WHOLE door texture, one half per leaf:
 * double_door.tim for DOOR_PANEL_OUTER and inr_dbl_dr.tim for DOOR_PANEL_INNER.
 * Both are 4bpp 128x128, which is 32 VRAM words by 128 rows - exactly the
 * footprint of the 8bpp 64x128 half-door TIMs they replace - so each is loaded
 * into that retired half's slot (see SLOT_OUTER below) rather than its own
 * room slot, which other rooms stream over. Both slots are page-aligned at
 * Voff 128, so within the page the left leaf is U[0,63] (outer edge at 0, seam
 * at 63) and the right leaf U[64,127] (seam at 64, outer edge at 127), V
 * [128,255]. Same constants for both variants. */
#define DOOR_L_U_OUTER   0
#define DOOR_L_U_SEAM   63
#define DOOR_R_U_SEAM   64
#define DOOR_R_U_OUTER 127
#define DOOR_V_TOP    128
#define DOOR_V_BOT    255

/* The wood variant (DOOR_PANEL_WOOD) is a SINGLE door: the full 128x128
 * wd_dr.tim (16bpp, no CLUT, Voff 0) on one leaf that swings about its right
 * hinge — same timing, sound, zoom and fades as the double doors. */
#define WOOD_U_FREE     0
#define WOOD_U_HINGE  127
#define WOOD_V_TOP      0
#define WOOD_V_BOT    127

/* DOOR_PANEL_EXIT is the odd one out. The Attic Exit's unlocked door onto the
 * Garden Stairs is TWO separate 64x128 TIMs — xt_dr_lft_hlf and xt_dr_rt_hlf —
 * rather than one leaf image drawn twice mirrored, and BOTH leaves swing away
 * from the camera about their outer hinges. Each is page-aligned at Voff 128
 * (x832 and x896, y128), so U spans 0..63 and V 128..255 exactly like the other
 * double doors; only the U ENDS differ per leaf, because the two images are not
 * mirrors of each other:
 *   left  leaf: U 0 = outer edge,  U 63 = centre seam
 *   right leaf: U 0 = centre seam, U 63 = outer edge  */
#define EXIT_L_U_OUTER   0
#define EXIT_L_U_SEAM   63
#define EXIT_R_U_SEAM    0
#define EXIT_R_U_OUTER  63

/* And it is WIDER than the house doors, because the door it stands in for is.
 * The xt_dr panel in the Attic Exit's north wall spans x[-225,225] y[-467,0]
 * (see attic_exit.h) — 450 wide by 467 tall, very nearly square, where a house
 * door at the shared PANEL_W is 160 by 200. At PANEL_W the transition read as a
 * tall narrow doorway that did not match the one the player had just walked up
 * to, at either end of it: the same panel plays the Garden Stairs -> Garden
 * Courtyard transition too.
 *
 * The height stays at DOOR_HALF_H — widening only is the point, as with the
 * gate below — and the WIDTH is solved for the real door's proportions:
 * 200 * 450/467 = 192 across, VISIBLE. Visible is 2*(W - EXIT_INSET), so W is
 * 106 and the leaves still overlap by a tenth of themselves each. The final
 * dolly takes the outer edge to 96 * ZOOM_MAX/256 = 134 either side of centre,
 * the same reach the garden gate has and still inside the 320-wide screen. */
#define EXIT_PANEL_W    106

/* The two leaves are drawn closer together than their own width, so the closed
 * door has no hairline of background showing down the centre seam. EACH leaf
 * crosses the centre line by 10% of its own width, making the overlapping strip
 * 20% of a leaf. Each is translated inward by that amount, hinge and all, so the
 * swing still pivots about its own outer edge and neither image is stretched. */
#define EXIT_INSET       (EXIT_PANEL_W / 10)

/* DOOR_PANEL_GATE, the garden gate. ONE texture, grdn_gte.tim (4bpp 128x128),
 * one half per leaf, loaded into the slot the old left-leaf TIM grdngtl had:
 * VRAM x544 y128, the RIGHT half of the page the outer double door sits in.
 * At 4bpp that half of the page is U 128..255, so the left leaf is U[128,191]
 * and the right leaf U[192,255]; V is 128..255 as usual. door_anim_draw resets
 * the texture window to no-wrapping, so U past 127 is fine here. Left leaf
 * reads outer-edge-first, right leaf seam-first, exactly as the exit door's
 * pair do.
 *
 * No EXIT_INSET here: the art is see-through, so overlapping the leaves would
 * double-draw the bars down the centre seam instead of hiding a hairline.
 *
 * And it is WIDER than every other variant: a garden gate is a wide, low thing
 * next to a house door, and at the shared PANEL_W it read as a narrow slot. 96
 * is PANEL_W + 20%, giving a 192-wide gate on a 320-wide screen. Height is left
 * at DOOR_HALF_H — widening only is the point. The final dolly takes it to
 * 96 * ZOOM_MAX/256 = 134 either side of centre, which still lands inside the
 * screen; anything much past this would start clipping the hinge off-screen. */
#define GATE_PANEL_W    ((PANEL_W * 12) / 10)   /* 96 */
#define GATE_L_U_OUTER  128
#define GATE_L_U_SEAM   191
#define GATE_R_U_SEAM   192
#define GATE_R_U_OUTER  255

/* DOOR_PANEL_GREENHOUSE, the door between the Stables and the Greenhouse. The
 * WOOD variant's geometry - one leaf, the whole door swinging - on the shared
 * clock and with SFX_DOOR. Three things differ.
 *
 * IT IS HINGED ON ITS LEFT EDGE, where the wooden door is hinged on its right,
 * so it swings open the other way. That is `hinge_sign` in door_anim_draw. The
 * artwork is NOT mirrored to match - it reads the same way round as it always
 * did, only the swing changed.
 *
 * IT IS WIDER. A greenhouse door is a broader thing than a house door, and at
 * the shared PANEL_W it read as a house door with the wrong picture on it. 96 is
 * PANEL_W + 20%, the same widening the garden gate takes and arrived at the same
 * way; the height stays at DOOR_HALF_H, because widening only is the point. The
 * final dolly takes the free edge to 96 * ZOOM_MAX/256 = 134 from the hinge,
 * which still lands inside the screen.
 *
 * AND ITS TEXTURE IS ROOM ART, not a reserved panel. greenhouse door.tim is
 * 4bpp at VRAM x320 y256 - Voff 0 - on a page shared with frnt_dr, red_crpt and
 * dbl_dr_rg. It is therefore NOT read off the CD by door_anim_load_assets; see
 * the note there.
 *
 * >>> IT IS 64x64, NOT 128x128, so U and V run 0..63. It was sub-packed to its
 *     real size (tools/TEXTURING_NOTES.txt PART 5) and these UVs are HAND
 *     WRITTEN here, so shrinking the TIM does not fix them the way it fixes the
 *     mesh's. At 0..127 the panel read three quarters of its area straight off
 *     the end of the texture and into frnt_dr/red_crpt/dbl_dr_rg beside it,
 *     which looked like a double-door panel pasted over the greenhouse door.
 *     ANY hand-written UV in this file must match its TIM's real size. */
#define GH_PANEL_W      ((PANEL_W * 12) / 10)   /* 96 */
#define GH_U_FREE        0
#define GH_U_HINGE      63
#define GH_V_TOP         0
#define GH_V_BOT        63

/* DOOR_PANEL_CATACOMB, the doors inside Chapter 3. The WOOD variant's geometry —
 * one leaf, hinged on its RIGHT edge, the whole door swinging — with its own
 * clock (above), its own sound and its own width.
 *
 * IT IS NARROW, WHERE THE GATE AND THE GREENHOUSE DOOR ARE BROAD, and the number
 * is solved the way the exit door's was rather than picked: the door the player
 * walks up to in the mesh spans 200 wide by 400 tall (x[-300], z[-100,100],
 * y[-1400,-1000] at the Up Down Maze's west wall, and the same proportions at
 * the Catacombs Entry's east end). The panel's height is DOOR_HALF_H*2 = 200, so
 * matching those proportions gives 200 * 200/400 = 100 across. A single leaf's
 * closed width IS its panel width, so CAT_PANEL_W is 100 — a tall, narrow slot
 * of a door, which is what a catacomb has and what the player has just been
 * standing in front of. At the shared PANEL_W of 80 it read very slightly
 * squarer than the real thing; at the gate's 96 it read like a house door.
 *
 * The final dolly takes the free edge to 100 * CAT_ZOOM_MAX/256 = 120 from the
 * hinge, comfortably inside the 320-wide screen — and further inside it than
 * any other variant, because this one's dolly is half the others' (see that
 * define). At the shared ZOOM_MAX it would be 140, which also fitted.
 *
 * ITS TEXTURE IS A FULL 128x128 TILE at Voff 0, so U and V both run 0..127 like
 * the wooden door's and unlike the greenhouse door's 0..63. That is checked
 * rather than assumed — tools/VRAM_MAP.txt lists catacomb inner door.tim as
 * 8bpp, 128x128, at (832,0) — because a hand-written UV in this file that does
 * not match its TIM's real size is the trap the greenhouse door's note records,
 * and here the next 128 texels of that page are whatever the last room left
 * there. */
#define CAT_PANEL_W    100
#define CAT_U_FREE       0
#define CAT_U_HINGE    127
#define CAT_V_TOP        0
#define CAT_V_BOT      127

/* DOOR_PANEL_GAOL, the gaol door between the Gaol Entry and the Gaol Cells. The
 * CATACOMB variant in everything but its shape: the catacomb clock, SFX_CTCMBDR
 * and the half-speed dolly, all through is_cat() below. Two things differ.
 *
 * IT IS TWICE AS WIDE: 2 * CAT_PANEL_W = 200, at the same height — a square
 * panel, which is what the mesh's 400 x 400 barred gate is. Closed, it spans
 * x[60,260] of the 320-wide screen; the dolly scales about the screen centre,
 * so even at CAT_ZOOM_MAX (1.2x) that span is x[36,284] and the leaf never
 * leaves the screen.
 *
 * IT IS HINGED ON ITS LEFT EDGE, where the catacomb door is hinged on its right
 * (hinge_sign -1, the greenhouse door's; the art is not mirrored).
 *
 * gaol door.tim is a FULL 128x128 TILE, 4bpp at (640,0), Voff 0 — checked in
 * tools/VRAM_MAP.txt, per the greenhouse door's warning — so U and V both run
 * 0..127. */
#define GAOL_PANEL_W    (CAT_PANEL_W * 2)   /* 200 */
#define GAOL_U_FREE      0
#define GAOL_U_HINGE   127
#define GAOL_V_TOP       0
#define GAOL_V_BOT     127

/* ==========================================================================
   DOOR_PANEL_FALL — the drop into Asag's arena. NOT A DOOR.
   ==========================================================================
   No leaf, no hinge, no swing and no sound. Four mud quads in a flat 2x2
   square, a long way down the view axis, with the camera accelerating into
   them and fading to black before it gets there. See door_anim.h.

   ---- THE PROJECTION IS DONE BY HAND, AND ON PURPOSE -----------------------
   Everything else in this file is screen-space with a fake-perspective fudge
   (PERSP_D). This one needs a real divide, because the whole effect IS the
   1/z: a plane closing on the camera at constant speed reads as a lift, and
   one closing on t^2 reads as a fall. So a corner at plane offset `o` and
   depth `z` lands at

       screen = CENTRE + o * FALL_FOCAL / z

   FALL_FOCAL is 256 to match gte_SetGeomScreen(256), which is the projection
   every other thing in this game is drawn through — the plane therefore
   foreshortens at the same rate the arena will a second later, rather than at
   some rate of its own that happens to look similar.

   >>> IT DOES NOT USE THE GTE. <<< This runs in STATE_DOOR_ANIM, which draws
   no world and loads no view matrix; four corner divides a frame is cheaper
   than standing one up.

   ---- THE NUMBERS, AND WHERE EACH ONE COMES FROM ---------------------------
   FALL_SIDE is the square's world size. 2048 is the scale of the room being
   fallen into — the arena is 3000 across — so the mud reads as ground rather
   than as a texture swatch.

   The on-screen half-size is (FALL_SIDE/2) * FALL_FOCAL / z = 262144/z, which
   pins both ends of the travel:
     Z_FAR  4096  ->  64 px half: a 128 px square of mud in the middle of a
                      320x240 screen. Small, clearly distant, clearly a floor.
     Z_NEAR  600  -> 437 px half: past 160 and 120 in both axes, so the mud
                      covers the screen completely and nothing can be seen
                      past its edge at the moment the fade finishes.

   THE CLOCK IS ONE RUSH WITH BOTH FADES INSIDE IT, not the doors' five-stage
   sequence: 150 frames (2.5 s) end to end, fading up over the first 36 while
   ALREADY MOVING, and down over the last 45.

   The fade-out is timed to END on the last frame rather than to start on it,
   which is what "fading out before they collide" actually needs. At frame 105,
   where it begins, the depth is 2389 and the half-size 110 px — the plane's
   edges are still on screen and it plainly has somewhere left to fall. By frame
   150 it is 437 px and covers the screen completely, and the screen is black by
   then, so nothing is ever visible past the mud's edge. The camera never
   reaches the plane: z bottoms out at Z_NEAR and the state ends there.

   2.5 s IS SHORTER THAN EVERY DOOR, and that is fine. The note in
   main.c's STATE_LOADING about a transition's "five seconds of runway" is about
   the black screen being continuous across the blocking CD read, not about the
   transition pre-loading anything — the read happens after this finishes and
   pumps its own loading screen. A fall wants to be quick.

   THE UVs ARE 0..127 AND MUST STAY THERE. Each sub-quad carries one whole copy
   of mud, so the square tiles 2x2. mud.tim is 128 texels wide at VRAM x384 and
   "Boss Wall" is the NEXT 128 texels of the same 8bpp page, so a u of 128 or
   more samples the arena's wall instead of its floor — the same hand-written-UV
   trap the greenhouse door's note in door_anim.h records, and the reason
   door_anim_draw resets the texture window to no-wrapping. */
#define FALL_FOCAL       256
#define FALL_SIDE       2048
#define FALL_HALF       (FALL_SIDE / 2)
#define FALL_Z_FAR      4096
#define FALL_Z_NEAR      600
#define FALL_T_LO          0
#define FALL_T_HI        127

#define FALL_RUSH_FRAMES     150   /* 2.5 s: the whole thing. z runs FAR->NEAR */
#define FALL_FADE_IN_FRAMES   36   /* 0.6 s up from black, already moving      */
#define FALL_FADE_OUT_FRAMES  45   /* 0.75 s down, ENDING on the last frame    */
#define FALL_TOTAL_FRAMES    FALL_RUSH_FRAMES
#define FALL_FADE_START      (FALL_TOTAL_FRAMES - FALL_FADE_OUT_FRAMES)  /* 105 */

/* ==========================================================================
   DOOR_PANEL_DESTINY — Destiny's Door. The double door, both leaves, x3.
   ==========================================================================
   THE CLOCK is the shared one with every stage tripled ("it will take 3 times
   as long"), the dolly window too, so the camera pushes in at a third of the
   speed over the last 6 seconds and still lands on the fade-out:

       frame   0   fading up from black, both leaves shut
       frame 180   fully up; held shut
       frame 270   both leaves begin to swing
       frame 630   wide open; held
       frame 720   fade to black begins
       frame 900   black; STATE_LOADING takes over (15 s)

   THE GEOMETRY is the exit door's - both leaves swing away about their outer
   hinges - with one image split down the middle (destinys door.tim, 8bpp
   128x128 at x768 y0, Voff 0: left leaf U 0..63, right leaf U 64..127, V
   0..127, checked against tools/VRAM_MAP.txt per the greenhouse door's
   warning). 4:3, the door's own proportions in the Chamber of Destiny (800 x
   600): 2 x 112 wide by 2 x 84 tall, so the final 1.4x dolly takes the hinges
   to 157 from centre, inside the 320-wide screen. */
#define DST_FADE_IN_FRAMES   (FADE_IN_FRAMES     * 3)   /* 180 */
#define DST_HOLD_CLOSED      (HOLD_CLOSED_FRAMES * 3)   /*  90 */
#define DST_SWING_FRAMES     (SWING_FRAMES       * 3)   /* 360 */
#define DST_HOLD_OPEN        (HOLD_OPEN_FRAMES   * 3)   /*  90 */
#define DST_FADE_FRAMES      (FADE_FRAMES        * 3)   /* 180 */
#define DST_ZOOM_FRAMES      (ZOOM_FRAMES        * 3)   /* 360 */
#define DST_SWING_START      (DST_FADE_IN_FRAMES + DST_HOLD_CLOSED)
#define DST_FADE_START       (DST_SWING_START + DST_SWING_FRAMES + DST_HOLD_OPEN)
#define DST_TOTAL_FRAMES     (DST_FADE_START + DST_FADE_FRAMES)
/* THE SOUNDS, three of them, per the brief (all SND_BANK_PLINTH, which both
   rooms load - see sound.h):
     DESTINY1 "when the door first appears"   - frame 1, the first tick of the
              fade up from black (door_anim_update increments before testing,
              so frame 0 is never seen there).
     DESTINY2 "as it opens"                    - the frame the leaves start.
     DESTINY3 "after the camera has moved through it, but before the room
              loads" - the dolly runs out on the last frame, together with the
              fade, and door_anim_finished hands that frame to STATE_LOADING. */
#define DST_SFX1_FRAME       1                     /*   0.0 s */
#define DST_SFX2_FRAME       DST_SWING_START       /* 270, 4.5 s */
#define DST_SFX3_FRAME       DST_TOTAL_FRAMES      /* 900, 15 s  */
#define DST_PANEL_W         112
#define DST_HALF_H           84
#define DST_L_U_OUTER         0
#define DST_L_U_SEAM         63
#define DST_R_U_SEAM         64
#define DST_R_U_OUTER       127
#define DST_V_TOP             0
#define DST_V_BOT           127

/* ==========================================================================
   DOOR_PANEL_HEAVEN - the gold gate. Destiny's geometry, the shared clock x2.
   ==========================================================================
       frame   0   fading up from black, both leaves shut
       frame 120   fully up; held shut
       frame 180   both leaves begin to swing inwards (SFX_GATE)
       frame 420   wide open - and the camera starts to move through
       frame 480   fade to black begins, the dolly still going
       frame 600   black; STATE_LOADING takes over (10 s)
   The dolly window is the hold open plus the fade, so it begins on the frame
   the leaves stop ("both sides open inwards slowly BEFORE the camera moves
   through") and lands on the fade-out like every other variant's.

   THE GEOMETRY: two SQUARE leaves (the gate's own, 855 x 854 in Heavens
   Gate), 112 a side, so 224 x 112 overall; the final 1.4x dolly takes the
   hinges to 157 from centre, inside the 320-wide screen. Each leaf is the
   whole of its own 4bpp 128x128 texture (U 0..127, V 0..127, Voff 0). */
#define HVN_FADE_IN_FRAMES   (FADE_IN_FRAMES     * 2)   /* 120 */
#define HVN_HOLD_CLOSED      (HOLD_CLOSED_FRAMES * 2)   /*  60 */
#define HVN_SWING_FRAMES     (SWING_FRAMES       * 2)   /* 240 */
#define HVN_HOLD_OPEN        (HOLD_OPEN_FRAMES   * 2)   /*  60 */
#define HVN_FADE_FRAMES      (FADE_FRAMES        * 2)   /* 120 */
#define HVN_SWING_START      (HVN_FADE_IN_FRAMES + HVN_HOLD_CLOSED)
#define HVN_FADE_START       (HVN_SWING_START + HVN_SWING_FRAMES + HVN_HOLD_OPEN)
#define HVN_TOTAL_FRAMES     (HVN_FADE_START + HVN_FADE_FRAMES)
#define HVN_ZOOM_FRAMES      (HVN_HOLD_OPEN + HVN_FADE_FRAMES)   /* 180 */
#define HVN_PANEL_W         112
#define HVN_HALF_H           56
#define HVN_U_LO              0
#define HVN_U_HI            127
#define HVN_V_TOP             0
#define HVN_V_BOT           127

/* ==========================================================================
   DOOR_PANEL_ANZU - the anzu gate. The single wooden door's swing, on the
   garden gate's clock (GATE_*: SFX_GATE at 60, the swing cut to the clip),
   on a leaf the gate's own 2:3 shape and nearly the screen's height.
   ==========================================================================
   ONE LEAF, TWO QUADS: anzu gate top above the seam, anzu gate bottom below
   it, both whole 128x128 textures at Voff 0. The seam's free-edge corner
   stays at DOOR_CENTER_Y as the leaf foreshortens about it, so the two
   halves stay joined through the whole swing. */
#define ANZU_PANEL_W        144
#define ANZU_HALF_H         108
#define ANZU_U_FREE           0
#define ANZU_U_HINGE        127
#define ANZU_V_TOP            0
#define ANZU_V_BOT          127

/* 14: DOOR_PANEL_GAOL_UW (10) and DOOR_PANEL_HEAVEN_TOWARD (12) are request
   ids that door_anim_start turns into DOOR_PANEL_GAOL / DOOR_PANEL_HEAVEN, so
   their slots in the tables below are never used. */
#define DOOR_PANEL_COUNT 14

static int32_t  anim_timer  = 0;
static int      anim_active = 0;
static int      anim_variant = DOOR_PANEL_OUTER;   /* which door texture to draw */
static int      heaven_toward = 0;  /* the gold gate's leaves open TOWARDS the
                                       camera (DOOR_PANEL_HEAVEN_TOWARD) */

/* One tpage/clut pair per variant (indexed by DOOR_PANEL_*). For the single-leaf
 * doors and the double doors drawn from two halves of one image this is the
 * whole story. */
static uint16_t panel_tpage[DOOR_PANEL_COUNT];
static uint16_t panel_clut [DOOR_PANEL_COUNT];
/* The RIGHT leaf of the one variant whose leaves are different images rather
 * than two halves of one image (DOOR_PANEL_EXIT). Its left leaf uses the
 * panel_* entry above; the others leave this unset. */
static uint16_t panel_r_tpage[DOOR_PANEL_COUNT];
static uint16_t panel_r_clut [DOOR_PANEL_COUNT];
static int      tex_loaded  = 0;

/* ------------------------------------------------------------ asset loading */
/* Mirrors fatdoors_load_assets: a CD read + LoadImage, done ONCE at startup.
 * LoadImage is only safe before the per-frame draw loop begins (see
 * tools/TEXTURING_NOTES.txt) — never call this mid-game. */
/* Where a panel goes in VRAM when it is NOT where its own .tim says. */
typedef struct {
    int16_t x, y;     /* pixel rect origin, VRAM words */
    int16_t cx, cy;   /* CLUT origin */
} PanelSlot;

/* THE THREE WHOLE-DOOR PANELS ARE ROOM ART LOADED SOMEWHERE ELSE. double_door,
   inr_dbl_dr and grdn_gte each have a room slot of their own that other rooms
   stream over, so the transition cannot draw from there. Each is instead put
   up a second time, here, into the slot (and CLUT) of the half-door TIM it
   replaced. Those were reserved for exactly this and nothing else writes them
   except the Lumberer, which door_anim_restore_panels answers. A 4bpp 128x128
   door is the same 32x128 words as the 8bpp 64x128 half it stands in for. */
static const PanelSlot SLOT_OUTER = { 512, 128,   0, 487 };  /* was dbl_dr_hlf      */
static const PanelSlot SLOT_INNER = { 576, 128,   0, 502 };  /* was inr_dbl_dr_half */
static const PanelSlot SLOT_GATE  = { 544, 128, 672, 493 };  /* was grdngtl         */

/* Load one door-panel TIM into VRAM and record its tpage/clut through the given
 * pointers. `at` moves it (pixels and CLUT) off the slot its header names;
 * NULL leaves it there. Returns 1 on success. */
static int load_panel_to(const char *path, const PanelSlot *at,
                         uint16_t *tpage_out, uint16_t *clut_out) {
    CdlFILE file;
    if (!CdSearchFile(&file, (char *)path)) return 0;

    int   sectors = (file.size + 2047) / 2048;
    void *buf     = malloc(sectors * 2048);
    if (!buf) return 0;

    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)buf, CdlModeSpeed);
    CdReadSync(0, NULL);

    TIM_IMAGE tim;
    GetTimInfo((uint32_t *)buf, &tim);
    RECT prect = *tim.prect;
    RECT crect = (tim.mode & 0x8) ? *tim.crect : prect;
    if (at) {
        prect.x = at->x;  prect.y = at->y;
        crect.x = at->cx; crect.y = at->cy;
    }
    LoadImage(&prect, tim.paddr);
    DrawSync(0);
    if (tim.mode & 0x8) {
        LoadImage(&crect, tim.caddr);
        DrawSync(0);
        *clut_out = getClut(crect.x, crect.y);
    }
    *tpage_out = getTPage(tim.mode & 0x3, 0, prect.x, prect.y);

    free(buf);
    return 1;
}

/* ---- THE THREE PANEL HALVES CHAPTER 3 BORROWS -----------------------------
   >>> A PANEL USED TO BE A STARTUP READ AND NOTHING COULD EVER TAKE ITS PAGE.
   <<< door_anim_load_assets() ran once in main()'s init block, LoadImage'd every
   leaf and freed the buffer, so overwriting one of those rects was permanent for
   the run: there was no way to put it back, and a door opened afterwards drew
   whatever had landed there. That is the same trap the zombie pair was in before
   the Crawler, and it is why tools/VRAM_MAP.txt reports the Voff-128 band as
   full when a third of it is art the Catacombs never draws.

   door_anim_restore_panels() is the way back. These leaves sit in or beside
   the two pages the Lumberer's sheet takes (src/lumberer.h):

     double_door   x[512,544) y128   DOOR_PANEL_OUTER, both leaves
     grdn_gte      x[544,576) y128   DOOR_PANEL_GATE, both leaves
     xt_dr_lft_hlf x[832,864) y128   DOOR_PANEL_EXIT's left leaf
     xt_dr_rt_hlf  x[896,928) y128   DOOR_PANEL_EXIT's right leaf

   Since the Lumberer went 4bpp its halves are 64 words wide (x[448,512) and
   x[832,896)), so of these only xt_dr_lft_hlf is actually overwritten now. The
   restore still puts all of them back: it is one gated read each, and it means
   the next sheet that grows does not have to remember this list.

   IT RE-READS FROM THE DISC RATHER THAN FROM A texmgr COPY, and that is the
   whole reason it is affordable. A texmgr registration would make these ~35 KB
   resident in the MANSION, GARDEN and RABISU banks — a permanent tax on the
   tightest bank in the game (476 KB) to solve a Catacombs problem. A CD read
   costs nothing at rest and lands inside STATE_LOADING, which is already reading
   a 60-118 KB mesh with the drive spun up.

   AND IT IS GATED, so the ordinary case pays nothing at all: `panels_taken` is
   set by whoever overwrites the pages and cleared here, so the reads happen on
   the ONE transition that leaves Chapter 3 and on no other door in the game. */
static int panels_taken = 0;

void door_anim_panels_taken(void) { panels_taken = 1; }

/* Load into a variant's own slot — what every variant's single/left leaf wants. */
static int load_panel(const char *path, int variant) {
    return load_panel_to(path, NULL, &panel_tpage[variant], &panel_clut[variant]);
}

/* ...and into the right-leaf slot, for the one variant that has one. */
static int load_panel_r(const char *path, int variant) {
    return load_panel_to(path, NULL, &panel_r_tpage[variant], &panel_r_clut[variant]);
}

/* A whole-door texture into its reserved panel slot (see SLOT_OUTER above). */
static int load_panel_at(const char *path, const PanelSlot *at, int variant) {
    return load_panel_to(path, at, &panel_tpage[variant], &panel_clut[variant]);
}

void door_anim_load_assets(void) {
    int ok = load_panel_at("\\DBLDOOR.TIM;1", &SLOT_OUTER, DOOR_PANEL_OUTER);
    load_panel_at("\\INRDBLDR.TIM;1", &SLOT_INNER, DOOR_PANEL_INNER);
    /* wd_dr is also loaded by fatdoors_load_assets (same VRAM rect, 768,256);
       re-reading it here just records its tpage the same way as the others. */
    load_panel("\\WDDR.TIM;1", DOOR_PANEL_WOOD);
    /* The exit door's two leaves: the left in the variant's own slot, the right
       in its own pair — this is the one variant whose leaves are different
       images rather than one image drawn twice. */
    load_panel("\\TEX\\XTDRLHLF.TIM;1", DOOR_PANEL_EXIT);
    load_panel_r("\\TEX\\XTDRRHLF.TIM;1", DOOR_PANEL_EXIT);
    /* The garden gate: one texture, both leaves (see GATE_L_U_OUTER). */
    load_panel_at("\\TEX\\GRDNGTE.TIM;1", &SLOT_GATE, DOOR_PANEL_GATE);
    /* The greenhouse door: HEADER ONLY, no CD read and no LoadImage.
       Every panel above lives in a VRAM rect nobody else writes, so loading it
       once at startup settles it for the whole run. This one does not: its
       texture is the Greenhouse's own room art at x320 y256, a page that
       frnt_dr, red_crpt and dbl_dr_rg all stream over, so a copy put up here
       would be gone the first time the player walked into Reception.

       It does not need one. This panel is only ever drawn on the transition
       between the Stables and the Greenhouse, both of which are in the
       garden-west VRAM bank, and BOTH of them upload greenhouse door.tim on
       entry (stables_upload_textures owns it; greenhouse_upload_textures calls
       that function wholesale, partly for this reason). So whichever side the
       player triggers the door from, the pixels are already in VRAM - and a
       tpage/clut is a pair of compile-time constants, not something that has to
       be discovered by reading the file back off the disc. */
    panel_tpage[DOOR_PANEL_GREENHOUSE] = TIM_TPAGE_GRNHSDR;
    panel_clut [DOOR_PANEL_GREENHOUSE] = TIM_CLUT_GRNHSDR;
    /* The catacomb inner door: HEADER ONLY too, on the greenhouse door's
       argument exactly. Its texture is the Catacombs Entry's own room art at
       x832 y0 - a page con_tile, double_door, drain, opn_drwr, plinth, stables
       wood and xt_dr_cg all stream over - so a copy put up here at startup would
       be gone the first time the player walked into the conservatory, long
       before Chapter 3 ever came up.

       It does not need one. This panel is only ever drawn on a transition
       BETWEEN two Chapter 3 rooms, and every one of those rooms uploads catacomb
       inner door.tim on entry (catacombs_entry_upload_textures owns it;
       up_down_maze_upload_textures calls catacombs_entry_upload_inner_door for
       partly this reason). So whichever side the player triggers from, the
       pixels are already in VRAM - and a tpage/clut is a pair of compile-time
       constants, not something that has to be discovered by reading the file
       back off the disc. */
    panel_tpage[DOOR_PANEL_CATACOMB] = TIM_TPAGE_CTCMBDR;
    panel_clut [DOOR_PANEL_CATACOMB] = TIM_CLUT_CTCMBDR;
    /* The gaol door: HEADER ONLY, on the catacomb door's argument. It is the
       Gaol Entry's room art on the arms' page (x640 y0), which half of Chapter 3
       takes turns on, and both rooms its transition joins put it up on entry. */
    panel_tpage[DOOR_PANEL_GAOL] = TIM_TPAGE_GAOLDOOR;
    panel_clut [DOOR_PANEL_GAOL] = TIM_CLUT_GAOLDOOR;
    /* Destiny's Door: HEADER ONLY, on the same argument. Hero's Plinth's own
       art at x768 y0, uploaded on entry to both rooms the transition joins. */
    panel_tpage[DOOR_PANEL_DESTINY] = TIM_TPAGE_DSTNYDR;
    panel_clut [DOOR_PANEL_DESTINY] = TIM_CLUT_DSTNYDR;
    /* The gold gate: HEADER ONLY, on the same argument, and a texture per
       leaf as the exit door has. Heavens Gate's own art at x576 y0 / x704 y0,
       uploaded on entry to both rooms the transition joins. */
    panel_tpage  [DOOR_PANEL_HEAVEN] = TIM_TPAGE_HVNGTL;
    panel_clut   [DOOR_PANEL_HEAVEN] = TIM_CLUT_HVNGTL;
    panel_r_tpage[DOOR_PANEL_HEAVEN] = TIM_TPAGE_HVNGTR;
    panel_r_clut [DOOR_PANEL_HEAVEN] = TIM_CLUT_HVNGTR;
    /* The anzu gate: HEADER ONLY, on the same argument - Stairway to Heaven's
       own art, the top half on the leaf's upper quad and the bottom half on
       its lower (the _r pair). */
    panel_tpage  [DOOR_PANEL_ANZU] = TIM_TPAGE_ANZUGTT;
    panel_clut   [DOOR_PANEL_ANZU] = TIM_CLUT_ANZUGTT;
    panel_r_tpage[DOOR_PANEL_ANZU] = TIM_TPAGE_ANZUGTB;
    panel_r_clut [DOOR_PANEL_ANZU] = TIM_CLUT_ANZUGTB;
    /* The outer door is the default/fallback; require at least it to draw. */
    if (ok) tex_loaded = 1;
}

/* Put back the three leaves listed above, and only if something has taken them.
   Called from main.c's STATE_LOADING block for any destination outside
   TEXBANK_CATACOMBS, with the GPU already idled for that block's other uploads.

   >>> THE PANEL HAS TO BE IN VRAM BEFORE ITS DOOR STARTS OPENING, NOT AFTER.
   <<< door_anim draws its panel BETWEEN the outgoing room's last update and
   STATE_LOADING, so the restore cannot live on the far side of the transition
   that uses it — it has to have run on entry to the room the player is standing
   in. Restoring on entry to every non-Catacombs room is what guarantees that,
   and it is why this is keyed on the DESTINATION's bank rather than on the one
   being left.

   The three rooms that actually open these panels are the Attic Exit
   (DOOR_PANEL_EXIT), the Garden Stairs (EXIT and GATE) and the Garden Courtyard
   (EXIT) — none of them in Chapter 3, so there is no room that both borrows
   these pages and needs them. */
void door_anim_restore_panels(void) {
    if (!panels_taken) return;
    panels_taken = 0;
    load_panel_at("\\DBLDOOR.TIM;1",      &SLOT_OUTER, DOOR_PANEL_OUTER);
    load_panel   ("\\TEX\\XTDRLHLF.TIM;1", DOOR_PANEL_EXIT);
    load_panel_r ("\\TEX\\XTDRRHLF.TIM;1", DOOR_PANEL_EXIT);
    load_panel_at("\\TEX\\GRDNGTE.TIM;1",  &SLOT_GATE,  DOOR_PANEL_GATE);
}

/* ------------------------------------------------------------- state machine */
void door_anim_start(int variant) {
    /* THE GAOL DOOR'S TWO HOMES. DOOR_PANEL_GAOL_UW is a request, not a
       variant: the gaol transition on the Lava Maze's copy of the art (x576
       y0), because in Chapter 4 the original's page is the sky's. The pair is
       re-picked on EVERY start so neither home can leak into the other's
       transition. */
    /* THE GOLD GATE THE WAY UP: DOOR_PANEL_HEAVEN, its leaves swinging towards
       the camera instead of away. Re-picked on every start, like the gaol's. */
    heaven_toward = (variant == DOOR_PANEL_HEAVEN_TOWARD);
    if (heaven_toward) variant = DOOR_PANEL_HEAVEN;
    int gaol_uw = (variant == DOOR_PANEL_GAOL_UW);
    if (gaol_uw) variant = DOOR_PANEL_GAOL;
    panel_tpage[DOOR_PANEL_GAOL] = gaol_uw ? TIM_TPAGE_GAOLDRUW : TIM_TPAGE_GAOLDOOR;
    panel_clut [DOOR_PANEL_GAOL] = gaol_uw ? TIM_CLUT_GAOLDRUW  : TIM_CLUT_GAOLDOOR;

    anim_timer   = 0;
    anim_active  = 1;
    anim_variant = (variant >= 0 && variant < DOOR_PANEL_COUNT) ? variant
                                                                : DOOR_PANEL_OUTER;
    /* THE FALL READS ITS TEXTURE OFF THE DISC HERE, and it is the only variant
       that does. Every panel above is either put in VRAM once at startup into a
       rect nobody else writes, or (the greenhouse door) guaranteed to be in VRAM
       already because both ends of its transition upload it. Neither is true of
       the arena's mud: this transition draws BEFORE STATE_LOADING, so the
       destination room's uploader has not run and what is at x384 y0 is still
       The Hatch's art.

       So it is streamed now, into the same rect and the same recorded
       tpage/clut the room itself will use — see asag_arena_upload_mud(), which
       owns the DrawSync and the cdaudio bracket that makes a mid-game LoadImage
       legal. Reading the pair back rather than caching it is deliberate: the
       room is the authority on where its own art landed. */
    if (anim_variant == DOOR_PANEL_FALL) {
        asag_arena_upload_mud();
        panel_tpage[DOOR_PANEL_FALL] = asag_arena_tex_page(ASAG_TEX_MUD);
        panel_clut [DOOR_PANEL_FALL] = asag_arena_tex_clut(ASAG_TEX_MUD);
    }
    /* Kill every monster sound the moment the transition begins: from here the
       area update stops running, so a looped scuttle/writhe would otherwise
       follow the player into the next room. */
    world_silence_monsters();
    /* The door sound starts when the fade-in finishes (see door_anim_update),
       so it lines up with the door becoming fully visible, not with the black. */
}

/* The clock. Every variant but the gate runs on the shared timing at the top of
 * the file; the gate's swing is cut to the length of its own sound and pushes
 * the fade and the total out with it. Kept as four accessors rather than four
 * `if`s scattered through the file so there is one place the two clocks are
 * stated, and so a third variant with its own timing is a one-line change. */
/* THREE CLOCKS NOW. The fall has no swing at all, so its swing_* answers are
   never read — the fall branch of door_anim_draw returns before swing_angle()
   is reached. Only its fade and its total matter here, and they matter because
   door_anim_finished() is what hands off to STATE_LOADING. */
/* FOUR CLOCKS NOW, and the catacomb door brought a fifth accessor with it:
   fade_in_frames(). Every variant before it faded up over the shared 60 and
   started its swing at or after that frame, so the fade-in was only ever read by
   the intensity ramp and never had to differ from it; this one swings THROUGH
   its own fade-in, so the two numbers come apart. See CAT_FADE_IN_FRAMES. */
/* "gate" is the GATE CLOCK, not the garden gate's texture: the anzu gate
   runs on it too - its timing and its SFX_GATE - and differs only in
   geometry, which door_anim_draw decides by variant. */
static int is_gate(void)             { return anim_variant == DOOR_PANEL_GATE ||
                                              anim_variant == DOOR_PANEL_ANZU; }
static int is_fall(void)             { return anim_variant == DOOR_PANEL_FALL; }
/* "cat" is the CATACOMB CLOCK, not the catacomb texture: the gaol door runs on
   it too — its timing, its SFX_CTCMBDR, its half-speed dolly — and differs only
   in geometry, which door_anim_draw's single-leaf branch decides by variant. */
static int is_cat(void)              { return anim_variant == DOOR_PANEL_CATACOMB ||
                                              anim_variant == DOOR_PANEL_GAOL;     }
/* FIVE CLOCKS: Destiny's Door is the shared one, every stage x3, so it brings
   two more accessors - the fade-OUT length and the dolly window, the two the
   other clocks all share. */
static int is_destiny(void)          { return anim_variant == DOOR_PANEL_DESTINY; }
/* SIX: the gold gate, the shared clock x2 with its own dolly window. */
static int is_heaven(void)           { return anim_variant == DOOR_PANEL_HEAVEN; }
static int32_t swing_start(void)     { return is_heaven()  ? HVN_SWING_START :
                                              is_destiny() ? DST_SWING_START :
                                              is_cat()  ? CAT_SWING_START   :
                                              is_gate() ? GATE_SWING_START  : SWING_START;  }
static int32_t swing_frames(void)    { return is_heaven()  ? HVN_SWING_FRAMES :
                                              is_destiny() ? DST_SWING_FRAMES :
                                              is_cat()  ? CAT_SWING_FRAMES  :
                                              is_gate() ? GATE_SWING_FRAMES : SWING_FRAMES; }
static int32_t fade_in_frames(void)  { return is_heaven()  ? HVN_FADE_IN_FRAMES :
                                              is_destiny() ? DST_FADE_IN_FRAMES :
                                              is_cat()  ? CAT_FADE_IN_FRAMES
                                                        : FADE_IN_FRAMES;                   }
static int32_t fade_start(void)      { return is_heaven()  ? HVN_FADE_START :
                                              is_destiny() ? DST_FADE_START :
                                              is_fall() ? FALL_FADE_START   :
                                              is_cat()  ? CAT_FADE_START    :
                                              is_gate() ? GATE_FADE_START   : FADE_START;   }
static int32_t total_frames(void)    { return is_heaven()  ? HVN_TOTAL_FRAMES :
                                              is_destiny() ? DST_TOTAL_FRAMES :
                                              is_fall() ? FALL_TOTAL_FRAMES :
                                              is_cat()  ? CAT_TOTAL_FRAMES  :
                                              is_gate() ? GATE_TOTAL_FRAMES : TOTAL_FRAMES; }
static int32_t fade_frames(void)     { return is_heaven()  ? HVN_FADE_FRAMES :
                                              is_destiny() ? DST_FADE_FRAMES : FADE_FRAMES; }
static int32_t zoom_frames(void)     { return is_heaven()  ? HVN_ZOOM_FRAMES :
                                              is_destiny() ? DST_ZOOM_FRAMES : ZOOM_FRAMES; }

void door_anim_update(void) {
    if (!anim_active) return;
    anim_timer++;
    /* The gate has a sound of its own — see DOOR_PANEL_GATE in door_anim.h —
       and the FALL has none: the drop in the yard that leads into it is silent
       too, and the brief asks for the rush of the plane and nothing over it. */
    if (is_fall()) return;
    /* DESTINY'S DOOR HAS THREE CUES OF ITS OWN, never SFX_DOOR (see DST_SFX_*):
       DESTINY1 as the door first appears, DESTINY2 as the leaves begin to
       open, DESTINY3 once the camera is through - the dolly and the fade both
       end on DST_TOTAL_FRAMES, the frame door_anim_finished hands over to
       STATE_LOADING, so it rings out before the room loads. All three are
       SND_BANK_PLINTH, the bank of both rooms this door joins. */
    /* THE GOLD GATE: SFX_GATE as the leaves begin to move, and nothing on
       the shared fade-in frame (it is still coming up out of black then). */
    if (is_heaven()) {
        if (anim_timer == HVN_SWING_START) sound_play(SFX_GATE);
        return;
    }
    if (is_destiny()) {
        if      (anim_timer == DST_SFX1_FRAME) sound_play(SFX_DESTINY1);
        else if (anim_timer == DST_SFX2_FRAME) sound_play(SFX_DESTINY2);
        else if (anim_timer == DST_SFX3_FRAME) sound_play(SFX_DESTINY3);
        return;
    }
    /* THE CATACOMB DOOR'S SOUND FRAME IS NOT ITS FADE-IN FRAME. Every other
       variant plays on the frame the door becomes fully visible, because for
       those two that is the same frame; this one comes up out of black at 30,
       holds shut, and only starts to move at 60. The brief states the sound as
       an absolute 1 second from the start of the transition, so CAT_SFX_FRAME
       says that and nothing else. It currently coincides with the end of the
       pause; see the note by that define for why nothing relies on it. */
    if (is_cat()) {
        if (anim_timer == CAT_SFX_FRAME) sound_play(SFX_CTCMBDR);
        return;
    }
    if (anim_timer == FADE_IN_FRAMES)
        sound_play(is_gate() ? SFX_GATE : SFX_DOOR);
}

int door_anim_finished(void) {
    if (anim_active && anim_timer >= total_frames()) {
        anim_active = 0;
        return 1;
    }
    return 0;
}

int door_anim_active(void) {
    return anim_active;
}

/* Swinging-leaf angle in GTE units (0 = closed, 1024 = 90deg open), with an
 * ease-out curve so the door flings open then settles. */
static int32_t swing_angle(void) {
    int32_t start = swing_start(), frames = swing_frames();
    if (anim_timer <= start)          return 0;
    if (anim_timer >= start + frames) return 1024;
    int32_t t   = (anim_timer - start) * 256 / frames;   /* 0..256 */
    int32_t inv = 256 - t;
    int32_t eased = 256 - (inv * inv / 256);   /* ease-out, 0..256 */
    return eased * 1024 / 256;                 /* 0..1024 */
}

/* How far the dolly travels, per variant. ZOOM_FRAMES is shared — every variant
 * moves over the same final two seconds — so this constant alone is the dolly's
 * SPEED. See CAT_ZOOM_MAX for why the catacomb door halves this rather than
 * stretching the window. */
static int32_t zoom_max(void) { return is_cat() ? CAT_ZOOM_MAX : ZOOM_MAX; }

/* Camera dolly: door scale about screen centre, 256 = 1.0x. Ramps from 1.0x up
 * to zoom_max() over the final ZOOM_FRAMES — measured back from whichever total
 * this variant runs to, so the dolly always lands on the fade-out. */
static int32_t zoom_factor(void) {
    int32_t zf = zoom_frames();
    int32_t zoom_start = total_frames() - zf;
    if (anim_timer <= zoom_start) return 256;
    int32_t zt = anim_timer - zoom_start;
    if (zt > zf) zt = zf;
    return 256 + (zoom_max() - 256) * zt / zf;
}

/* ----------------------------------------------------------------- rendering */
/* Emit one textured quad (TL, TR, BL, BR order) at OT index 200. All corners are
 * scaled by `zoom` (256 = 1.0x) about screen centre for the camera dolly.
 * `tpage`/`clut` are passed rather than read from anim_variant because the exit
 * door's two leaves come from different TIMs. */
static void emit_panel_tex(RenderContext *ctx, uint8_t *buf_end,
                       uint16_t tpage, uint16_t clut,
                       int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                       int32_t x2, int32_t y2, int32_t x3, int32_t y3,
                       int u0, int v0, int u1, int v1,
                       int u2, int v2, int u3, int v3,
                       int32_t intensity, int32_t zoom) {
    if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) return;

#define ZX(x) (DOOR_CENTER_X + ((x) - DOOR_CENTER_X) * zoom / 256)
#define ZY(y) (DOOR_CENTER_Y + ((y) - DOOR_CENTER_Y) * zoom / 256)
    x0 = ZX(x0); y0 = ZY(y0);  x1 = ZX(x1); y1 = ZY(y1);
    x2 = ZX(x2); y2 = ZY(y2);  x3 = ZX(x3); y3 = ZY(y3);
#undef ZX
#undef ZY

    POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(poly);
    setRGB0(poly, (uint8_t)intensity, (uint8_t)intensity, (uint8_t)intensity);
    poly->x0 = (int16_t)x0; poly->y0 = (int16_t)y0;
    poly->x1 = (int16_t)x1; poly->y1 = (int16_t)y1;
    poly->x2 = (int16_t)x2; poly->y2 = (int16_t)y2;
    poly->x3 = (int16_t)x3; poly->y3 = (int16_t)y3;
    poly->u0 = (uint8_t)u0; poly->v0 = (uint8_t)v0;
    poly->u1 = (uint8_t)u1; poly->v1 = (uint8_t)v1;
    poly->u2 = (uint8_t)u2; poly->v2 = (uint8_t)v2;
    poly->u3 = (uint8_t)u3; poly->v3 = (uint8_t)v3;
    poly->tpage = tpage;
    poly->clut  = clut;
    addPrim(&ctx->buffers[ctx->active_buffer].ot[200], poly);
    ctx->next_packet += sizeof(POLY_FT4);
}

/* The common case: draw with the current variant's own texture. */
#define emit_panel(ctx, buf_end, ...) \
    emit_panel_tex((ctx), (buf_end), panel_tpage[anim_variant], \
                   panel_clut[anim_variant], __VA_ARGS__)

void door_anim_draw(RenderContext *ctx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    /* Full-screen black background (covers the room/sky clear colour). */
    if (ctx->next_packet + sizeof(TILE) <= buf_end) {
        TILE *bg = (TILE *)ctx->next_packet;
        setTile(bg);
        setXY0(bg, 0, 0);
        setWH(bg, SCREEN_XRES, SCREEN_YRES);
        setRGB0(bg, 0, 0, 0);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_LENGTH - 1], bg);
        ctx->next_packet += sizeof(TILE);
    }

    if (!tex_loaded) return;

    /* Reset the GPU texture window to the full page. The kitchen renderer leaves
     * a 128x128 window active, which would otherwise wrap our V coords (128..255)
     * back to 0..127 and draw the wrong texels. RECT {0,0,0,0} = no wrapping. */
    if (ctx->next_packet + sizeof(DR_TWIN) <= buf_end) {
        RECT     tw   = { 0, 0, 0, 0 };
        DR_TWIN *twin = (DR_TWIN *)ctx->next_packet;
        setTexWindow(twin, &tw);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[300], twin);
        ctx->next_packet += sizeof(DR_TWIN);
    }

    /* ---- THE FALL. It shares nothing below this point but the black
     * background and the texture window, so it is handled here and returns.
     *
     * FOUR QUADS, 2x2, one copy of mud each. The subdivision is not decoration:
     * a single quad the size of this plane would be interpolated across the
     * whole screen from four corners, and the PS1 has no perspective-correct
     * texturing - the affine warp on one enormous face rushing at the camera is
     * the classic PS1 floor wobble. Splitting it once halves the error, and at
     * four polys a frame it is free.
     *
     * THE DEPTH RUNS ON t^2, NOT LINEARLY. That is the difference between this
     * reading as a fall and reading as a lift, and it matches the in-room drop
     * this carries on from: hatch_puzzle.c's HP_FALL runs cam_y on the same
     * curve for the same reason.
     *
     * ITS OWN FADE, on its own two constants, because its clock is nothing like
     * the doors': it fades UP over the first FALL_FADE_IN_FRAMES while already
     * moving, holds, and then fades to black over the LAST
     * FALL_FADE_OUT_FRAMES - ending on the final frame rather than starting on
     * it. See the note by those defines for why that is what the brief's "fading
     * out before they collide" actually requires. */
    if (anim_variant == DOOR_PANEL_FALL) {
        int32_t t = anim_timer;
        if (t > FALL_RUSH_FRAMES) t = FALL_RUSH_FRAMES;

        /* Depth: FAR -> NEAR on t^2, in 256ths. */
        int32_t p   = t * 256 / FALL_RUSH_FRAMES;      /* 0..256 */
        int32_t acc = (p * p) / 256;                   /* 0..256, t^2 */
        int32_t z   = FALL_Z_FAR + ((FALL_Z_NEAR - FALL_Z_FAR) * acc) / 256;
        if (z < 1) z = 1;                              /* the divide's guard */

        /* Half the square, projected. */
        int32_t h = (FALL_HALF * FALL_FOCAL) / z;

        int32_t fi;
        if (anim_timer < FALL_FADE_IN_FRAMES) {
            fi = 128 * anim_timer / FALL_FADE_IN_FRAMES;
        } else if (anim_timer > FALL_FADE_START) {
            int32_t f = (anim_timer - FALL_FADE_START) * 256
                        / FALL_FADE_OUT_FRAMES;
            if (f > 256) f = 256;
            fi = 128 * (256 - f) / 256;
        } else {
            fi = 128;
        }

        /* Split ONCE per axis, so three gridlines per axis: the two edges and
           the centre. The cells are the four (col,row) pairs the loops walk. */
        const int32_t gx[3] = { DOOR_CENTER_X - h, DOOR_CENTER_X,
                                DOOR_CENTER_X + h };
        const int32_t gy[3] = { DOOR_CENTER_Y - h, DOOR_CENTER_Y,
                                DOOR_CENTER_Y + h };
        for (int row = 0; row < 2; row++) {
            for (int col = 0; col < 2; col++) {
                emit_panel_tex(ctx, buf_end,
                               panel_tpage[DOOR_PANEL_FALL],
                               panel_clut [DOOR_PANEL_FALL],
                               gx[col],   gy[row],     gx[col+1], gy[row],
                               gx[col],   gy[row+1],   gx[col+1], gy[row+1],
                               FALL_T_LO, FALL_T_LO,   FALL_T_HI, FALL_T_LO,
                               FALL_T_LO, FALL_T_HI,   FALL_T_HI, FALL_T_HI,
                               fi, 256 /* no dolly: the depth IS the dolly */);
            }
        }
        return;
    }

    /* Door brightness: 0 -> 128 over the fade-in, full through the middle, then
     * 128 -> 0 over the fade-out. With the black background, a fully-dark door
     * means a fully-black screen. */
    int32_t intensity;
    int32_t fade_in = fade_in_frames();
    if (anim_timer < fade_in) {
        intensity = 128 * anim_timer / fade_in;          /* 0 -> 128 */
    } else if (anim_timer > fade_start()) {
        int32_t fade = (anim_timer - fade_start()) * 256 / fade_frames();
        if (fade > 256) fade = 256;
        intensity = 128 * (256 - fade) / 256;            /* 128 -> 0 */
    } else {
        intensity = 128;
    }

    int32_t zoom = zoom_factor();
    int32_t top = DOOR_CENTER_Y - DOOR_HALF_H;
    int32_t bot = DOOR_CENTER_Y + DOOR_HALF_H;

    /* Single-leaf doors: one quad, centred, the whole door swinging about one
     * vertical edge. The hinge sits half a leaf either side of centre so the
     * closed door stays centred, and the free edge rotates away into the screen
     * - its X collapsing toward the hinge as it foreshortens vertically.
     *
     * THREE VARIANTS SHARE THIS BODY and differ in how wide the leaf is, which
     * texture it carries, and WHICH EDGE THE HINGE IS ON:
     *   wooden house door - PANEL_W,     hinged on its RIGHT edge
     *   greenhouse door   - GH_PANEL_W,  hinged on its LEFT edge (20% broader
     *                       too - see the note by that define)
     *   catacomb door     - CAT_PANEL_W, hinged on its RIGHT edge, and NARROWER
     *                       than either (see the note by that define). It runs
     *                       on its own clock as well, but that is swing_start
     *                       and friends' business, not this branch's.
     *   gaol door         - GAOL_PANEL_W, hinged on its LEFT edge, and TWICE
     *                       the catacomb door's width; on the catacomb
     *                       door's clock (is_cat)
     * `hinge_sign` is +1 for a right-hand hinge and -1 for a left-hand one, and
     * is the only thing the two paths differ by geometrically: the hinge moves
     * to the other side of centre and the free edge travels the other way. The
     * TEXTURE IS NOT MIRRORED WITH IT - the UV ends stay pinned to the screen,
     * so both leaves draw the same picture the same way round. See the note at
     * the emit below.
     *
     * UVs are selected per variant rather than assumed, so a third single door
     * with a differently-shaped source stays a two-line change here. */
    if (anim_variant == DOOR_PANEL_WOOD || anim_variant == DOOR_PANEL_GREENHOUSE ||
        anim_variant == DOOR_PANEL_CATACOMB || anim_variant == DOOR_PANEL_GAOL) {
        int     gh      = (anim_variant == DOOR_PANEL_GREENHOUSE);
        int     cat     = (anim_variant == DOOR_PANEL_CATACOMB);
        int     gaol    = (anim_variant == DOOR_PANEL_GAOL);
        int32_t w       = gh   ? GH_PANEL_W   : cat ? CAT_PANEL_W :
                          gaol ? GAOL_PANEL_W : PANEL_W;
        int     u_free  = gh   ? GH_U_FREE    : cat ? CAT_U_FREE  :
                          gaol ? GAOL_U_FREE  : WOOD_U_FREE;
        int     u_hinge = gh   ? GH_U_HINGE   : cat ? CAT_U_HINGE :
                          gaol ? GAOL_U_HINGE : WOOD_U_HINGE;
        int     v_top   = gh   ? GH_V_TOP     : cat ? CAT_V_TOP   :
                          gaol ? GAOL_V_TOP   : WOOD_V_TOP;
        int     v_bot   = gh   ? GH_V_BOT     : cat ? CAT_V_BOT   :
                          gaol ? GAOL_V_BOT   : WOOD_V_BOT;
        /* -1 = hinged on the LEFT edge: the greenhouse door, and the gaol door,
           which the brief hangs on the catacomb door's opposite edge. The
           catacomb door takes the wooden door's RIGHT hinge: nothing in the
           brief asks otherwise, and a right hinge is this file's default for a
           single leaf. */
        int32_t hinge_sign = (gh || gaol) ? -1 : 1;

        int32_t swing  = swing_angle();
        int32_t cos_t  = icos(swing);
        int32_t sin_t  = isin(swing);
        int32_t z      = w * sin_t / 4096;
        int32_t persp  = PERSP_D * 256 / (PERSP_D + z);
        int32_t hinge_x = DOOR_CENTER_X + hinge_sign * (w / 2);
        int32_t xoff    = (-hinge_sign * w * cos_t / 4096) * persp / 256;
        int32_t free_x  = hinge_x + xoff;
        int32_t free_hh = DOOR_HALF_H * persp / 256;

        /* Corners go in TL, TR, BL, BR SCREEN order, so which of the two edges
           is the left-hand pair flips with the hinge.

           THE UVS DO NOT FLIP WITH IT. U_FREE stays on the screen-LEFT corners
           and U_HINGE on the screen-RIGHT ones either way, so the artwork reads
           left-to-right on screen exactly as it always has. Only the geometry
           is mirrored: on a left-hinged leaf the screen-left corners are the
           hinge and the screen-right ones the free edge, which is the reverse
           of which end of the texture they carry. That is deliberate — hanging
           the door on the other side is not meant to reprint the picture on
           it. (Note it means the texture's fixed end travels and its moving end
           stays put; nothing in the swing cares, because the quad is textured
           by its corners.) */
        if (hinge_sign > 0) {
            emit_panel(ctx, buf_end,
                       free_x,  DOOR_CENTER_Y - free_hh,  hinge_x, top,
                       free_x,  DOOR_CENTER_Y + free_hh,  hinge_x, bot,
                       u_free, v_top,  u_hinge, v_top,
                       u_free, v_bot,  u_hinge, v_bot,
                       intensity, zoom);
        } else {
            emit_panel(ctx, buf_end,
                       hinge_x, top,  free_x,  DOOR_CENTER_Y - free_hh,
                       hinge_x, bot,  free_x,  DOOR_CENTER_Y + free_hh,
                       u_free, v_top,  u_hinge, v_top,
                       u_free, v_bot,  u_hinge, v_bot,
                       intensity, zoom);
        }
        return;
    }

    /* Exit door: BOTH leaves swing away from the camera, each about its own
     * outer hinge, so the doorway opens from the centre seam outwards. Same
     * swing curve, perspective and foreshortening as the single-leaf cases —
     * the left leaf is simply the right leaf's mirror, with its hinge at
     * center-W and its free edge travelling to the RIGHT as it opens. */
    if (anim_variant == DOOR_PANEL_EXIT) {
        int32_t swing  = swing_angle();
        int32_t cos_t  = icos(swing);
        int32_t sin_t  = isin(swing);
        int32_t z      = EXIT_PANEL_W * sin_t / 4096;
        int32_t persp  = PERSP_D * 256 / (PERSP_D + z);
        int32_t free_hh = DOOR_HALF_H * persp / 256;
        int32_t xoff    = (EXIT_PANEL_W * cos_t / 4096) * persp / 256;

        /* Left leaf: hinge on the left, free (seam) edge swinging right. */
        {
            int32_t hinge_x = DOOR_CENTER_X - EXIT_PANEL_W + EXIT_INSET;
            int32_t free_x  = hinge_x + xoff;
            emit_panel(ctx, buf_end,
                       hinge_x, top,  free_x, DOOR_CENTER_Y - free_hh,
                       hinge_x, bot,  free_x, DOOR_CENTER_Y + free_hh,
                       EXIT_L_U_OUTER, DOOR_V_TOP,  EXIT_L_U_SEAM, DOOR_V_TOP,
                       EXIT_L_U_OUTER, DOOR_V_BOT,  EXIT_L_U_SEAM, DOOR_V_BOT,
                       intensity, zoom);
        }

        /* Right leaf: hinge on the right, free (seam) edge swinging left. Its
           own texture, hence emit_panel_tex rather than the macro. */
        {
            int32_t hinge_x = DOOR_CENTER_X + EXIT_PANEL_W - EXIT_INSET;
            int32_t free_x  = hinge_x - xoff;
            emit_panel_tex(ctx, buf_end,
                       panel_r_tpage[anim_variant], panel_r_clut[anim_variant],
                       free_x, DOOR_CENTER_Y - free_hh,  hinge_x, top,
                       free_x, DOOR_CENTER_Y + free_hh,  hinge_x, bot,
                       EXIT_R_U_SEAM, DOOR_V_TOP,  EXIT_R_U_OUTER, DOOR_V_TOP,
                       EXIT_R_U_SEAM, DOOR_V_BOT,  EXIT_R_U_OUTER, DOOR_V_BOT,
                       intensity, zoom);
        }
        return;
    }

    /* Destiny's Door: BOTH leaves swing away about their outer hinges, the exit
     * door's motion, on its own (tripled) clock and its own 4:3 panel, drawn
     * from the two halves of one image. No inset: the halves meet exactly at
     * the seam, as the house double door's do. */
    if (anim_variant == DOOR_PANEL_DESTINY) {
        int32_t swing  = swing_angle();
        int32_t cos_t  = icos(swing);
        int32_t sin_t  = isin(swing);
        int32_t z      = DST_PANEL_W * sin_t / 4096;
        int32_t persp  = PERSP_D * 256 / (PERSP_D + z);
        int32_t free_hh = DST_HALF_H * persp / 256;
        int32_t xoff    = (DST_PANEL_W * cos_t / 4096) * persp / 256;
        int32_t dtop    = DOOR_CENTER_Y - DST_HALF_H;
        int32_t dbot    = DOOR_CENTER_Y + DST_HALF_H;

        /* Left leaf: hinge on the left, free (seam) edge swinging right. */
        {
            int32_t hinge_x = DOOR_CENTER_X - DST_PANEL_W;
            int32_t free_x  = hinge_x + xoff;
            emit_panel(ctx, buf_end,
                       hinge_x, dtop,  free_x, DOOR_CENTER_Y - free_hh,
                       hinge_x, dbot,  free_x, DOOR_CENTER_Y + free_hh,
                       DST_L_U_OUTER, DST_V_TOP,  DST_L_U_SEAM, DST_V_TOP,
                       DST_L_U_OUTER, DST_V_BOT,  DST_L_U_SEAM, DST_V_BOT,
                       intensity, zoom);
        }
        /* Right leaf: hinge on the right, free (seam) edge swinging left. */
        {
            int32_t hinge_x = DOOR_CENTER_X + DST_PANEL_W;
            int32_t free_x  = hinge_x - xoff;
            emit_panel(ctx, buf_end,
                       free_x, DOOR_CENTER_Y - free_hh,  hinge_x, dtop,
                       free_x, DOOR_CENTER_Y + free_hh,  hinge_x, dbot,
                       DST_R_U_SEAM, DST_V_TOP,  DST_R_U_OUTER, DST_V_TOP,
                       DST_R_U_SEAM, DST_V_BOT,  DST_R_U_OUTER, DST_V_BOT,
                       intensity, zoom);
        }
        return;
    }

    /* The anzu gate: ONE leaf hinged on its LEFT edge (the user's, Dec 2026:
     * the right-hand hinge was the wrong side), the greenhouse door's swing,
     * as two stacked quads - the top texture above the seam and the
     * bottom one below. The free edge foreshortens about the seam (screen
     * centre), so the halves stay joined. */
    if (anim_variant == DOOR_PANEL_ANZU) {
        int32_t swing   = swing_angle();
        int32_t cos_t   = icos(swing);
        int32_t sin_t   = isin(swing);
        int32_t z       = ANZU_PANEL_W * sin_t / 4096;
        int32_t persp   = PERSP_D * 256 / (PERSP_D + z);
        int32_t hinge_x = DOOR_CENTER_X - ANZU_PANEL_W / 2;
        int32_t free_x  = hinge_x + (ANZU_PANEL_W * cos_t / 4096) * persp / 256;
        int32_t free_hh = ANZU_HALF_H * persp / 256;
        int32_t atop    = DOOR_CENTER_Y - ANZU_HALF_H;
        int32_t abot    = DOOR_CENTER_Y + ANZU_HALF_H;

        /* Corners in TL, TR, BL, BR screen order: the hinge is the
           screen-LEFT pair now. The UVs stay pinned to the screen (U 0 on
           the left), as the greenhouse door's do, so the art reads the same
           way round. */
        /* Upper half: anzu gate top. */
        emit_panel(ctx, buf_end,
                   hinge_x, atop,           free_x, DOOR_CENTER_Y - free_hh,
                   hinge_x, DOOR_CENTER_Y,  free_x, DOOR_CENTER_Y,
                   ANZU_U_FREE, ANZU_V_TOP,  ANZU_U_HINGE, ANZU_V_TOP,
                   ANZU_U_FREE, ANZU_V_BOT,  ANZU_U_HINGE, ANZU_V_BOT,
                   intensity, zoom);
        /* Lower half: anzu gate bottom. */
        emit_panel_tex(ctx, buf_end,
                   panel_r_tpage[anim_variant], panel_r_clut[anim_variant],
                   hinge_x, DOOR_CENTER_Y,  free_x, DOOR_CENTER_Y,
                   hinge_x, abot,           free_x, DOOR_CENTER_Y + free_hh,
                   ANZU_U_FREE, ANZU_V_TOP,  ANZU_U_HINGE, ANZU_V_TOP,
                   ANZU_U_FREE, ANZU_V_BOT,  ANZU_U_HINGE, ANZU_V_BOT,
                   intensity, zoom);
        return;
    }

    /* The gold gate: Destiny's motion - both leaves away about their outer
     * hinges - on its own square leaves, each leaf its own whole texture (the
     * right one through emit_panel_tex, as the exit door's). */
    if (anim_variant == DOOR_PANEL_HEAVEN) {
        int32_t swing  = swing_angle();
        int32_t cos_t  = icos(swing);
        int32_t sin_t  = isin(swing);
        /* Away: the free edges recede (z > 0). TOWARDS (the way up): they
           come at the camera (z < 0, at most 112 of PERSP_D's 220, so the
           divide stays positive), and the free edge's whole offset from the
           centre is put through the perspective, so it swings OUT past the
           hinge and off the side of the screen rather than folding onto it. */
        int32_t z      = (heaven_toward ? -HVN_PANEL_W : HVN_PANEL_W) * sin_t / 4096;
        int32_t persp  = PERSP_D * 256 / (PERSP_D + z);
        int32_t free_hh = HVN_HALF_H * persp / 256;
        int32_t xoff    = heaven_toward
                        ? HVN_PANEL_W - (HVN_PANEL_W - HVN_PANEL_W * cos_t / 4096) * persp / 256
                        : (HVN_PANEL_W * cos_t / 4096) * persp / 256;
        int32_t htop    = DOOR_CENTER_Y - HVN_HALF_H;
        int32_t hbot    = DOOR_CENTER_Y + HVN_HALF_H;

        /* Left leaf: hinge on the left (U 0), free (seam, U 127) edge
           swinging right. */
        {
            int32_t hinge_x = DOOR_CENTER_X - HVN_PANEL_W;
            int32_t free_x  = hinge_x + xoff;
            emit_panel(ctx, buf_end,
                       hinge_x, htop,  free_x, DOOR_CENTER_Y - free_hh,
                       hinge_x, hbot,  free_x, DOOR_CENTER_Y + free_hh,
                       HVN_U_LO, HVN_V_TOP,  HVN_U_HI, HVN_V_TOP,
                       HVN_U_LO, HVN_V_BOT,  HVN_U_HI, HVN_V_BOT,
                       intensity, zoom);
        }
        /* Right leaf: hinge on the right (U 127), free (seam, U 0) edge
           swinging left. Its own texture. */
        {
            int32_t hinge_x = DOOR_CENTER_X + HVN_PANEL_W;
            int32_t free_x  = hinge_x - xoff;
            emit_panel_tex(ctx, buf_end,
                       panel_r_tpage[anim_variant], panel_r_clut[anim_variant],
                       free_x, DOOR_CENTER_Y - free_hh,  hinge_x, htop,
                       free_x, DOOR_CENTER_Y + free_hh,  hinge_x, hbot,
                       HVN_U_LO, HVN_V_TOP,  HVN_U_HI, HVN_V_TOP,
                       HVN_U_LO, HVN_V_BOT,  HVN_U_HI, HVN_V_BOT,
                       intensity, zoom);
        }
        return;
    }

    /* Garden gate: the LEFT leaf alone swings, about its own outer (left) hinge
     * and away from the camera, exactly as the exit door's left leaf does; the
     * right leaf is drawn flat and shut for the whole transition. Both leaves
     * meet edge to edge at screen centre — no inset, because the art is
     * see-through and an overlap would double the bars down the seam.
     *
     * The swing itself is slower than every other variant's: swing_angle()
     * spreads it over GATE_SWING_FRAMES, the length of SFX_GATE. */
    if (anim_variant == DOOR_PANEL_GATE) {
        int32_t swing  = swing_angle();
        int32_t cos_t  = icos(swing);
        int32_t sin_t  = isin(swing);
        int32_t z      = GATE_PANEL_W * sin_t / 4096;
        int32_t persp  = PERSP_D * 256 / (PERSP_D + z);
        int32_t free_hh = DOOR_HALF_H * persp / 256;
        int32_t xoff    = (GATE_PANEL_W * cos_t / 4096) * persp / 256;

        /* Right leaf: shut. Drawn first so the swinging leaf overlaps it rather
           than the other way about, which matters for the frame or two either
           side of fully closed. The other half of the same texture. */
        {
            int32_t xl = DOOR_CENTER_X;                  /* seam (inner) edge */
            int32_t xr = DOOR_CENTER_X + GATE_PANEL_W;   /* outer edge        */
            emit_panel(ctx, buf_end,
                       xl, top,  xr, top,
                       xl, bot,  xr, bot,
                       GATE_R_U_SEAM, DOOR_V_TOP,  GATE_R_U_OUTER, DOOR_V_TOP,
                       GATE_R_U_SEAM, DOOR_V_BOT,  GATE_R_U_OUTER, DOOR_V_BOT,
                       intensity, zoom);
        }

        /* Left leaf: hinge on the left, free (seam) edge swinging right and
           into the screen. */
        {
            int32_t hinge_x = DOOR_CENTER_X - GATE_PANEL_W;
            int32_t free_x  = hinge_x + xoff;
            emit_panel(ctx, buf_end,
                       hinge_x, top,  free_x, DOOR_CENTER_Y - free_hh,
                       hinge_x, bot,  free_x, DOOR_CENTER_Y + free_hh,
                       GATE_L_U_OUTER, DOOR_V_TOP,  GATE_L_U_SEAM, DOOR_V_TOP,
                       GATE_L_U_OUTER, DOOR_V_BOT,  GATE_L_U_SEAM, DOOR_V_BOT,
                       intensity, zoom);
        }
        return;
    }

    /* Left leaf: static, closed. Spans x[center-W, center], drawn from the
     * door texture's left half: outer edge on the left, seam at centre. */
    {
        int32_t xl = DOOR_CENTER_X - PANEL_W;  /* outer edge */
        int32_t xr = DOOR_CENTER_X;            /* seam (inner) edge */
        emit_panel(ctx, buf_end,
                   xl, top,  xr, top,
                   xl, bot,  xr, bot,
                   DOOR_L_U_OUTER, DOOR_V_TOP,  DOOR_L_U_SEAM, DOOR_V_TOP,
                   DOOR_L_U_OUTER, DOOR_V_BOT,  DOOR_L_U_SEAM, DOOR_V_BOT,
                   intensity, zoom);
    }

    /* Right leaf: swings open about its outer hinge at x = center+W. The free
     * (inner/seam) edge rotates away into the screen — its X collapses toward
     * the hinge and it foreshortens vertically, revealing the black doorway. */
    {
        int32_t swing  = swing_angle();
        int32_t cos_t  = icos(swing);                  /* -4096..4096 */
        int32_t sin_t  = isin(swing);
        int32_t z      = PANEL_W * sin_t / 4096;       /* free-edge depth */
        int32_t persp  = PERSP_D * 256 / (PERSP_D + z);/* 0..256 */
        int32_t hinge_x = DOOR_CENTER_X + PANEL_W;
        int32_t xoff    = (-PANEL_W * cos_t / 4096) * persp / 256;
        int32_t free_x  = hinge_x + xoff;
        int32_t free_hh = DOOR_HALF_H * persp / 256;

        emit_panel(ctx, buf_end,
                   free_x,  DOOR_CENTER_Y - free_hh,  hinge_x, top,
                   free_x,  DOOR_CENTER_Y + free_hh,  hinge_x, bot,
                   DOOR_R_U_SEAM, DOOR_V_TOP,  DOOR_R_U_OUTER, DOOR_V_TOP,
                   DOOR_R_U_SEAM, DOOR_V_BOT,  DOOR_R_U_OUTER, DOOR_V_BOT,
                   intensity, zoom);
    }
}
