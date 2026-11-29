#include <stdint.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>
#include <inline_c.h>
#include "stair_anim.h"
#include "sound.h"
#include "world.h"   /* world_silence_monsters */
#include "tim_slots.h"   /* the heaven mode's HVNSTRS, header-only */

/* ------------------------------------------------------------------ timing
   Fade in from black, hold ~1s, then three step-ups (~1s each), then a 1s fade
   to black. Footsteps land on the step boundaries: step1 as the first step
   begins, then step2/step1/step2 at the end of steps 1/2/3 (alternating A/B
   footfalls). All frame counts @ 60fps. */
#define FADE_IN_FRAMES 30    /* 0.5s image fades up from black                  */
#define WAIT_FRAMES    60    /* 1.0s hold before the first footstep + movement  */
#define INTRO_FRAMES   (FADE_IN_FRAMES + WAIT_FRAMES)   /* 90 */
#define STEP_FRAMES    60
#define STEP_COUNT      3
#define FADE_FRAMES    60
#define STEPS_START    INTRO_FRAMES                      /* 90  */
#define STEPS_END      (STEPS_START + STEP_FRAMES * STEP_COUNT)  /* 270 */
#define TOTAL_FRAMES   (STEPS_END + FADE_FRAMES)         /* 330 */

/* ------------------------------------------------------ on-screen geometry
   The upstairs image is a centred quad; each step nudges the "camera" a little
   forward (the quad zooms in about screen centre) and up/down (it slides on Y).
   Motion is eased per step so each one reads as a distinct lurch. */
#define SCR_CX        160
#define SCR_CY        120
#define QUAD_HW       130     /* half width  of the base quad */
#define QUAD_HH       110     /* half height of the base quad */
#define STEP_DY        18     /* screen pixels the image slides per step        */
#define ZOOM_TOTAL    144     /* extra scale (256 = 1.0x) at full 3-step climb  */

/* Upstairs texture: 128x128 4bpp at page-top (Voff 0), so U/V span 0..127. */
#define UPS_U0   0
#define UPS_U1 127
#define UPS_V0   0
#define UPS_V1 127

static int32_t  anim_timer  = 0;
static int      anim_active = 0;
static int      anim_dir    = STAIR_UP;
static int      anim_heaven = 0;   /* 1 = the heaven stairs (below), not the mansion's */

static uint16_t ups_tpage = 0;
static uint16_t ups_clut  = 0;
static int      tex_ready  = 0;

/* Read the upstairs TIM header at startup to capture its tpage/clut. No
   LoadImage — the pixels are already resident (uploaded by the conservatory /
   hall on entry) whenever this transition actually runs. */
void stair_anim_load_assets(void) {
    CdlFILE file;
    if (!CdSearchFile(&file, "\\TEX\\UPSTAIRS.TIM;1")) return;
    int   sectors = (file.size + 2047) / 2048;
    void *buf     = malloc(sectors * 2048);
    if (!buf) return;
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)buf, CdlModeSpeed);
    CdReadSync(0, NULL);

    TIM_IMAGE tim;
    GetTimInfo((uint32_t *)buf, &tim);
    if (tim.mode & 0x8) ups_clut = getClut(tim.crect->x, tim.crect->y);
    ups_tpage = getTPage(tim.mode & 0x3, 0, tim.prect->x, tim.prect->y);
    tex_ready = 1;
    free(buf);
}

/* ------------------------------------------------------------- state machine */
void stair_anim_start(int direction) {
    anim_timer  = 0;
    anim_active = 1;
    anim_heaven = 0;
    anim_dir    = (direction == STAIR_DOWN) ? STAIR_DOWN : STAIR_UP;
    /* Same as the door transition: silence the monsters we are leaving behind
       before the area update stops running. */
    world_silence_monsters();
    /* No sound yet: the image fades in and holds for INTRO_FRAMES first. */
}

/* The heaven stairs: the same entry, its own clock and picture (below). */
void stair_anim_start_heaven(int direction) {
    stair_anim_start(direction);
    anim_heaven = 1;
}

static void heaven_update(void);
static void heaven_draw(RenderContext *ctx);

void stair_anim_update(void) {
    if (!anim_active) return;
    if (anim_heaven) { heaven_update(); return; }
    anim_timer++;
    /* Footfalls: step1 as movement begins (after the fade-in + 1s hold), then
       step2/step1/step2 at the end of steps 1/2/3. */
    if (anim_timer == STEPS_START)                   sound_play(SFX_STEP1);
    if (anim_timer == STEPS_START + STEP_FRAMES)     sound_play(SFX_STEP2);
    if (anim_timer == STEPS_START + STEP_FRAMES * 2) sound_play(SFX_STEP1);
    if (anim_timer == STEPS_START + STEP_FRAMES * 3) sound_play(SFX_STEP2);
}

#define HS_TOTAL_FRAMES 330   /* the heaven stairs' clock; see heaven_update */

int stair_anim_finished(void) {
    if (anim_active && anim_timer >= (anim_heaven ? HS_TOTAL_FRAMES : TOTAL_FRAMES)) {
        anim_active = 0;
        return 1;
    }
    return 0;
}

/* Cumulative eased climb in 1/256-of-a-step units (0 .. STEP_COUNT*256). Each
   step eases out so the rise lurches then settles. Frozen at the top once the
   steps finish and the fade takes over. */
static int32_t climb256(void) {
    int32_t t = anim_timer - STEPS_START;          /* movement starts after the intro */
    if (t < 0) t = 0;
    if (t > STEP_FRAMES * STEP_COUNT) t = STEP_FRAMES * STEP_COUNT;
    int32_t s     = t / STEP_FRAMES;               /* completed steps 0..3   */
    int32_t local = t - s * STEP_FRAMES;           /* frames into this step  */
    int32_t lt    = local * 256 / STEP_FRAMES;     /* 0..255                 */
    int32_t inv   = 256 - lt;
    int32_t eased = 256 - (inv * inv / 256);       /* ease-out 0..256        */
    return s * 256 + eased;                          /* 0 .. STEP_COUNT*256   */
}

/* ----------------------------------------------------------------- rendering */
void stair_anim_draw(RenderContext *ctx) {
    if (anim_heaven) { heaven_draw(ctx); return; }
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    /* Full-screen black background. */
    if (ctx->next_packet + sizeof(TILE) <= buf_end) {
        TILE *bg = (TILE *)ctx->next_packet;
        setTile(bg);
        setXY0(bg, 0, 0);
        setWH(bg, SCREEN_XRES, SCREEN_YRES);
        setRGB0(bg, 0, 0, 0);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_LENGTH - 1], bg);
        ctx->next_packet += sizeof(TILE);
    }

    if (!tex_ready) return;

    /* Full-page texture window so the upstairs UVs (0..127) don't wrap. */
    if (ctx->next_packet + sizeof(DR_TWIN) <= buf_end) {
        RECT     tw   = { 0, 0, 0, 0 };
        DR_TWIN *twin = (DR_TWIN *)ctx->next_packet;
        setTexWindow(twin, &tw);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[300], twin);
        ctx->next_packet += sizeof(DR_TWIN);
    }

    int32_t c    = climb256();                       /* 0 .. STEP_COUNT*256 */
    int32_t cmax = STEP_COUNT * 256;

    /* Camera forward -> zoom in about screen centre. */
    int32_t scale   = 256 + (ZOOM_TOTAL * c) / cmax;  /* 256 = 1.0x */
    /* Camera up (climb) slides the image DOWN; descending slides it UP. */
    int32_t dir_sig = (anim_dir == STAIR_DOWN) ? -1 : 1;
    int32_t shift_y = dir_sig * (STEP_DY * STEP_COUNT * c) / cmax;

    /* Brightness: fade up from black over FADE_IN_FRAMES, hold at texture-neutral
       128 through the wait + climb, then fade to black over the final FADE_FRAMES
       (128 is PS1's pass-through for a textured poly, so the image shows at its
       natural brightness). */
    int32_t intensity = 128;
    if (anim_timer < FADE_IN_FRAMES) {
        intensity = 128 * anim_timer / FADE_IN_FRAMES;      /* 0 -> 128 */
    } else if (anim_timer > STEPS_END) {
        int32_t fade = (anim_timer - STEPS_END) * 256 / FADE_FRAMES;
        if (fade > 256) fade = 256;
        intensity = 128 * (256 - fade) / 256;               /* 128 -> 0 */
    }

    if (ctx->next_packet + sizeof(POLY_FT4) > buf_end) return;

    /* Base corners, scaled about (SCR_CX,SCR_CY) then shifted on Y. */
#define SX(x) (SCR_CX + ((x) - SCR_CX) * scale / 256)
#define SY(y) (SCR_CY + ((y) - SCR_CY) * scale / 256 + shift_y)
    int32_t xl = SX(SCR_CX - QUAD_HW), xr = SX(SCR_CX + QUAD_HW);
    int32_t yt = SY(SCR_CY - QUAD_HH), yb = SY(SCR_CY + QUAD_HH);
#undef SX
#undef SY

    POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(poly);
    setRGB0(poly, (uint8_t)intensity, (uint8_t)intensity, (uint8_t)intensity);
    poly->x0 = (int16_t)xl; poly->y0 = (int16_t)yt;
    poly->x1 = (int16_t)xr; poly->y1 = (int16_t)yt;
    poly->x2 = (int16_t)xl; poly->y2 = (int16_t)yb;
    poly->x3 = (int16_t)xr; poly->y3 = (int16_t)yb;
    poly->u0 = UPS_U0; poly->v0 = UPS_V0;
    poly->u1 = UPS_U1; poly->v1 = UPS_V0;
    poly->u2 = UPS_U0; poly->v2 = UPS_V1;
    poly->u3 = UPS_U1; poly->v3 = UPS_V1;
    poly->tpage = ups_tpage;
    poly->clut  = ups_clut;
    addPrim(&ctx->buffers[ctx->active_buffer].ot[200], poly);
    ctx->next_packet += sizeof(POLY_FT4);
}

/* ==========================================================================
   THE HEAVEN STAIRS - one of the gold gate's two stages (the user's, Nov 2026)
   ==========================================================================
   Heavens Gate -> Stairway to Heaven: the gate (leaves towards the camera),
   THEN this climb (STAIR_UP), FADING TO WHITE at the top, then
   STATE_LOADING. The way back: this descent (STAIR_DOWN) FIRST, FADING TO
   RED at the bottom, THEN the gate (leaves away), then STATE_LOADING. main.c
   does the chaining (heaven_stairs_dir, heaven_gate_next).

   THE PICTURE is a real slope, not the mansion's flat card: Heavens Gate's
   "heavens stairs" texture tiled over a plane rising (or falling) at 35
   degrees away from the player, projected here by hand - a centre-of-screen
   perspective, F = 256 - with the "camera" HS_EYE above the slope and
   nearly level, so the 35 degrees reads against the frame: climbing, the
   camera looks 5 degrees up and the stairs rise to fill the screen;
   descending, it looks 35 degrees down and they fall away below a dark
   void. (Pitched to look ALONG the slope, both directions read as the same
   flat floor - tried in a mock-up and dropped.)
   The slope's far end goes into black like the door transitions' backdrop.
   A plane never overlaps itself, so every quad shares one OT slot and no
   sort is needed.

   THE MOTION is the mansion stair's: eased lurches, one footstep at the
   start of each (SFX_STEP1/2 alternating, both SND_RESIDENT), each carrying
   the camera HS_STEP_LEN along the slope with a small rise and settle.

       frame   0  fading up from black (the gate's stage ended black)
       frame  30  fully up; held
       frame  60  the first lurch (SFX_STEP1), five in all, 48 frames each
       frame 204  the colour fade begins (white up, red down) over the last
                  two lurches...
       frame 300  ...reaching full colour as the last one lands
       frame 330  held on the colour; STATE_LOADING takes over (5.5 s, the
                  mansion stair's length)

   THE TEXTURE is HVNSTRS (4bpp x512 y0), Heavens Gate's own, which BOTH
   rooms the transition joins upload on entry (Stairway through
   heavens_gate_upload_stairway_art) and nothing in between replaces: tpage
   and CLUT straight from tim_slots.h, no file read. ONE COPY of the 128 x
   128 texture is stretched over the whole flight - HS_HALF_W * 2 across and
   HS_STAIR_LEN up the slope - so there is no repeat and no seam (the user's,
   Nov 2026: the first version tiled it and showed both). The flight is
   narrow enough that its edges show against the black. It is cut into rows
   of 128 along the slope and four columns across, to keep the PS1's affine
   warp small; each quad takes its own slice of U and V.

   THE COLOUR FADE is a lerp: the slope's vertex colours scale by (1-k) and an
   ADDITIVE full-screen TILE adds colour*k, so k = 1 is the flat colour. The
   TILE's ABR=1 comes from its own DR_TPAGE, as ahriman.c's flash does. */
#define HS_ANG             398    /* 35 degrees, 4096 to the turn            */
#define HS_PITCH_UP         57    /*  +5: all but level, up the climb         */
#define HS_PITCH_DOWN    (-398)   /* -35: down over the descent               */
#define HS_F               256    /* screen distance, pixels                  */
#define HS_EYE             240    /* camera height above the slope            */
#define HS_BOB              12    /* the rise mid-lurch                       */
#define HS_STAIR_LEN      3840    /* the flight's length along the slope:     */
                                  /* the whole texture's V, 30 rows           */
#define HS_ROW             128    /* row depth along the slope                */
#define HS_HALF_W          384    /* the flight's half width - its edges show */
#define HS_COL             192    /* column width across it: 4 columns        */
#define HS_COLS          ((2 * HS_HALF_W) / HS_COL)
#define HS_NEAR             64    /* no vertex nearer than this (view depth)  */
#define HS_FOG_NEAR        900    /* full brightness to here...               */
#define HS_FOG_FAR        2400    /* ...black from here                       */
#define HS_DT_MAX         2700    /* slope rows drawn ahead of the camera     */
#define HS_LIMIT           900    /* screen coord bound (GPU's is +-1023)     */

#define HS_FADE_IN_FRAMES   30
#define HS_WAIT_FRAMES      30
#define HS_STEPS_START     (HS_FADE_IN_FRAMES + HS_WAIT_FRAMES)            /*  60 */
#define HS_STEP_FRAMES      48
#define HS_STEP_COUNT        5
#define HS_STEP_LEN        192
#define HS_STEPS_END       (HS_STEPS_START + HS_STEP_FRAMES * HS_STEP_COUNT) /* 300 */
#define HS_COLOUR_START    (HS_STEPS_START + HS_STEP_FRAMES * 3)           /* 204 */
/* HS_TOTAL_FRAMES (330, above stair_anim_finished): HS_STEPS_END + 30 held. */

static void heaven_update(void) {
    int32_t t;
    anim_timer++;
    t = anim_timer - HS_STEPS_START;
    if (t >= 0 && t < HS_STEP_FRAMES * HS_STEP_COUNT && t % HS_STEP_FRAMES == 0)
        sound_play(((t / HS_STEP_FRAMES) & 1) ? SFX_STEP2 : SFX_STEP1);
}

/* The camera along the slope (world units) and its rise, from the clock: each
   lurch eases out over HS_STEP_FRAMES, as climb256() does. */
static void heaven_camera(int32_t *s_out, int32_t *bob_out) {
    int32_t t = anim_timer - HS_STEPS_START;
    int32_t n, local, lt, inv, eased;
    if (t < 0) t = 0;
    if (t > HS_STEP_FRAMES * HS_STEP_COUNT) t = HS_STEP_FRAMES * HS_STEP_COUNT;
    n     = t / HS_STEP_FRAMES;
    local = t - n * HS_STEP_FRAMES;
    if (n >= HS_STEP_COUNT) { n = HS_STEP_COUNT; local = 0; }
    lt    = local * 256 / HS_STEP_FRAMES;          /* 0..255 */
    inv   = 256 - lt;
    eased = 256 - (inv * inv / 256);               /* ease-out 0..256 */
    *s_out   = n * HS_STEP_LEN + (eased * HS_STEP_LEN >> 8);
    *bob_out = (HS_BOB * 4 * lt * inv) >> 16;      /* 0 .. HS_BOB .. 0 */
}

static void heaven_draw(RenderContext *ctx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    uint32_t *ot     = ctx->buffers[ctx->active_buffer].ot;
    int     up   = (anim_dir != STAIR_DOWN);
    int32_t dirn = up ? 1 : -1;
    int32_t pitch = up ? HS_PITCH_UP : HS_PITCH_DOWN;
    int32_t sa = isin(HS_ANG), ca = icos(HS_ANG);
    int32_t sp = isin(pitch),  cp = icos(pitch);
    /* View depth f and view height u of the slope point dt ahead of the
       camera's foot: both linear in dt (see the block comment). */
    int32_t A = (ca * cp + dirn * sa * sp) >> 12;
    int32_t B = (dirn * sa * cp - ca * sp) >> 12;
    int32_t s, bob, fe, ue, keep, fade_k, fade_in;
    int32_t k, k0, k1;

    heaven_camera(&s, &bob);
    fe = ((HS_EYE + bob) * sp) >> 12;
    ue = ((HS_EYE + bob) * cp) >> 12;

    /* The colour fade k (0..256) and the fade up from black. */
    fade_k = 0;
    if (anim_timer >= HS_STEPS_END) fade_k = 256;
    else if (anim_timer > HS_COLOUR_START)
        fade_k = (anim_timer - HS_COLOUR_START) * 256 / (HS_STEPS_END - HS_COLOUR_START);
    fade_in = anim_timer >= HS_FADE_IN_FRAMES ? 256
            : anim_timer * 256 / HS_FADE_IN_FRAMES;
    keep = (256 - fade_k) * fade_in >> 8;          /* 0..256 */

    /* The backdrop: black, behind everything (the mansion stair's). */
    if (ctx->next_packet + sizeof(TILE) <= buf_end) {
        TILE *bg = (TILE *)ctx->next_packet;
        setTile(bg);
        setXY0(bg, 0, 0);
        setWH(bg, SCREEN_XRES, SCREEN_YRES);
        setRGB0(bg, 0, 0, 0);
        addPrim(&ot[OT_LENGTH - 1], bg);
        ctx->next_packet += sizeof(TILE);
    }

    /* THE COLOUR, added over everything (k = 0 adds nothing; skip it). The
       TILE goes in first and its DR_TPAGE second, so the DR_TPAGE runs first. */
    if (fade_k > 0 &&
        ctx->next_packet + sizeof(TILE) + sizeof(DR_TPAGE) <= buf_end) {
        int32_t cr = 255 * fade_k >> 8;
        int32_t cg = up ? cr : 0;
        TILE *tl = (TILE *)ctx->next_packet;
        setTile(tl);
        setSemiTrans(tl, 1);
        setXY0(tl, 0, 0);
        setWH(tl, SCREEN_XRES, SCREEN_YRES);
        setRGB0(tl, (uint8_t)cr, (uint8_t)cg, (uint8_t)cg);
        addPrim(&ot[2], tl);
        ctx->next_packet += sizeof(TILE);

        DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;
        setDrawTPage(dp, 0, 0, getTPage(0, 1 /* ABR=1: additive */, 320, 0));
        addPrim(&ot[2], dp);
        ctx->next_packet += sizeof(DR_TPAGE);
    }

    if (keep <= 0) return;   /* the colour (or black) alone */

    /* Full-page texture window: every UV here is inside 0..127. */
    if (ctx->next_packet + sizeof(DR_TWIN) <= buf_end) {
        RECT     tw   = { 0, 0, 0, 0 };
        DR_TWIN *twin = (DR_TWIN *)ctx->next_packet;
        setTexWindow(twin, &tw);
        addPrim(&ot[300], twin);
        ctx->next_packet += sizeof(DR_TWIN);
    }

    /* THE SLOPE, row by row from just behind the camera's foot to HS_DT_MAX
       ahead. s >= 0, so the shifts are floors. */
    k0 = (s >> 7) - 2;
    k1 = (s + HS_DT_MAX) >> 7;
    if (k0 < 0) k0 = 0;                                    /* the flight's foot */
    if (k1 > HS_STAIR_LEN / HS_ROW - 1) k1 = HS_STAIR_LEN / HS_ROW - 1;   /* head */
    for (k = k0; k <= k1; k++) {
        int32_t dta = (k << 7) - s, dtb = dta + HS_ROW;   /* near, far edge */
        int32_t fa = ((dta * A) >> 12) - fe, fb = ((dtb * A) >> 12) - fe;
        int32_t ua = ((dta * B) >> 12) - ue, ub = ((dtb * B) >> 12) - ue;
        int32_t ya, yb, ba, bb, c;
        uint8_t va, vb;
        int32_t sxa[HS_COLS + 1], sxb[HS_COLS + 1];

        if (fa < HS_NEAR || fb < HS_NEAR) continue;     /* behind / too near */
        if (fa >= HS_FOG_FAR && fb >= HS_FOG_FAR) continue;   /* all black */
        ya = SCR_CY - (HS_F * ua) / fa;
        yb = SCR_CY - (HS_F * ub) / fb;
        if ((ya < 0 && yb < 0) || (ya >= SCREEN_YRES && yb >= SCREEN_YRES)) continue;
        if (ya < SCR_CY - HS_LIMIT || ya > SCR_CY + HS_LIMIT ||
            yb < SCR_CY - HS_LIMIT || yb > SCR_CY + HS_LIMIT) continue;

        /* Brightness at each edge: the distance fog times the fades. */
        ba = fa <= HS_FOG_NEAR ? 256 : fa >= HS_FOG_FAR ? 0
           : (HS_FOG_FAR - fa) * 256 / (HS_FOG_FAR - HS_FOG_NEAR);
        bb = fb <= HS_FOG_NEAR ? 256 : fb >= HS_FOG_FAR ? 0
           : (HS_FOG_FAR - fb) * 256 / (HS_FOG_FAR - HS_FOG_NEAR);
        ba = (128 * ba >> 8) * keep >> 8;
        bb = (128 * bb >> 8) * keep >> 8;

        /* V: this row's slice of the one stretched texture, 0 at the foot
           of the flight, 127 at its head. */
        va = (uint8_t)(((k << 7) * 127) / HS_STAIR_LEN);
        vb = (uint8_t)((((k << 7) + HS_ROW) * 127) / HS_STAIR_LEN);

        for (c = 0; c <= HS_COLS; c++) {
            int32_t x = -HS_HALF_W + c * HS_COL;
            sxa[c] = SCR_CX + (x * HS_F) / fa;
            sxb[c] = SCR_CX + (x * HS_F) / fb;
        }
        for (c = 0; c < HS_COLS; c++) {
            int32_t l = sxa[c] < sxb[c] ? sxa[c] : sxb[c];
            int32_t rr = sxa[c + 1] > sxb[c + 1] ? sxa[c + 1] : sxb[c + 1];
            /* U: this column's quarter of the one texture, 0 to 127 across. */
            uint8_t u0 = (uint8_t)(c * 127 / HS_COLS);
            uint8_t u1 = (uint8_t)((c + 1) * 127 / HS_COLS);
            POLY_GT4 *poly;
            if (rr < 0 || l >= SCREEN_XRES) continue;   /* off the sides */
            if (l < SCR_CX - HS_LIMIT || rr > SCR_CX + HS_LIMIT) continue;
            if (ctx->next_packet + sizeof(POLY_GT4) > buf_end) return;

            poly = (POLY_GT4 *)ctx->next_packet;
            setPolyGT4(poly);
            /* v0 v1 the far edge, v2 v3 the near; left to right. */
            poly->x0 = (int16_t)sxb[c];     poly->y0 = (int16_t)yb;
            poly->x1 = (int16_t)sxb[c + 1]; poly->y1 = (int16_t)yb;
            poly->x2 = (int16_t)sxa[c];     poly->y2 = (int16_t)ya;
            poly->x3 = (int16_t)sxa[c + 1]; poly->y3 = (int16_t)ya;
            setRGB0(poly, (uint8_t)bb, (uint8_t)bb, (uint8_t)bb);
            setRGB1(poly, (uint8_t)bb, (uint8_t)bb, (uint8_t)bb);
            setRGB2(poly, (uint8_t)ba, (uint8_t)ba, (uint8_t)ba);
            setRGB3(poly, (uint8_t)ba, (uint8_t)ba, (uint8_t)ba);
            poly->u0 = u0; poly->v0 = vb;
            poly->u1 = u1; poly->v1 = vb;
            poly->u2 = u0; poly->v2 = va;
            poly->u3 = u1; poly->v3 = va;
            poly->tpage = TIM_TPAGE_HVNSTRS;
            poly->clut  = TIM_CLUT_HVNSTRS;
            addPrim(&ot[200], poly);
            ctx->next_packet += sizeof(POLY_GT4);
        }
    }
}
