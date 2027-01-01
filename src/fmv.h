#ifndef FMV_H
#define FMV_H

#include "render.h"

/* FULL-MOTION VIDEO (tools/FMV_NOTES.txt). Plays a .STR off the disc, 320x240 at 15
   frames a second in 24-bit colour with its own XA sound, and returns when it ends or
   START is pressed. Nothing else runs meanwhile.

   IT LEAVES THINGS AS IT FOUND THEM: 24-bit colour needs VRAM up to x=480, so the
   textures at x[320,480) are kept in RAM and put back. That and its buffers are about
   225 KB of heap WHILE IT PLAYS, so play one with no room or boss loaded. The frame
   being built is dropped, both framebuffers are left black, and the music is stopped.

   from_white: for one that opens on white, out of a white screen. The screen stays
   white until its first frame is up, where it would otherwise go black.

   Returns 1 if it played, 0 if it could not start (no file, or not enough heap). */
int fmv_play(RenderContext *ctx, const char *path, int from_white);

/* How the last one went, for checking a new video. */
typedef struct {
    int shown;      /* frames put on screen                               */
    int dropped;    /* frames lost: a sector missed, or the CPU too slow  */
    int late;       /* most vblanks between two of them (4 is on time)    */
    int skipped;    /* START ended it                                     */
} FmvStats;
extern FmvStats fmv_stats;

#endif
