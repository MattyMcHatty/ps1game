#ifndef NINURTA_STATUE_H
#define NINURTA_STATUE_H

#include <stdint.h>
#include "render.h"

/* -------------------------------------------------------------------------
 * THE NINURTA STATUE - Heavens Gate's set dressing, on the lawn in front of
 * the gate's west leaf.
 * -------------------------------------------------------------------------
 * Exported IN PLACE (assets/props/Ninurta Statue.smx), so nothing here is a
 * typed coordinate: the position, size and pivot are all measured off the
 * mesh at load. As authored: a 200 x 200 x 100 brick PEDESTAL at
 * x[1300,1500] z[2550,2750] (heavens bricks, the room's own HVNBRCK), and on
 * it a flat CUT-OUT of Ninurta, 400 wide x 600 tall, in the plane z=2650
 * through the pedestal's middle, facing +Z (the lawn).
 *
 * THE CUT-OUT TURNS WITH THE CAMERA, as a sprite enemy does: every frame its
 * vertices are swung about the pedestal's vertical axis into the plane of the
 * screen (the creep's right axis, icos/-isin of cam_rot), so it reads the same
 * from every side. The PEDESTAL does not turn. Which polys are the cut-out is
 * read off the palette smxlink baked into each prim: the two statue textures
 * are the cut-out, anything else is the pedestal.
 *
 * Two textures, both 8bpp 128x128 (never 16 colours), on pages Heavens Gate
 * draws nothing else from and whose own rooms re-upload their tenants:
 *   "ninurta statue top"    \TEXUNDW\NNSTTOP.TIM  x896 y256, CLUT (672,490) -
 *                           the Chamber's tablet bottom-left page and palette
 *   "ninurta statue bottom" \TEXUNDW\NNSTBOT.TIM  x448 y128, CLUT (672,499) -
 *                           the Column's block (Lava Maze), Voff 128, so its
 *                           polys draw with the room's 128 texture window OFF
 *                           (one bracket round the cut-out's single OT slot).
 *
 * Decoration only: no sign, no flag, no interaction. Gated to
 * STATE_HEAVENS_GATE and to the mesh still being in the room arena inside,
 * so every entry point may be called unconditionally.
 * ----------------------------------------------------------------------- */

void ninurta_statue_load_assets(void);     /* startup: two registrations        */
/* ROOM ENTRY (heavens_gate_load_geometry, after its room_data_bind): the mesh
   into the room arena's tail - room-scoped, no heap - rebased and measured.
   The next room's load overwrites it. */
void ninurta_statue_load_geometry(void);
void ninurta_statue_upload_textures(void); /* room entry: pure LoadImage        */

/* Player push-out against the pedestal's box, floor to the statue's head.
   THE STANDOFF (tools/ADDING_A_PROP.txt STEP 4): the biggest face is the
   cut-out, 400 wide and its head 511 above the eye, so S = 511 and the eye
   must stay >= 128 off it. The cut-out stands in the pedestal's middle, 100
   inside every side, so the prop's 75 holds the eye >= 175 off it at any
   turn. The pedestal's own faces are 200 wide - well inside 75's ~300.
   Called BEFORE the walls (collision.c): the gatehouse's north wall is 150
   behind the pedestal's back, inside 2 x 75. */
#define NS_COLLIDE_RADIUS 75
void ninurta_statue_collide(int32_t *px, int32_t py, int32_t *pz, int32_t radius);

/* World: the pedestal and the turned cut-out. Leaves the view as it found it
   (it only loads vertices). */
void ninurta_statue_draw(RenderContext *ctx);

#endif
