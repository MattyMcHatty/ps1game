#ifndef ANZU_CAM_H
#define ANZU_CAM_H

#include <stdint.h>

/* THE ANZU FIGHT'S CAMERA MOVES, shared by its two directors (src/anzu_boss.c,
   src/anzu_boss2.c). They move cam_* itself, so the player must be anchored. */

/* From where the camera is now, turning the short way. */
void    anzu_cam_to(int32_t x, int32_t y, int32_t z, int32_t rot, int32_t pitch,
                    int32_t frames);
/* Frame t of it: eased in and out (smooth), or out only. */
void    anzu_cam_step(int32_t t, int smooth);
/* The pitch that aims at a point dy below and dz in front. */
int32_t anzu_cam_aim(int32_t dy, int32_t dz);
/* A cut. */
void    anzu_cam_cut(int32_t x, int32_t y, int32_t z, int32_t rot, int32_t pitch);

#endif
