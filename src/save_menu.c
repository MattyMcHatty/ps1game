#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <psxgpu.h>
#include <psxpad.h>
#include "save_menu.h"
#include "render.h"
#include "btn_glyph.h"
#include "camera.h"
#include "player.h"
#include "title.h"
#include "memcard.h"
#include "savegame.h"
#include "save_point.h"
#include "reception.h"
#include "garden_stairs.h"
#include "sound.h"
#include "menu.h"      /* the rounds' icons and counts */

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

/* ---- Flow screens ---------------------------------------------------------- */
enum {
    SM_CARD_SELECT,   /* choose memory card 1 / 2                */
    SM_FILE_SELECT,   /* choose "new save" or a save to overwrite */
    SM_CONFIRM,       /* confirm an overwrite                     */
    SM_SAVING,        /* writing to the card (blocking)           */
    SM_RESULT,        /* "save complete" / error                  */
    SM_CONVERT,       /* New Game Plus: how many Atomic Rounds?   */
    SM_CONVERT_SURE,  /* ...and is the player sure?               */
};

/* ---- Panel layout (screen pixels, 320x240) --------------------------------- */
#define PANEL_X    10
#define PANEL_Y    45
#define PANEL_W   300
#define PANEL_H   150
#define OPT_Y0   (PANEL_Y + 34)
#define OPT_DY    16
#define MAX_OPTS  16
/* Rows that fit between the first option and the button prompt along the
   bottom of the panel — six at the current geometry. A full card offers a "new
   save" plus fifteen existing saves, so the list scrolls rather than running
   over the prompt and out through the panel frame. */
#define OPT_VISIBLE ((PANEL_Y + PANEL_H - 16 - OPT_Y0) / OPT_DY)

/* OT layers within the menu-reserved range (< SCENE_OT_MIN); lower = on top. */
#define OT_DIM     15   /* full-screen dim                */
#define OT_PANEL   12   /* panel fill                     */
#define OT_FRAME   10   /* panel + option outlines        */
#define OT_HILITE   8   /* cursor row highlight           */
#define OT_TEXT     4   /* FntSort text (front-most)      */

static int  sm_screen;
static int  sm_ngp;           /* 1 = the end credits' New Game Plus save */
static int  sm_closed;        /* ...and it has been left                 */
static int  sm_port;          /* 0 = card slot 1, 1 = slot 2 */
static int  sm_cursor;
static int  sm_dpad_prev;

static SaveSlotInfo sm_slots[SAVE_MAX_SLOTS];
static int  sm_slot_count;
static int  sm_free_block;

/* Built option list for SM_FILE_SELECT. */
static char sm_label[MAX_OPTS][40];
static int  sm_block[MAX_OPTS];   /* target card block for this option */
static int  sm_isnew[MAX_OPTS];
static int  sm_rain[MAX_OPTS];    /* 1 = a New Game Plus save: in rainbow */
static int  sm_opt_count;

static int  sm_target_block;
static int  sm_target_isnew;
static int  sm_save_delay;        /* defers the write one frame so "SAVING" shows */
static int  sm_result;            /* MC_* code from the last write               */

/* ---- Making Atomic Rounds --------------------------------------------------- */
static int  sm_make;              /* Atomic Rounds asked for                     */
static int  sm_yes;               /* SM_CONVERT_SURE's cursor is on YES          */
static int  sm_held;              /* frames a direction has been held            */

/* The third line of the card screen: New Game Plus only, and not on the save the
   end credits offer, which has no rounds in it. */
static int can_convert(void) { return game_flag(FLAG_NEW_GAME_PLUS) && !sm_ngp; }
/* The RESERVE pays, not the cylinder: it is the number the inventory shows. */
static int convert_max(void)  { return player_ammo[AMMO_STANDARD] / ATOMIC_COST; }

static void enter_convert(void) {
    sm_make   = convert_max() > 0 ? 1 : 0;
    sm_held   = 0;
    sm_screen = SM_CONVERT;
}

static const char *area_name(int area) {
    switch (area) {
        case STATE_RECEPTION:      return "RECEPTION";
        case STATE_KITCHEN_DINING: return "KITCHEN";
        case STATE_DELIVERY_AREA:  return "DELIVERY";
        case STATE_PIANO_ROOM:     return "PIANO ROOM";
        case STATE_CONSERVATORY:   return "CONSERVATORY";
        case STATE_2F_HALL:        return "2F HALL";
        case STATE_MASTER_BEDROOM: return "MASTER BEDROOM";
        case STATE_EAST_HALL:      return "EAST HALL";
        case STATE_LIBRARY:        return "LIBRARY";
        case STATE_EAST_STAIRWELL: return "EAST STAIRWELL";
        case STATE_ATTIC_STAIRWELL:return "ATTIC STAIRWELL";
        case STATE_ATTIC_EXIT:     return "ATTIC EXIT";
        case STATE_GARDEN_STAIRS:  return "GARDEN";
        case STATE_GARDEN_COURTYARD: return "COURTYARD";
        case STATE_FOUNTAIN_SQUARE: return "FOUNTAIN SQUARE";
        case STATE_OUTSIDE_CATACOMBS: return "OUTSIDE CATACOMBS";
        case STATE_MAZE_ONE:          return "MAZE ONE";
        case STATE_MAZE_TWO:          return "MAZE TWO";
        case STATE_KEYSTONE_MAZE:     return "KEYSTONE MAZE";
        case STATE_CHAIN_ROOM:        return "CHAIN ROOM";
        case STATE_THE_HATCH:         return "THE HATCH";
        case STATE_REAR_GATE:         return "REAR GATE";
        case STATE_WEST_CORRIDOR:     return "WEST CORRIDOR";
        case STATE_STABLES:           return "STABLES";
        case STATE_GREENHOUSE:        return "GREENHOUSE";
        /* Unreachable in normal play — the arena has no save point, and that is
           deliberate (a sealed encounter is only sealed if a save/reload is not
           an exit; see src/asag_arena.h). Here so a debug jump followed by a
           card write does not display "MANSION" for a room a thousand units
           under the garden. */
        case STATE_ASAG_ARENA:        return "ASAG'S ARENA";
        case STATE_CATACOMBS_ENTRY:   return "CATACOMBS ENTRY";
        case STATE_UP_DOWN_MAZE:      return "UP DOWN MAZE";
        case STATE_INCINERATOR_ROOM:  return "INCINERATOR ROOM";
        case STATE_TOMB:              return "TOMB";
        case STATE_ROOM_OF_ARMS:      return "ROOM OF ARMS";
        case STATE_THE_PIT:           return "THE PIT";
        case STATE_NORTH_CHAMBER:     return "NORTH CHAMBER";
        case STATE_ROOM_OF_HEADS:     return "ROOM OF HEADS";
        case STATE_CLEAVER_CORRIDOR:  return "CLEAVER CORRIDOR";
        case STATE_CRUCIFIX_CORRIDOR: return "CRUCIFIX CORRIDOR";
        case STATE_SLIDING_BARS_ROOM: return "SLIDING BARS ROOM";
        case STATE_ROOM_OF_LEGS:      return "ROOM OF LEGS";
        case STATE_MEAT_PLANT:        return "MEAT PLANT";
        case STATE_ROOM_OF_BONES:     return "ROOM OF BONES";
        case STATE_CLEAVER_L:         return "CLEAVER L";
        case STATE_ZIG_ZAG_TOMB:      return "ZIG ZAG TOMB";
        case STATE_H_CORRIDOR:        return "H CORRIDOR";
        case STATE_ROOM_OF_TORSOS:    return "ROOM OF TORSOS";
        case STATE_THE_SHELF:         return "THE SHELF";
        case STATE_GAOL_ENTRY:        return "GAOL ENTRY";
        case STATE_GAOL_CELLS:        return "GAOL CELLS";
        case STATE_NURSERY:           return "NURSERY";
        /* Not "ROOM OF BABY NAMES": do_save()'s on-card title is 32
           characters, and "3. ROOM OF BABY NAMES - 005 SAVES" is 33. */
        case STATE_ROOM_OF_BABY_NAMES: return "BABY NAMES";
        /* The longest, "3. DEAD END CHRISTOF - 005 SAVES", is exactly the
           32 do_save()'s on-card title allows. */
        case STATE_DEAD_END_BENJ:     return "DEAD END BENJ";
        case STATE_DEAD_END_MATTHEW:  return "DEAD END MATTHEW";
        case STATE_DEAD_END_CHRISTOF: return "DEAD END CHRISTOF";
        case STATE_DEAD_END_LUKE:     return "DEAD END LUKE";
        case STATE_DEAD_END_MARK:     return "DEAD END MARK";
        case STATE_THROAT:            return "THROAT";
        case STATE_ROOM_OF_GUTS:      return "ROOM OF GUTS";
        case STATE_NECK:              return "THE NECK";
        case STATE_THE_HEAD:          return "THE HEAD";
        case STATE_KENNELS:           return "KENNELS";
        case STATE_LAMASHTU_ARENA:    return "LAMASHTU ARENA";
        case STATE_SEAL:              return "THE SEAL";
        case STATE_DESCENT_TO_HELL:   return "DESCENT TO HELL";
        case STATE_HELL_HATH_NO_FURY: return "HELL HATH NO FURY";
        case STATE_SHARURS_TRIAL:     return "SHARUR'S TRIAL";
        case STATE_LAVA_U:            return "LAVA U";
        case STATE_WINGSCAPE:         return "WINGSCAPE";
        case STATE_HEROS_PLINTH:      return "HERO'S PLINTH";
        case STATE_CHAMBER_OF_DESTINY: return "CHAMBER OF DESTINY";
        case STATE_A_WOMAN_SCORNED:   return "A WOMAN SCORNED";
        case STATE_RIBCAGE:           return "RIBCAGE";
        case STATE_LAVA_MAZE:         return "LAVA MAZE";
        case STATE_LIGHTNINGS_EDGE:   return "LIGHTNINGS EDGE";
        case STATE_HEAVENS_GATE:      return "HEAVENS GATE";
        case STATE_THE_TUBE:          return "THE TUBE";
        case STATE_DESTINYS_CABIN:    return "DESTINYS CABIN";
        case STATE_STAIRWAY_TO_HEAVEN: return "STAIRWAY TO HEAVEN";
        /* No save point in the arena (src/bird_cage.h); here for a debug
           jump followed by a card write, as Asag's arena is. */
        case STATE_BIRD_CAGE:         return "BIRD CAGE";
        case STATE_CAGED_PILLARS:     return "CAGED PILLARS";
        case STATE_ANZU_SKY:          return "THE SKY";
        case STATE_LIBRARY_DESTROYED: return "LIBRARY";
        default:                   return "MANSION";
    }
}

/* ---- Small draw helpers (same primitives as the pause menu) ---------------- */
static void draw_rect(RenderContext *ctx, int x, int y, int w, int h,
                      uint8_t r, uint8_t g, uint8_t b, int ot_idx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(TILE) > buf_end) return;
    TILE *t = (TILE *)ctx->next_packet;
    setTile(t);
    setXY0(t, x, y);
    setWH(t, w, h);
    setRGB0(t, r, g, b);
    addPrim(&ctx->buffers[ctx->active_buffer].ot[ot_idx], t);
    ctx->next_packet += sizeof(TILE);
}

static void draw_outline(RenderContext *ctx, int x, int y, int w, int h,
                         uint8_t r, uint8_t g, uint8_t b, int ot_idx) {
    draw_rect(ctx, x,       y,       w, 1, r, g, b, ot_idx);
    draw_rect(ctx, x,       y+h-1,   w, 1, r, g, b, ot_idx);
    draw_rect(ctx, x,       y,       1, h, r, g, b, ot_idx);
    draw_rect(ctx, x+w-1,   y,       1, h, r, g, b, ot_idx);
}

static void draw_text(RenderContext *ctx, int x, int y, const char *s) {
    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    ctx->next_packet = FntSort(&ot[OT_TEXT], ctx->next_packet, x, y, s);
}

/* A save's name in a list: a New Game Plus one, or a continuation of one, is in
   rainbow. */
static void draw_label(RenderContext *ctx, int x, int y, const char *s, int rain) {
    if (rain)
        rainbow_text_draw(ctx, x, y, s, OT_TEXT);
    else
        draw_text(ctx, x, y, s);
}

/* ---- Flow transitions ------------------------------------------------------ */

/* Seed the d-pad/button edge detector from the current pad so the press that
   arrives with a new screen isn't re-consumed. */
static void seed_buttons(void) {
    if (pad_buff_len[0]) {
        PadResponse *pad = (PadResponse *)pad_buff[0];
        sm_dpad_prev = ~pad->btn;
    } else {
        sm_dpad_prev = 0;
    }
}

static void enter_file_select(void) {
    sm_slot_count = savegame_list(sm_port, sm_slots, SAVE_MAX_SLOTS);
    if (sm_slot_count < 0) {                 /* card vanished mid-read */
        sm_result = MC_NO_CARD;
        sm_screen = SM_RESULT;
        seed_buttons();
        return;
    }
    sm_free_block = savegame_free_block(sm_port);
    if (sm_free_block < 0) sm_free_block = 0;

    /* Build the option list: an optional "new save", then each existing save. */
    sm_opt_count = 0;
    if (sm_free_block > 0) {
        strcpy(sm_label[sm_opt_count], "* NEW SAVE *");
        sm_block[sm_opt_count] = sm_free_block;
        sm_isnew[sm_opt_count] = 1;
        sm_rain[sm_opt_count]  = 0;
        sm_opt_count++;
    }
    int i;
    for (i = 0; i < sm_slot_count && sm_opt_count < MAX_OPTS; i++) {
        snprintf(sm_label[sm_opt_count], sizeof(sm_label[0]), "%s", sm_slots[i].title);
        sm_block[sm_opt_count] = sm_slots[i].block;
        sm_isnew[sm_opt_count] = 0;
        sm_rain[sm_opt_count]  = sm_slots[i].ngp;
        sm_opt_count++;
    }

    sm_cursor = 0;
    sm_screen = SM_FILE_SELECT;
    seed_buttons();
}

static void close_menu(void) {
    if (sm_ngp) { sm_closed = 1; return; }   /* no room to go back to */
    /* Re-arm the interaction edges so the confirming Circle/Cross doesn't leak
       into the room and immediately re-open something. */
    save_point_arm();
    reception_door_arm();
    /* Same for the Garden Stairs exit door — the other room a save point stands
       in. Both arms are unconditional: arming a door in a room you are not in is
       harmless, and the alternative (switching on current_area) has to be
       remembered every time a save point is placed somewhere new. */
    garden_stairs_door_arm();
    game_state = current_area;
}

/* Perform the actual card write (called once "SAVING" is already on screen). */
static void do_save(void) {
    SaveData sd;
    char     title[33];
    /* This write is save number player_save_count+1 of the playthrough. The
       counter is global — overwrites and saves to other slots/cards all keep
       counting up — and lives in the save data too, so a future load restores
       it. It is only committed once the card write actually succeeds. */
    int count = sm_ngp ? 0 : player_save_count + 1;
    savegame_capture(&sd);
    sd.counter = (uint32_t)count;
    /* On-card title, e.g. "3. RECEPTION - 005 SAVES". */
    if (sm_ngp)
        strcpy(title, SAVE_TITLE_NEW_GAME_PLUS);
    else
        snprintf(title, sizeof(title), "%d. %s - %03d SAVES",
                 sm_target_block, area_name(sd.area), count);
    sm_result = savegame_write(sm_port, sm_target_block, &sd, title);
    if (sm_result == MC_OK)
        player_save_count = count;
    sm_screen = SM_RESULT;
    seed_buttons();
}

/* ---- Public API ------------------------------------------------------------ */

void save_menu_open_new_game_plus(void) {
    save_menu_open();
    sm_ngp = 1;
    game_flag_set(FLAG_NEW_GAME_PLUS);
}

int save_menu_closed(void) { return sm_closed; }

int save_menu_converting(void) {
    return game_state == STATE_SAVE_MENU &&
           (sm_screen == SM_CONVERT || sm_screen == SM_CONVERT_SURE);
}

void save_menu_open(void) {
    sm_ngp    = 0;
    sm_closed = 0;
    sm_screen = SM_CARD_SELECT;
    sm_cursor = 0;
    sm_port   = 0;
    seed_buttons();
    /* Only ever reached from a Circle press. */
    sound_play(SFX_SELECT);
}

void save_menu_update(void) {
    /* The blocking write happens here, one frame after we switch to SM_SAVING,
       so the "SAVING" screen has already been flipped to the display. */
    if (sm_screen == SM_SAVING) {
        if (sm_save_delay > 0) { sm_save_delay--; return; }
        do_save();
        return;
    }

    if (!pad_buff_len[0]) return;
    PadResponse *pad = (PadResponse *)pad_buff[0];
    uint16_t btn     = ~pad->btn;
    uint16_t pressed = btn & ~sm_dpad_prev;
    sm_dpad_prev     = btn;

    int confirm = (pressed & PAD_CIRCLE) ? 1 : 0;
    int back    = (pressed & PAD_CROSS)  ? 1 : 0;
    int cancel  = (pressed & PAD_START)  ? 1 : 0;

    switch (sm_screen) {
    case SM_CARD_SELECT:
        if (pressed & (PAD_UP | PAD_DOWN)) {
            int n = can_convert() ? 3 : 2;
            sm_cursor = (sm_cursor + ((pressed & PAD_UP) ? n - 1 : 1)) % n;
            sound_play(SFX_CURSOR);
        }
        if (cancel || back) { sound_play(SFX_BACK); close_menu(); return; }
        if (confirm) {
            /* The blip is on the press, not on the outcome: a missing card
               still took the input, and the RESULT screen is what says so. */
            sound_play(SFX_SELECT);
            if (sm_cursor == 2) { enter_convert(); return; }
            sm_port = sm_cursor;
            memcard_begin();
            int present = memcard_present(sm_port);
            memcard_end();
            if (!present) { sm_result = MC_NO_CARD; sm_screen = SM_RESULT; seed_buttons(); return; }
            enter_file_select();
        }
        break;

    case SM_FILE_SELECT:
        /* An empty list (CARD FULL) has nothing to move between and nothing to
           choose, so neither the cursor nor the confirm makes a sound there. */
        if (sm_opt_count > 0) {
            if (pressed & (PAD_UP | PAD_DOWN)) sound_play(SFX_CURSOR);
            if (pressed & PAD_UP)   sm_cursor = (sm_cursor + sm_opt_count - 1) % sm_opt_count;
            if (pressed & PAD_DOWN) sm_cursor = (sm_cursor + 1) % sm_opt_count;
        }
        if (back)   { sound_play(SFX_BACK); sm_screen = SM_CARD_SELECT; sm_cursor = sm_port; seed_buttons(); return; }
        if (cancel) { sound_play(SFX_BACK); close_menu(); return; }
        if (confirm && sm_opt_count > 0) {
            sound_play(SFX_SELECT);
            sm_target_block = sm_block[sm_cursor];
            sm_target_isnew = sm_isnew[sm_cursor];
            if (sm_target_isnew) {
                sm_save_delay = 1;
                sm_screen     = SM_SAVING;
            } else {
                sm_screen = SM_CONFIRM;
                seed_buttons();
            }
        }
        break;

    case SM_CONFIRM:
        if (confirm) { sound_play(SFX_SELECT); sm_save_delay = 1; sm_screen = SM_SAVING; }
        else if (back || cancel) { sound_play(SFX_BACK); sm_screen = SM_FILE_SELECT; seed_buttons(); }
        break;

    case SM_CONVERT: {
        /* Up and down, and held they run: a tap a frame after a third of a second. */
        int dir = (btn & PAD_UP) ? 1 : (btn & PAD_DOWN) ? -1 : 0;
        int max = convert_max();
        sm_held = dir ? sm_held + 1 : 0;
        if (dir && max > 0 && (sm_held == 1 || (sm_held > 20 && sm_held % 4 == 0))) {
            int n = sm_make + dir;
            if (n >= 1 && n <= max) { sm_make = n; sound_play(SFX_CURSOR); }
        }
        if (back) { sound_play(SFX_BACK); sm_screen = SM_CARD_SELECT; sm_cursor = 2; return; }
        if (cancel) { sound_play(SFX_BACK); close_menu(); return; }
        if (confirm && sm_make > 0) {
            sound_play(SFX_SELECT);
            sm_yes    = 1;
            sm_screen = SM_CONVERT_SURE;
        }
        break;
    }

    case SM_CONVERT_SURE:
        if (pressed & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)) {
            sm_yes = !sm_yes;
            sound_play(SFX_CURSOR);
        }
        if (back || cancel || (confirm && !sm_yes)) {
            sound_play(SFX_BACK);
            sm_screen = SM_CONVERT;
            sm_held   = 0;
        } else if (confirm) {
            player_ammo[AMMO_STANDARD] -= sm_make * ATOMIC_COST;
            player_ammo[AMMO_ATOMIC]   += sm_make;
            menu_inventory_sync();
            sound_play(SFX_PICKUP);
            enter_convert();
        }
        break;

    case SM_RESULT:
        /* The prompt is a bare "O OK", so every key that dismisses it is an
           acknowledgement rather than a retreat — SELECT, even for Cross. */
        if (confirm || back || cancel) {
            sound_play(SFX_SELECT);
            if (sm_ngp && sm_result != MC_OK) {
                sm_screen = SM_CARD_SELECT;
                sm_cursor = sm_port;
                seed_buttons();
            } else {
                close_menu();
            }
            return;
        }
        break;

    default:
        break;
    }
}

/* The rounds that go in, the arrow, and the rounds that come out. */
#define CV_ICON     64
#define CV_LEFT_X  (PANEL_X + 34)
#define CV_RIGHT_X (PANEL_X + PANEL_W - 34 - CV_ICON)
#define CV_ICON_Y  (PANEL_Y + 34)
#define CV_COUNT_Y (CV_ICON_Y + CV_ICON + 4)

static void draw_centred(RenderContext *ctx, int cx, int y, const char *s) {
    draw_text(ctx, cx - (int)strlen(s) * 4, y, s);
}

static void draw_convert(RenderContext *ctx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    char s[24];
    const int mid = PANEL_X + PANEL_W / 2, ay = CV_ICON_Y + CV_ICON / 2;

    draw_text(ctx, PANEL_X + 10, PANEL_Y + 8, "CONVERT HOW MANY?");

    /* The room's texture window, off: it is still up at this point in the frame. */
    if (ctx->next_packet + sizeof(DR_TWIN) <= buf_end) {
        RECT full = {0, 0, 0, 0};
        DR_TWIN *tw = (DR_TWIN *)ctx->next_packet;
        setTexWindow(tw, &full);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_PANEL], tw);
        ctx->next_packet += sizeof(DR_TWIN);
    }
    menu_draw_item_icon_any(ctx, MENU_SLOT_ROUNDS,        CV_LEFT_X,  CV_ICON_Y, CV_ICON, OT_HILITE);
    menu_draw_item_icon_any(ctx, MENU_SLOT_ATOMIC_ROUNDS, CV_RIGHT_X, CV_ICON_Y, CV_ICON, OT_HILITE);

    /* The arrow, with what is being asked for over and under it. */
    draw_rect(ctx, mid - 26, ay - 3, 36, 6, 220, 200, 60, OT_HILITE);
    if (ctx->next_packet + sizeof(POLY_F3) <= buf_end) {
        POLY_F3 *p = (POLY_F3 *)ctx->next_packet;
        setPolyF3(p);
        setRGB0(p, 220, 200, 60);
        setXY3(p, mid + 10, ay - 11, mid + 26, ay, mid + 10, ay + 11);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_HILITE], p);
        ctx->next_packet += sizeof(POLY_F3);
    }
    snprintf(s, sizeof(s), "MAKE %d", sm_make);
    colour_text_draw(ctx, mid - (int)strlen(s) * 4, ay - 24, s, 128, 128, 24, OT_TEXT);
    snprintf(s, sizeof(s), "USE %d", sm_make * ATOMIC_COST);
    draw_centred(ctx, mid, ay + 18, s);

    draw_centred(ctx, CV_LEFT_X  + CV_ICON / 2, CV_COUNT_Y, "STANDARD");
    draw_centred(ctx, CV_RIGHT_X + CV_ICON / 2, CV_COUNT_Y, "ATOMIC");
    snprintf(s, sizeof(s), "HELD %d", player_ammo[AMMO_STANDARD]);
    draw_centred(ctx, CV_LEFT_X  + CV_ICON / 2, CV_COUNT_Y + 10, s);
    snprintf(s, sizeof(s), "HELD %d", player_ammo[AMMO_ATOMIC]);
    draw_centred(ctx, CV_RIGHT_X + CV_ICON / 2, CV_COUNT_Y + 10, s);
}

void save_menu_draw(RenderContext *ctx) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    /* Dimmed, semi-transparent backdrop over the frozen room (as the pause menu). */
    if (ctx->next_packet + sizeof(TILE) <= buf_end) {
        TILE *t = (TILE *)ctx->next_packet;
        setTile(t);
        setSemiTrans(t, 1);
        setXY0(t, 0, 0);
        setWH(t, 320, 240);
        setRGB0(t, 18, 14, 24);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_DIM], t);
        ctx->next_packet += sizeof(TILE);
    }
    if (ctx->next_packet + sizeof(DR_TPAGE) <= buf_end) {
        DR_TPAGE *dp = (DR_TPAGE *)ctx->next_packet;
        setDrawTPage(dp, 0, 0, getTPage(0, 0, 0, 0));   /* abr=0 = 50% blend */
        addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_DIM], dp);
        ctx->next_packet += sizeof(DR_TPAGE);
    }

    /* Panel */
    draw_rect(ctx, PANEL_X, PANEL_Y, PANEL_W, PANEL_H, 24, 20, 34, OT_PANEL);
    draw_outline(ctx, PANEL_X, PANEL_Y, PANEL_W, PANEL_H, 120, 90, 170, OT_FRAME);
    draw_rect(ctx, PANEL_X + 8, PANEL_Y + 22, PANEL_W - 16, 1, 90, 70, 120, OT_FRAME);

    switch (sm_screen) {
    case SM_CARD_SELECT: {
        draw_text(ctx, PANEL_X + 10, PANEL_Y + 8, "SAVE - SELECT CARD");
        static const char *cards[2] = { "MEMORY CARD 1", "MEMORY CARD 2" };
        int i;
        for (i = 0; i < 2; i++) {
            int y = OPT_Y0 + i * OPT_DY;
            if (i == sm_cursor)
                draw_rect(ctx, PANEL_X + 8, y - 2, PANEL_W - 16, 12, 70, 55, 110, OT_HILITE);
            draw_text(ctx, PANEL_X + 14, y, cards[i]);
        }
        if (can_convert()) {
            int y = OPT_Y0 + 2 * OPT_DY;
            if (sm_cursor == 2)
                draw_rect(ctx, PANEL_X + 8, y - 2, PANEL_W - 16, 12, 70, 55, 110, OT_HILITE);
            colour_text_draw(ctx, PANEL_X + 14, y, "CREATE ATOMIC ROUNDS", 128, 128, 24, OT_TEXT);
        }
        btn_prompt_draw(ctx, PANEL_X + 10, PANEL_Y + PANEL_H - 14,
                        BTN_CIRCLE " SELECT   " BTN_CROSS " BACK", OT_TEXT);
        break;
    }
    case SM_FILE_SELECT: {
        draw_text(ctx, PANEL_X + 10, PANEL_Y + 8, "SAVE - SELECT FILE");
        /* Scroll a window of OPT_VISIBLE rows, derived from the cursor rather
           than tracked separately so wrapping off either end lands correctly. */
        int first = (sm_cursor >= OPT_VISIBLE) ? sm_cursor - OPT_VISIBLE + 1 : 0;
        int i;
        for (i = first; i < sm_opt_count && i < first + OPT_VISIBLE; i++) {
            int y = OPT_Y0 + (i - first) * OPT_DY;
            if (i == sm_cursor)
                draw_rect(ctx, PANEL_X + 8, y - 2, PANEL_W - 16, 12, 70, 55, 110, OT_HILITE);
            draw_label(ctx, PANEL_X + 14, y, sm_label[i], sm_rain[i]);
        }
        if (sm_opt_count == 0)
            draw_text(ctx, PANEL_X + 14, OPT_Y0, "CARD FULL");
        btn_prompt_draw(ctx, PANEL_X + 10, PANEL_Y + PANEL_H - 14,
                        BTN_CIRCLE " SAVE   " BTN_CROSS " BACK", OT_TEXT);
        break;
    }
    case SM_CONFIRM: {
        draw_text(ctx, PANEL_X + 10, PANEL_Y + 8, "OVERWRITE?");
        draw_label(ctx, PANEL_X + 14, OPT_Y0,         sm_label[sm_cursor], sm_rain[sm_cursor]);
        draw_text(ctx, PANEL_X + 14, OPT_Y0 + OPT_DY, "This will be replaced.");
        btn_prompt_draw(ctx, PANEL_X + 10, PANEL_Y + PANEL_H - 14,
                        BTN_CIRCLE " YES   " BTN_CROSS " NO", OT_TEXT);
        break;
    }
    case SM_CONVERT:
        draw_convert(ctx);
        if (sm_make > 0)
            btn_prompt_draw(ctx, PANEL_X + 10, PANEL_Y + PANEL_H - 14,
                            BTN_CIRCLE " CONVERT   " BTN_CROSS " BACK", OT_TEXT);
        else
            btn_prompt_draw(ctx, PANEL_X + 10, PANEL_Y + PANEL_H - 14,
                            "6 STANDARD MAKE 1   " BTN_CROSS " BACK", OT_TEXT);
        break;
    case SM_CONVERT_SURE: {
        char s[40];
        int  i;
        draw_text(ctx, PANEL_X + 10, PANEL_Y + 8, "ARE YOU SURE?");
        snprintf(s, sizeof(s), "%d STANDARD INTO %d ATOMIC", sm_make * ATOMIC_COST, sm_make);
        draw_text(ctx, PANEL_X + 14, OPT_Y0, s);
        for (i = 0; i < 2; i++) {
            int y = OPT_Y0 + (2 + i) * OPT_DY;
            if (i == !sm_yes)
                draw_rect(ctx, PANEL_X + 8, y - 2, PANEL_W - 16, 12, 70, 55, 110, OT_HILITE);
            draw_text(ctx, PANEL_X + 14, y, i ? "NO" : "YES");
        }
        btn_prompt_draw(ctx, PANEL_X + 10, PANEL_Y + PANEL_H - 14,
                        BTN_CIRCLE " SELECT   " BTN_CROSS " BACK", OT_TEXT);
        break;
    }
    case SM_SAVING: {
        draw_text(ctx, PANEL_X + 10, PANEL_Y + 8, "SAVING...");
        draw_text(ctx, PANEL_X + 14, OPT_Y0,          "Writing to memory card.");
        draw_text(ctx, PANEL_X + 14, OPT_Y0 + OPT_DY, "Do not remove the card.");
        break;
    }
    case SM_RESULT: {
        const char *msg1, *msg2;
        if (sm_result == MC_OK)           { msg1 = "SAVE COMPLETE";  msg2 = "Your progress is saved."; }
        else if (sm_result == MC_NO_CARD) { msg1 = "NO MEMORY CARD"; msg2 = "None found in this slot."; }
        else                              { msg1 = "SAVE FAILED";    msg2 = "The card may be full/bad."; }
        draw_text(ctx, PANEL_X + 10, PANEL_Y + 8, msg1);
        draw_text(ctx, PANEL_X + 14, OPT_Y0, msg2);
        btn_prompt_draw(ctx, PANEL_X + 10, PANEL_Y + PANEL_H - 14,
                        BTN_CIRCLE " OK", OT_TEXT);
        break;
    }
    default: break;
    }
}
