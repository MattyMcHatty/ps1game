#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxetc.h>
#include <psxcd.h>
#include <psxpad.h>
#include "render.h"
#include "title.h"
#include "btn_glyph.h"
#include "memcard.h"
#include "savegame.h"
#include "debug_opts.h"
#include "intro.h"
#include "sound.h"

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

/* ---- Debug menu (opened with Select on the title screen) -------------------
   Two columns side by side: rooms to jump to on the left, cheat toggles on the
   right (see debug_opts.h). Left/Right switches column and each keeps its own
   cursor, so moving across never loses your place in the room list. Both
   columns are collapsed under group headings (see DebugTree below). */

enum { DBG_COL_LEVELS = 0, DBG_COL_OPTS };

static int debug_menu_open   = 0;
int        title_fmv         = 0;
static int debug_col         = DBG_COL_LEVELS;
static int level_select_fnt  = -1;
static int debug_fnt         = -1;   /* left column, top-left  */

/* The right column is drawn with btn_prompt_draw (FntSort straight into the OT)
   rather than a font stream of its own. FntOpen is capped at EIGHT streams
   SDK-wide and does not bounds-check: the project already opens exactly eight
   (gameover, notify, items, weapons, menu, level_select, load_list, debug), so a
   ninth silently writes a stream struct past the end of its array and corrupts
   whatever bss follows. Do not add another FntOpen without freeing one first. */
#define DBG_OPT_X       144   /* left edge of the options column   */
#define DBG_OPT_BOX_X   152   /* the [ ] checkbox                  */
#define DBG_OPT_NAME_X  184   /* the label                         */
#define DBG_OPT_TOP_Y    24   /* first row: below "OPTIONS" + blank */
/* The footer is pinned to the bottom of the screen rather than trailing the
   longer of the two lists, so it does not jump around as entries are added.
   The taller column (levels) SCROLLS to stay clear of it — see DBG_LIST_ROWS. */
#define DBG_FOOTER_Y    224
/* Rows of the OPTIONS column on screen at once: y=24 down to the footer, 8px
   each. The column outgrew it at 28 options (the three Blood Pearls), so it
   scrolls with its cursor the way the level column does. */
#define DBG_OPT_ROWS    ((DBG_FOOTER_Y - DBG_OPT_TOP_Y) / 8)

/* Rows of the level column that are on screen at once. The column opens at y=8
   with "LEVEL SELECT" and a blank row, so the list itself runs from y=24, and
   the last row has to end by DBG_FOOTER_Y - 8 to leave a clear line above the
   button prompt. The list is longer than that (the rooms plus the chapter
   headings below), so it scrolls with the cursor instead of running off the
   bottom of the screen underneath the footer, which is what the last few
   entries used to do. */
#define DBG_LIST_TOP_Y   24
#define DBG_LIST_ROWS   ((DBG_FOOTER_Y - 8 - DBG_LIST_TOP_Y) / 8)

/* ---- Start menu (opened with Start): New Game / Load Game ------------------
   Load Game walks card slot -> save file, reads the chosen SaveData, stages it
   (savegame_stage_load) and routes into the saved area exactly like the level
   select does; main.c applies the staged state once the area is initialised. */
enum { TM_CLOSED, TM_MAIN, TM_CARD, TM_FILE, TM_DIFF };
static int tmenu        = TM_CLOSED;
static int tmenu_cursor = 0;
static int tmenu_port   = 0;                 /* chosen card slot (0/1) */
static const char *tmenu_msg = 0;            /* inline error line, if any */
static SaveSlotInfo tmenu_slots[SAVE_MAX_SLOTS];
static int tmenu_slot_count = 0;
static SaveData tmenu_save;                  /* read, and waiting on TM_DIFF */
static int tmenu_file = 0;                   /* the TM_FILE row it came from */
static int load_list_fnt    = -1;            /* wider stream for save titles */

/* The menu sits in the band under the logo (which ends at y=164), with nothing
   below it but its own button prompt. The debug font is 8x8 and FntPrint steps
   one line per 8px, so the band holds six rows above the prompt.

   Its window is 22 characters wide starting at TMENU_X, giving a centre line of
   TMENU_X + 88 = 168. FntPrint is left-aligned and the window cannot move per
   state, so each line is centred on the SCREEN centre (160) by padding it with
   leading spaces; that only buys 8px steps, hence the odd half-character
   offsets noted against the strings below. */
#define TMENU_X          80
#define TMENU_Y         172
#define TMENU_ROW         8   /* 8x8 font: one printed line */

/* One prompt, one place, for all three menu states — TM_MAIN, TM_CARD and
   TM_FILE each lay their rows out above it rather than trailing it after their
   own last line. It is 15 characters, so x=100 centres it on 160. */
#define TMENU_PROMPT    BTN_CIRCLE ":SELECT " BTN_CROSS ":BACK"
#define TMENU_PROMPT_X  100
#define TMENU_PROMPT_Y  220

/* Save rows that fit between the save list's first entry (heading + blank row
   below TMENU_Y) and the prompt. Four at the current spacing; a full card holds
   fifteen saves, so the list scrolls. */
#define TMENU_FILE_ROWS ((TMENU_PROMPT_Y - (TMENU_Y + 2 * TMENU_ROW)) / TMENU_ROW)

/* The cursor is a dash on either side of the highlighted entry ("- NEW GAME -").
   Both halves have a blank stand-in so an unselected row occupies exactly the
   same cells — the whole block would otherwise shuffle sideways as the cursor
   moves. Each row's leading pad is one character smaller than it was for the
   old single asterisk, which keeps the block sitting where it always did. */
#define TMENU_MARK(sel)  ((sel) ? "-" : " ")

/* >>> EVERY NAME HERE IS 14 CHARACTERS AT MOST. <<< The debug menu prints a
   room as " * NAME" in a 17-character column (debug_fnt, see title_init), so a
   15th character wraps onto a second line and pushes every row below it down.
   When adding a room, shorten an over-long name AS YOU ADD IT - don't wait for
   it to be reported. Cut it the way the rows below already are: drop a leading
   "THE"/"A"/"ROOM OF" or a trailing "ROOM", then abbreviate a word
   ("CORRIDOR" -> "CORR", "CATACOMBS" -> "CCOMBS", "CHAMBER" -> "CHMBR"),
   keeping the word that tells the rooms apart. Leave a comment giving the full
   name, as the long ones below do. This only applies to the debug list: the
   save screen's full name lives in area_name() (src/save_menu.c), which has
   room for it. */
static const char *const level_names[] = {
    "DELIVERY AREA",
    "KITCHEN DINING",
    "RECEPTION",
    "PIANO ROOM",
    "CONSERVATORY",
    "2F HALL",
    "MASTER BEDROOM",
    "EAST HALL",
    "LIBRARY",
    "EAST STAIRWELL",
    "ATC STAIRWELL",
    "ATTIC EXIT",
    "GARDEN STAIRS",
    "GRDN COURTYARD",
    "FOUNTAIN SQR",
    "OUT CATACOMBS",
    "MAZE ONE",
    "MAZE TWO",
    "REAR GATE",
    "WEST CORRIDOR",
    "LIBRARY DSTRYD",
    "STABLES",
    "KEYSTONE MAZE",
    "GREENHOUSE",
    "CHAIN ROOM",
    "THE HATCH",
    /* ASAG ARENA. One of the room's two ways in; the other is The Hatch's drop
       (src/main.c, at hatch_puzzle_drop_done()). >>> AND IT IS THE ONLY WAY
       OUT. <<< The arena has no exit in this build, so a session that walks in
       through the drop is stuck there until it dies; this row is what makes the
       room testable without one. A row here needs the matching entry in
       level_states and level_pending below - all three, in the same position. */
    "ASAG ARENA",
    /* CHAPTER 3. Jumping straight here is the ONLY way to reach the Catacombs
       without killing Asag, and it goes through STATE_LOADING like every other
       row, which is what makes area_bank_sync() run (src/area_bank.h): the jump
       purges the mansion and the garden and loads the Catacombs' art exactly as
       walking through the mouth would. Jumping back OUT to any Chapter 1 or 2
       row restores them, by the same call. */
    "CCOMBS ENTRY",
    /* The UP DOWN MAZE, the chapter's second room. Reached in play only through
       the Catacombs Entry's inner door, so this row is the way to test it
       without walking the whole chapter - and like every other row it goes
       through STATE_LOADING, which is what makes area_bank_sync() run. */
    "UP DOWN MAZE",
    /* The INCINERATOR ROOM, the chapter's third room. Reached in play only
       through the Up Down Maze's south-lower door, two rooms deep, so this row
       is the way to test it without walking the whole chapter - and like every
       other row it goes through STATE_LOADING, which is what makes
       area_bank_sync() run.

       "INCINERATOR", not "INCINERATOR ROOM": this column is 16 characters wide
       INCLUDING the "* " cursor, so a name has 14 to play with. That is the
       same 14 that turned "CATACOMBS ENTRY" into "CCOMBS ENTRY" two rows up. */
    "INCINERATOR",
    "TOMB",
    /* The ROOM OF ARMS, the chapter's fifth room. Reached in play only
       through the Tomb's west door, FOUR rooms deep, so this row is the only
       practical way to look at it - and like every other row it goes through
       STATE_LOADING, which is what makes area_bank_sync() run.

       12 characters, inside the 14 the column allows. */
    "ROOM OF ARMS",
    /* THE PIT, the chapter's sixth room. Reached in play only through the Tomb's
       north door, FIVE rooms deep, so this row is the only practical way to look
       at it - and like every other row it goes through STATE_LOADING, which is
       what makes area_bank_sync() run.

       >>> AND IT IS THE ROW THAT MATTERS MOST FOR THIS ROOM, because the jump
       lands on the GALLERY and not in the pit. <<< the_pit_init() calls
       the_pit_spawn_south(), whose cam_y is the y=-1000 walkway's eye height; a
       jump that arrived at the ground-floor eye would be standing 1000 units down
       the shaft on the one floor that has no way out of it.

       7 characters, well inside the 14 the column allows. */
    "THE PIT",
    /* THE NORTH CHAMBER, the chapter's seventh room, behind The Pit's north door.
       The jump lands on the ground floor at the south door, which is also the
       only arrival. 13 characters, inside the 14 the column allows. */
    "NORTH CHAMBER",
    /* THE ROOM OF HEADS, the chapter's eighth room, behind the North Chamber's
       west door. The jump lands at its one door. 13 characters, inside the 14
       the column allows. */
    "ROOM OF HEADS",
    /* THE CLEAVER CORRIDOR, the chapter's ninth room, at the top of the North
       Chamber's ladder. The jump lands at the top of the ladder, its only
       arrival. "CLEAVER CORR": the full name is 16 characters, past the 14 the
       column allows. */
    "CLEAVER CORR",
    /* THE CRUCIFIX CORRIDOR, the chapter's tenth room, off the Up Down Maze's
       lower storey. The jump lands at its west door, its only arrival.
       "CRUCIFIX CORR": the full name is 17 characters, past the 14 the column
       allows. */
    "CRUCIFIX CORR",
    /* THE SLIDING BARS ROOM, the chapter's eleventh room, off the north end of
       the Crucifix Corridor's cross arm. The jump lands at its south-west door,
       its only arrival. "SLIDING BARS": the full name is 17 characters. */
    "SLIDING BARS",
    /* THE ROOM OF LEGS, the chapter's twelfth room, behind the Sliding Bars
       Room's north-east door. The jump lands at its one door. 12 characters,
       inside the 14 the column allows. */
    "ROOM OF LEGS",
    /* THE MEAT PLANT, the chapter's thirteenth room, behind the Sliding Bars
       Room's south-east door. The jump lands at its one wired door, the west
       one. 10 characters. */
    "MEAT PLANT",
    /* THE ROOM OF BONES, the chapter's fourteenth room, behind the door at the
       back of the Meat Plant's west alcove. The jump lands at its one door. 13
       characters, inside the 14 the column allows. */
    "ROOM OF BONES",
    /* CLEAVER L, the chapter's fifteenth room, behind the door at the back of
       the Meat Plant's south alcove. The jump lands at its one wired door, the
       north one. 9 characters. */
    "CLEAVER L",
    /* THE ZIG ZAG TOMB, the chapter's sixteenth room, behind the Crucifix
       Corridor's south door. The jump lands at its north door. 12 characters. */
    "ZIG ZAG TOMB",
    /* THE H CORRIDOR, the chapter's seventeenth room, behind the Zig Zag
       Tomb's south door. The jump lands at its one wired door, the north one.
       10 characters. */
    "H CORRIDOR",
    /* THE ROOM OF TORSOS, the chapter's eighteenth room, behind the H
       Corridor's south door. The jump lands at its one door. 14 characters,
       exactly what the column allows. */
    "ROOM OF TORSOS",
    /* THE SHELF, the chapter's nineteenth room, up the H Corridor's ladder.
       The jump lands at its door, from the Up Down Maze. 9 characters. */
    "THE SHELF",
    /* THE GAOL ENTRY, the chapter's twentieth room, behind the Up Down Maze's
       east-upper door. The jump lands at its one wired door. 10 characters. */
    "GAOL ENTRY",
    /* THE GAOL CELLS, the chapter's twenty-first room, behind the Gaol Entry's
       gaol door. The jump lands at that door, on the cells' side, whether or
       not it has been unlocked. 10 characters. */
    "GAOL CELLS",
    /* THE NURSERY, the chapter's twenty-second room, behind the Gaol Cells'
       south-east door. The jump lands at its east door. 7 characters. */
    "NURSERY",
    /* THE ROOM OF BABY NAMES, the chapter's twenty-third room, behind the
       Gaol Cells' east door. The jump lands at its west door, the only one.
       "BABY NAMES": the full name is 18 characters, past the 14 the column
       allows. */
    "BABY NAMES",
    /* THE FIVE DEAD ENDS, behind the Room of Baby Names' named doors. Each
       jump lands at its one door. Matthew and Christof are cut to fit the
       14-character column. */
    "DEAD END BENJ",
    "DEAD END MATT",
    "DEAD END CHRIS",
    "DEAD END LUKE",
    "DEAD END MARK",
    "THROAT",
    "ROOM OF GUTS",
    "NECK",
    "THE HEAD",
    "KENNELS",
    "LAMASHTU ARENA",
    "SEAL",
    /* DESCENT TO HELL and HELL HATH NO FURY, cut to fit the 14-character
       column (15 and 17 in full). */
    "DESCENT",
    "HELL HATH",
    "SHARURS TRIAL",
    "LAVA U",
    "WINGSCAPE",
    "HEROS PLINTH",
    /* CHAMBER OF DESTINY, A WOMAN SCORNED and LIGHTNINGS EDGE, cut to fit the
       14-character column (18, 15 and 15 in full). */
    "CHMBR DESTINY",
    "WOMAN SCORNED",
    "RIBCAGE",
    "LAVA MAZE",
    "LIGHTNING EDGE",
    "HEAVENS GATE",
    "THE TUBE",
    "DESTINY CABIN",
    "STAIRWAY HVN",
    "BIRD CAGE",
    "CAGED PILLARS",
    "THE SKY",
    /* FMVS: not rooms. The last FMV_COUNT rows, in title_fmv's order (title.h). */
    "BAD ENDING",
    "GOOD ENDING",
    "OPENING",
    "TEST CLIP",
};
#define FMV_COUNT 4
#define LEVEL_SELECT_COUNT ((int)(sizeof(level_names) / sizeof(level_names[0])))

/* Target game state for each entry (index matches level_names). Rooms set up by
   STATE_LOADING use level_pending[] below to say which area to switch to. */
static const GameState level_states[LEVEL_SELECT_COUNT] = {
    STATE_DELIVERY_AREA,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,
    STATE_LOADING,        /* ASAG ARENA */
    STATE_LOADING,        /* CATACOMBS ENTRY */
    STATE_LOADING,        /* UP DOWN MAZE */
    STATE_LOADING,        /* INCINERATOR ROOM */
    STATE_LOADING,        /* TOMB */
    STATE_LOADING,        /* ROOM OF ARMS */
    STATE_LOADING,        /* THE PIT */
    STATE_LOADING,        /* NORTH CHAMBER */
    STATE_LOADING,        /* ROOM OF HEADS */
    STATE_LOADING,        /* CLEAVER CORRIDOR */
    STATE_LOADING,        /* CRUCIFIX CORRIDOR */
    STATE_LOADING,        /* SLIDING BARS ROOM */
    STATE_LOADING,        /* ROOM OF LEGS */
    STATE_LOADING,        /* MEAT PLANT */
    STATE_LOADING,        /* ROOM OF BONES */
    STATE_LOADING,        /* CLEAVER L */
    STATE_LOADING,        /* ZIG ZAG TOMB */
    STATE_LOADING,        /* H CORRIDOR */
    STATE_LOADING,        /* ROOM OF TORSOS */
    STATE_LOADING,        /* THE SHELF */
    STATE_LOADING,        /* GAOL ENTRY */
    STATE_LOADING,        /* GAOL CELLS */
    STATE_LOADING,        /* NURSERY */
    STATE_LOADING,        /* BABY NAMES */
    STATE_LOADING,        /* DEAD END BENJ */
    STATE_LOADING,        /* DEAD END MATT */
    STATE_LOADING,        /* DEAD END CHRIS */
    STATE_LOADING,        /* DEAD END LUKE */
    STATE_LOADING,        /* DEAD END MARK */
    STATE_LOADING,        /* THROAT */
    STATE_LOADING,        /* ROOM OF GUTS */
    STATE_LOADING,        /* NECK */
    STATE_LOADING,        /* THE HEAD */
    STATE_LOADING,        /* KENNELS */
    STATE_LOADING,        /* LAMASHTU ARENA */
    STATE_LOADING,        /* SEAL */
    STATE_LOADING,        /* DESCENT TO HELL */
    STATE_LOADING,        /* HELL HATH NO FURY */
    STATE_LOADING,        /* SHARURS TRIAL */
    STATE_LOADING,        /* LAVA U */
    STATE_LOADING,        /* WINGSCAPE */
    STATE_LOADING,        /* HEROS PLINTH */
    STATE_LOADING,        /* CHAMBER OF DESTINY */
    STATE_LOADING,        /* A WOMAN SCORNED */
    STATE_LOADING,        /* RIBCAGE */
    STATE_LOADING,        /* LAVA MAZE */
    STATE_LOADING,        /* LIGHTNINGS EDGE */
    STATE_LOADING,        /* HEAVENS GATE */
    STATE_LOADING,        /* THE TUBE */
    STATE_LOADING,        /* DESTINYS CABIN */
    STATE_LOADING,        /* STAIRWAY TO HEAVEN */
    STATE_LOADING,        /* BIRD CAGE */
    STATE_LOADING,        /* CAGED PILLARS */
    STATE_LOADING,        /* THE SKY */
};

/* For STATE_LOADING entries, the area STATE_LOADING should switch to. */
static const GameState level_pending[LEVEL_SELECT_COUNT] = {
    STATE_DELIVERY_AREA,    /* unused (not a STATE_LOADING entry) */
    STATE_KITCHEN_DINING,
    STATE_RECEPTION,
    STATE_PIANO_ROOM,
    STATE_CONSERVATORY,
    STATE_2F_HALL,
    STATE_MASTER_BEDROOM,
    STATE_EAST_HALL,
    STATE_LIBRARY,
    STATE_EAST_STAIRWELL,
    STATE_ATTIC_STAIRWELL,
    STATE_ATTIC_EXIT,
    STATE_GARDEN_STAIRS,
    STATE_GARDEN_COURTYARD,
    STATE_FOUNTAIN_SQUARE,
    STATE_OUTSIDE_CATACOMBS,
    STATE_MAZE_ONE,
    STATE_MAZE_TWO,
    STATE_REAR_GATE,
    STATE_WEST_CORRIDOR,
    STATE_LIBRARY_DESTROYED,
    STATE_STABLES,
    STATE_KEYSTONE_MAZE,
    STATE_GREENHOUSE,
    STATE_CHAIN_ROOM,
    STATE_THE_HATCH,
    STATE_ASAG_ARENA,
    STATE_CATACOMBS_ENTRY,
    STATE_UP_DOWN_MAZE,
    STATE_INCINERATOR_ROOM,
    STATE_TOMB,
    STATE_ROOM_OF_ARMS,
    STATE_THE_PIT,
    STATE_NORTH_CHAMBER,
    STATE_ROOM_OF_HEADS,
    STATE_CLEAVER_CORRIDOR,
    STATE_CRUCIFIX_CORRIDOR,
    STATE_SLIDING_BARS_ROOM,
    STATE_ROOM_OF_LEGS,
    STATE_MEAT_PLANT,
    STATE_ROOM_OF_BONES,
    STATE_CLEAVER_L,
    STATE_ZIG_ZAG_TOMB,
    STATE_H_CORRIDOR,
    STATE_ROOM_OF_TORSOS,
    STATE_THE_SHELF,
    STATE_GAOL_ENTRY,
    STATE_GAOL_CELLS,
    STATE_NURSERY,
    STATE_ROOM_OF_BABY_NAMES,
    STATE_DEAD_END_BENJ,
    STATE_DEAD_END_MATTHEW,
    STATE_DEAD_END_CHRISTOF,
    STATE_DEAD_END_LUKE,
    STATE_DEAD_END_MARK,
    STATE_THROAT,
    STATE_ROOM_OF_GUTS,
    STATE_NECK,
    STATE_THE_HEAD,
    STATE_KENNELS,
    STATE_LAMASHTU_ARENA,
    STATE_SEAL,
    STATE_DESCENT_TO_HELL,
    STATE_HELL_HATH_NO_FURY,
    STATE_SHARURS_TRIAL,
    STATE_LAVA_U,
    STATE_WINGSCAPE,
    STATE_HEROS_PLINTH,
    STATE_CHAMBER_OF_DESTINY,
    STATE_A_WOMAN_SCORNED,
    STATE_RIBCAGE,
    STATE_LAVA_MAZE,
    STATE_LIGHTNINGS_EDGE,
    STATE_HEAVENS_GATE,
    STATE_THE_TUBE,
    STATE_DESTINYS_CABIN,
    STATE_STAIRWAY_TO_HEAVEN,
    STATE_BIRD_CAGE,
    STATE_CAGED_PILLARS,
    STATE_ANZU_SKY,
};

/* ---- Collapsible groups, used by both columns -----------------------------
   Each column is a run of items under group headings. A heading is a row of its
   own and Circle on it opens or closes the group; a closed group shows only its
   heading. `first` is the index of the group's first item, and the group runs
   to the item before the next group's first, so the items only have to stay in
   group order for the headings to fall in the right places.

   The cursor and the scroll window both count VISIBLE ROWS — headings, plus the
   items of open groups — and debug_tree_row maps a row back to what is on it.
   Opening or closing a group never moves the rows above it, so a cursor sitting
   on a heading stays on that heading through the toggle. */
typedef struct {
    int         first;
    const char *name;
} DebugGroup;

typedef struct {
    const DebugGroup *groups;
    int      group_count;
    int      item_count;
    int      window;      /* rows on screen at once                   */
    uint32_t open;        /* bit g set = group g is expanded          */
    int      cursor;      /* visible row the cursor is on             */
    int      scroll;      /* first visible row on screen              */
} DebugTree;

#define DBG_COUNT(a)  ((int)(sizeof(a) / sizeof((a)[0])))

/* Level column: `first` indexes level_names. The split is by position in that
   list rather than by anything the rooms know about themselves because it does
   not follow the geography: WEST CORRIDOR is a house room and sits with the
   garden rooms of chapter two. Adding a room in the middle of a chapter needs
   nothing here; adding one at the head of a chapter means bumping the `first`
   below it. Headings are at most 16 characters (see title_init). */
static const DebugGroup debug_chapters[] = {
    {  0, "CH1 - MANSION"    },
    { 14, "CH2 - GARDEN"     },   /* FOUNTAIN SQR onwards, WEST CORRIDOR included */
    { 27, "CH3 - CATACOMBS"  },   /* CATACOMBS ENTRY onwards */
    { 62, "CH4 - UNDERWORLD" },   /* DESCENT TO HELL onwards */
    { LEVEL_SELECT_COUNT - FMV_COUNT, "FMVS" },
};

/* Option column: the DebugOpt enum is in the order the options were ADDED, not
   the order they read best in, so the column draws through this table instead
   and `first` below indexes it. Every DebugOpt must appear exactly once — the
   size check under it fails the build if a new option has not been placed. */
static const DebugOpt debug_opt_order[] = {
    /* PLAYER */
    DBG_HAS_GRAVEOLVER, DBG_HAS_HELLUMINATOR, DBG_HAS_SHARUR,
    DBG_HAS_DESTINY_TABLET,
    DBG_MAX_MEDPACKS,
    DBG_INFINITE_LIFE,  DBG_INFINITE_STAMINA,
    DBG_HARD_MODE,
    /* CH1 - MANSION: the house's items and the Attic Exit's door */
    DBG_HAS_WAX_AND_POT, DBG_HAS_PIANO_KEY,
    DBG_HAS_KEY_STONES,  DBG_EXIT_DOOR_SOLVED,
    /* CH2 - GARDEN: the valve and keystone chains, Hadad, Asag */
    DBG_HAS_VALVE_HANDLE, DBG_HAS_HATCH_KEYS,
    DBG_HADAD_FLAG_ONE,   DBG_HADAD_FLAG_TWO, DBG_HADAD_FLAG_THREE,
    DBG_ASAG_DEFEATED,
    /* CH3 - CATACOMBS */
    DBG_HAS_MEAT_SACK, DBG_HAS_GAOL_KEY,
    DBG_CRIB_ARMS,  DBG_CRIB_HEADS,  DBG_CRIB_LEGS,
    DBG_CRIB_BONES, DBG_CRIB_TORSOS, DBG_CRIB_GUTS,
    DBG_PEARL_CLEAVER, DBG_PEARL_UP_DOWN, DBG_PEARL_GAOL,
    /* CH4 - UNDERWORLD */
    DBG_SHARUR_TABLET_SOLVED, DBG_WINGS_TABLET_SOLVED,
    DBG_LIGHTNING_TABLET_SOLVED, DBG_DESTINY_TABLET_SOLVED,
    DBG_NINURTA_STATUE_SOLVED,
    DBG_ADAPA_DEAD, DBG_HADAD_DEAD, DBG_GULA_DEAD,
    DBG_DESTINY_DOOR,
};
typedef char debug_opt_order_is_complete
    [(DBG_COUNT(debug_opt_order) == DEBUG_OPT_COUNT) ? 1 : -1];

static const DebugGroup debug_opt_groups[] = {
    {  0, "PLAYER"           },
    {  8, "CH1 - MANSION"    },
    { 12, "CH2 - GARDEN"     },
    { 18, "CH3 - CATACOMBS"  },
    { 29, "CH4 - UNDERWORLD" },   /* Sharur's Tablet onwards */
};

static DebugTree debug_levels = {
    debug_chapters, DBG_COUNT(debug_chapters), LEVEL_SELECT_COUNT, DBG_LIST_ROWS
};
static DebugTree debug_optlist = {
    debug_opt_groups, DBG_COUNT(debug_opt_groups), DEBUG_OPT_COUNT, DBG_OPT_ROWS
};

/* Index of the item one past the end of group g. */
static int debug_group_end(const DebugTree *t, int g) {
    return (g + 1 < t->group_count) ? t->groups[g + 1].first : t->item_count;
}

/* Rows group g takes up: its heading, plus its items while it is open. */
static int debug_group_rows(const DebugTree *t, int g) {
    if (!((t->open >> g) & 1)) return 1;
    return 1 + debug_group_end(t, g) - t->groups[g].first;
}

static int debug_tree_rows(const DebugTree *t) {
    int g, rows = 0;
    for (g = 0; g < t->group_count; g++) rows += debug_group_rows(t, g);
    return rows;
}

/* What is on visible row r: the item's index, or -1 for a heading. *group gets
   the group the row belongs to either way. */
static int debug_tree_row(const DebugTree *t, int r, int *group) {
    int g;
    for (g = 0; g < t->group_count; g++) {
        int n = debug_group_rows(t, g);
        if (r < n) {
            *group = g;
            return r ? t->groups[g].first + r - 1 : -1;
        }
        r -= n;
    }
    *group = 0;
    return -1;
}

/* Pull the scroll window onto the cursor: the fewest rows that puts it back on
   screen, so the list only moves when it has to — and back up when closing a
   group has left blank rows at the bottom of the window. */
static void debug_tree_follow(DebugTree *t) {
    int rows = debug_tree_rows(t);
    if (t->cursor < t->scroll)              t->scroll = t->cursor;
    if (t->cursor >= t->scroll + t->window) t->scroll = t->cursor - t->window + 1;
    if (t->scroll > rows - t->window)       t->scroll = rows - t->window;
    if (t->scroll < 0)                      t->scroll = 0;
}

/* Up/Down: one row, wrapping round either end. */
static void debug_tree_step(DebugTree *t, int step) {
    int rows = debug_tree_rows(t);
    t->cursor = (t->cursor + step + rows) % rows;
    debug_tree_follow(t);
}

/* Circle on a heading. Opening scrolls down far enough to show as much of the
   group as fits, without pushing its heading off the top. */
static void debug_tree_toggle(DebugTree *t, int g) {
    t->open ^= 1u << g;
    if ((t->open >> g) & 1) {
        int last = t->cursor + debug_group_rows(t, g) - 1;
        if (last >= t->scroll + t->window) t->scroll = last - t->window + 1;
        if (t->scroll > t->cursor)         t->scroll = t->cursor;
    }
    debug_tree_follow(t);
}

/* ---- Letter bitmasks: 7 rows x 5 cols, row 0 = top ---- */

static const uint8_t LETTER_H[7][5] = {
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
};

static const uint8_t LETTER_O[7][5] = {
    {0,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {0,1,1,1,0},
};

static const uint8_t LETTER_R[7][5] = {
    {1,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,0},
    {1,0,1,0,0},
    {1,0,0,1,0},
    {1,0,0,0,1},
};

static const uint8_t LETTER_P[7][5] = {
    {1,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
};

static const uint8_t LETTER_E[7][5] = {
    {1,1,1,1,1},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,1,1,1,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,1,1,1,1},
};

static const uint8_t LETTER_S[7][5] = {
    {0,1,1,1,1},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {0,1,1,1,0},
    {0,0,0,0,1},
    {0,0,0,0,1},
    {1,1,1,1,0},
};

static const uint8_t LETTER_T[7][5] = {
    {1,1,1,1,1},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
};

static const uint8_t LETTER_A[7][5] = {
    {0,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
};

static const uint8_t LETTER_SPACE[7][5] = {
    {0,0,0,0,0},{0,0,0,0,0},{0,0,0,0,0},{0,0,0,0,0},
    {0,0,0,0,0},{0,0,0,0,0},{0,0,0,0,0},
};

static const uint8_t LETTER_L[7][5] = {
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,1,1,1,1},
};

static const uint8_t LETTER_D[7][5] = {
    {1,1,1,1,0},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,1,1,1,0},
};

static const uint8_t LETTER_I[7][5] = {
    {1,1,1,1,1},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {0,0,1,0,0},
    {1,1,1,1,1},
};

static const uint8_t LETTER_N[7][5] = {
    {1,0,0,0,1},
    {1,1,0,0,1},
    {1,0,1,0,1},
    {1,0,0,1,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
};

static const uint8_t LETTER_F[7][5] = {
    {1,1,1,1,1},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,1,1,1,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,0,0,0},
};

static const uint8_t LETTER_U[7][5] = {
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {0,1,1,1,0},
};

static const uint8_t LETTER_G[7][5] = {
    {0,1,1,1,1},
    {1,0,0,0,0},
    {1,0,0,0,0},
    {1,0,1,1,1},
    {1,0,0,0,1},
    {1,0,0,0,1},
    {0,1,1,1,1},
};

static const uint8_t LETTER_DOT[7][5] = {
    {0,0,0,0,0},
    {0,0,0,0,0},
    {0,0,0,0,0},
    {0,0,0,0,0},
    {0,0,0,0,0},
    {0,1,1,0,0},
    {0,1,1,0,0},
};

/* ---- Helpers ---- */

typedef const uint8_t (*LetterPtr)[5];

static void draw_letter(
    RenderContext *ctx,
    LetterPtr letter,
    int32_t sx, int32_t sy,
    int32_t tile_size,
    uint8_t r, uint8_t g, uint8_t b
) {
    int row, col;
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;

    for (row = 0; row < 7; row++) {
        for (col = 0; col < 5; col++) {
            if (!letter[row][col]) continue;
            if (ctx->next_packet + sizeof(TILE) > buf_end) return;

            TILE *tile = (TILE *)ctx->next_packet;
            setTile(tile);
            setXY0(tile, sx + col * tile_size, sy + row * tile_size);
            setWH(tile, tile_size - 1, tile_size - 1);
            setRGB0(tile, r, g, b);
            addPrim(&ctx->buffers[ctx->active_buffer].ot[1], tile);
            ctx->next_packet += sizeof(TILE);
        }
    }
}

static LetterPtr char_to_letter(char c) {
    switch (c) {
        case 'H': return LETTER_H;
        case 'O': return LETTER_O;
        case 'R': return LETTER_R;
        case 'P': return LETTER_P;
        case 'E': return LETTER_E;
        case 'S': return LETTER_S;
        case 'T': return LETTER_T;
        case 'A': return LETTER_A;
        case 'L': return LETTER_L;
        case 'D': return LETTER_D;
        case 'I': return LETTER_I;
        case 'N': return LETTER_N;
        case 'G': return LETTER_G;
        case 'F': return LETTER_F;
        case 'U': return LETTER_U;
        case '.': return LETTER_DOT;
        default:  return LETTER_SPACE;
    }
}

static void draw_title_string(
    RenderContext *ctx,
    const char    *str,
    int32_t        sx, int32_t sy,
    int32_t        tile_size,
    uint8_t r, uint8_t g, uint8_t b
) {
    int32_t letter_width = 5 * tile_size + tile_size;
    int i = 0;
    while (str[i]) {
        draw_letter(ctx, char_to_letter(str[i]),
                    sx + i * letter_width, sy,
                    tile_size, r, g, b);
        i++;
    }
}

static void draw_press_start(RenderContext *ctx) {
    static const LetterPtr letters[11] = {
        LETTER_P, LETTER_R, LETTER_E, LETTER_S, LETTER_S,
        LETTER_SPACE,
        LETTER_S, LETTER_T, LETTER_A, LETTER_R, LETTER_T,
    };

    /* Well under the title's tile size: this is the prompt, not the name of the
       game. It sits in the same band the New Game / Load Game menu takes over
       (see TMENU_Y), so pressing Start does not shift the screen around. */
    int32_t tile_size    = 2;
    int32_t letter_width = 5 * tile_size + tile_size;   /* 12  */
    int32_t total_width  = letter_width * 11;            /* 132 */
    int32_t start_x      = (SCREEN_XRES - total_width) / 2;
    int32_t start_y      = 182;
    int i;

    for (i = 0; i < 11; i++) {
        draw_letter(ctx, letters[i],
                    start_x + i * letter_width, start_y,
                    tile_size, 200, 200, 200);
    }
}

/* ---- Public functions ---- */

/* ---- The logo --------------------------------------------------------------
   The 512x512 original shrunk to 144 tall by tools/make_title_logo.py, 8bpp,
   drawn 1:1 so its thin lines are never rescaled. A V range cannot hold 144 rows
   from y=0 without running into the door panels at y=128, so it is two TIMs that
   share one palette and meet on a pixel boundary:

     TITLLOGO  rows 0..127    x[512,576) y[0,128), CLUT (672,500)
     TITLLOG2  rows 128..143  x[64,128) y[484,500), unused space in the CLUT band

   THE FIRST ONE'S VRAM IS BORROWED: it is exactly the slot Asag's arena wall
   uses. Everything else there belongs to a room that uploads it again on entry,
   so the title need not put it back. (The page to its right would have held the
   overflow, but is NOT borrowable: red_wlppr lives there and only the kitchen
   uploads it.) The reverse is why title_load_logo() has to run on EVERY arrival
   at the title: whichever room the player quit from may be sitting in it. */
#define LOGO_W       128
#define LOGO_TOP_H   128
#define LOGO_BOT_H    16
#define LOGO_X       ((SCREEN_XRES - LOGO_W) / 2)
#define LOGO_Y        20
#define LOGO_FADE     90   /* 1.5s at 60Hz */

typedef struct { uint16_t tpage, clut; uint8_t v; } LogoPart;
static LogoPart logo_top, logo_bot;      /* tpage 0 = not loaded, not drawn */

static uint16_t logo_pal[256];           /* the art's own palette            */
static uint16_t logo_pal_now[256];       /* ...eased towards the background  */
static RECT     logo_pal_rect;
static int      logo_fade = 0;           /* frames of the fade-in drawn      */
static int32_t  title_flash = 0;         /* PRESS START's blink              */

static void load_logo_part(const char *path, LogoPart *part) {
    CdlFILE file;
    if (!CdSearchFile(&file, path)) return;
    int   sectors = (file.size + 2047) / 2048;
    void *buf     = malloc(sectors * 2048);
    if (!buf) return;
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)buf, CdlModeSpeed);
    CdReadSync(0, NULL);

    TIM_IMAGE tim;
    int i;
    GetTimInfo((uint32_t *)buf, &tim);
    DrawSync(0);                  /* the last frame may still be drawing */
    LoadImage(tim.prect, tim.paddr);
    DrawSync(0);
    /* The palette goes up from draw_title's fade, not from here. */
    for (i = 0; i < 256; i++) logo_pal[i] = ((uint16_t *)tim.caddr)[i];
    logo_pal_rect = *tim.crect;
    part->clut  = getClut(tim.crect->x, tim.crect->y);
    part->tpage = getTPage(tim.mode & 3, 0, tim.prect->x, tim.prect->y);
    part->v     = (uint8_t)(tim.prect->y & 255);
    free(buf);
}

void title_load_logo(void) {
    load_logo_part("\\TEX\\TITLLOGO.TIM;1", &logo_top);
    load_logo_part("\\TEX\\TITLLOG2.TIM;1", &logo_bot);
    logo_fade   = 0;              /* every arrival starts on a blank screen */
    title_flash = 0;
}

/* Fade in by easing the PALETTE from the background colour to the art's own.
   Dimming the primitive instead would start from black, not from the purple, and
   the logo would first show up as a dark cut-out of itself. Entry 0x0000 is the
   transparent one and stays put. */
static void logo_fade_step(void) {
    static const int bg[3] = { TITLE_BG_R >> 3, TITLE_BG_G >> 3, TITLE_BG_B >> 3 };
    int i, c;
    logo_fade++;
    for (i = 0; i < 256; i++) {
        uint16_t src = logo_pal[i], out = 0;
        if (src) {
            out = src & 0x8000;
            for (c = 0; c < 3; c++) {
                int v = (src >> (c * 5)) & 31;
                v = bg[c] + (v - bg[c]) * logo_fade / LOGO_FADE;
                out |= (uint16_t)(v << (c * 5));
            }
        }
        logo_pal_now[i] = out;
    }
    DrawSync(0);                  /* the frame in flight reads this palette */
    LoadImage(&logo_pal_rect, (uint32_t *)logo_pal_now);
    DrawSync(0);
}

static void draw_logo_part(RenderContext *ctx, const LogoPart *part,
                           int y, int h, int level) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (!part->tpage || ctx->next_packet + sizeof(POLY_FT4) > buf_end) return;

    POLY_FT4 *p = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(p);
    setRGB0(p, level, level, level);
    setXYWH(p, LOGO_X, y, LOGO_W, h);
    setUVWH(p, 0, part->v, LOGO_W, h);
    p->tpage = part->tpage;
    p->clut  = part->clut;
    addPrim(&ctx->buffers[ctx->active_buffer].ot[1], p);
    ctx->next_packet += sizeof(POLY_FT4);
}

/* `level` is 0 (black) to TITLE_LOGO_FULL (the art's own colours). Shared by
   draw_title and by the opening sequence, which fades it to black. The soft
   edges are baked against TITLE_BG_*, so the background must be faded by the
   same fraction or they show as an outline. */
void title_draw_logo(RenderContext *ctx, int level) {
    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (level <= 0) return;

    draw_logo_part(ctx, &logo_top, LOGO_Y,              LOGO_TOP_H, level);
    draw_logo_part(ctx, &logo_bot, LOGO_Y + LOGO_TOP_H, LOGO_BOT_H, level);

    /* Clear any texture window the last room left set: the lower part sits deep
       in its page and would wrap. Higher OT index, so the GPU sees it first. */
    if (ctx->next_packet + sizeof(DR_TWIN) <= buf_end) {
        RECT     full = {0, 0, 0, 0};
        DR_TWIN *tw   = (DR_TWIN *)ctx->next_packet;
        setTexWindow(tw, &full);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[2], tw);
        ctx->next_packet += sizeof(DR_TWIN);
    }
}

void draw_title(RenderContext *ctx) {
    /* Blank, then the logo alone, then PRESS START (see update_title, which
       holds the pad off until the fade is done). */
    if (logo_fade < LOGO_FADE) {
        logo_fade_step();
        title_draw_logo(ctx, TITLE_LOGO_FULL);
        return;
    }

    /* The debug level select takes over the whole screen — hide the title
       while it is open; it returns when Select backs out to PRESS START. */
    if (!debug_menu_open)
        title_draw_logo(ctx, TITLE_LOGO_FULL);

    if (debug_menu_open) {
        const DebugTree *lv = &debug_levels, *op = &debug_optlist;
        int r, g, k, rows;
        /* Left column: chapter headings, each followed by its rooms while it is
           open, windowed to the rows that fit above the footer (see
           DBG_LIST_ROWS). Only the rows inside the window are printed at all —
           FntPrint advances a line per string printed, so skipping the rest is
           what does the scrolling, and it keeps the stream's per-frame character
           budget down as a bonus. Headings print as "*NAME" and rooms one step
           in as " * NAME", 17 characters at most either way (see title_init).
           The cursor only shows while this column is active, so it is always
           clear which row Circle will act on. */
        FntPrint(debug_fnt, "LEVEL SELECT\n\n");
        rows = debug_tree_rows(lv);
        for (r = lv->scroll; r < rows && r < lv->scroll + lv->window; r++) {
            const char *mark =
                (debug_col == DBG_COL_LEVELS && r == lv->cursor) ? "*" : " ";
            k = debug_tree_row(lv, r, &g);
            if (k < 0) FntPrint(debug_fnt, "%s%s\n", mark, lv->groups[g].name);
            else       FntPrint(debug_fnt, " %s %s\n", mark, level_names[k]);
        }
        FntFlush(debug_fnt);

        /* Right column: group headings, and under each open one its cheat
           toggles as "*[X] NAME" — cursor, then a checkbox carrying the on/off
           state. A heading sits in the checkbox's column, so the boxes are what
           tell the two apart. Drawn piece by piece at fixed columns (no string
           building, and no font stream — see the cap noted above); the 8px
           advance matches the left column's line height. */
        btn_prompt_draw(ctx, DBG_OPT_X, 8, "OPTIONS", 1);
        rows = debug_tree_rows(op);
        for (r = op->scroll; r < rows && r < op->scroll + op->window; r++) {
            int oy = DBG_OPT_TOP_Y + (r - op->scroll) * 8;
            if (debug_col == DBG_COL_OPTS && r == op->cursor)
                btn_prompt_draw(ctx, DBG_OPT_X, oy, "*", 1);
            k = debug_tree_row(op, r, &g);
            if (k < 0) {
                btn_prompt_draw(ctx, DBG_OPT_BOX_X, oy, op->groups[g].name, 1);
                continue;
            }
            k = debug_opt_order[k];
            btn_prompt_draw(ctx, DBG_OPT_BOX_X,  oy, debug_opts[k] ? "[X]" : "[ ]", 1);
            btn_prompt_draw(ctx, DBG_OPT_NAME_X, oy, debug_opt_names[k], 1);
        }

        /* Footer with the coloured button glyphs, along the bottom of the
           screen (the Fnt streams can't hold coloured glyphs, so it is drawn
           separately). Circle acts, Cross backs out — the same convention as
           the start menu and the in-game save menu. */
        btn_prompt_draw(ctx, 8, DBG_FOOTER_Y,
                        BTN_CIRCLE ":LOAD/TOGGLE  " BTN_CROSS ":BACK", 1);
    } else if (tmenu == TM_MAIN) {
        /* 12 characters wide with both dashes; 4 spaces put them at x=112..208,
           dead centre. */
        FntPrint(level_select_fnt, "    %s NEW GAME %s\n    %s LOAD GAME %s\n",
                 TMENU_MARK(tmenu_cursor == 0), TMENU_MARK(tmenu_cursor == 0),
                 TMENU_MARK(tmenu_cursor == 1), TMENU_MARK(tmenu_cursor == 1));
        FntFlush(level_select_fnt);
    } else if (tmenu == TM_CARD) {
        /* Heading is 9 wide and the card lines 17, so they centre at 5 and 1
           spaces respectively (each a half-character shy of exact). */
        FntPrint(level_select_fnt, "     LOAD GAME\n\n");
        FntPrint(level_select_fnt, " %s MEMORY CARD 1 %s\n %s MEMORY CARD 2 %s\n",
                 TMENU_MARK(tmenu_cursor == 0), TMENU_MARK(tmenu_cursor == 0),
                 TMENU_MARK(tmenu_cursor == 1), TMENU_MARK(tmenu_cursor == 1));
        /* The error line's length varies, so it takes a fixed indent rather
           than a centring pad. It sits on the row below the second card. */
        if (tmenu_msg)
            FntPrint(level_select_fnt, "   %s\n", tmenu_msg);
        FntFlush(level_select_fnt);
    } else if (tmenu == TM_FILE) {
        /* Same heading row as TM_CARD, then as many save rows as fit above the
           prompt (see TMENU_FILE_ROWS), scrolled so the cursor is always in
           view. An error line borrows the last row rather than being drawn on
           top of the prompt, so a full list shows one entry fewer while it is
           up. Titles run to 32 characters, hence the wider window. */
        int fnt   = load_list_fnt >= 0 ? load_list_fnt : level_select_fnt;
        int rows  = tmenu_msg ? TMENU_FILE_ROWS - 1 : TMENU_FILE_ROWS;
        int first = (tmenu_cursor >= rows) ? tmenu_cursor - rows + 1 : 0;
        int k;
        /* 11 characters, 13 spaces in from x=8: centred on 160 like LOAD GAME. */
        FntPrint(fnt, "             SELECT SAVE\n\n");
        for (k = first; k < tmenu_slot_count && k < first + rows; k++) {
            const char *title = tmenu_slots[k].title;
            /* A New Game Plus save is in rainbow, which a font stream cannot do:
               the stream leaves its letters blank and they are drawn over them. */
            if (tmenu_slots[k].ngp) {
                static const char blank[] = "                                ";
                rainbow_text_draw(ctx, 8 + 2 * 8,
                                  TMENU_Y + (2 + k - first) * TMENU_ROW, title, 1);
                title = blank + sizeof(blank) - 1 - strlen(title);   /* as long */
            }
            FntPrint(fnt, "%s %s %s\n",
                     TMENU_MARK(k == tmenu_cursor), title,
                     TMENU_MARK(k == tmenu_cursor));
        }
        if (tmenu_msg)
            FntPrint(fnt, "%s\n", tmenu_msg);
        FntFlush(fnt);
    } else if (tmenu == TM_DIFF) {
        /* 22 and 8 characters, each centred on 160. */
        btn_prompt_draw(ctx, 72, TMENU_Y, "SELECT YOUR DIFFICULTY", 1);
        btn_prompt_draw(ctx, 128, TMENU_Y + 2 * TMENU_ROW,
                        tmenu_cursor == 0 ? "- EASY -" : "  EASY", 1);
        btn_prompt_draw(ctx, 128, TMENU_Y + 3 * TMENU_ROW,
                        tmenu_cursor == 1 ? "- HARD -" : "  HARD", 1);
    } else {
        title_flash++;
        if ((title_flash & 63) < 40)
            draw_press_start(ctx);
    }

    /* Drawn once here rather than per state so all three menus show the same
       prompt in the same place, in the same font as the debug menu's footer. */
    if (!debug_menu_open && tmenu != TM_CLOSED)
        btn_prompt_draw(ctx, TMENU_PROMPT_X, TMENU_PROMPT_Y, TMENU_PROMPT, 1);
}

void title_init(void) {
    /* Font window for the start menu, in the band below the logo — see
       the TMENU_* notes above. 176px is 22 characters, wide enough for the
       memory-card lines and the longest error message, and the height stops it
       short of the prompt row. */
    level_select_fnt = FntOpen(TMENU_X, TMENU_Y, 176, 48, 0, 256);
    /* The save-file list starts on the same row so its heading lines up with
       TM_CARD's, but needs a wider window (32-char titles + a dash and a space
       on each side is 36 characters, so 304px / 38 characters from x=8). */
    load_list_fnt = FntOpen(8, TMENU_Y, 304, 48, 0, 512);
    /* Debug menu's LEFT column only — 136px is 17 characters, which runs it
       right up to the options column's cursor at x=144: a heading is "*" plus
       up to 16 ("*CH4 - UNDERWORLD"), a room " * " plus up to 14 ("ROOM OF
       TORSOS"). The right column needs no stream (see the eight-
       stream cap documented at the top of this file). This is the eighth and
       last FntOpen in the project.

       The last argument is the CHARACTER budget for one frame's FntPrints, and
       FntPrint silently drops everything past it — the symptom is the tail of
       the list vanishing, with the row that straddles the limit printed
       half-finished ("MAZE ONE" came out as "MAZE ON"). The header plus a row
       per level costs 14 + sum(strlen(name) + 3), which was 268 at eighteen
       rooms and had already overrun 256. 512 leaves room for roughly sixteen
       more entries; raise it again when the list next grows. */
    debug_fnt = FntOpen(8, 8, 136, 224, 0, 512);
}

/* ---- Held-direction auto-repeat -------------------------------------------
   Every menu on this screen navigates with the d-pad, and a long list (the
   debug room column especially) is miserable to walk one full press at a time.
   A held direction therefore repeats: NAV_DELAY frames after the press, then
   one step every NAV_RATE frames for as long as it is held. The confirm and
   back buttons deliberately do NOT repeat — a held Circle must not fire twice.

   Fresh presses still come through the moment they happen, so a quick tap is
   exactly as responsive as it was; the repeat only ever ADDS steps. */
#define NAV_DELAY  14   /* frames held before the first repeat  */
#define NAV_RATE    4   /* frames between repeats after that    */
#define NAV_DIRS   (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)

/* What has to be held at once to open the debug menu from the title screen. */
#define DEBUG_COMBO (PAD_L1 | PAD_L2 | PAD_R1 | PAD_R2 | PAD_SELECT | PAD_START)

/* Returns the directions that should act THIS frame: the newly pressed ones,
   plus the held ones once their timer comes round. */
static uint16_t nav_repeat(uint16_t held, uint16_t pressed) {
    static int timer = 0;
    uint16_t dirs = held & NAV_DIRS;
    uint16_t fresh = pressed & NAV_DIRS;

    if (!dirs) { timer = 0; return 0; }
    /* A new direction restarts the wait, so rolling from one to another does
       not inherit the previous one's part-spent timer. */
    if (fresh) { timer = NAV_DELAY; return fresh; }
    if (--timer <= 0) { timer = NAV_RATE; return dirs; }
    return 0;
}

/* Set when the title is handed the screen back mid-session, so the first frame
   here re-baselines the edge detector instead of acting on it. See
   title_input_arm below. */
static int input_rebase = 0;

/* SWALLOW WHATEVER IS STILL HELD when the title comes back. The edge detector
   below is a function-local static, so returning to this screen resumes with
   whatever was down the LAST time it ran — and every route back arrives with
   buttons down: Start on the game-over screen, Circle at the end of the credits,
   and all six of DEBUG_COMBO on the in-game soft reset, which is the same six that open the
   debug menu. Without this, quitting to the title with the soft reset dropped
   the player straight into the debug menu on arrival.

   Called from main.c's return-to-title hook, so every route in is covered. */
void title_input_arm(void) { input_rebase = 1; }

/* A GameFlag of the second word, as a save's flags2 mask. */
#define TM_FLAG2(f)  (1 << ((f) - 32))

/* Start the game in tmenu_save: stage the state for main.c to apply once the area
   is set up, then route into the saved area exactly like the level select. */
static void load_save(void) {
    savegame_stage_load(&tmenu_save);
    tmenu = TM_CLOSED;
    /* The delivery area is entered directly; every other area is set up by
       STATE_LOADING (kitchen, reception, piano room, conservatory). */
    if (tmenu_save.area == (int32_t)STATE_DELIVERY_AREA) {
        game_state = STATE_DELIVERY_AREA;
    } else {
        pending_area = (GameState)tmenu_save.area;
        game_state   = STATE_LOADING;
    }
}

void update_title(void) {
    /* Nothing to press while the logo fades in; a button held through it is
       swallowed like any other held on arrival. */
    if (logo_fade < LOGO_FADE) { input_rebase = 1; return; }

    if (!pad_buff_len[0]) return;
    PadResponse *pad = (PadResponse *)pad_buff[0];

    /* Edge-detect newly pressed buttons (pad bits are active-low). */
    static uint16_t prev_held = 0;
    uint16_t held    = ~pad->btn;

    /* One frame of nothing-happens: everything held on arrival becomes "was
       already down", so only a press made after a release counts. */
    if (input_rebase) {
        input_rebase = 0;
        prev_held    = held;
        return;
    }

    uint16_t pressed = held & ~prev_held;
    prev_held = held;

    /* Directions go through the auto-repeat; everything else stays edge-only.
       Called once, unconditionally, so the timer keeps ticking whichever menu
       state is up and cannot be left part-wound by a state change. */
    uint16_t nav = nav_repeat(held, pressed);

    if (!debug_menu_open && tmenu == TM_CLOSED) {
        /* The debug menu is behind a deliberate handful: all four shoulders plus
           Select and Start, held together. It fires on the frame the LAST of the
           six goes down (`pressed` touches the set and `held` has all of it), so
           the order they are pressed in does not matter and a held combo cannot
           re-fire.

           Start is part of the combo, so the plain-Start branch has to be an
           `else if` AND has to see that none of the other five are down —
           otherwise rolling onto the combo with Start first would open New Game
           on the way in. */
        if ((pressed & DEBUG_COMBO) && (held & DEBUG_COMBO) == DEBUG_COMBO) {
            /* The room list opens fully collapsed with the cursor on the first
               chapter; the options keep whatever was left open last time. */
            debug_menu_open     = 1;
            debug_levels.open   = 0;
            debug_levels.cursor = 0;
            debug_levels.scroll = 0;
            sound_play(SFX_SELECT);
        } else if ((pressed & PAD_START) && !(held & (DEBUG_COMBO & ~PAD_START))) {
            tmenu        = TM_MAIN;   /* New Game / Load Game */
            tmenu_cursor = 0;
            tmenu_msg    = 0;
            sound_play(SFX_SELECT);
        }
        return;
    }

    if (debug_menu_open) {
        /* Up/Down moves within the active column, Left/Right switches column,
           Circle loads (levels) or flips the toggle (options), Cross backs out.
           Select on its own still closes the menu: closing it does not need to
           be as awkward as reaching it, and Select is the part of the combo a
           player's thumb is already on. */
        /* One cursor blip for any move, whichever column it happens in — a
           column switch reads as a cursor move to the player exactly as an
           up/down step does. */
        if ((nav & (PAD_UP | PAD_DOWN)) || (pressed & (PAD_LEFT | PAD_RIGHT)))
            sound_play(SFX_CURSOR);

        /* Only UP/DOWN auto-repeats here. Left/Right is a two-way switch, so a
           held direction would flap between the columns several times a second
           instead of settling on the one being pointed at. */
        if (pressed & (PAD_LEFT | PAD_RIGHT))
            debug_col = (debug_col == DBG_COL_LEVELS) ? DBG_COL_OPTS : DBG_COL_LEVELS;

        {
            DebugTree *t = (debug_col == DBG_COL_LEVELS) ? &debug_levels
                                                         : &debug_optlist;
            if (nav & PAD_UP)   debug_tree_step(t, -1);
            if (nav & PAD_DOWN) debug_tree_step(t,  1);
        }

        if (pressed & (PAD_SELECT | PAD_CROSS)) {
            debug_menu_open = 0;
            sound_play(SFX_BACK);
        }
        if (pressed & PAD_CIRCLE) {
            DebugTree *t = (debug_col == DBG_COL_LEVELS) ? &debug_levels
                                                         : &debug_optlist;
            int g, k = debug_tree_row(t, t->cursor, &g);
            sound_play(SFX_SELECT);
            if (k < 0) {
                /* A heading, in either column: open or close its group. */
                debug_tree_toggle(t, g);
            } else if (debug_col == DBG_COL_OPTS) {
                /* Toggling leaves the menu open so several can be set in a row. */
                k = debug_opt_order[k];
                debug_opts[k] = !debug_opts[k];
            } else if (k >= LEVEL_SELECT_COUNT - FMV_COUNT) {
                /* A video: played over the title, and back to this menu. */
                title_fmv = k - (LEVEL_SELECT_COUNT - FMV_COUNT) + 1;
            } else {
                debug_menu_open = 0;
                GameState target = level_states[k];
                /* STATE_LOADING entries (kitchen, reception) need the area to switch to. */
                if (target == STATE_LOADING) pending_area = level_pending[k];
                /* The inventory cheats can't be handed out yet — the destination
                   room hasn't initialised. Arm them; main.c applies them once it
                   has, alongside a staged save's player state. */
                debug_opts_arm_grants();
                game_state = target;
            }
        }
        return;
    }

    /* ---- Start menu ----
       Circle = select, X = back: matches the in-game save menu's convention. */
    int confirm = (pressed & PAD_CIRCLE) ? 1 : 0;
    int back    = (pressed & PAD_CROSS)  ? 1 : 0;

    /* One place for all three states' blips. SELECT fires on every confirm the
       menu acts on, including the ones that end in an inline error (NO MEMORY
       CARD, LOAD FAILED): the press was registered and the player needs to hear
       that, and the message on screen is what says it did not work. */
    /* The save list is the only start-menu state long enough to be worth
       holding a direction on; the other two are two-way toggles that would
       flap under auto-repeat, so they stay on the fresh press. */
    if (((tmenu == TM_FILE ? nav : pressed) & (PAD_UP | PAD_DOWN)))
        sound_play(SFX_CURSOR);
    if (back)    sound_play(SFX_BACK);
    if (confirm) sound_play(SFX_SELECT);

    if (tmenu == TM_MAIN) {
        if (pressed & (PAD_UP | PAD_DOWN)) tmenu_cursor ^= 1;
        if (back) { tmenu = TM_CLOSED; return; }
        if (confirm) {
            if (tmenu_cursor == 0) {
                /* New Game runs the opening sequence first; it hands over to
                   the delivery area itself once it finishes (or is skipped).
                   Closing the menu here is what makes the rest of the title's
                   text vanish immediately — draw_title stops being called on
                   the very next frame, so nothing of it is left to fade. */
                tmenu      = TM_CLOSED;
                intro_start();
                game_state = STATE_INTRO;
            } else {
                tmenu        = TM_CARD;             /* Load Game */
                tmenu_cursor = 0;
                tmenu_msg    = 0;
            }
        }
    } else if (tmenu == TM_CARD) {
        if (pressed & (PAD_UP | PAD_DOWN)) { tmenu_cursor ^= 1; tmenu_msg = 0; }
        if (back) { tmenu = TM_MAIN; tmenu_cursor = 1; tmenu_msg = 0; return; }
        if (confirm) {
            tmenu_port = tmenu_cursor;
            memcard_begin();
            int present = memcard_present(tmenu_port);
            memcard_end();
            if (!present) { tmenu_msg = "NO MEMORY CARD"; return; }
            int n = savegame_list(tmenu_port, tmenu_slots, SAVE_MAX_SLOTS);
            if (n < 0)       { tmenu_msg = "CARD READ ERROR"; return; }
            if (n == 0)      { tmenu_msg = "NO SAVES ON CARD"; return; }
            tmenu_slot_count = n;
            tmenu        = TM_FILE;
            tmenu_cursor = 0;
            tmenu_msg    = 0;
        }
    } else if (tmenu == TM_FILE) {
        if (nav & PAD_UP)
            tmenu_cursor = (tmenu_cursor + tmenu_slot_count - 1) % tmenu_slot_count;
        if (nav & PAD_DOWN)
            tmenu_cursor = (tmenu_cursor + 1) % tmenu_slot_count;
        if (back) { tmenu = TM_CARD; tmenu_cursor = tmenu_port; tmenu_msg = 0; return; }
        if (confirm) {
            if (savegame_read(tmenu_port, tmenu_slots[tmenu_cursor].block, &tmenu_save) != MC_OK) {
                tmenu_msg = "LOAD FAILED";
                return;
            }
            /* A New Game Plus nobody has started - the credits' own save, the only
               one with no saves counted - asks how hard it is to be. Once it has
               been saved the answer is in it, and it is not asked again. */
            if ((tmenu_save.flags2 & TM_FLAG2(FLAG_NEW_GAME_PLUS)) &&
                tmenu_save.counter == 0) {
                tmenu        = TM_DIFF;
                tmenu_file   = tmenu_cursor;
                tmenu_cursor = 0;
                tmenu_msg    = 0;
                return;
            }
            load_save();
        }
    } else if (tmenu == TM_DIFF) {
        if (pressed & (PAD_UP | PAD_DOWN)) tmenu_cursor ^= 1;
        if (back) { tmenu = TM_FILE; tmenu_cursor = tmenu_file; return; }
        if (confirm) {
            tmenu_save.flags2 &= ~TM_FLAG2(FLAG_HARD_MODE);
            if (tmenu_cursor == 1) tmenu_save.flags2 |= TM_FLAG2(FLAG_HARD_MODE);
            load_save();
        }
    }
}

/* ---- The loading screen's slashing crucifaxe ------------------------------
   The red LOADING screen used to be completely static apart from three dots,
   which on a long room build reads as a hung console rather than a busy one.
   The axe gives it constant motion: it swings down and back on the spot while
   travelling from one side of the screen to the other, then flips and comes
   back the other way.

   >>> THIS ONLY MOVES IF SOMEBODY PUMPS IT. <<< A load is one long BLOCKING
   pass inside a single frame (main.c's STATE_LOADING), so nothing on screen
   changes for its whole duration unless the loader stops between steps to draw
   and flip. main.c's loading_screen_pump() is that stop; the animation state
   below advances once per draw, so the number of frames the player sees is
   exactly the number of pump calls. Adding a step to a load without pumping
   after it simply freezes the axe for that step's duration.

   The icon is the menu's CRFXICON.TIM, loaded again here rather than borrowed
   from menu.c: menu_init() runs at the END of main()'s startup block, and the
   longest freeze in the game is that block itself. Loading it first thing means
   the axe is already on screen for it. The second LoadImage in menu_init hits
   the same VRAM address with the same pixels, so the two copies cost a CD read,
   not VRAM. */

static uint16_t axe_tpage = 0;   /* 0 = not loaded; the loading screen skips it */
static uint16_t axe_clut  = 0;
static uint8_t  axe_u0 = 0, axe_v0 = 0, axe_u1 = 0, axe_v1 = 0;

/* The spin rate is per DRAWN FRAME, and a load draws nowhere near sixty of
   those a second — it draws one per loading_screen_pump() call, which is one
   per step of the load. It is therefore tuned against the number of pumps a
   load makes (a few dozen), not against a frame rate: at 30 degrees a frame the
   axe turns a full circle every twelve steps. Slower and it reads as a still
   image with a twitch in it, which is the thing this is here to avoid. */
#define AXE_SIZE     24   /* on-screen square, in pixels                     */
#define AXE_MARGIN   16   /* gap kept between the icon and the screen edges  */
#define AXE_SPIN_DEG 30   /* degrees turned per drawn frame                  */

void loading_screen_load_axe(void) {
    CdlFILE file;
    if (!CdSearchFile(&file, "\\CRFXICON.TIM;1")) return;
    int   sectors = (file.size + 2047) / 2048;
    void *buf     = malloc(sectors * 2048);
    if (!buf) return;
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)buf, CdlModeSpeed);
    CdReadSync(0, NULL);

    TIM_IMAGE tim;
    GetTimInfo((uint32_t *)buf, &tim);
    LoadImage(tim.prect, tim.paddr);
    DrawSync(0);
    if (tim.mode & 0x8) {
        LoadImage(tim.crect, tim.caddr);
        DrawSync(0);
        axe_clut = getClut(tim.crect->x, tim.crect->y);
    }

    /* UV within the tpage - same derivation as menu.c's load_icon_tim. */
    int bpp_mode = tim.mode & 3;
    int px_mult  = (bpp_mode == 0) ? 4 : (bpp_mode == 1) ? 2 : 1;
    int u_off    = (tim.prect->x & 63) * px_mult;
    axe_u0 = (uint8_t)u_off;
    axe_v0 = (uint8_t)(tim.prect->y % 256);
    axe_u1 = (uint8_t)(u_off + tim.prect->w * px_mult - 1);
    axe_v1 = (uint8_t)(axe_v0 + tim.prect->h - 1);

    axe_tpage = getTPage(bpp_mode, 0, tim.prect->x, tim.prect->y);
    free(buf);
}

/* One frame of the axe: advance the walk and the swing, then sort a rotated
   POLY_FT4 for it. Called from draw_loading_screen only. */
static void draw_loading_axe(RenderContext *ctx) {
    if (!axe_tpage) return;

    /* Parked in the bottom-left corner, one margin in from both edges. It does
       not travel: the spin alone is the "something is still happening" signal,
       and a fixed position keeps it out of the way of the word above it. */
    const int32_t half = AXE_SIZE / 2;
    const int32_t cx   = AXE_MARGIN + half;
    const int32_t cy   = 240 - AXE_MARGIN - half;

    /* Turned a fixed amount every drawn frame, wrapping at a full circle.
       Measured in ONE units (4096 = 360 degrees) rather than degrees so the
       wrap is exact and nothing accumulates rounding. */
    static int32_t ang = 0;
    ang = (ang + (AXE_SPIN_DEG * ONE) / 360) & (ONE - 1);
    int32_t sn = isin(ang), cs = icos(ang);

    uint8_t *buf_end = ctx->buffers[ctx->active_buffer].buffer + BUFFER_LENGTH;
    if (ctx->next_packet + sizeof(POLY_FT4) + sizeof(DR_TWIN) > buf_end) return;

    POLY_FT4 *poly = (POLY_FT4 *)ctx->next_packet;
    setPolyFT4(poly);
    setRGB0(poly, 255, 255, 255);  /* dark source art, drawn at 2x as the HUD's is */

    /* Corners TL, TR, BL, BR, each rotated about the centre - which is the
       centre of the icon's own square, so the axe turns on the spot. The quad
       is the whole trick: the GPU shears the texture to fit whatever four
       corners it is given. */
    int32_t cos_h = (cs * half) >> 12;   /* half-diagonal components, once */
    int32_t sin_h = (sn * half) >> 12;
    setXY4(poly,
           cx - cos_h + sin_h, cy - sin_h - cos_h,   /* top-left     */
           cx + cos_h + sin_h, cy + sin_h - cos_h,   /* top-right    */
           cx - cos_h - sin_h, cy - sin_h + cos_h,   /* bottom-left  */
           cx + cos_h - sin_h, cy + sin_h + cos_h);  /* bottom-right */

    poly->u0 = axe_u0;  poly->v0 = axe_v0;
    poly->u1 = axe_u1;  poly->v1 = axe_v0;
    poly->u2 = axe_u0;  poly->v2 = axe_v1;
    poly->u3 = axe_u1;  poly->v3 = axe_v1;

    poly->tpage = axe_tpage;
    poly->clut  = axe_clut;
    addPrim(&ctx->buffers[ctx->active_buffer].ot[2], poly);
    ctx->next_packet += sizeof(POLY_FT4);

    /* Reset the texture window before the icon, for the reason menu.c does it:
       a room that sorted a 128x128 window at the top of the OT is still active
       here, and this icon's texture sits at V offset 128 within its page - with
       the window left in place it samples the texture above it instead.
       RECT{0,0,0,0} = full page. Sorted BEHIND the icon (higher OT index) so the
       GPU applies it before the icon is drawn. */
    {
        RECT full = {0, 0, 0, 0};
        DR_TWIN *tw = (DR_TWIN *)ctx->next_packet;
        setTexWindow(tw, &full);
        addPrim(&ctx->buffers[ctx->active_buffer].ot[3], tw);
        ctx->next_packet += sizeof(DR_TWIN);
    }
}

void draw_loading_screen(RenderContext *ctx) {
    /* Full-screen red background */
    TILE *bg = (TILE *)ctx->next_packet;
    setTile(bg);
    setXY0(bg, 0, 0);
    setWH(bg, 320, 240);
    setRGB0(bg, 120, 0, 0);
    addPrim(&ctx->buffers[ctx->active_buffer].ot[OT_LENGTH - 1], bg);
    ctx->next_packet += sizeof(TILE);

    int32_t tile_size    = 4;
    int32_t letter_width = 5 * tile_size + tile_size;  /* 24 */
    int32_t start_x      = (320 - (7 * letter_width)) / 2;   /* "LOADING" = 7 */
    int32_t start_y      = 100;
    draw_title_string(ctx, "LOADING", start_x, start_y, tile_size, 255, 255, 255);

    /* NO ANIMATED DOTS. There used to be three, cycling every thirty frames,
       and at tile_size 4 the title font draws each one as a plain white block.
       They never cycled either: a load draws one frame per step (see the pump
       note above), so thirty of them is longer than most loads and what the
       player actually saw was a couple of white squares sitting still under the
       word. The axe is the progress indicator now. */

    draw_loading_axe(ctx);
}
