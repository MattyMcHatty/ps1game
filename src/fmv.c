#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <psxetc.h>
#include <psxapi.h>
#include <psxgpu.h>
#include <psxcd.h>
#include <psxpad.h>
#include <psxpress.h>
#include "fmv.h"
#include "cdaudio.h"

/* After the SDK's mdec/strvideo example. Three things run at once:

     the drive    a sector interrupts every 1/150 s; on_sector() gathers a frame's
                  chunks. The sound's sectors go to the SPU by themselves
     the CPU      unpacks a gathered frame's bitstream into MDEC codes
     the MDEC     turns the codes into 16-pixel columns, which on_slice() sends to
                  the framebuffer that is not on screen

   The drive never waits. There are two of each buffer, and a frame that arrives
   while both are taken is dropped, never written over one in use. */

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

FmvStats fmv_stats;

#define PIC_W           320
#define PIC_H           240
#define PIC_VRAM_W      480            /* 320 pixels of 24 bits, in 16-bit words   */
#define SLICE_W          24            /* 16 of them                               */
#define SLICE_WORDS     (SLICE_W * PIC_H / 2)
#define CHUNK_BYTES    2016
/* tools/make_fmv.py checks a video against these two. */
#define FMV_CHUNKS       12
#define FMV_CODE_WORDS (BUFFER_LENGTH / 4)
#define FMV_TIMEOUT     180            /* vblanks with no new frame: give up       */
#define STACK_MARGIN   8192

/* A .STR video sector starts with this (32 bytes). */
typedef struct {
    uint16_t magic, type, chunk, chunks;
    uint32_t frame, bytes;
    uint16_t width, height;
    uint32_t bs[2], unused;
} StrHeader;

typedef struct { uint32_t data[2][FMV_CHUNKS * CHUNK_BYTES / 4]; } Bits;
typedef struct { uint32_t data[2][SLICE_WORDS]; }                  Slices;

static Bits      *bits;
static Slices    *slices;
static StrHeader  header;              /* DMA target: not on the callback's stack  */

/* The gathering side, written by the interrupts. */
static int           in_buf, in_left;  /* in_left: chunks to come, -1 = skipping   */
static int32_t       in_frame;
static volatile int  ready;            /* a gathered buffer, or -1                 */
static volatile int  busy;             /* the one being unpacked, or -1            */
static volatile int  ended, sector_waiting;

/* The MDEC's side. */
static RECT          slice_at;
static int           slice_buf;
static volatile int  slices_left;

static void on_sector(void) {
    if (ended) return;
    CdGetSector(&header, sizeof(header) / 4);
    /* Past the last sector is some other file, or a second video. */
    if (header.magic != 0x0160 || (int32_t)header.frame < in_frame) { ended = 1; return; }
    if (header.type != 0x8001) return;

    if ((int32_t)header.frame != in_frame) {
        if (in_left > 0) fmv_stats.dropped++;          /* the last one had a gap */
        in_frame = header.frame;
        in_left  = header.chunks;
        in_buf   = ready == 0 || busy == 0 ? 1 : 0;
        if (in_buf == ready || in_buf == busy || header.chunks > FMV_CHUNKS ||
            header.width != PIC_W || header.height != PIC_H) {
            fmv_stats.dropped++;
            in_left = -1;
        }
    }
    if (in_left <= 0 || header.chunk >= FMV_CHUNKS) return;
    CdGetSector(&bits->data[in_buf][header.chunk * (CHUNK_BYTES / 4)], CHUNK_BYTES / 4);
    if (--in_left == 0) ready = in_buf;
}

/* The drive's DMA and the MDEC's must not run together, so a sector that comes while
   a column is on its way is read between columns. */
static void on_cd(CdlIntrResult event, uint8_t *result) {
    (void)result;
    if (event == CdlDiskError) { ended = 1; return; }
    if (event != CdlDataReady) return;
    if (slices_left) sector_waiting = 1;
    else             on_sector();
}

static void on_slice(void) {
    if (sector_waiting) { sector_waiting = 0; on_sector(); }
    LoadImage(&slice_at, slices->data[slice_buf]);
    slice_buf  ^= 1;
    slice_at.x += SLICE_W;
    if (--slices_left) DecDCTout(slices->data[slice_buf], SLICE_WORDS);
}

/* malloc never fails here: past the end of the heap it hands out the stack
   (tools/HEAP_BUDGET.txt), so ask where the block landed. */
static void *take(int bytes) {
    register uint32_t sp __asm__("$29");
    uint8_t *p = malloc(bytes);
    if (p && (uint32_t)p + bytes + STACK_MARGIN > sp) { free(p); return NULL; }
    return p;
}

/* Put the picture that has just been drawn on screen, at the next vblank. */
static DISPENV disp;
static int     back, last;

static void show(void) {
    int now;
    DrawSync(0);
    VSync(0);
    disp.disp.y = back * PIC_H;
    PutDispEnv(&disp);
    now = VSync(-1);
    if (fmv_stats.shown && now - last > fmv_stats.late) fmv_stats.late = now - last;
    last  = now;
    back ^= 1;
    fmv_stats.shown++;
}

static void black(void) {
    static FILL f;
    DrawSync(0);
    setFill(&f);
    setRGB0(&f, 0, 0, 0);
    setXY0(&f, 0, 0);
    setWH(&f, PIC_VRAM_W, 2 * PIC_H);
    termPrim(&f);
    DrawOTag((uint32_t *)&f);
    DrawSync(0);
}

/* All of it white, in 15 bits a dot and in 24: every bit set, which a fill cannot do. */
static void white(void) {
    RECT r = { 0, 0, SLICE_W, PIC_H };
    memset(slices, 0xFF, sizeof(Slices));
    for (r.y = 0; r.y < 2 * PIC_H; r.y += PIC_H)
        for (r.x = 0; r.x < PIC_VRAM_W; r.x += SLICE_W) {
            LoadImage(&r, slices->data[0]);
            DrawSync(0);
        }
}

int fmv_play(RenderContext *ctx, const char *path, int from_white) {
    CdlFILE   file;
    RECT      side = { PIC_W, 0, PIC_VRAM_W - PIC_W, 2 * PIC_H };
    uint32_t *kept, *codes[2];
    void     *old_cd, *old_dma;
    int       code = 0, drawing = 0, wait_from;
    uint16_t  held = 0xFFFF;           /* what is down as it starts is not a press */

    memset(&fmv_stats, 0, sizeof(fmv_stats));
    cdaudio_stop();
    CdSync(0, 0);
    if (!CdSearchFile(&file, path)) return 0;

    kept   = take(side.w * side.h * 2);
    bits   = take(sizeof(Bits));
    slices = take(sizeof(Slices));
    if (!kept || !bits || !slices) {
        free(slices); free(bits); free(kept);
        return 0;
    }

    /* The packet buffers are not in use while no frame is built: they hold the MDEC
       codes. */
    DrawSync(0);
    codes[0] = (uint32_t *)ctx->buffers[0].buffer;
    codes[1] = (uint32_t *)ctx->buffers[1].buffer;

    VSync(0);
    if (!from_white) SetDispMask(0);
    StoreImage(&side, kept);
    DrawSync(0);
    if (from_white) white();
    else            black();
    SetDefDispEnv(&disp, 0, 0, PIC_W, PIC_H);
    disp.isrgb24 = 1;
    PutDispEnv(&disp);

    in_left = 0; in_frame = -1; ready = busy = -1;
    ended = sector_waiting = slices_left = slice_buf = 0;
    back  = 1;
    DecDCTReset(0);
    EnterCriticalSection();
    old_dma = DMACallback(DMA_MDEC_OUT, on_slice);
    old_cd  = CdReadyCallback(on_cd);
    ExitCriticalSection();

    {
        uint8_t mode = CdlModeRT | CdlModeSpeed;
        cdaudio_set_mix(cdaudio_mix_full());
        CdControlB(CdlSetmode, &mode, 0);
        CdControl(CdlReadS, &file.pos, 0);
    }
    VSync(0);
    SetDispMask(1);

    last = wait_from = VSync(-1);
    for (;;) {
        /* A picture that has finished drawing goes up at the next vblank. */
        if (drawing && !slices_left) {
            show();
            drawing = 0;
        }

        if (pad_buff_len[0]) {
            uint16_t down = ~((PadResponse *)pad_buff[0])->btn;
            if (down & ~held & PAD_START) { fmv_stats.skipped = 1; break; }
            held = down;
        }

        if (busy < 0 && ready >= 0) {
            /* Unpack it, while the picture before it may still be drawing. */
            VLC_Context vlc;
            int bad;
            EnterCriticalSection();
            busy  = ready;
            ready = -1;
            ExitCriticalSection();
            wait_from = VSync(-1);
            bad  = DecDCTvlcStart(&vlc, codes[code], FMV_CODE_WORDS, bits->data[busy]);
            busy = -1;
            if (bad) { fmv_stats.dropped++; continue; }

            while (slices_left && VSync(-1) - wait_from < FMV_TIMEOUT) ;
            if (slices_left) break;
            if (drawing) show();       /* it finished during the unpacking */
            DecDCTinSync(0);
            setRECT(&slice_at, 0, back * PIC_H, SLICE_W, PIC_H);
            slices_left = PIC_W / 16;
            drawing     = 1;
            DecDCTin(codes[code], DECDCT_MODE_24BPP);
            DecDCTout(slices->data[slice_buf], SLICE_WORDS);
            code ^= 1;
            continue;
        }

        if (!drawing && ready < 0 && ended) break;
        if (VSync(-1) - wait_from > FMV_TIMEOUT) break;
    }

    /* Stop everything before any of its memory goes. */
    EnterCriticalSection();
    ended = 1;
    CdReadyCallback(old_cd);
    DMACallback(DMA_MDEC_OUT, old_dma);
    ExitCriticalSection();
    DecDCTReset(1);
    CdControlB(CdlPause, 0, 0);

    SetDispMask(0);
    black();
    LoadImage(&side, kept);
    DrawSync(0);
    PutDispEnv(&ctx->buffers[ctx->active_buffer ^ 1].disp_env);
    ClearOTagR(ctx->buffers[0].ot, OT_LENGTH);
    ClearOTagR(ctx->buffers[1].ot, OT_LENGTH);
    ctx->next_packet = ctx->buffers[ctx->active_buffer].buffer;
    VSync(0);
    SetDispMask(1);

    free(slices); free(bits); free(kept);
    return 1;
}
