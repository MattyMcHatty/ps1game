#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "memcard.h"
#include "savegame.h"
#include "player.h"
#include "camera.h"
#include "menu.h"
#include "title.h"
#include "world.h"
#include "oil_dispenser.h"   /* the oil tanks ride in SaveData.disp_oil[] */
#include "incinerator.h"     /* ...and its conveyor in incin_slot/incin_count   */
#include "sliding_bars_room.h" /* ...and the four gates in sb_gates            */
#include "kennels_puzzle.h"    /* ...and the Kennels' levers + dogs (kennels) */
#include "arm_puzzle.h"      /* ...and The Head's pearls in arm_pearls          */

/* ---- PlayStation memory-card directory format ------------------------------
   Block 0 is the directory. Frame 0 is the card header ("MC" magic). Frames
   1..15 are one directory entry per data block (block N <-> frame N). A data
   block's own frame 0 is a "title frame" ("SC" magic + a Shift-JIS title + a
   16x16 icon) that the console's card manager displays.

   A save is ONE block. It used to chain across as many as five, because the
   world went on the card as a raw copy of every room's entity arrays; it is now
   a WorldDelta of a couple of hundred bytes and fits with room to spare. The
   chain-walking directory code that went with the old format is gone. */

/* Directory-entry state byte (frame[0]). */
#define DIR_STATE_USED   0x51   /* in use, first (and, for us, only) block */
#define DIR_STATE_FREE   0xA0   /* available */

/* Where a title frame says its save is a New Game Plus, and what it says there.
   One of the bytes the format reserves (68..79), so an older save has 0. */
#define TITLE_NGP_AT     68
#define TITLE_NGP_MARK   '+'

/* All our files share this product-code prefix so listing/overwrite only ever
   touches OUR saves, never another game's on the same card. */
#define SAVE_PREFIX      "BESLES-00000GRV"

/* Layout within a save block. */
#define TITLE_FRAME       0     /* "SC" + title + icon clut  */
#define ICON_FRAME        1     /* 16x16 4bpp icon bitmap    */
#define DATA_FRAME        2     /* our SaveData              */
#define DELTA_FRAME0      3     /* WorldDelta, ceil(size/128) frames           */
#define DELTA_MAX_FRAMES  (MC_FRAMES_PER_BLOCK - DELTA_FRAME0)   /* 61 frames  */

_Static_assert(sizeof(WorldDelta) <= SAVE_DELTA_MAX_BYTES,
               "world delta outgrew a single memory-card block");

/* AND THE SAME GUARD ON SaveData, which had none until it grew a field for the
   oil dispenser. Both savegame_write and savegame_read memcpy the whole struct
   in and out of a 128-byte `frame` on the STACK: one field past the frame is a
   silent overflow of a local buffer at exactly the moment the player is writing
   to their card, which is the worst place in the game to find one. It is 124
   bytes today. */
_Static_assert(sizeof(SaveData) <= MC_FRAME_SIZE,
               "SaveData outgrew one memory-card frame");
_Static_assert(SAVE_AMMO_TYPES == AMMO_ATOMIC && MAX_AMMO_TYPES == AMMO_ATOMIC + 1,
               "an AmmoType has no place in SaveData");
_Static_assert(OD_TANK_COUNT <= sizeof(((SaveData *)0)->disp_oil),
               "a new oil tank needs a byte in SaveData.disp_oil");

/* ---- Save-block icon (cosmetic; shown in the console card manager) ---------
   16x16 4bpp bitmap + a 16-entry BGR555 palette, both generated from
   textures/save_icon.png by tools/gen_save_icon.py. Edit the PNG and re-run
   that script to change the icon. */
#include "save_icon_data.h"

void savegame_capture(SaveData *sd) {
    /* The current room's live entities are normally only snapshotted into its
       rooms[] slot when the player LEAVES it — flush them now so the world blob
       serialised alongside this capture reflects the moment of saving. */
    world_leave(current_area);

    memset(sd, 0, sizeof(*sd));
    sd->magic   = SAVE_MAGIC;
    sd->version = SAVE_VERSION;
    sd->area    = (int32_t)current_area;
    sd->cam_x   = cam_x;
    sd->cam_y   = cam_y;
    sd->cam_z   = cam_z;
    sd->cam_rot = cam_rot;
    sd->health  = player_health;
    {
        int a;
        for (a = 0; a < SAVE_AMMO_TYPES; a++) sd->ammo[a] = player_ammo[a];
    }
    sd->loaded      = graveolver_loaded;
    sd->loaded_type = (int32_t)graveolver_ammo;
    sd->weapons = player_weapons;
    sd->keys    = player_keys;
    sd->items   = player_items;
    sd->hatch_keys  = (int16_t)player_hatch_keys;
    sd->ammo_atomic = (int16_t)(player_ammo[AMMO_ATOMIC] > 32767 ? 32767
                                                       : player_ammo[AMMO_ATOMIC]);
    sd->blood_pearls = (int16_t)player_blood_pearls;
    sd->medpacks     = (int16_t)player_medpacks;
    sd->oil        = player_oil;
    for (int i = 0; i < OD_TANK_COUNT; i++)
        sd->disp_oil[i] = (uint8_t)oil_dispenser_oil(i);
    /* The Incinerator's conveyor. Written unconditionally, -1 and 0 when it is
       empty, so a reader never has to ask whether the fields are live. */
    sd->incin_slot  = incinerator_slot();
    sd->incin_count = incinerator_count();
    sd->incin_tray  = incinerator_tray();
    sd->sb_gates = sliding_bars_room_gates();
    sd->arm_pearls = arm_puzzle_pearls();
    sd->kennels    = kennels_puzzle_levers() |
                     (kennels_puzzle_dogs_dead() << 8);
    sd->flags   = game_flags;
    sd->flags2  = game_flags2;
    menu_inventory_save(sd->item_order);
    sd->counter = 0;
    sd->delta_size = (uint32_t)sizeof(WorldDelta);
}

/* True if a directory frame is one of ours (used, with our filename prefix). */
static int dir_is_ours(const uint8_t *dir) {
    if ((dir[0] & 0xF0) != 0x50) return 0;   /* not in use */
    return memcmp(dir + 10, SAVE_PREFIX, sizeof(SAVE_PREFIX) - 1) == 0;
}

/* Decode a save block's title frame into an ASCII string (Shift-JIS, but our
   titles are plain ASCII, a Shift-JIS subset). Falls back to "SAVE" on error. */
static void read_title(int port, int block, char *out /*33*/, int *ngp) {
    uint8_t frame[128];
    strcpy(out, "SAVE");
    *ngp = 0;
    if (memcard_read_frame(port, block * MC_FRAMES_PER_BLOCK + TITLE_FRAME, frame) != MC_OK)
        return;
    if (frame[0] != 'S' || frame[1] != 'C') return;
    int i;
    for (i = 0; i < 32; i++) {
        uint8_t c = frame[4 + i];
        if (c == 0) break;
        out[i] = (c >= 0x20 && c < 0x7F) ? (char)c : ' ';
    }
    out[i] = '\0';
    /* The text as well, for a credits save from before the mark. */
    *ngp = frame[TITLE_NGP_AT] == TITLE_NGP_MARK ||
           strcmp(out, SAVE_TITLE_NEW_GAME_PLUS) == 0;
}

int savegame_list(int port, SaveSlotInfo *out, int max) {
    uint8_t dir[128];
    int count = 0;

    memcard_begin();
    int b;
    for (b = 1; b <= SAVE_MAX_SLOTS && count < max; b++) {
        int rc = memcard_read_frame(port, b, dir);   /* dir frame b == block b */
        if (rc == MC_NO_CARD || rc == MC_TIMEOUT) { memcard_end(); return rc; }
        if (rc != MC_OK) continue;                   /* bad frame: skip it */
        if (!dir_is_ours(dir)) continue;
        out[count].used  = 1;
        out[count].block = b;
        read_title(port, b, out[count].title, &out[count].ngp);
        count++;
    }
    memcard_end();
    return count;
}

int savegame_free_block(int port) {
    uint8_t dir[128];
    int lowest = 0;

    memcard_begin();
    int b;
    for (b = 1; b <= SAVE_MAX_SLOTS && !lowest; b++) {
        int rc = memcard_read_frame(port, b, dir);
        if (rc == MC_NO_CARD || rc == MC_TIMEOUT) { memcard_end(); return rc; }
        if (rc != MC_OK) continue;
        if ((dir[0] & 0xF0) != 0x50) lowest = b;   /* free */
    }
    memcard_end();
    return lowest;   /* 0 = card full */
}

/* XOR checksum over bytes [0..126], stored at [127] (directory-frame format). */
static void set_dir_checksum(uint8_t *frame) {
    uint8_t cs = 0;
    for (int i = 0; i < 127; i++) cs ^= frame[i];
    frame[127] = cs;
}

/* Format a blank card just enough for our own saves: write the "MC" header and
   mark every directory entry free. Only called when frame 0 lacks the magic. */
static int format_card(int port) {
    uint8_t frame[128];
    int i;

    memset(frame, 0, sizeof(frame));
    frame[0] = 'M'; frame[1] = 'C';
    set_dir_checksum(frame);
    if (memcard_write_frame(port, 0, frame) != MC_OK) return MC_BAD_DATA;

    for (i = 1; i <= SAVE_MAX_SLOTS; i++) {
        memset(frame, 0, sizeof(frame));
        frame[0] = DIR_STATE_FREE;
        frame[4] = 0x00; frame[5] = 0x00;   /* size 0 */
        frame[8] = 0xFF; frame[9] = 0xFF;   /* no next block */
        set_dir_checksum(frame);
        if (memcard_write_frame(port, i, frame) != MC_OK) return MC_BAD_DATA;
    }
    return MC_OK;
}

/* World-delta staging: savegame_read parks the loaded delta here; it is applied
   by savegame_apply_pending once the destination area is set up. */
static WorldDelta staged_delta;
static int        delta_staged = 0;

int savegame_read(int port, int block, SaveData *sd) {
    uint8_t frame[128];
    if (block < 1 || block > SAVE_MAX_SLOTS) return MC_BAD_DATA;

    delta_staged = 0;
    memcard_begin();

    int rc = memcard_read_frame(port, block * MC_FRAMES_PER_BLOCK + DATA_FRAME, frame);
    if (rc != MC_OK) { memcard_end(); return rc; }
    memcpy(sd, frame, sizeof(*sd));
    /* delta_size must match the CURRENT WorldDelta layout: a save written by a
       build with a different room or entity-category set cannot be replayed. */
    if (sd->magic != SAVE_MAGIC || sd->version != SAVE_VERSION ||
        sd->delta_size != (uint32_t)sizeof(WorldDelta)) {
        memcard_end(); return MC_BAD_DATA;
    }

    int total = (int)sd->delta_size;
    int nf    = (total + MC_FRAME_SIZE - 1) / MC_FRAME_SIZE;
    for (int f = 0; f < nf; f++) {
        rc = memcard_read_frame(port,
                block * MC_FRAMES_PER_BLOCK + DELTA_FRAME0 + f, frame);
        if (rc != MC_OK) { memcard_end(); return rc; }
        int off = f * MC_FRAME_SIZE;
        int n   = total - off;
        if (n > MC_FRAME_SIZE) n = MC_FRAME_SIZE;
        memcpy((uint8_t *)&staged_delta + off, frame, n);
    }

    memcard_end();
    delta_staged = 1;
    return MC_OK;
}

/* ---- Staged load (see savegame.h) ------------------------------------------ */
static SaveData staged_load;
static int      load_pending = 0;

void savegame_stage_load(const SaveData *sd) {
    staged_load  = *sd;
    load_pending = 1;
}

int savegame_pending_hard(void) {
    return load_pending ? staged_load.flags2 & (1 << (FLAG_HARD_MODE - 32)) : 0;
}

void savegame_apply_pending(void) {
    if (!load_pending) return;
    load_pending = 0;

    SaveData *sd = &staged_load;
    cam_x   = sd->cam_x;
    cam_y   = sd->cam_y;
    cam_z   = sd->cam_z;
    cam_rot = sd->cam_rot;
    cam_vy  = 0;
    player_health     = sd->health;
    {
        int a;
        for (a = 0; a < SAVE_AMMO_TYPES; a++) player_ammo[a] = sd->ammo[a];
        player_ammo[AMMO_ATOMIC] = sd->ammo_atomic < 0 ? 0 : sd->ammo_atomic;
    }
    graveolver_loaded = sd->loaded;
    /* Clamp the chambered type: a corrupt or out-of-range value would index
       ammo_info[] out of bounds every frame in the HUD. */
    graveolver_ammo   = (sd->loaded_type >= 0 && sd->loaded_type < MAX_AMMO_TYPES)
                        ? (AmmoType)sd->loaded_type : AMMO_STANDARD;
    player_weapons    = sd->weapons;
    player_keys       = sd->keys;
    player_items      = sd->items;
    /* Clamp: the count drives a menu cell's number, and menu_item_held reads it
       as "carried at all", so a corrupt value must not survive as one. */
    player_hatch_keys = (sd->hatch_keys < 0) ? 0
                      : (sd->hatch_keys > HATCH_KEYS_MAX) ? HATCH_KEYS_MAX
                      : (int)sd->hatch_keys;
    player_blood_pearls = (sd->blood_pearls < 0) ? 0
                        : (sd->blood_pearls > BLOOD_PEARLS_MAX) ? BLOOD_PEARLS_MAX
                        : (int)sd->blood_pearls;
    player_medpacks = (sd->medpacks < 0) ? 0
                    : (sd->medpacks > MEDPACKS_MAX) ? MEDPACKS_MAX
                    : (int)sd->medpacks;
    /* Clamped on the way in like every other counter: the HUD and the menu both
       print it and the lantern spends it, so a corrupt value would show as a
       nonsense reading and burn for an implausible length of time. */
    player_oil        = (sd->oil < 0) ? 0
                      : (sd->oil > HELL_OIL_MAX) ? HELL_OIL_MAX
                      : (int)sd->oil;
    /* The tank, clamped by the setter itself rather than here — it is the only
       way into that scalar, so putting the clamp behind it covers this call and
       every later one. */
    for (int i = 0; i < OD_TANK_COUNT; i++)
        oil_dispenser_set_oil(i, (int)sd->disp_oil[i]);
    /* ...and the conveyor, clamped by its setter for the same reason: a slot
       off the end of MENU_ITEM_SLOTS would index menu_item_name() out of
       bounds, and the setter is the only way into those two.

       BEFORE menu_inventory_load below, which reconciles the grid against what
       the player holds — an item in the machine is NOT held, and restoring the
       hopper after the grid would leave a cell pointing at it. */
    incinerator_set_stored((int)sd->incin_slot, (int)sd->incin_count);
    /* The east tray (the pearl, the Gaol Key). Only the bits, masked by the
       setter: the room spawns their pickups after world_enter
       (incinerator_room_apply_flags in main.c). */
    incinerator_set_tray((int)sd->incin_tray);
    /* The gates. Only the byte: the room re-places them after world_enter
       (sliding_bars_room_apply_flags in main.c). */
    sliding_bars_room_set_gates((int)sd->sb_gates);
    /* The Head's pearls. Only the bits, masked by the setter: the_head_init()
       poses the arms from them on entry (arm_puzzle_arm). */
    arm_puzzle_set_pearls((int)sd->arm_pearls);
    /* The Kennels' levers. Only the bits: the room re-places its levers and
       gates after world_enter (kennels_puzzle_place in main.c). */
    kennels_puzzle_set_levers((int)(sd->kennels & 0xFF));
    kennels_puzzle_set_dogs_dead((int)((sd->kennels >> 8) & 0xFF));
    game_flags        = sd->flags;
    game_flags2       = sd->flags2;
    player_save_count = (int)sd->counter;
    /* AFTER the inventory fields above: the arrangement is reconciled against
       what the player actually holds, so it has to be restored last. */
    menu_inventory_load(sd->item_order);

    /* Rebuild every visited room from the delta, over the fresh rooms[] the
       new-game path just built, then enter the saved area so the live entity
       arrays (enemies, crates, pickups, door state) come from the LOADED slot
       rather than the room init's defaults.

       This must come AFTER the inventory restore above: world_load_delta only
       touches world state, on the understanding that the player's own state is
       already in place and must not be clobbered. */
    if (delta_staged) {
        delta_staged = 0;
        world_load_delta(&staged_delta);
        world_enter((GameState)sd->area);
    }
}

/* Mark every continuation block of an existing save at `block` free. A no-op
   unless the entry is one of ours AND chains onward, which only saves written
   before v12 do. Bytes 8-9 of an entry hold the 0-based next block number,
   0xFFFF for end of chain. Bounded by SAVE_MAX_SLOTS steps so a corrupt card
   cannot loop forever. */
static void release_chain(int port, int block) {
    uint8_t frame[128];
    int     steps;

    if (memcard_read_frame(port, block, frame) != MC_OK) return;
    if (!dir_is_ours(frame)) return;

    for (steps = 0; steps < SAVE_MAX_SLOTS; steps++) {
        int nxt = frame[8] | (frame[9] << 8);
        if (nxt == 0xFFFF) return;
        nxt += 1;
        if (nxt < 1 || nxt > SAVE_MAX_SLOTS || nxt == block) return;
        if (memcard_read_frame(port, nxt, frame) != MC_OK) return;
        if ((frame[0] & 0xF0) != 0x50) return;   /* already free */

        {   /* Read the link out before overwriting the entry with a free one. */
            uint8_t link_lo = frame[8], link_hi = frame[9];
            memset(frame, 0, sizeof(frame));
            frame[0] = DIR_STATE_FREE;
            frame[8] = 0xFF; frame[9] = 0xFF;
            set_dir_checksum(frame);
            if (memcard_write_frame(port, nxt, frame) != MC_OK) return;
            frame[8] = link_lo; frame[9] = link_hi;   /* walk on from the old link */
        }
    }
}

int savegame_write(int port, int block, const SaveData *sd, const char *title) {
    uint8_t frame[128];
    char    filename[21];

    if (block < 1 || block > SAVE_MAX_SLOTS) return MC_BAD_DATA;

    memcard_begin();

    /* Ensure the card is formatted (has the "MC" header); format if blank. */
    if (memcard_read_frame(port, 0, frame) != MC_OK || frame[0] != 'M' || frame[1] != 'C') {
        if (format_card(port) != MC_OK) { memcard_end(); return MC_BAD_DATA; }
    }

    /* Saves used to span up to five chained blocks. Overwriting one of those
       would leave its continuation entries marked in-use with nothing pointing
       at them — they carry no filename, so savegame_list would not show them
       and savegame_free_block would never hand them out, and the card would
       quietly lose blocks on every save. Release the chain first. */
    release_chain(port, block);

    /* --- Directory entry (block 0, frame `block`) --- */
    memset(frame, 0, sizeof(frame));
    frame[0] = DIR_STATE_USED;
    {   /* File size in bytes — one block — little-endian at [4..7]. */
        uint32_t sz = 0x2000u;
        frame[4] = (uint8_t)(sz);       frame[5] = (uint8_t)(sz >> 8);
        frame[6] = (uint8_t)(sz >> 16); frame[7] = (uint8_t)(sz >> 24);
    }
    frame[8] = 0xFF; frame[9] = 0xFF;   /* no next block */
    snprintf(filename, sizeof(filename), "%s%02d", SAVE_PREFIX, block);
    memcpy(frame + 10, filename, strlen(filename));   /* NUL-terminated by memset */
    set_dir_checksum(frame);
    if (memcard_write_frame(port, block, frame) != MC_OK) {
        memcard_end(); return MC_BAD_DATA;
    }

    /* --- Title frame (block, frame 0): "SC" magic + title + icon palette --- */
    memset(frame, 0, sizeof(frame));
    frame[0] = 'S'; frame[1] = 'C';
    frame[2] = 0x11;   /* icon: 1 frame */
    frame[3] = 0x01;   /* 1 block */
    {
        int n = title ? (int)strlen(title) : 0;
        if (n > 32) n = 32;
        if (title) memcpy(frame + 4, title, n);   /* ASCII == Shift-JIS subset */
    }
    if (sd->flags2 & (1 << (FLAG_NEW_GAME_PLUS - 32)))
        frame[TITLE_NGP_AT] = TITLE_NGP_MARK;
    memcpy(frame + 96, save_icon_clut, sizeof(save_icon_clut));   /* clut at offset 96 */
    if (memcard_write_frame(port, block * MC_FRAMES_PER_BLOCK + TITLE_FRAME, frame) != MC_OK) {
        memcard_end(); return MC_BAD_DATA;
    }

    /* --- Icon bitmap frame --- */
    memcpy(frame, save_icon_pixels, sizeof(save_icon_pixels));
    if (memcard_write_frame(port, block * MC_FRAMES_PER_BLOCK + ICON_FRAME, frame) != MC_OK) {
        memcard_end(); return MC_BAD_DATA;
    }

    /* --- Save-data frame --- */
    memset(frame, 0, sizeof(frame));
    memcpy(frame, sd, sizeof(*sd));
    if (memcard_write_frame(port, block * MC_FRAMES_PER_BLOCK + DATA_FRAME, frame) != MC_OK) {
        memcard_end(); return MC_BAD_DATA;
    }

    /* --- World delta, 128 bytes per frame in the tail of this same block --- */
    {
        WorldDelta     wd;
        const uint8_t *wb    = (const uint8_t *)&wd;
        int            total = (int)sd->delta_size;
        world_save_delta(&wd);
        int nf = (total + MC_FRAME_SIZE - 1) / MC_FRAME_SIZE;
        if (nf > DELTA_MAX_FRAMES) { memcard_end(); return MC_BAD_DATA; }
        for (int f = 0; f < nf; f++) {
            int off = f * MC_FRAME_SIZE;
            int n   = total - off;
            if (n > MC_FRAME_SIZE) n = MC_FRAME_SIZE;
            memset(frame, 0, sizeof(frame));
            memcpy(frame, wb + off, n);
            if (memcard_write_frame(port,
                    block * MC_FRAMES_PER_BLOCK + DELTA_FRAME0 + f, frame) != MC_OK) {
                memcard_end(); return MC_BAD_DATA;
            }
        }
    }

    memcard_end();
    return MC_OK;
}
