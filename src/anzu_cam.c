#include <stdint.h>
#include <psxgpu.h>
#include <psxgte.h>
#include "render.h"
#include "camera.h"
#include "anzu_cam.h"

/* See anzu_cam.h. The two curves are tools/ADDING_A_BOSS_ENCOUNTER.txt's. */

typedef struct { int32_t x, y, z, rot, pitch; } CamShot;
static CamShot src, dst;
static int32_t rot_delta, glide_len;

void anzu_cam_to(int32_t x, int32_t y, int32_t z, int32_t rot, int32_t pitch,
                 int32_t frames) {
    src.x = cam_x; src.y = cam_y; src.z = cam_z; src.rot = cam_rot; src.pitch = cam_pitch;
    dst.x = x; dst.y = y; dst.z = z; dst.rot = rot; dst.pitch = pitch;
    rot_delta = (rot - cam_rot) & 4095;
    if (rot_delta > 2048) rot_delta -= 4096;
    glide_len = frames;
}

void anzu_cam_cut(int32_t x, int32_t y, int32_t z, int32_t rot, int32_t pitch) {
    cam_x = x; cam_y = y; cam_z = z;
    cam_rot = rot & 4095; cam_pitch = pitch; cam_vy = 0;
}

void anzu_cam_step(int32_t t, int smooth) {
    /* The end BEFORE the divide, not a clamp after it. */
    if (t >= glide_len) { anzu_cam_cut(dst.x, dst.y, dst.z, dst.rot, dst.pitch); return; }
    int32_t p = (t * 256) / glide_len;
    int32_t e = smooth ? (p * p * (3 * 256 - 2 * p)) / (256 * 256)
                       : 256 - ((256 - p) * (256 - p)) / 256;
    cam_x     = src.x + ((dst.x - src.x) * e) / 256;
    cam_y     = src.y + ((dst.y - src.y) * e) / 256;
    cam_z     = src.z + ((dst.z - src.z) * e) / 256;
    cam_rot   = (src.rot + (rot_delta * e) / 256) & 4095;
    cam_pitch = src.pitch + ((dst.pitch - src.pitch) * e) / 256;
    cam_vy    = 0;
}

int32_t anzu_cam_aim(int32_t dy, int32_t dz) {
    int32_t lo = -1024, hi = 1024;
    while (hi - lo > 1) {
        int32_t mid = (lo + hi) >> 1, a = mid & 4095;
        if (isin(a) * dz < icos(a) * dy) lo = mid;
        else                             hi = mid;
    }
    return lo;
}
