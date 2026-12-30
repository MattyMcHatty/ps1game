#include <stdint.h>
#include "area_bank.h"
#include "texmgr.h"
#include "cdaudio.h"

/* Every module that holds a prop model. Kept in the one place on purpose: a
   prop added to the game with a kept buffer and no row in prop_banks[] below is
   4 KB that every area pays for and most of them never see. */
#include "concrete_props.h"
#include "dining_table.h"
#include "piano_props.h"
#include "trick_drawers.h"
#include "valve_handle.h"
#include "vines.h"
#include "chainlink_door.h"
#include "dresser.h"
#include "fatdoor.h"
#include "grinder.h"
#include "lever.h"

/* ---- Which bank each room's textures live in ------------------------------
   A switch rather than a table indexed by GameState, because GameState also
   holds the non-room states (the title, the menu, the transitions) and a table
   would silently give one of those a bank the day somebody appended an enum
   value in the wrong place. The default is MANSION, which is where the game
   starts and the only safe wrong answer. */
TexBank area_bank_of(GameState area) {
    switch (area) {
    /* ---- THE MANSION ------------------------------------------------- */
    case STATE_DELIVERY_AREA:
    case STATE_KITCHEN_DINING:
    case STATE_RECEPTION:
    case STATE_PIANO_ROOM:
    case STATE_CONSERVATORY:
    case STATE_2F_HALL:
    case STATE_MASTER_BEDROOM:
    case STATE_EAST_HALL:
    case STATE_LIBRARY:
    case STATE_LIBRARY_DESTROYED:
    case STATE_EAST_STAIRWELL:
    case STATE_ATTIC_STAIRWELL:
    case STATE_ATTIC_EXIT:
    /* The West Corridor is a GARDEN-chapter room by the debug menu's reckoning
       and a HOUSE room by its art: its uploader runs the kitchen's and the
       piano room's and nothing of the garden's. The bank follows the ART. */
    case STATE_WEST_CORRIDOR:
        return TEXBANK_MANSION;

    /* ---- THE GARDEN --------------------------------------------------- */
    /* The Garden Stairs are reached from the Attic Exit, so this boundary is
       the one the player crosses first and the one most likely to be blamed
       for a longer load. It is the right place for it even so: the stairs draw
       the courtyard's set, not the attic's. */
    case STATE_GARDEN_STAIRS:
    case STATE_FOUNTAIN_SQUARE:
    case STATE_OUTSIDE_CATACOMBS:
    case STATE_MAZE_ONE:
    case STATE_MAZE_TWO:
    case STATE_KEYSTONE_MAZE:
    case STATE_CHAIN_ROOM:
    case STATE_THE_HATCH:
    case STATE_REAR_GATE:
        return TEXBANK_GARDEN;

    /* ---- THE RABISU'S ROOM -------------------------------------------- */
    /* One room, and it is NOT a sealed pocket — it sits between the Garden
       Stairs and Fountain Square and the player walks through it both ways.
       It gets its own bank because of what is READ there and nowhere else:
       104 KB of boss model and clip, plus SND_BANK_BOSS, whose EMERGE clip is
       a 70 KB malloc and the largest single transient in the program. This
       cuts what is resident at that door from 424 KB to 206 KB. */
    case STATE_GARDEN_COURTYARD:
        return TEXBANK_RABISU;

    /* ---- THE WEST GARDEN ---------------------------------------------- */
    case STATE_STABLES:
    case STATE_GREENHOUSE:
        return TEXBANK_WEST_GARDEN;

    /* ---- ASAG'S ARENA, AND IT IS EMPTY --------------------------------- */
    /* Not a stub: that room streams every texture it draws into a scratch
       buffer it frees again (src/asag_arena.h) and registers none at all. So
       selecting this bank frees everything and reads nothing, and the tightest
       door in the game — where 90 KB of boss model is read — goes from about
       92 KB of contiguous heap to the whole of it. */
    case STATE_ASAG_ARENA:
        return TEXBANK_ASAG;

    /* ---- CHAPTER 3 ----------------------------------------------------- */
    case STATE_CATACOMBS_ENTRY:
    /* The Up Down Maze draws COBBLE and CTCMBDR and nothing else, both of them
       the Catacombs Entry's own registrations, so its bank is that room's by
       construction rather than by geography. py tools/check_tex_banks.py walks
       up_down_maze_upload_textures() to the two narrow uploaders and proves it.  */
    case STATE_UP_DOWN_MAZE:
    /* The Incinerator Room is the Up Down Maze's case again, and for the same
       reason rather than because it is next door: it draws COBBLE and CTCMBDR
       and nothing else, both of them the Catacombs Entry's own registrations.
       py tools/check_tex_banks.py walks incinerator_room_upload_textures() to
       the same two narrow uploaders and proves it. */
    case STATE_INCINERATOR_ROOM:
    /* The Tomb is the third room in a row to be here by CONSTRUCTION rather
       than by geography: it draws COBBLE, LOCULUS and CTCMBDR and nothing else,
       all three of them the Catacombs Entry's own registrations. py
       tools/check_tex_banks.py walks tomb_upload_textures() to that room's
       three narrow uploaders and proves it. It is the first room besides the
       burial hall to draw the loculus, which is why the third of those
       uploaders exists at all. */
    case STATE_ROOM_OF_ARMS:
    /* >>> THE PIT IS THE FIRST CHAPTER 3 ROOM SINCE THE ROOM OF ARMS TO BE HERE
       BECAUSE IT OWNS SOMETHING, not merely because it borrows. <<< It draws
       COBBLE and CTCMBDR through the Catacombs Entry's two narrow uploaders like
       the three rooms above, AND it registers RUSTY.TIM itself — so this case is
       load-bearing twice over: without it the_pit_upload_textures()' borrowed
       pages would be out of bank, and the room's OWN registration would be
       tagged with whatever texmgr_set_bank last selected. py
       tools/check_tex_banks.py walks the graph and fails if the two disagree. */
    case STATE_THE_PIT:
    /* THE NORTH CHAMBER owns LADDER.TIM and borrows the rest, The Pit's terms. */
    case STATE_NORTH_CHAMBER:
    /* THE ROOM OF HEADS owns HEADS.TIM (on the arms' page) and borrows the rest. */
    case STATE_ROOM_OF_HEADS:
    /* THE CLEAVER CORRIDOR owns nothing: cobble and the inner door through the
       Catacombs Entry's narrow uploaders, the ladder through the North
       Chamber's. Here by construction, as the Tomb is. */
    case STATE_CLEAVER_CORRIDOR:
    /* THE CRUCIFIX CORRIDOR owns nothing either: cobble and the inner door
       through the Catacombs Entry's narrow uploaders, the sconce through its
       own module's. */
    case STATE_CRUCIFIX_CORRIDOR:
    /* THE SLIDING BARS ROOM owns nothing: cobble, the inner door and the
       loculus through the Catacombs Entry's narrow uploaders, the incinerator
       panel and the bars through their own modules'. */
    case STATE_SLIDING_BARS_ROOM:
    /* THE ROOM OF LEGS owns LEGS.TIM (on the arms' page, the heads' terms) and
       borrows the rest. */
    case STATE_ROOM_OF_LEGS:
    /* THE MEAT PLANT owns nothing: rusty, the legs and the inner door, each
       through its owner's narrow uploader. */
    case STATE_MEAT_PLANT:
    /* THE ROOM OF BONES owns BONES.TIM (on the arms' page, the legs' terms) and
       borrows the rest. */
    case STATE_ROOM_OF_BONES:
    /* CLEAVER L owns nothing: cobble and the inner door through the Catacombs
       Entry's narrow uploaders, and the blades' rusty through The Pit's. */
    case STATE_CLEAVER_L:
    /* THE ZIG ZAG TOMB owns nothing: cobble, the inner door and the loculus
       through the Catacombs Entry's narrow uploaders, the bars through
       bars_upload_texture() - the Sliding Bars Room's set less its panel. */
    case STATE_ZIG_ZAG_TOMB:
    /* THE H CORRIDOR owns nothing: cobble and the inner door through the
       Catacombs Entry's narrow uploaders, the ladder through the North
       Chamber's - the Cleaver Corridor's set. */
    case STATE_H_CORRIDOR:
    /* THE ROOM OF TORSOS owns TORSOS.TIM (on the arms' page, the legs' and
       bones' terms) and borrows the rest. */
    case STATE_ROOM_OF_TORSOS:
    /* THE SHELF owns SHLFINCN.TIM (the incinerator's art on the arms' page,
       because its own page is the ladder's) and borrows the rest. */
    case STATE_THE_SHELF:
    /* THE GAOL ENTRY owns GAOLDOOR.TIM (4bpp on the arms' page, its own
       palette) and borrows the rest. */
    case STATE_GAOL_ENTRY:
    /* THE GAOL CELLS owns GAOLMUD.TIM (Asag's mud converted again, on the
       crib's page and palette) and borrows the rest, the gaol door included. */
    case STATE_GAOL_CELLS:
    /* THE NURSERY owns nothing: cobble and the inner door are borrowed, the
       gula tablet comes through the Gula Tablet prop's uploader and the cots
       through the crib's. */
    case STATE_NURSERY:
    /* THE ROOM OF BABY NAMES owns BBYNAMES.TIM (4bpp on the arms' page, its
       own palette, the gula tablet's terms) and borrows cobble, the inner
       door and the sconce's gold for its plinth. */
    case STATE_ROOM_OF_BABY_NAMES:
    /* THE FIVE DEAD ENDS own nothing: cobble and the inner door, borrowed. */
    case STATE_DEAD_END_BENJ:
    case STATE_DEAD_END_MATTHEW:
    case STATE_DEAD_END_CHRISTOF:
    case STATE_DEAD_END_LUKE:
    case STATE_DEAD_END_MARK:
    /* THE THROAT owns nothing either: the Dead End's two, borrowed. */
    case STATE_THROAT:
    /* THE ROOM OF GUTS owns GUTS.TIM (4bpp on the arms' page, its own
       palette, the baby names' terms) and borrows the rest. */
    case STATE_ROOM_OF_GUTS:
    /* THE NECK owns nothing: the Throat's two, borrowed. */
    case STATE_NECK:
    /* THE HEAD owns LMSPEARL.TIM (4bpp on the arms' page, its own palette),
       and its arm switches LMSHARM.TIM (4bpp, x768 y0). */
    case STATE_THE_HEAD:
    /* THE KENNELS own GULACODE.TIM (4bpp on the arm switch's page and
       palette) and borrow the rest, the gula tablet and the bars among it. */
    case STATE_KENNELS:
    /* THE LAMASHTU ARENA owns nothing: the Tomb's three, borrowed. */
    case STATE_LAMASHTU_ARENA:
    /* THE SEAL owns SEAL.TIM (4bpp on the crib's page, Lamashtu's palette). */
    case STATE_SEAL:
    case STATE_TOMB:
        return TEXBANK_CATACOMBS;

    /* ---- CHAPTER 4 ----------------------------------------------------- */
    /* DESCENT TO HELL owns LAVA.TIM and HELLBG.TIM (both 4bpp, x320 y256 and
       x640 y0) and borrows nothing. It is reached only from the Seal's white,
       one way, and leaves only for the title, so selecting this bank hands
       back the whole of Chapter 3's art and every prop model. */
    case STATE_DESCENT_TO_HELL:
    /* HELL HATH NO FURY owns VOLCANIC.TIM (4bpp x384 y256) and draws the sky,
       which with the room's lava is the Descent's art. It borrows cobble and the
       inner door through the Catacombs Entry's narrow uploaders and the seal
       through the Seal's, so those three modules' masks carry this bank too -
       py tools/check_tex_banks.py walks the graph and proves it. */
    case STATE_HELL_HATH_NO_FURY:
    /* SHARUR'S TRIAL owns ROCKS.TIM (4bpp x512 y0) and borrows the rest: the
       volcanic paths from Hell Hath No Fury, the lava from the Descent, cobble
       and the inner door from the Catacombs Entry, all through narrow
       uploaders; wd_dr is resident. */
    case STATE_SHARURS_TRIAL:
    /* LAVA U owns nothing: volcanic from Hell Hath No Fury, lava from the
       Descent, rocks from Sharur's Trial, all through narrow uploaders; wd_dr
       is resident. */
    case STATE_LAVA_U:
    /* WINGSCAPE owns no room texture: Lava U's three, plus the inner door
       from the Catacombs Entry, all through narrow uploaders; wd_dr is
       resident. Its tablet's art is the Wings Tablet module's. */
    case STATE_WINGSCAPE:
    /* HERO'S PLINTH owns Destiny's Door's frame (four) and the door itself:
       five registrations of its own; the volcanic, the lava and the inner
       door through narrow uploaders; wd_dr is resident. */
    case STATE_HEROS_PLINTH:
    /* THE CHAMBER OF DESTINY owns its six (marble, night sky, the tablet's
       four quarters); Destiny's Door through Hero's Plinth's narrow
       uploader. */
    case STATE_CHAMBER_OF_DESTINY:
    /* A WOMAN SCORNED owns nothing: volcanic from Hell Hath No Fury, lava
       from the Descent, rocks from Sharur's Trial and the inner door from
       the Catacombs Entry, all through narrow uploaders; inr_dbl_dr is the
       kitchen's, resident. */
    case STATE_A_WOMAN_SCORNED:
    /* RIBCAGE owns one, its copy of the double door (DBLDRUW, x576 y0);
       volcanic from Hell Hath No Fury, lava from the Descent, rocks from
       Sharur's Trial and the inner door from the Catacombs Entry come
       through narrow uploaders; wd_dr is the fat door's, resident. */
    case STATE_RIBCAGE:
    /* THE LAVA MAZE owns one, its copy of the gaol door (GAOLDRUW, x576 y0);
       cobble and the inner door from the Catacombs Entry and lava from the
       Descent come through narrow uploaders; wd_dr is the fat door's,
       resident. */
    case STATE_LAVA_MAZE:
    /* LIGHTNINGS EDGE owns none: volcanic from Hell Hath No Fury and the
       garden gate from the Garden Courtyard, both through narrow
       uploaders. */
    case STATE_LIGHTNINGS_EDGE:
    /* HEAVENS GATE owns five (the four heavens textures and its 128 copy of
       the greenhouse door); grss from the Conservatory, the inner door from
       the Catacombs Entry and the greenhouse door (the panel out) from the
       Stables come through narrow uploaders. */
    case STATE_HEAVENS_GATE:
    /* THE TUBE owns nothing: Sharur's Trial's rocks and the Catacombs
       Entry's inner door through narrow uploaders, wd_dr resident. */
    case STATE_THE_TUBE:
    /* DESTINYS CABIN owns nothing either: the lava, the volcanic rock, the
       Stables' wood, the lawn and the garden gate through narrow uploaders. */
    case STATE_DESTINYS_CABIN:
    /* STAIRWAY TO HEAVEN owns four (the anzu gate's halves, and copies of
       rocks and bars moved off pages it also needs); Heavens Gate's bricks,
       stairs and gate leaves and the Conservatory's grss come through narrow
       uploaders. */
    case STATE_STAIRWAY_TO_HEAVEN:
    /* THE BIRD CAGE owns one (the hay); Stairway to Heaven's bars and anzu
       gate halves come through a narrow uploader. */
    case STATE_BIRD_CAGE:
    /* CAGED PILLARS owns one (the pillar), and its boss's skin; the volcanic
       rock comes through a narrow uploader. */
    case STATE_CAGED_PILLARS:
    /* THE SKY owns one (the clouds), and its boss's skin. */
    case STATE_ANZU_SKY:
        return TEXBANK_UNDERWORLD;

    /* ---- THE END CREDITS: no room, but a bank of its own --------------- */
    case STATE_CREDITS:
        return TEXBANK_CREDITS;

    default:
        return TEXBANK_MANSION;
    }
}

int area_is_catacombs(GameState area) {
    return area == STATE_CATACOMBS_ENTRY ||
           area == STATE_UP_DOWN_MAZE ||
           area == STATE_INCINERATOR_ROOM ||
           area == STATE_TOMB ||
           area == STATE_ROOM_OF_ARMS ||
           area == STATE_THE_PIT ||
           area == STATE_NORTH_CHAMBER ||
           area == STATE_ROOM_OF_HEADS ||
           area == STATE_CLEAVER_CORRIDOR ||
           area == STATE_CRUCIFIX_CORRIDOR ||
           area == STATE_SLIDING_BARS_ROOM ||
           area == STATE_ROOM_OF_LEGS ||
           area == STATE_MEAT_PLANT ||
           area == STATE_ROOM_OF_BONES ||
           area == STATE_CLEAVER_L ||
           area == STATE_ZIG_ZAG_TOMB ||
           area == STATE_H_CORRIDOR ||
           area == STATE_ROOM_OF_TORSOS ||
           area == STATE_THE_SHELF ||
           area == STATE_GAOL_ENTRY ||
           area == STATE_GAOL_CELLS ||
           area == STATE_NURSERY ||
           area == STATE_ROOM_OF_BABY_NAMES ||
           area_is_dead_end(area) ||
           area == STATE_THROAT ||
           area == STATE_ROOM_OF_GUTS ||
           area == STATE_NECK ||
           area == STATE_THE_HEAD ||
           area == STATE_KENNELS ||
           area == STATE_LAMASHTU_ARENA ||
           area == STATE_SEAL;
}

/* An explicit list rather than a STATE_ range: rooms are appended to the
   GameState enum, so a later Gaol room would land outside any range. */
int area_is_gaol(GameState area) {
    return area == STATE_GAOL_ENTRY ||
           area == STATE_GAOL_CELLS ||
           area == STATE_NURSERY ||
           area == STATE_ROOM_OF_BABY_NAMES ||
           area_is_dead_end(area) ||
           area == STATE_THROAT ||
           area == STATE_ROOM_OF_GUTS ||
           area == STATE_NECK ||
           area == STATE_THE_HEAD ||
           area == STATE_KENNELS;
}

int area_is_underworld(GameState area) {
    return area == STATE_DESCENT_TO_HELL ||
           area == STATE_HELL_HATH_NO_FURY ||
           area == STATE_SHARURS_TRIAL ||
           area == STATE_LAVA_U ||
           area == STATE_WINGSCAPE ||
           area == STATE_HEROS_PLINTH ||
           area == STATE_CHAMBER_OF_DESTINY ||
           area == STATE_A_WOMAN_SCORNED ||
           area == STATE_RIBCAGE ||
           area == STATE_LAVA_MAZE ||
           area == STATE_LIGHTNINGS_EDGE ||
           area == STATE_HEAVENS_GATE ||
           area == STATE_THE_TUBE ||
           area == STATE_DESTINYS_CABIN ||
           area == STATE_STAIRWAY_TO_HEAVEN ||
           area == STATE_BIRD_CAGE ||
           area == STATE_CAGED_PILLARS ||
           area == STATE_ANZU_SKY;
}

/* ---- The prop models -------------------------------------------------------
   43 KB of .smd read at startup. Every one of them is NULL-safe and leaves its
   module's SMD pointer NULL, which every draw and collide in those files
   already tests, so a prop whose bank is out draws nothing rather than
   following a dangling pointer.

   >>> THE MASKS HERE ARE DELIBERATELY COARSE, AND THAT IS NOT LAZINESS. <<<
   Every one of them is "anywhere a Chapter 1 or 2 room can be", which is what
   these props already cost before banking existed. Narrowing them to the rooms
   each prop is actually PLACED in would save perhaps 30 KB in the mansion's
   bank — and the placement sets are spread across room inits, puzzle modules
   and world_seed_room(), so getting one wrong means a prop that is silently
   invisible and un-collidable in a room it belongs in. That is a worse bug
   than 30 KB in a bank with 480 KB of headroom, and it is not checkable the
   way the TEXTURE masks are (tools/check_tex_banks.py has an uploader call
   graph to walk; placement has no equivalent). Narrow them when something
   needs the space, with the placements verified one at a time.

   What they DO buy as written: the two pockets. Asag's arena and the Catacombs
   free all 43 KB, which is exactly where it matters. */
#define PROP_CHAPTERS_1_2 (TEXBANK_MANSION | TEXBANK_GARDEN | \
                           TEXBANK_RABISU  | TEXBANK_WEST_GARDEN)

static const struct {
    TexBank banks;
    void  (*free_fn)(void);
    void  (*reload_fn)(void);   /* NULL = the room's own init re-reads it */
} prop_banks[] = {
    { PROP_CHAPTERS_1_2, concrete_props_free_assets,   concrete_props_reload_assets   },
    /* dining_tables has no reload: its geometry is read by dining_tables_init(),
       which runs on every kitchen entry, so it restores itself. */
    { PROP_CHAPTERS_1_2, dining_tables_free_assets,    NULL                           },
    { PROP_CHAPTERS_1_2, piano_props_free_assets,      piano_props_reload_assets      },
    { PROP_CHAPTERS_1_2, trick_drawers_free_assets,    trick_drawers_reload_assets    },
    { PROP_CHAPTERS_1_2, valve_handles_free_assets,    valve_handles_reload_assets    },
    { PROP_CHAPTERS_1_2, vines_free_assets,            vines_reload_assets            },
    { PROP_CHAPTERS_1_2, chainlink_doors_free_assets,  chainlink_doors_reload_assets  },
    { PROP_CHAPTERS_1_2, dresser_free_assets,          dresser_reload_assets          },
    { PROP_CHAPTERS_1_2, fatdoors_free_assets,         fatdoors_reload_assets         },
    { PROP_CHAPTERS_1_2, grinder_free_assets,          grinder_reload_assets          },
    /* The lever is the one prop Chapter 3 places too: the Kennels' four
       (src/kennels_puzzle.c). One sector, so the Catacombs keep it. */
    { PROP_CHAPTERS_1_2 | TEXBANK_CATACOMBS,
                         levers_free_assets,           levers_reload_assets           },
};
#define PROP_COUNT ((int)(sizeof prop_banks / sizeof prop_banks[0]))

/* One bit per row above: 1 = that prop's model is currently held. They all are
   at boot, because main()'s startup block reads them. */
static uint32_t props_held = (1u << PROP_COUNT) - 1u;

/* >>> THE PROP RELOADS ARE GEOMETRY ONLY. <<< Their *_load_assets()
   counterparts also register textures, and calling those again would add a
   SECOND texmgr entry for each — a second RAM copy and one more against
   TEXMGR_MAX, which fails silently when it runs out (see the head of
   src/texmgr.c). The registrations come back through texmgr_bank_select(),
   which re-reads entries that already exist rather than making new ones.

   They are raw CdReads — their originals run at startup, where nothing is
   streaming, and do not suspend CD-DA for themselves — so they are bracketed
   here. texmgr_bank_select does its own. */
static void props_sync(TexBank bank) {
    int i;
    uint32_t want = 0;
    for (i = 0; i < PROP_COUNT; i++)
        if (prop_banks[i].banks & bank) want |= (1u << i);
    if (want == props_held) return;

    /* Free before load, the same rule texmgr_bank_select follows and for the
       same reason: the heap top is the stack. */
    for (i = 0; i < PROP_COUNT; i++)
        if ((props_held & (1u << i)) && !(want & (1u << i)))
            prop_banks[i].free_fn();

    cdaudio_suspend();
    for (i = 0; i < PROP_COUNT; i++)
        if (!(props_held & (1u << i)) && (want & (1u << i)) && prop_banks[i].reload_fn)
            prop_banks[i].reload_fn();
    cdaudio_resume();

    props_held = want;
}

void area_bank_sync(GameState area) {
    TexBank bank = area_bank_of(area);
    /* Props first: they are the smaller free and doing them ahead of the
       texture bank means the texture reads start against a slightly emptier
       heap. Neither ordering is load-bearing — both halves free before they
       load — but if one of them is going to be the peak it should be the one
       that is measured, which is the texture bank. */
    props_sync(bank);
    /* TEXTURES BY ROOM, not by area (src/texmgr.h): the destination room's own
       set, from tools/gen_tex_rooms.py's table. The area's bank is passed for
       the fallback - any texture the table does not name is held by area, the
       way every texture used to be. */
    texmgr_room_select((int)area, bank);
}
