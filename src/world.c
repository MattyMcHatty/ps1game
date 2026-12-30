#include <string.h>
#include "world.h"
#include "demondog.h"
#include "zombie.h"
#include "spider.h"
#include "crawler.h"
#include "lumberer.h"
#include "crate.h"
#include "key.h"
#include "sml_med.h"
#include "item_pickup.h"
#include "player.h"      /* GRAVEOLVER_CAPACITY */
#include "door.h"
#include "fatdoor.h"
#include "vines.h"
#include "greenhouse_flood.h"
#include "valve_handle.h"
#include "valve_puzzle.h"   /* VP_DRAIN_KEY_* — the Rear Gate's washed-down key */
#include "tentacle.h"
#include "rafflesia.h"
#include "mushroom.h"
#include "birdcage.h"    /* BIRDCAGE_X/_Z/_MID_Y: the caged Hatch Key */
#include "living_statue.h"
#include "hadad.h"
#include "rabisu.h"
#include "savegame.h"
#include "crib.h"       /* the crib encounters' solved set rides in the delta */
#include "creep.h"      /* ...and its Creeps are dropped on every room change */
#include "lms_creep.h"  /* ...and so are Lamashtu's */
#include "maggot.h"
#include "nessie.h"     /* Chapter 4's lava monster: global, area-tagged */
#include "ahriman.h"    /* ...and its floating eye: likewise                */
#include "golem.h"      /* ...and its rock giant: likewise                  */
#include "column.h"     /* ...and its living (and static) columns: likewise */
#include "wings_tablet.h" /* where the tablet's summoned guard stands     */

/* Wingscape's Golem: its two spots, one per arrival door. See
   world_place_wingscape_golem() for the derivation. */
#define WS_GOLEM_W_X   (-2800)   /* in front of the west door       */
#define WS_GOLEM_W_Z   (-1400)
#define WS_GOLEM_SE_X    2546    /* in front of the south-east door */
#define WS_GOLEM_SE_Z  (-1946)
#include <stddef.h>     /* offsetof — the nessies_dead layout asserts     */
#include "sound.h"

/* A saved snapshot of one room's entities. Mirrors the live arrays below.
   This lives in RAM only — the memory card gets the far smaller WorldDelta
   (see world.h), which is rebuilt into these by world_load_delta().

   >>> SPLIT IN TWO, AND THE SPLIT IS BY CHAPTER. <<< Every room has a
   RoomState: its pickups and its door. Only the TWELVE CHAPTER 1 MANSION ROOMS
   (hostile_areas[] below) also have a RoomHostiles: demon dogs, zombies and
   crates, 2,080 bytes a room, which nothing outside the mansion has ever held.
   They used to be in every RoomState, which was 31 rooms x 2 KB of zeroes —
   ~65 KB of RAM, in every area, for good (tools/RAM_RECLAIM_CHECKLIST.txt
   PART B). A room with no RoomHostiles leaves the three live arrays EMPTY on
   entry, exactly as world_seed_room() leaves them for every room it does not
   place them in.

   SO A ROOM OUTSIDE hostile_areas[] CAN NEVER KEEP A DOG, A ZOMBIE OR A CRATE:
   they would be dropped the first time the player walked out. Put the room in
   the table first (and raise WORLD_HOSTILE_ROOMS). */
typedef struct {
    int       visited;

    KeyPickup  keys[MAX_KEYS];             int key_count;
    SmlMed     meds[MAX_SML_MEDS];         int med_count;
    ItemPickup items[MAX_ITEM_PICKUPS];    int item_count;
    DoorState  door_state;
} RoomState;

typedef struct {
    DemonDog  dogs[MAX_DEMON_DOGS];   int dog_count;
    Zombie    zombs[MAX_ZOMBIES];     int zomb_count;
    Crate     crates[MAX_CRATES];     int crate_count;
} RoomHostiles;

/* The rooms that may hold demon dogs, zombies or crates: Chapter 1, the
   mansion. Not the Garden Stairs or the Garden Courtyard, though the debug menu
   files them under Chapter 1 — they are garden, and nothing seeds or spawns any
   of the three in either. Not the West Corridor or Library Destroyed, the two
   Chapter 2 rooms inside the house. The slot is the position in this table. */
#define WORLD_HOSTILE_ROOMS 12
static const GameState hostile_areas[] = {
    STATE_DELIVERY_AREA,  STATE_KITCHEN_DINING, STATE_RECEPTION,
    STATE_PIANO_ROOM,     STATE_CONSERVATORY,   STATE_2F_HALL,
    STATE_MASTER_BEDROOM, STATE_EAST_HALL,      STATE_LIBRARY,
    STATE_EAST_STAIRWELL, STATE_ATTIC_STAIRWELL, STATE_ATTIC_EXIT,
};
_Static_assert(sizeof hostile_areas / sizeof hostile_areas[0] == WORLD_HOSTILE_ROOMS,
               "hostile_areas[] and WORLD_HOSTILE_ROOMS disagree");

/* The live world, in RAM: the per-room snapshots plus global (non-room-swapped)
   state. The fatdoors are one global array tagged by area — they never pass
   through world_leave/enter's swapping, so they get their own section, mirrored
   on every leave. */
typedef struct {
    RoomState rooms[WORLD_NUM_ROOMS];
    RoomHostiles hostiles[WORLD_HOSTILE_ROOMS];   /* see hostile_areas[] */
    FatDoor   fatdoors[MAX_FATDOORS];
    int       fatdoor_count;
    Tentacle  tentacles[MAX_TENTACLES];   /* also global + area-tagged, like fatdoors */
    int       tentacle_count;
    Spider    spiders[MAX_SPIDERS];       /* likewise: one global area-tagged array */
    int       spider_count;
    Crawler   crawlers[MAX_CRAWLERS];     /* ditto: Chapter 3's hit-and-run  */
    int       crawler_count;
    Lumberer  lumberers[MAX_LUMBERERS];   /* ditto: Chapter 3's patrolling bruiser */
    int       lumberer_count;
    Rabisu    rabisus[MAX_RABISUS];       /* the boss: same global area-tagged model */
    int       rabisu_count;
    Nessie    nessies[MAX_NESSIES];       /* ditto: Chapter 4's lava monster */
    int       nessie_count;
    Ahriman   ahrimans[MAX_AHRIMANS];     /* ditto: Chapter 4's floating eye */
    int       ahriman_count;
    Golem     golems[MAX_GOLEMS];         /* ditto: Chapter 4's rock giant  */
    int       golem_count;
    Column    columns[MAX_COLUMNS];       /* ditto: Chapter 4's columns     */
    int       column_count;
    Mushroom  mushrooms[MAX_MUSHROOMS];   /* ditto: the garden's pacing ambusher */
    int       mushroom_count;
    LivingStatue living_statues[MAX_LIVING_STATUES]; /* ditto: the maze's stalker */
    int          living_statue_count;
    Vine      vines[MAX_VINES];           /* ditto: one global area-tagged array */
    int       vine_count;
    ValveMount valve_mounts[MAX_VALVE_MOUNTS]; /* ditto — see valve_handle.h    */
    int        valve_mount_count;
    Hadad     hadads[MAX_HADADS];         /* ditto: the five scripted encounters
                                             — the Reception's ceiling drop, the
                                             Rear Gate's plinth, the West
                                             Corridor's corner ambush, that same
                                             corridor's return leg and the
                                             Library Destroyed's U-shaped chase */
    int       hadad_count;
} WorldState;

/* The delta's bit widths must cover the live arrays. Raise the WD_MAX_* in
   world.h (and widen the matching field) if one of these fires. */
_Static_assert(MAX_ZOMBIES       <= WD_MAX_PER_ROOM, "zombies_dead too narrow");
_Static_assert(MAX_DEMON_DOGS    <= WD_MAX_PER_ROOM, "dogs_dead too narrow");
_Static_assert(MAX_SML_MEDS      <= WD_MAX_PER_ROOM, "meds_gone too narrow");
_Static_assert(MAX_ITEM_PICKUPS  <= WD_MAX_PER_ROOM, "items_gone too narrow");
_Static_assert(MAX_CRATES        <= WD_MAX_CRATES,   "crates_smashed too narrow");
_Static_assert(MAX_KEYS          <= WD_MAX_KEYS,     "keys_gone too narrow");
_Static_assert(MAX_FATDOORS      <= WD_MAX_FATDOORS, "fatdoor_health too short");
_Static_assert(MAX_TENTACLES     <= WD_MAX_TENTACLES,"tentacle_health too short");
_Static_assert(MAX_SPIDERS       <= WD_MAX_SPIDERS,  "spiders_dead too narrow");
_Static_assert(MAX_CRAWLERS      <= WD_MAX_CRAWLERS, "crawlers_dead too narrow");
_Static_assert(MAX_LUMBERERS     <= WD_MAX_LUMBERERS,"lumberers_dead too narrow");
_Static_assert(MAX_RABISUS       <= WD_MAX_RABISUS,  "rabisus_dead too narrow");
_Static_assert(MAX_NESSIES       <= WD_MAX_NESSIES,  "nessies_dead too narrow");
/* nessies_dead used to take the padding byte after spiders_dead, asserted
   here. It is a uint16_t now (Ribcage's four Nessies made nine), the delta's
   shape moved, and SAVE_VERSION 40 rejects an older save - see the field in
   world.h. */
/* ...and ahrimans_dead took the padding byte after rabisus_dead, on the same
   terms: if either of these fires, bump SAVE_VERSION instead. */
_Static_assert(MAX_AHRIMANS      <= WD_MAX_AHRIMANS, "ahrimans_dead too narrow");
_Static_assert(offsetof(WorldDelta, ahrimans_dead) == offsetof(WorldDelta, rabisus_dead) + 1,
               "ahrimans_dead is not in the byte after rabisus_dead");
_Static_assert(offsetof(WorldDelta, lumberers_dead) == offsetof(WorldDelta, rabisus_dead) + 2,
               "ahrimans_dead moved lumberers_dead — the save layout changed");
/* ...and golems_dead took the padding byte after asags_dead, on the same
   terms: if either of these fires, bump SAVE_VERSION instead. */
_Static_assert(MAX_GOLEMS        <= WD_MAX_GOLEMS, "golems_dead too narrow");
_Static_assert(offsetof(WorldDelta, golems_dead) == offsetof(WorldDelta, asags_dead) + 1,
               "golems_dead is not in the byte after asags_dead");
_Static_assert(offsetof(WorldDelta, hadads_state) == offsetof(WorldDelta, asags_dead) + 2,
               "golems_dead moved hadads_state — the save layout changed");
/* ...and columns_dead took the padding byte after spiders_dead, on the same
   terms: if either of these fires, bump SAVE_VERSION instead. Its bits count
   ALIVE Columns only (column.h), so the budget asserted is theirs. */
_Static_assert(MAX_ALIVE_COLUMNS <= WD_MAX_COLUMNS, "columns_dead too narrow");
_Static_assert(offsetof(WorldDelta, columns_dead) == offsetof(WorldDelta, spiders_dead) + 1,
               "columns_dead is not in the byte after spiders_dead");
_Static_assert(offsetof(WorldDelta, nessies_dead) == offsetof(WorldDelta, spiders_dead) + 2,
               "columns_dead moved nessies_dead — the save layout changed");
_Static_assert(MAX_MUSHROOMS     <= WD_MAX_MUSHROOMS,"mushrooms_dead too narrow");
_Static_assert(MAX_LIVING_STATUES <= WD_MAX_LIVING_STATUES,
               "living_statues_dead too narrow");
_Static_assert(MAX_HADADS        <= WD_MAX_HADADS,  "hadads_state too narrow");
_Static_assert(MAX_VINES         <= WD_MAX_VINES,   "vine_health too short");
_Static_assert(MAX_VALVE_MOUNTS  <= 8,              "valve_present too narrow");
/* The `visited` bitmap used to cap the room count — one bit per room. It was a
   uint16_t, a uint32_t and a uint64_t, and each filled exactly (Maze One, The
   Pit, Lava U). It is a RoomBits now, sized from WORLD_NUM_ROOMS, so this
   assert can no longer fire; it stays as the statement of the invariant. */
_Static_assert(WORLD_NUM_ROOMS <= 8 * sizeof(((WorldDelta *)0)->visited),
               "WorldDelta.visited too narrow for WORLD_NUM_ROOMS");
/* The crib encounters are keyed by room_index() too — one bit per room, same
   ceiling, same failure mode if it is ever exceeded silently. See the note on
   cribs_solved in world.h. */
_Static_assert(WORLD_NUM_ROOMS <= 8 * sizeof(((WorldDelta *)0)->cribs_solved),
               "WorldDelta.cribs_solved too narrow for WORLD_NUM_ROOMS");

static WorldState world;

/* Live entity arrays (owned by their modules) — the "working set" for the
   room the player is currently in. */
extern DemonDog  demon_dogs[MAX_DEMON_DOGS];   extern int demon_dog_count;
extern Zombie    zombies[MAX_ZOMBIES];         extern int zombie_count;
extern Spider    spiders[MAX_SPIDERS];         extern int spider_count;
extern Crawler   crawlers[MAX_CRAWLERS];       extern int crawler_count;
extern Lumberer  lumberers[MAX_LUMBERERS];     extern int lumberer_count;
extern Rabisu    rabisus[MAX_RABISUS];         extern int rabisu_count;
extern Nessie    nessies[MAX_NESSIES];         extern int nessie_count;
extern Ahriman   ahrimans[MAX_AHRIMANS];       extern int ahriman_count;
extern Golem     golems[MAX_GOLEMS];           extern int golem_count;
extern Column    columns[MAX_COLUMNS];         extern int column_count;
extern Mushroom  mushrooms[MAX_MUSHROOMS];     extern int mushroom_count;
extern LivingStatue living_statues[MAX_LIVING_STATUES];
extern int          living_statue_count;
extern Hadad     hadads[MAX_HADADS];           extern int hadad_count;
extern Vine      vines[MAX_VINES];             extern int vine_count;
extern ValveMount valve_mounts[MAX_VALVE_MOUNTS];
extern int        valve_mount_count;
extern Crate     crates[MAX_CRATES];           extern int crate_count;
extern KeyPickup keys[MAX_KEYS];               extern int key_count;
extern SmlMed    sml_meds[MAX_SML_MEDS];       extern int sml_med_count;
extern ItemPickup item_pickups[MAX_ITEM_PICKUPS]; extern int item_pickup_count;
extern DoorState door_state;

/* room_index()'s inverse. The save rebuild walks the rooms in this order, which
   is what makes the global spider/rabisu arrays come back in a canonical layout
   no matter what route the player actually took through the house — see
   world_load_delta(). Keep the two tables in step. */
static const GameState room_areas[WORLD_NUM_ROOMS] = {
    STATE_DELIVERY_AREA,  STATE_KITCHEN_DINING, STATE_RECEPTION,
    STATE_PIANO_ROOM,     STATE_CONSERVATORY,   STATE_2F_HALL,
    STATE_MASTER_BEDROOM, STATE_EAST_HALL,      STATE_LIBRARY,
    STATE_EAST_STAIRWELL, STATE_ATTIC_STAIRWELL,STATE_ATTIC_EXIT,
    STATE_GARDEN_STAIRS,  STATE_GARDEN_COURTYARD, STATE_FOUNTAIN_SQUARE,
    STATE_OUTSIDE_CATACOMBS, STATE_MAZE_ONE,      STATE_MAZE_TWO,
    STATE_REAR_GATE,      STATE_WEST_CORRIDOR,
    STATE_LIBRARY_DESTROYED, STATE_STABLES,
    STATE_KEYSTONE_MAZE,  STATE_GREENHOUSE,
    STATE_CHAIN_ROOM,     STATE_THE_HATCH,
    STATE_ASAG_ARENA,     STATE_CATACOMBS_ENTRY,
    STATE_UP_DOWN_MAZE,   STATE_INCINERATOR_ROOM,
    STATE_TOMB,           STATE_ROOM_OF_ARMS,
    STATE_THE_PIT,        STATE_NORTH_CHAMBER,
    STATE_ROOM_OF_HEADS,   STATE_CLEAVER_CORRIDOR,
    STATE_CRUCIFIX_CORRIDOR, STATE_SLIDING_BARS_ROOM,
    STATE_ROOM_OF_LEGS,    STATE_MEAT_PLANT,
    STATE_ROOM_OF_BONES,   STATE_CLEAVER_L,
    STATE_ZIG_ZAG_TOMB,    STATE_H_CORRIDOR,
    STATE_ROOM_OF_TORSOS,  STATE_THE_SHELF,
    STATE_GAOL_ENTRY,      STATE_GAOL_CELLS,
    STATE_NURSERY,         STATE_ROOM_OF_BABY_NAMES,
    STATE_DEAD_END_BENJ,   STATE_DEAD_END_MATTHEW,
    STATE_DEAD_END_CHRISTOF, STATE_DEAD_END_LUKE,
    STATE_DEAD_END_MARK,   STATE_THROAT,
    STATE_ROOM_OF_GUTS,    STATE_NECK,
    STATE_THE_HEAD,        STATE_KENNELS,
    STATE_LAMASHTU_ARENA,  STATE_SEAL,
    STATE_HELL_HATH_NO_FURY, STATE_SHARURS_TRIAL,
    STATE_LAVA_U,          STATE_WINGSCAPE,
    STATE_HEROS_PLINTH,    STATE_CHAMBER_OF_DESTINY,
    STATE_A_WOMAN_SCORNED, STATE_RIBCAGE,
    STATE_LAVA_MAZE,       STATE_LIGHTNINGS_EDGE,
    STATE_HEAVENS_GATE,    STATE_THE_TUBE,
    STATE_DESTINYS_CABIN,  STATE_STAIRWAY_TO_HEAVEN,
    STATE_BIRD_CAGE,
};

/* A room with NO SLOT in room_areas[]: DESCENT TO HELL, Chapter 4's opening
   cutscene, and CAGED PILLARS and THE SKY, the Anzu's second and third arenas (sealed, no save point,
   left only by dying or by what comes after it). The player never has control there, never saves there, and
   leaves only for the title, so there is nothing about it to persist - and
   giving it a slot would grow WorldDelta and reject every existing save for
   nothing. world_enter() and world_leave() skip their snapshot/restore for it
   instead, because room_index() would otherwise answer 0 and the visit would
   be written over the DELIVERY AREA's state (see world_room_index in
   world.h). */
static int area_untracked(GameState area) {
    return area == STATE_DESCENT_TO_HELL || area == STATE_CAGED_PILLARS ||
           area == STATE_ANZU_SKY;
}

static int room_index(GameState area) {
    switch (area) {
        case STATE_DELIVERY_AREA:  return 0;
        case STATE_KITCHEN_DINING: return 1;
        case STATE_RECEPTION:      return 2;
        case STATE_PIANO_ROOM:     return 3;
        case STATE_CONSERVATORY:   return 4;
        case STATE_2F_HALL:        return 5;
        case STATE_MASTER_BEDROOM: return 6;
        case STATE_EAST_HALL:      return 7;
        case STATE_LIBRARY:        return 8;
        case STATE_EAST_STAIRWELL: return 9;
        case STATE_ATTIC_STAIRWELL:return 10;
        case STATE_ATTIC_EXIT:     return 11;
        case STATE_GARDEN_STAIRS:  return 12;
        case STATE_GARDEN_COURTYARD: return 13;
        case STATE_FOUNTAIN_SQUARE: return 14;
        case STATE_OUTSIDE_CATACOMBS: return 15;
        case STATE_MAZE_ONE:          return 16;
        case STATE_MAZE_TWO:          return 17;
        case STATE_REAR_GATE:         return 18;
        case STATE_WEST_CORRIDOR:     return 19;
        case STATE_LIBRARY_DESTROYED: return 20;
        case STATE_STABLES:           return 21;
        case STATE_KEYSTONE_MAZE:     return 22;
        case STATE_GREENHOUSE:        return 23;
        case STATE_CHAIN_ROOM:        return 24;
        case STATE_THE_HATCH:         return 25;
        /* Asag's arena. It is seeded EMPTY — world_seed_room has no branch for
           it — and that is not a stub: nothing but the boss belongs in a sealed
           one-way arena, and the boss is not built yet. It still needs a slot,
           because without one it would fall through the default below and share
           the DELIVERY AREA's, which is how a room silently inherits another
           room's smashed crates and dead enemies. */
        case STATE_ASAG_ARENA:        return 26;
        /* Catacombs Entry, the first room of Chapter 3. No enemies — nothing
           from Chapters 1 or 2 can be placed down there (src/area_bank.h has
           freed its art by then) and Chapter 3 has none of its own yet — but
           ONE medipac, seeded below, so this slot is what makes collecting it
           stick across a re-entry as well as across a save. */
        case STATE_CATACOMBS_ENTRY:   return 27;
        /* The Up Down Maze. Seeded by world_seed_room (crawlers, a Blood
           Pearl and CHAPTER 3'S SUPPLIES). It needs a slot of its own, because
           without one it would fall through the default below and share the
           DELIVERY AREA's, which is how a room silently inherits another
           room's smashed crates and dead enemies. */
        case STATE_UP_DOWN_MAZE:      return 28;
        /* The Incinerator Room. Seeded with two boxes of rounds (CHAPTER 3'S
           SUPPLIES, INC_SEEDED_PICKUPS); the east tray's pickups are spawned at
           run time. It needs a slot of its own, because without one it would
           fall through the default below and share the DELIVERY AREA's, which
           is how a room silently inherits another room's smashed crates and
           dead enemies. */
        case STATE_INCINERATOR_ROOM:  return 29;
        /* The Tomb. Seeded EMPTY, for the same two reasons as the three rooms
           above: Chapter 3's one monster is placed in the maze and nowhere else
           so far, and nothing from Chapters 1 or 2 can be placed down here
           because area_bank_sync() has freed their art (src/area_bank.h). It
           still needs a slot of its own, because without one it would fall
           through the default below and share the DELIVERY AREA's, which is how
           a room silently inherits another room's smashed crates and dead
           enemies. */
        case STATE_TOMB:              return 30;
        /* The Room of Arms. Seeded EMPTY, for the same two reasons as the four
           rooms above: Chapter 3's two monsters are placed in the maze and the
           Tomb and nowhere else so far, and nothing from Chapters 1 or 2 can be
           placed down here because area_bank_sync() has freed their art
           (src/area_bank.h). It still needs a slot of its own, because without
           one it would fall through the default below and share the DELIVERY
           AREA's, which is how a room silently inherits another room's smashed
           crates and dead enemies.
           >>> AND IT IS SLOT 31 OF 32. <<< See the note on WORLD_NUM_ROOMS in
           world.h: WorldDelta.visited is a uint32_t and this room takes its last
           bit. The _Static_assert below fires on the next room added. */
        case STATE_ROOM_OF_ARMS:      return 31;
        /* THE PIT, Chapter 3's sixth room, through the NORTH door of the Tomb.
           Same terms as the two above: nothing from Chapters 1 or 2 can be placed
           down here, and it still needs a slot of its own or it falls through the
           default below and shares the DELIVERY AREA's.
           >>> AND IT IS SLOT 32, THE ONE PAST THE END OF THE OLD uint32_t. <<<
           The Room of Arms' note said the assert above would fire on the next
           room added, and it did; `visited` and `cribs_solved` are uint64_t now,
           so the ceiling is 64 and this is slot 32 of it. */
        case STATE_THE_PIT:           return 32;
        /* THE NORTH CHAMBER, Chapter 3's seventh room, through The Pit's north
           door. Slot 33 of the 64 `visited` now holds. */
        case STATE_NORTH_CHAMBER:     return 33;
        /* THE ROOM OF HEADS, Chapter 3's eighth room, through the North
           Chamber's west door. Slot 34 of 64. */
        case STATE_ROOM_OF_HEADS:     return 34;
        /* THE CLEAVER CORRIDOR, Chapter 3's ninth room, at the top of the North
           Chamber's ladder. Slot 35 of 64. */
        case STATE_CLEAVER_CORRIDOR:  return 35;
        /* THE CRUCIFIX CORRIDOR, Chapter 3's tenth room, through the Up Down
           Maze's lower north-east door. Slot 36 of 64. */
        case STATE_CRUCIFIX_CORRIDOR: return 36;
        /* THE SLIDING BARS ROOM, Chapter 3's eleventh room, through the north
           door of the Crucifix Corridor's cross arm. Slot 37 of 64. */
        case STATE_SLIDING_BARS_ROOM: return 37;
        /* THE ROOM OF LEGS, Chapter 3's twelfth room, through the Sliding Bars
           Room's north-east door. Slot 38 of 64. */
        case STATE_ROOM_OF_LEGS:      return 38;
        /* THE MEAT PLANT, Chapter 3's thirteenth room, through the Sliding Bars
           Room's south-east door. Slot 39 of 64. */
        case STATE_MEAT_PLANT:        return 39;
        /* THE ROOM OF BONES, Chapter 3's fourteenth room, through the door at
           the back of the Meat Plant's west alcove. Slot 40 of 64. */
        case STATE_ROOM_OF_BONES:     return 40;
        /* CLEAVER L, Chapter 3's fifteenth room, through the door at the back
           of the Meat Plant's south alcove. Slot 41 of 64. */
        case STATE_CLEAVER_L:         return 41;
        /* THE ZIG ZAG TOMB, Chapter 3's sixteenth room, through the Crucifix
           Corridor's south door. Slot 42 of 64. */
        case STATE_ZIG_ZAG_TOMB:      return 42;
        /* THE H CORRIDOR, Chapter 3's seventeenth room, through the Zig Zag
           Tomb's south door. Slot 43 of 64. */
        case STATE_H_CORRIDOR:        return 43;
        /* THE ROOM OF TORSOS, Chapter 3's eighteenth room, through the H
           Corridor's south door. Slot 44 of 64. Seeded EMPTY: its one
           encounter is the crib, which keeps its own solved bit. */
        case STATE_ROOM_OF_TORSOS:    return 44;
        /* THE SHELF, Chapter 3's nineteenth room, up the H Corridor's ladder
           and through the Up Down Maze's south-upper door. Slot 45 of 64. */
        case STATE_THE_SHELF:         return 45;
        /* THE GAOL ENTRY, Chapter 3's twentieth room, through the Up Down
           Maze's east-upper door. Slot 46 of 64. One medipac. */
        case STATE_GAOL_ENTRY:        return 46;
        /* THE GAOL CELLS, Chapter 3's twenty-first room, through the Gaol
           Entry's gaol door. Slot 47 of 64. A Blood Pearl and two
           Lumberers (world_seed_room). */
        case STATE_GAOL_CELLS:        return 47;
        /* THE NURSERY, Chapter 3's twenty-second room, through the Gaol
           Cells' south door. Slot 48 of 64. Seeded EMPTY: its six cots are
           placed by nursery_init() and light off the five crib rooms' bits. */
        case STATE_NURSERY:           return 48;
        /* THE ROOM OF BABY NAMES, Chapter 3's twenty-third room, through the
           Gaol Cells' east door. Slot 49 of 64. Seeded EMPTY: its one
           interaction, the plinth, keeps no state. */
        case STATE_ROOM_OF_BABY_NAMES: return 49;
        /* THE FIVE DEAD ENDS, behind the Room of Baby Names' named doors.
           One mesh and one module (src/dead_end.c), but a slot EACH: the
           pickups are room-swapped by slot, so Christof's Flame Rounds and
           Luke's medipac would otherwise be one shared array. Slots 50-54
           of 64. Seeded below. */
        case STATE_DEAD_END_BENJ:     return 50;
        case STATE_DEAD_END_MATTHEW:  return 51;
        case STATE_DEAD_END_CHRISTOF: return 52;
        case STATE_DEAD_END_LUKE:     return 53;
        case STATE_DEAD_END_MARK:     return 54;
        /* THE THROAT, Chapter 3's twenty-ninth room, behind the Room of Baby
           Names' ANTONI door. Slot 55 of 64. Seeded EMPTY. */
        case STATE_THROAT:            return 55;
        /* THE ROOM OF GUTS, Chapter 3's thirtieth room, behind the Throat's
           south door. Slot 56 of 64, and so the sixth crib's solved bit.
           Seeded EMPTY: its Creeps are the crib's, and transient. */
        case STATE_ROOM_OF_GUTS:      return 56;
        /* THE NECK, Chapter 3's thirty-first room, behind the Room of Baby
           Names' blank-plate door. Slot 57 of 64. One medipac; its save
           point and oil tank are props, placed by neck_init(). */
        case STATE_NECK:              return 57;
        /* THE HEAD, Chapter 3's thirty-second room, behind the Neck's east
           door. Slot 58 of 64. Seeded EMPTY: its arm switches are props,
           placed by the_head_init(). */
        case STATE_THE_HEAD:          return 58;
        /* THE KENNELS, Chapter 3's thirty-third room, behind the Nursery's
           west door. Slot 59 of 64. Two boxes of rounds, two medipacs. */
        case STATE_KENNELS:           return 59;
        /* THE LAMASHTU ARENA, Chapter 3's thirty-fourth room, behind The
           Head's east door. Slot 60 of 64. Seeded EMPTY. */
        case STATE_LAMASHTU_ARENA:    return 60;
        /* THE SEAL, Chapter 3's thirty-fifth room, where the arena fades to
           on Lamashtu's death. Slot 61 of 64. Seeded EMPTY. */
        case STATE_SEAL:              return 61;
        case STATE_HELL_HATH_NO_FURY: return 62;
        /* SHARUR'S TRIAL, Chapter 4's second room, behind Hell Hath No
           Fury's south-west door. Slot 63 - the last bit of the uint64_t
           `visited` and `cribs_solved` that used to be. */
        case STATE_SHARURS_TRIAL:     return 63;
        /* LAVA U, Chapter 4's third room, behind Sharur's Trial's south and
           south-west doors. Slot 64: the sixty-fifth room, and the one that
           turned both bitmaps into RoomBits (src/world.h), sized from
           WORLD_NUM_ROOMS. Seeded EMPTY. */
        case STATE_LAVA_U:            return 64;
        /* WINGSCAPE, Chapter 4's fourth room, behind Hell Hath No Fury's
           north-west door. Slot 65. Seeded EMPTY. */
        case STATE_WINGSCAPE:         return 65;
        /* HERO'S PLINTH, Chapter 4's fifth room, between Sharur's Trial and
           Wingscape. Slot 66. Seeded EMPTY. */
        case STATE_HEROS_PLINTH:      return 66;
        /* THE CHAMBER OF DESTINY, Chapter 4's sixth room, behind Destiny's
           Door in Hero's Plinth. Slot 67. Seeded EMPTY. */
        case STATE_CHAMBER_OF_DESTINY: return 67;
        /* A WOMAN SCORNED, Chapter 4's seventh room, behind Hell Hath No
           Fury's north-east door. Slot 68. Seeded with two Golems, two
           Nessies and two Ahrimans (world_seed_room). */
        case STATE_A_WOMAN_SCORNED:   return 68;
        /* RIBCAGE, Chapter 4's eighth room, behind Hell Hath No Fury's
           south-east door. Slot 69. Seeded with four Nessies and a Golem
           (world_seed_room). */
        case STATE_RIBCAGE:           return 69;
        /* THE LAVA MAZE, Chapter 4's ninth room, between Ribcage's north
           door and A Woman Scorned's south-east door. Slot 70. Seeded
           with nine Columns and a medipac (world_seed_room). */
        case STATE_LAVA_MAZE:         return 70;
        /* LIGHTNINGS EDGE, Chapter 4's tenth room, behind Ribcage's east
           door. Slot 71. Seeded EMPTY. */
        case STATE_LIGHTNINGS_EDGE:   return 71;
        /* HEAVENS GATE, Chapter 4's eleventh room, behind the Lava Maze's
           south-east door. Slot 72. Seeded with one box of
           rounds. */
        case STATE_HEAVENS_GATE:      return 72;
        /* THE TUBE, Chapter 4's twelfth room, behind Heavens Gate's east
           door. Slot 73. Seeded with one ALERT Golem, in front of the
           north door. */
        case STATE_THE_TUBE:          return 73;
        /* DESTINYS CABIN, Chapter 4's thirteenth room, behind The Tube's
           north door. Slot 74. Seeded with four Nessies and two Ahrimans
           (world_seed_room). */
        case STATE_DESTINYS_CABIN:    return 74;
        /* STAIRWAY TO HEAVEN, Chapter 4's fourteenth room, behind Heavens
           Gate's gold gate. Slot 75. Seeded with one medipac. */
        case STATE_STAIRWAY_TO_HEAVEN: return 75;
        /* THE BIRD CAGE, Chapter 4's fifteenth room, the Anzu's arena
           behind Stairway to Heaven's anzu gate. Slot 76. Seeds nothing
           yet - the fight is still to come. */
        case STATE_BIRD_CAGE:         return 76;
        default:                   return 0;
    }
}

/* The public face of room_index(), for the one thing outside this file that
   needs to key something by ROOM rather than by (room, ordinal): the crib's
   solved set (src/crib.h). A wrapper rather than dropping `static`, so every
   internal caller below stays on the short name and this note has somewhere to
   live.

   >>> IT INHERITS room_index()'s DEFAULT, WHICH IS 0. <<< An area with no case
   of its own comes back as the DELIVERY AREA's slot, so anything keying
   PERSISTENT state by this must only ever be handed an area that is listed
   above. Every room that can hold a crib is; a menu or cutscene GameState is
   not. */
int world_room_index(GameState area) { return room_index(area); }

/* Room slot `room` (a room_index()) -> its RoomHostiles, or NULL for a room
   outside hostile_areas[]. */
static RoomHostiles *hostiles_of(int room) {
    int i;
    for (i = 0; i < WORLD_HOSTILE_ROOMS; i++)
        if (room_areas[room] == hostile_areas[i]) return &world.hostiles[i];
    return NULL;
}

/* live arrays -> room slot `room` */
static void snapshot(int room) {
    RoomState    *r = &world.rooms[room];
    RoomHostiles *h = hostiles_of(room);
    if (h) {
        memcpy(h->dogs,   demon_dogs, sizeof demon_dogs); h->dog_count   = demon_dog_count;
        memcpy(h->zombs,  zombies,    sizeof zombies);    h->zomb_count  = zombie_count;
        memcpy(h->crates, crates,     sizeof crates);     h->crate_count = crate_count;
    }
    memcpy(r->keys,   keys,       sizeof keys);       r->key_count   = key_count;
    memcpy(r->meds,   sml_meds,   sizeof sml_meds);   r->med_count   = sml_med_count;
    memcpy(r->items,  item_pickups, sizeof item_pickups); r->item_count = item_pickup_count;
    r->door_state = door_state;
}

/* room slot `room` -> live arrays. A room with no RoomHostiles gets the three
   arrays EMPTY, which is what world_seed_room() leaves there for it. */
static void restore(int room) {
    const RoomState    *r = &world.rooms[room];
    const RoomHostiles *h = hostiles_of(room);
    if (h) {
        memcpy(demon_dogs, h->dogs,   sizeof demon_dogs); demon_dog_count = h->dog_count;
        memcpy(zombies,    h->zombs,  sizeof zombies);    zombie_count    = h->zomb_count;
        memcpy(crates,     h->crates, sizeof crates);     crate_count     = h->crate_count;
    } else {
        memset(demon_dogs, 0, sizeof demon_dogs);         demon_dog_count = 0;
        memset(zombies,    0, sizeof zombies);            zombie_count    = 0;
        memset(crates,     0, sizeof crates);             crate_count     = 0;
    }
    memcpy(keys,       r->keys,   sizeof keys);       key_count       = r->key_count;
    memcpy(sml_meds,   r->meds,   sizeof sml_meds);   sml_med_count   = r->med_count;
    memcpy(item_pickups, r->items, sizeof item_pickups); item_pickup_count = r->item_count;
    door_state = r->door_state;
}

/* Mirror the live global (non-room-swapped) arrays — fat doors, tentacles,
   spiders, the boss — into the blob's sections. */
static void snapshot_fatdoors(void) {
    memcpy(world.fatdoors, fatdoors, sizeof fatdoors);
    world.fatdoor_count = fatdoor_count;
    memcpy(world.tentacles, tentacles, sizeof tentacles);
    world.tentacle_count = tentacle_count;
    memcpy(world.spiders, spiders, sizeof spiders);
    world.spider_count = spider_count;
    memcpy(world.crawlers, crawlers, sizeof crawlers);
    world.crawler_count = crawler_count;
    memcpy(world.lumberers, lumberers, sizeof lumberers);
    world.lumberer_count = lumberer_count;
    memcpy(world.rabisus, rabisus, sizeof rabisus);
    world.rabisu_count = rabisu_count;
    memcpy(world.nessies, nessies, sizeof nessies);
    world.nessie_count = nessie_count;
    memcpy(world.ahrimans, ahrimans, sizeof ahrimans);
    world.ahriman_count = ahriman_count;
    memcpy(world.golems, golems, sizeof golems);
    world.golem_count = golem_count;
    memcpy(world.columns, columns, sizeof columns);
    world.column_count = column_count;
    memcpy(world.mushrooms, mushrooms, sizeof mushrooms);
    world.mushroom_count = mushroom_count;
    memcpy(world.living_statues, living_statues, sizeof living_statues);
    world.living_statue_count = living_statue_count;
    memcpy(world.hadads, hadads, sizeof hadads);
    world.hadad_count = hadad_count;
    memcpy(world.vines, vines, sizeof vines);
    world.vine_count = vine_count;
    memcpy(world.valve_mounts, valve_mounts, sizeof valve_mounts);
    world.valve_mount_count = valve_mount_count;
}

/* Rooms whose sconce pearl a debug grant has taken (world_take_sconce_pearl).
   Outside `world` so it is plainly not part of any save; world_new_game clears
   it, so a later real New Game seeds every pearl again. */
static RoomBits debug_pearls_taken;

static void take_pearls(ItemPickup *items, int count) {
    int i;
    for (i = 0; i < count; i++)
        if (items[i].kind == PICKUP_BLOOD_PEARL) items[i].active = 0;
}

void world_take_sconce_pearl(GameState area) {
    int r = room_index(area);
    room_bits_set(&debug_pearls_taken, r);
    if (area == current_area)
        take_pearls(item_pickups, item_pickup_count);
    else if (world.rooms[r].visited)
        take_pearls(world.rooms[r].items, world.rooms[r].item_count);
}

void world_new_game(void) {
    memset(&world, 0, sizeof world);
    memset(&debug_pearls_taken, 0, sizeof debug_pearls_taken);
    /* The starting room (delivery) already has its entities set up by the
       startup inits + reset_game, so capture that as its initial state. */
    int d = room_index(STATE_DELIVERY_AREA);
    snapshot(d);
    world.rooms[d].visited = 1;
    snapshot_fatdoors();
    /* The crib encounters are module state rather than a WorldState field
       (src/crib.h says why), so the memset above does NOT reach them and a new
       game would otherwise inherit the last playthrough's solved rooms. */
    {
        RoomBits none;
        memset(&none, 0, sizeof none);
        crib_solved_mask_set(&none);
    }
}

/* Cut every monster sound dead. Called the instant a room transition begins
   (door and stair alike), because the area update stops running from that frame
   on: a hardware-looped scuttle or writhe would otherwise keep sounding right
   through the transition and into the next room, and an in-flight groan or bark
   would ring out over it. The two looped sounds are latched inside their own
   modules, so they get dedicated helpers that clear the latch as well — see
   spiders_silence(). Player sounds (hurt, death, the gun) are deliberately left
   alone; only the monsters are silenced. */
void world_silence_monsters(void) {
    spiders_silence();          /* SFX_SPDR_WLK   — looped, latched */
    crawlers_silence();         /* the SAME looped voice, plus the crawler's
                                   own scream/whisper cooldowns */
    tentacles_silence();        /* SFX_TNTCL_WRTH — looped, latched */
    rafflesias_silence();       /* borrows BOTH of the above loops — see rafflesia.c */
    sound_stop(SFX_ZOMBIE);     /* groan, retriggered on an interval while alert */
    sound_stop(SFX_ZOMBIEDIE);
    sound_stop(SFX_DOGBARK);
    sound_stop(SFX_DOGDIE);
    sound_stop(SFX_SPIT);
    sound_stop(SFX_TNTCL_DIE);  /* also the spider's death cry (see spider.c) */
    sound_stop(SFX_CRWL_SCRM);  /* the crawler's wake/retreat/death cry */
    sound_stop(SFX_CRWL_WHSP);  /* ...and the whisper an idle one gives off */
    sound_stop(SFX_HISS);       /* the Mushroom Head's scream — which is also
                                   its death cry (mushroom.c) */
    sound_stop(SFX_RUMBLE);     /* the Living Statue's teleport, which is also
                                   its death (living_statue.c). 2.12 s, so one
                                   fired on the last frame before a transition
                                   would otherwise grind on into the next room */
    /* Hadad borrows that same rumble AND owns a CD-DA track, which the line
       above cannot touch. "The music should stop as soon as the player exits
       the current room" is this call: update_hadads is area-gated and stops
       running once the transition is under way, so nothing else could ever turn
       the track off again.
       >>> "ONCE UNDER WAY" IS NOT "IMMEDIATELY". <<< This runs from
       door_anim_start(), which the door-trigger branches call from the MIDDLE of
       update_current_area — the shared entity updates at the tail of that
       function, update_hadads among them, still get one more tick on the same
       frame. update_hadads carries its own door_anim_active() guard for that;
       see the note there before adding anything else here that a later tick
       could undo. */
    hadads_silence();
}

void world_leave(GameState area) {
    /* Enemy wake/chase state never persists: leaving a room — and saving, which
       also snapshots via this function — puts every still-living enemy back at
       its spawn point, asleep, at full health. Deaths stick. */
    zombies_rest();
    spiders_rest();
    /* NOT simply "back asleep": a crawler that has been woken comes back
       at its spawn still ACTIVE, and rushes the moment the player walks in
       again. crawlers_rest() owns that — see the note on it in crawler.c. */
    crawlers_rest();
    lumberers_rest();
    rabisus_rest();
    nessies_rest();
    ahrimans_rest();     /* ...and the freeze with them: a frozen player who
                            reaches a door walks out free */
    golems_rest();       /* ...full health and asleep again; deaths stick */
    columns_rest();      /* ...back where they were planted, calm and whole */
    mushrooms_rest();
    living_statues_rest();
    /* NOT simply "back at his spawn": where Hadad starts a visit depends on the
       two flags, and leaving mid-chase is also what burns the third encounter
       out. hadads_rest() owns both — see the note on it in hadad.h. */
    hadads_rest();
    demon_dogs_rest();
    /* The rafflesias go further than "rest": they come back at full health even
       if they were killed. They are the one enemy with no permanent death (see
       rafflesia.h), which is also why they have no WorldState section and no
       WorldDelta field — there is nothing about them worth saving. */
    rafflesias_rest();
    /* The Creeps go further still: they are DROPPED. There is no creeps_rest()
       and there is no spawn to go back to — a creep did not exist when the
       player walked in, so leaving the room (or saving, which comes through
       here) simply ends it. That is the same call this makes in reset_game, and
       it is the whole of the creeps' persistence. src/creep.h argues it, and
       the consequence — a crib encounter is not resumable — is written up in
       src/crib.h. */
    creeps_reset();
    lms_creeps_reset();   /* Lamashtu's, the same way (src/lms_creep.h) */
    /* The Maggots, on exactly the creeps' terms (src/maggot.h): dropped, not
       rested, and the buzz goes with them. */
    maggots_reset();
    /* ...and the cot that made them goes back to being a cot. It has to happen
       in the same breath as the line above, and the case that forces it is
       SAVING rather than leaving: savegame_capture() comes through here while
       the player is still standing in the room, so dropping the creeps on their
       own would satisfy the encounter's "ten released and none alive" end
       condition for free. src/crib.h's note on cribs_rest() has the argument. */
    cribs_rest();
    if (area_untracked(area)) return;   /* no slot: nothing to keep */
    snapshot(room_index(area));
    snapshot_fatdoors();
}

/* Build a room's entities exactly as they stand on a FIRST VISIT, into the live
   arrays. Called from world_enter() when the room has never been seen, and from
   world_load_delta() for every visited room while rebuilding a save.
 *
 * This runs for rooms that are NOT loaded — the save rebuild walks all fourteen
 * with only one room's geometry resident — so nothing in here may read the
 * current room's mesh or collision data. Every coordinate, floor height and
 * ceiling height must be AUTHORED here. That is why the spiders below use
 * spider_add_at() with an explicit ceiling rather than spider_add(), which
 * probes collision_ceiling_y().
 */
/* NEW GAME PLUS: a weapon the player brought with them is not lying where it is
   normally found. Its pickup is spawned and then put out, not left unspawned: the
   save counts the room's pickups by slot, so every one after it has to keep its
   place. Call it once the room's pickups are ALL down, or the next one spawned
   takes the slot. */
static void carried_over(int kind, int weapon) {
    int i;
    if (!game_flag(FLAG_NEW_GAME_PLUS) || !(player_weapons & (1 << weapon))) return;
    for (i = 0; i < item_pickup_count; i++)
        if (item_pickups[i].kind == kind) item_pickups[i].active = 0;
}

void world_seed_room(GameState area) {
    memset(demon_dogs, 0, sizeof demon_dogs); demon_dog_count = 0;
    memset(zombies,    0, sizeof zombies);    zombie_count    = 0;
    memset(crates,     0, sizeof crates);     crate_count     = 0;
    memset(keys,       0, sizeof keys);       key_count       = 0;
    memset(sml_meds,   0, sizeof sml_meds);   sml_med_count   = 0;
    memset(item_pickups, 0, sizeof item_pickups); item_pickup_count = 0;
    door_state = DOOR_LOCKED;

    /* The delivery area is the one room whose contents are placed by module
       inits (crates_init's table + demon_dogs_init's) rather than here, and
       the one room the player is already standing in when a new game starts.
       Restate that starting layout so a save rebuild can reproduce it — the
       crate-only variant, because crates_reset() would wipe the inventory
       the load has already restored. */
    if (area == STATE_DELIVERY_AREA) {
        crates_place_defaults();
        demon_dogs_reset();
    }

    /* Seed each room's resident enemies on first entry; they are then
       snapshotted on the next world_leave() and persist (deaths stick). */
    if (area == STATE_KITCHEN_DINING) {
        zombie_add(-309, -149, -1275);
        zombie_add(-892, -149,  -384);
        zombie_add(-2064, -149, -663);
        zombie_add(-2969, -149,  -13);
        zombie_add(-1997, -149,  830);

        /* Floating small medipac. sml_med_spawn adds SML_MED_FLOAT_Y, so
           this floats just above the floor at the requested spot. */
        sml_med_spawn(293, -149, -1399);
    }

    /* Reception: the Grave-olver gun and a box of Standard Rounds sit on top
       of the dresser (at x=580, z=958, rotated 90° so its long axis runs
       along Z), spaced 120 apart along that length and centred on it. */
    if (area == STATE_RECEPTION) {
        item_pickup_spawn(580, -149, 898,  PICKUP_GRAVEOLVER);
        item_pickup_spawn(580, -149, 1018, PICKUP_ROUNDS);
        carried_over(PICKUP_GRAVEOLVER, WEAPON_GRAVEOLVER);
    }

    if (area == STATE_CONSERVATORY) {
        /* A zombie lurking in the small room behind the east fatdoor
           (room x[-838,-333], z[385,997]), with a small medipac deeper in
           the room past it (sml_med_spawn floats it above the floor). */
        zombie_add(-585, -149, 750);
        sml_med_spawn(-585, -149, 900);

        /* Three demon dogs spread across the west end of the hall: one near
           the south wall (z=-311), one just south of the west double door
           (z=356), and one between them set further back (west). Fields set
           directly (no add helper, same as demon_dogs_init); apply_ddog_height
           settles their y onto the floor. */
        static const int32_t dpos[3][2] = {
            { -1600, -250 },   /* near the south wall            */
            { -1750,  315 },   /* near the west double door      */
            { -1950,   40 },   /* between them, a bit further back */
        };
        int di;
        for (di = 0; di < 3; di++) {
            demon_dogs[di].x      = dpos[di][0];
            demon_dogs[di].y      = -149;
            demon_dogs[di].z      = dpos[di][1];
            demon_dogs[di].spawn_x = dpos[di][0];  /* rest back here on exit, */
            demon_dogs[di].spawn_y = -149;         /* not the delivery-dog     */
            demon_dogs[di].spawn_z = dpos[di][1];  /* defaults from init       */
            demon_dogs[di].health = DDOG_MAX_HEALTH;
            demon_dogs[di].state  = DDOG_DORMANT;
            demon_dogs[di].active = 1;
        }
        demon_dog_count = 3;
    }

    /* Master Bedroom: a box of Standard Rounds in the middle of the bed
       chamber (x[-500,500]) in front of the bed — the bed's front edge sits
       behind the z=-379 wall, so this sits clear of it in open floor. One
       cylinder's worth (GRAVEOLVER_CAPACITY), stated explicitly rather than
       left to the ROUNDS_PER_PICKUP default.
       Y hovers it just off the floor rather than at chest height like the
       reception pair: the room's floor is world y=0, item_pickup_spawn
       raises the anchor 50, and the sprite is drawn centred with a ~70-unit
       half-height plus an 18-unit bob — so a centre at -100 keeps its bottom
       edge between 12 and 48 above the floorboards through the whole bob. */
    if (area == STATE_MASTER_BEDROOM) {
        item_pickup_spawn_amount(0, -50, -200, PICKUP_ROUNDS,
                                 GRAVEOLVER_CAPACITY);
    }

    /* East Hall: three ceiling spiders — two spread along the main
       east-west hall and one in the south offshoot room, behind the
       connector's fat door.

       -520 is the ceiling east_hall_init hands to collision_set_ceiling_y,
       which is a FLAT room-wide value, so spider_add_at with the number
       stated here places them exactly where the collision probe used to
       (the offshoot's drawn ceiling is -517, close enough not to warrant a
       per-point value). Authoring it is what lets a save rebuild this room
       without its geometry loaded — keep the two in step if the room's
       ceiling ever moves. */
    if (area == STATE_EAST_HALL) {
        spider_add_at(2132,  354, -520, STATE_EAST_HALL); /* east end of hall */
        spider_add_at(1127,  252, -520, STATE_EAST_HALL); /* above connector  */
        spider_add_at( 598, -540, -520, STATE_EAST_HALL); /* south offshoot   */
    }

    /* Library: three ceiling spiders spread across the reading room — one
       mid-floor between the two bookcase dividers, one in the far south-west
       corner past them, and one at the south-east end. All three sit in the
       room proper (z < -349), so they take its -730 ceiling rather than the
       entrance vestibule's -500 — and -730 is exactly what library_init
       hands to collision_set_ceiling_y, so stating it here reproduces the
       old probe. See the East Hall note above on why it is authored. */
    if (area == STATE_LIBRARY) {
        spider_add_at( -909, -1249, -730, STATE_LIBRARY); /* between bookcases */
        spider_add_at(-1531, -1784, -730, STATE_LIBRARY); /* south-west corner */
        spider_add_at(   -9, -1832, -730, STATE_LIBRARY); /* south-east end    */

        /* One zombie in the northern strip, between the entrance and the
           first bookcase divider — the y=-149 body reference every other
           y=0-floor room uses; apply_zombie_height settles it onto the
           floorboards. */
        zombie_add(-839, -149, -621);

        /* Flame Rounds, six of them (one full cylinder), on the floor
           between the bookcases — directly under the first spider. Stated
           explicitly rather than left to the ROUNDS_PER_PICKUP default so
           the count survives any retune of that constant. y=-50 matches the
           master bedroom's floor-level pickup: item_pickup_spawn raises the
           anchor 50, putting the sprite just above this room's y=0 boards. */
        item_pickup_spawn_amount(-909, -50, -1249, PICKUP_FLAME_ROUNDS,
                                 GRAVEOLVER_CAPACITY);
    }

    /* Library Destroyed: SEEDED WITH NOTHING, deliberately. It stands in the
       Library's place once FLAG_HADAD_TWO is set, and none of the four things
       above come with it — the three spiders, the zombie and the Flame Rounds
       are the Library's and stay tagged STATE_LIBRARY. The room has its own slot
       in room_areas[] precisely so that staying empty is a fact it remembers,
       rather than something inherited from whichever version was entered last.
       Nothing to write here; the `if` is left out rather than left empty. */

    /* East Stairwell: one full cylinder of Standard Rounds on the WEST
       landing's floor (the one you arrive on from the East Hall), out in
       open boards near the chain-link fence. Stated explicitly rather than
       left to the ROUNDS_PER_PICKUP default so the count survives any
       retune of that constant. y=-50 is the floor-level convention for a
       y=0 room: item_pickup_spawn adds IP_FLOAT_Y=50, putting the sprite
       just above the boards. The fence wall pushes the player back to
       x=-239, only 53 from this spot — well inside ITEM_PICKUP_RADIUS. */
    if (area == STATE_EAST_STAIRWELL) {
        item_pickup_spawn_amount(-186, -50, -7, PICKUP_ROUNDS,
                                 GRAVEOLVER_CAPACITY);

        /* Small medipac on the EAST landing (x>44), out in open boards.
           y=-149 is the same body reference the kitchen/conservatory
           medipacs use; sml_med_spawn adds SML_MED_FLOAT_Y=50, floating it
           just above this room's y=0 floor. */
        sml_med_spawn(289, -149, -139);
    }

    /* Attic Stairwell: the Piano Key and the Blue Key Stone, side by side in
       the MIDDLE of the counter top in the west room. Both are flag items —
       puzzle inputs with nothing consuming them yet — so the amount is
       irrelevant; the amount form is used anyway so the ROUNDS_PER_PICKUP
       default never applies.

       The counter is the con_tile block with footprint x[-2420,-2229]
       z[-543,-7], top surface y=-117. x=-2324 is the middle of that top face
       in X, and the two z values straddle its middle (-275) by 80 either way,
       so the pair reads as centred on the stone rather than perched on a lip.
       item_pickup_spawn subtracts IP_FLOAT_Y=50, so each sprite hovers just
       above the top face, 22 below the standing eye (-189) — well inside
       ITEM_PICKUP_HEIGHT. The 160 Z gap clears the sprites' IP_WORLD_HALF=70
       so they read as two objects side by side.

       They no longer have to be nudged toward the player to be reachable:
       each carries its own 320 collect range (the last argument). The counter
       is collided as a PROP (radius 75, see attic_stairwell_altar_collide),
       so the nearest the player can stand on its east side is x=-2154 — 170
       in X from the sprites, leaving 150 of Z slack inside the 320. Walking
       along the east face level with either one takes it. The default
       ITEM_PICKUP_RADIUS (200) would NOT reach the middle of the counter, so
       do not drop that range without moving these back toward the east lip. */
    if (area == STATE_ATTIC_STAIRWELL) {
        item_pickup_spawn_range(-2324, -117, -355, PICKUP_PIANO_KEY,      1, 320);
        item_pickup_spawn_range(-2324, -117, -195, PICKUP_BLUE_KEY_STONE, 1, 320);
    }

    /* Garden Stairs: two boxes of rounds on the MIDDLE WEST landing (floor
       y=-600), the one you reach after two flights down. Both hug the
       shaft's west wall (x=-2140) at x=-1867, one toward each end of the
       landing, so they read as a pair without overlapping.

       y=-650 is the floor-level convention: item_pickup_spawn subtracts
       IP_FLOAT_Y=50, centring each sprite at -700 — 89 above the standing
       eye of -789 on this landing, well inside ITEM_PICKUP_HEIGHT (150) and
       far outside it from the landings 600 above and below.

       Reach: the room's wide GS_WALL_RADIUS (260) stops the player at
       x=-1880, only 13 from these, so both stay inside ITEM_PICKUP_RADIUS.
       Widen that standoff and they go out of reach. One full cylinder each,
       stated explicitly so a retune of ROUNDS_PER_PICKUP cannot change it. */
    if (area == STATE_GARDEN_STAIRS) {
        item_pickup_spawn_amount(-1867, -650, 1430, PICKUP_ROUNDS,
                                 GRAVEOLVER_CAPACITY);
        item_pickup_spawn_amount(-1867, -650, 1991, PICKUP_FLAME_ROUNDS,
                                 GRAVEOLVER_CAPACITY);

        /* Small medipac at the BOTTOM of the shaft — same west wall and z
           as the Standard Rounds above, but on the y=0 landing two flights
           further down, so the two never compete for a pickup. y=-149 is
           the body reference every y=0-floor room uses; sml_med_spawn
           lowers it 50, floating it just above the boards. */
        sml_med_spawn(-1867, -149, 1430);
    }

    if (area == STATE_2F_HALL) {
        /* One guarding the reception exit door (east wall), one standing in
           front of the trick drawers in the west room. */
        zombie_add(-50,   -149, -320);
        zombie_add(-3299, -149, -1120);
    }

    /* Garden Courtyard: the Rabisu, the game's first boss, hovering in the
       dead centre of the garden.

       (-290, 0) is the mesh's own centre — the courtyard spans x[-2580,2000]
       and z[-2000,2000], so the midpoint is west of the origin, not on it.
       That point falls inside the sunken lawn zone (x[-1722,1142],
       z[-857,2000]), whose surface is y=900; rabisu_add hovers the model's
       underside RBS_HOVER (1 m) above that, at y=800.

       900 is the floor SURFACE, exactly as garden_courtyard_floor_zones_init
       states it. Do NOT pre-subtract GROUND_FLOOR_Y — that constant turns a
       surface into a STANDING anchor and has no business in a hover height
       (see mistake 2 in tools/ADDING_AN_ENEMY.txt). */
    if (area == STATE_GARDEN_COURTYARD) {
        rabisu_add(-290, 900, 0, STATE_GARDEN_COURTYARD);

        /* Two small medipacs for the boss fight, one on the west perimeter
           walk and one on the east, so whichever side the sweep drives the
           player to there is a heal within reach.

           Both sit on the RAISED WALK, not the lawn: x=-2229 is west of the
           -1722 lip and x=1654 is east of the +1142 one, which puts them in
           the y=800 zones (garden_courtyard_floor_zones_init). Hence 651,
           not the 751 a lawn placement would take — y=800 floor minus the
           149 body reference every other sml_med_spawn call passes, which
           spawn then lowers 50 to float them just above the paving. */
        sml_med_spawn(-2229, 651, 1442);
        sml_med_spawn( 1654, 651, 1475);
    }

    /* Fountain Square seeds NOTHING — no enemies, no pickups. That is not an
       oversight to be quietly corrected: it is what pays for the gate sound.
       SFX_GATE lives in the BOSS bank (there is no resident or house-bank room
       for it), so this room runs with the nine SND_BANK_HOUSE monster effects
       evicted, exactly as the Garden Courtyard does. Anything with a voice
       placed here would be silent. See src/sound.h before adding to this. */

    /* Outside Catacombs: ONE Mushroom Head, pacing the WESTERLY ROOM —
       x[-4396,-2498] z[-1449,1424], the big walled space off the west side of
       the map. It is reached through the one gap in its east wall, the
       z[-285,285] doorway at x=-2498 (collision walls 7 and 13 stop either side
       of it), by way of the corridor that runs west out of the central chamber.

       The patrol is a straight north-south run along the room's west wall:
           A  (-4039, -1055)      B  (-4039,  871)
       x=-4039 stands 357 clear of the west wall at -4396, and the two ends are
       394 and 553 clear of the south and north walls, so the whole leg is open
       floor and nothing on it is inside MSH_BODY_RADIUS of anything.

       That line runs BROADSIDE to the doorway, which is what makes the new
       three-part wake worth having: a player coming through at z~0 arrives
       square in the middle of the run, and whether they are seen depends on
       which way the mushroom happens to be walking when they do.

       y is the STANDING ANCHOR over this room's flat y=0 ground, -149 — the
       same value the rafflesias and every other y=0-floor placement here use.
       AUTHORED rather than probed, because world_seed_room runs for rooms whose
       geometry is not loaded.

       >>> THIS ROOM USED TO HAVE TO STAY EMPTY, AND NO LONGER DOES. <<< The
       note that stood here said so because the room was then on SND_BANK_BOSS
       purely to reach SFX_GATE, with every monster effect evicted. It is on
       SND_BANK_GARDEN now (main.c's STATE_LOADING), which is where SFX_HISS
       lives — so the scream sounds, and so do the effects the mushroom borrows:
       SFX_TNTCL_DIE for its death (garden bank) and SFX_AXEHIT / SFX_HURT
       (resident). Check any FURTHER placement against src/sound.h the same way;
       the nine house-bank effects are still evicted here. */
    if (area == STATE_OUTSIDE_CATACOMBS) {
        mushroom_add(-4039, -1055,   /* A: south end of the west wall run */
                     -4039,   871,   /* B: north end of it                */
                     -149, STATE_OUTSIDE_CATACOMBS);

        /* A small medipac and four Flame Rounds out on the SOUTH-EAST LAWN,
           the pocket east of the avenue between the south hedge and the
           z=1406 one. Both sit on the same north-south line 347 and 329 clear
           of the east perimeter (wall 38, x=4399), and 2100 apart in z, so
           they are two separate detours off the avenue rather than one pile:
           the medipac at the south end near the gate, the rounds at the north
           end where the lawn meets wall 9.

           Nothing else is placed in this half of the room — the mushroom above
           patrols the WESTERLY room — so neither pickup is contested.

           y: this room's ground is flat at y=0 throughout. -149 is the body
           reference every sml_med_spawn call passes (spawn floats it above the
           boards from there), and -50 is the matching floor-level value for
           item_pickup_spawn, which adds IP_FLOAT_Y=50. Both AUTHORED, not
           probed: world_seed_room runs for rooms whose geometry is not loaded.

           The count is stated explicitly rather than left to
           ROUNDS_PER_PICKUP, so a retune of that constant cannot silently
           change the four rounds asked for here. */
        sml_med_spawn(4052, -149, -1062);
        item_pickup_spawn_amount(4070, -50, 1042, PICKUP_FLAME_ROUNDS, 4);
    }

    /* Maze One: TWO Mushroom Heads, on the two patrol lines the design asked
       for. Both are legal walks, checked the way the Catacombs' one was —
       sampling each line every 20 units against maze_one_mesh_collision.c:

         A (  668, 3942) -> B (6765, 3942)   the full-width northern run, 6097
             long, outside the maze's north hedge. Tightest clearance anywhere
             on it is 242 (against the x[4800,6900] z=3700 run), so the whole
             leg clears MSH_BODY_RADIUS (90) nearly threefold and even the
             player's own 195 wall radius. This one is the long patrol: at
             MSH_WALK_SPEED it takes about 17 s a leg, and it runs BROADSIDE to
             most of the maze's northern exits, so which way it happens to be
             facing decides whether a player stepping out is noticed (see the
             three-part wake in mushroom.h).
         A ( 3825,  418) -> B (5279,  418)   a short 1454-long east-west leg
             inside the south-east of the maze, in a pocket 325 to 682 clear of
             the hedges either side.

       Neither line comes within MSH_SEP_RADIUS of the other or of any flower,
       and both are inside the region reachable from the gate.

       y is the STANDING ANCHOR over this room's flat y=0 ground, -149, the same
       value the rafflesias here take. AUTHORED, not probed — world_seed_room
       runs for rooms whose geometry is not resident.

       Sound: this room is on SND_BANK_GARDEN (main.c's STATE_LOADING), so
       SFX_HISS is loaded and the scream sounds, as do SFX_TNTCL_DIE for the
       death and the resident SFX_AXEHIT / SFX_HURT. */
    if (area == STATE_MAZE_ONE) {
        mushroom_add( 668, 3942, 6765, 3942, -149, STATE_MAZE_ONE);
        mushroom_add(3825,  418, 5279,  418, -149, STATE_MAZE_ONE);

        /* THE BIRD CAGE'S HATCH KEY. It hangs inside the wire cage over the
           south-east pocket — see src/birdcage.h for where the cage is and
           src/birdcage.c for the examine prompt under it.

           >>> THE RADIUS IS 1 SO IT CANNOT BE COLLECTED, AND THAT IS THE
           POINT. <<< item_pickups_update takes a pickup when the Manhattan X/Z
           distance is STRICTLY LESS than its reach, so a reach of 1 needs the
           camera on the cage's exact unit square — and the vertical test would
           still reject it, because the key sits 371 above the standing eye and
           ITEM_PICKUP_HEIGHT is 150. Either gate alone is enough; both together
           mean no amount of walking about under the cage picks it up. The key
           is there to be SEEN and refused, which is what the prompt's first
           line says.

           Deliberately a live pickup rather than a decorative sprite: when the
           puzzle is eventually resolved the answer is to widen this reach (or
           move the pickup), and every other thing a collectible needs — the
           sprite, the bob, the fog, the pickup log line, the per-room taken bit
           in WorldState.items_gone — is then already wired.

           y is BIRDCAGE_MID_Y + IP_FLOAT_Y: item_pickup_spawn_range subtracts
           IP_FLOAT_Y = 50 from whatever it is passed, so passing mid + 50 lands
           the sprite halfway up the inside of the cage. Amount 1 — one hatch,
           one key. AUTHORED, not probed; world_seed_room runs for rooms whose
           geometry is not resident. */
        int bck = item_pickup_spawn_range(BIRDCAGE_X, BIRDCAGE_MID_Y + 50,
                                          BIRDCAGE_Z, PICKUP_HATCH_KEY, 1, 1);
        /* BOTH DISPLAY OVERRIDES, because a pickup shut inside a prop needs
           both halves of "inside" to be true on screen.

           45 (a 90-unit sprite) fits the cage's 110 x 134 x 166 interior with
           room to spare, where the default 70 makes a 140-unit sprite WIDER
           than the cage — which is what read as the key sitting on top of it
           rather than in it.

           ITEM_PICKUP_ROOM_BIAS puts the sprite on the same depth footing as
           the room mesh, so the cage's near bars sort in FRONT of the key
           instead of 40 slots behind it. The chain texture is see-through
           where its PNG had alpha, so the result is a key seen through wire
           rather than a key pasted over it. */
        item_pickup_set_display(bck, 45, ITEM_PICKUP_ROOM_BIAS);

        /* A small medipac in the CENTRAL POCKET, the stub off the middle of the
           maze bounded east by the long x=4800 hedge (collision wall 56,
           z[1300,3700]), south by the z=1300 run (wall 54) and west by the
           x=4198 / z=1901 corner (walls 62 and 63). Clearance is 226 to the
           nearest of them, so the pocket is comfortably wider than the player's
           195 push radius and this is standing floor, not a corner they have to
           scrape into. Checked reachable by flooding the collision walls at the
           195 radius out from the west gate spawn.

           It is the maze's only supply and it is deliberately NOT on a route:
           the through-lines between the three gates all run past this stub
           rather than into it, so it costs a detour. Nothing contests it — the
           long northern patrol is at z=3942 and the short south-eastern one at
           z=418, both far outside MSH_ALERT_RADIUS of here, the nearest
           rafflesia is (4651,3400) 1763 away, and the bird cage is 1090 south-
           west at (3730,780).

           y: this maze's floor is flat at y=0 throughout (all twenty-seven
           collision floor planes agree), so -149 is the body reference every
           sml_med_spawn call passes — spawn adds SML_MED_FLOAT_Y=50 to float it
           above the grass from there. AUTHORED, not probed: world_seed_room
           runs for rooms whose geometry is not resident. */
        sml_med_spawn(4574, -149, 1639);
    }

    /* Maze Two: ONE Mushroom Head on the southern lane, and ONE Living Statue
       on the plinth — and the statue is a LIVING one. Its three
       poison_flower_base beds are planted now too, by rafflesia.c rather than
       here (the flowers are authored in rafflesias_init with the Catacombs' and
       Maze One's, because they have no WorldState section to seed).

       The mushroom's patrol is the length of the southern lane, the z[202,802]
       run (collision FLOOR 11) the player enters the room along:
           A  (1613, 530)      B  (5691, 517)
       4078 long — this room's answer to Maze One's long northern run, about
       11 s a leg at MSH_WALK_SPEED. Sampled every 20 units against
       maze_two_mesh_collision.c the tightest clearance anywhere on it is 273,
       at (1995, 529): three times MSH_BODY_RADIUS (90) and clear of the
       player's own 195 push radius, so the whole leg is open floor. Both
       endpoints are inside the region reachable from the south gate.

       It runs BROADSIDE to every opening off the lane, which is the point: the
       player arrives at the gate (-1300, 220) with the mushroom somewhere on a
       4078-unit line, and whether they are noticed depends on which way it is
       walking (see the three-part wake in mushroom.h). MSH_ALERT_RADIUS (1400)
       is well inside this room's 2500 fog-far (MT_FOG_FAR), so it never wakes
       to a player it cannot see.

       Nothing on the line is inside MSH_SEP_RADIUS of anything: the nearest
       flower is the doorway one at (3700, 901), 378 off the line, and the
       statue's plinth at (685, 2330) is far north of it.

       y is the STANDING ANCHOR over this room's flat y=0 ground, -149, the same
       value the rafflesias here take. AUTHORED, not probed — world_seed_room
       runs for rooms whose geometry is not resident.

       Sound: this room is on SND_BANK_GARDEN (main.c's STATE_LOADING), so
       SFX_HISS sounds for the scream, as do SFX_TNTCL_DIE for the death and the
       resident SFX_AXEHIT / SFX_HURT.

       >>> THIS IS THE FOURTH MUSHROOM. <<< MAX_MUSHROOMS is a WHOLE-GAME
       budget and is now 5 (one in the Catacombs, two in Maze One, this one and
       the Keystone Maze's), and mushroom_add drops silently once it is full —
       raise MAX_MUSHROOMS (and check it against WD_MAX_MUSHROOMS, 8) before
       placing a sixth.

       The plinth is x[593,777] z[2238,2422], 131 tall (maze_two.h), so its
       centre is (685, 2330) and its top face is at mesh y = -131. A statue's
       `y` is the STANDING ANCHOR and its feet are at y + 150, so the anchor is
       -131 - 150 = -281 and the body runs from -453 (top) to -131 (feet, flush
       with the plinth). AUTHORED, not probed — world_seed_room runs for rooms
       whose geometry is not resident, and lst_floor_anchor is only consulted on
       a teleport, which is the first moment the statue leaves the plinth.

       The anchor did NOT change when the body was cut to 128 x 322: the feet
       sit at y + 150 whatever the half-height is (LST_Y_OFFSET absorbs it), so
       the plinth placement is independent of the statue's size.

       >>> AT THIS SIZE THE HEAD DOES NOT CLEAR THE HEDGES. <<< They are 500
       tall and its crown reaches -453, so it is 47 short and cannot be spotted
       over the maze — it has to be found by walking into its alcove, which is a
       dead end behind two hedge runs (collision walls 5 and 6, whose normals
       both face away from the plinth; that is also why the player can walk into
       the plinth's footprint at all). At the original 460 it stood 91 proud.
       See LST_HALF_H if that trade wants revisiting.

       The 1 in the fourth argument is what makes it come alive. Pass 0 and the
       same call places ordinary masonry: solid, drawn, permanently inert. That
       is the provision for mixing real ones in with fakes — see living_statue.h.

       Sound: this room is on SND_BANK_GARDEN (main.c's STATE_LOADING), so
       SFX_RUMBLE is loaded and the teleport and the death both sound, as does
       the resident SFX_AXEHIT / SFX_HURT. */
    if (area == STATE_MAZE_TWO) {
        mushroom_add(1613, 530,      /* A: west end of the southern lane */
                     5691, 517,      /* B: east end of the same lane     */
                     -149, STATE_MAZE_TWO);
        living_statue_add(685, 2330, -281, 1, STATE_MAZE_TWO);

        /* TWO caches of ammunition, one at each far end of the room, so that
           neither is on the way to the other and the south lane's mushroom
           stands between them.

           FOUR FLAME ROUNDS in the north-west pocket, the strip between the
           x=810 hedge (collision wall 46, z[2445,4599]) and the room's north
           perimeter at z=4599 (wall 44), with the x=210 / z=3999 corner (walls
           3 and 4) closing it to the south-west. 327 clear of the nearest, so
           it is open floor. This is the deepest corner of the maze from the
           south gate and the flame rounds are the scarcer type — a real detour
           for the better ammunition.

           SIX STANDARD ROUNDS in the south-east alcove, the 600-wide dead-end
           corridor between the x=5400 and x=6000 hedges (walls 38 and 42)
           capped at its north end by z=2000 (wall 41). 257 clear. Its mouth
           opens onto the southern lane at z=802, which is the mushroom's own
           patrol line — so this one is cheap to reach but has to be taken with
           the mushroom somewhere on a 4078-unit walk past the entrance.

           Neither is near anything else: the statue's plinth is at (685,2330),
           the mushroom's lane is z~520, and the closest rafflesia to either is
           (3700,901), 2150 from the standard rounds. Both were flood-checked
           reachable from the south gate spawn at the player's 195 wall radius.

           y: this maze is flat at y=0 like Maze One next door, so -50 is the
           floor-level value for item_pickup_spawn_amount, which adds
           IP_FLOAT_Y=50 to hover the sprite just above the grass. AUTHORED, not
           probed — world_seed_room runs for rooms whose geometry is not
           resident.

           Both counts are stated explicitly rather than left to
           ROUNDS_PER_PICKUP, so a retune of that constant cannot silently
           change the quantities asked for here. */
        item_pickup_spawn_amount( 483, -50, 4239, PICKUP_FLAME_ROUNDS, 4);
        item_pickup_spawn_amount(5743, -50, 1583, PICKUP_ROUNDS,       6);
    }

    /* Reception: HADAD, the ceiling drop. Placed on his APPEARANCE POINT — in
       the ceiling in front of the second level's north-west door, feet on the
       -1200 plane — because HAD_ROLE_RECEPTION seeds in HAD_ABSENT and that is
       where his director puts him back. Nothing is in the room until
       src/reception_hadad.c begins him, and unlike the other three scripted
       roles he has no self-trigger at all: the gate is FLAG_HADAD_TWO with
       FLAG_RECEPTION_HADAD clear and the trigger is a place on a balcony, and
       neither is a property of this enemy. See THE RECEPTION ENCOUNTER in
       src/hadad.h.

       AUTHORED like the other three and for the same reason: world_seed_room
       runs for rooms whose geometry is not resident, so no floor may be probed
       here — and this placement is not on a floor at all.

       >>> THIS PLACEMENT MUST STAY ABOVE THE OTHER THREE. <<< The save's
       hadads_state indexes instances in the order the room walk in
       world_load_delta() rebuilds them, which is room_areas[] order —
       Reception (2), Rear Gate (18), West Corridor (19), Library Destroyed
       (20). Reception is the EARLIEST of the four, so it goes first, and
       inserting it is what shifted every existing save's bits by one pair and
       forced the SAVE_VERSION bump to 16 (savegame.h).

       Sound: this room takes the default SND_BANK_HOUSE (main.c's
       STATE_LOADING) and SFX_RUMBLE has a house copy, so his arrival sounds —
       and so does the entry quake, which needs the same clip's four alias
       voices (quake.h: HOUSE ROOMS ONLY). The room enters SILENT once it is
       sealed (main.c's re-derive block), so the stalker track update_hadads
       brings up is the only music it has. */
    if (area == STATE_RECEPTION) {
        hadad_add(HAD_RC_CEIL_X, HAD_RC_CEIL_Z, HAD_RC_CEIL_ANCHOR,
                  STATE_RECEPTION, HAD_ROLE_RECEPTION);
    }

    /* Rear Gate: HADAD, on the plinth in the middle of the lawn — the statue the
       block's own inscription is a memorial to (rear_gate.c's plinth text reads
       "In memoriam of Hadad, a great hero").

       The plinth is x[-300,300] z[2500,3100] and 200 tall (collision walls 2 and
       34-36 box it), so its centre is (0, 2800) and its top face is at mesh
       y=-200. A Hadad's `y` is the STANDING ANCHOR and his feet are at y + 150,
       so the anchor is -350 and the body runs from -800 (crown) to -200 (feet,
       flush with the stone). The anchor is independent of his HEIGHT — the
       invariant HAD_Y_OFFSET + HAD_HALF_H == 150 absorbs that — so halving him
       did not move this line. AUTHORED, not probed — world_seed_room
       runs for rooms whose geometry is not resident, and had_floor_anchor is
       only consulted when he TELEPORTS, which is the first moment he leaves the
       plinth.

       >>> THIS IS THE ONLY PLACEMENT HE EVER GETS, IN ANY FLAG STATE. <<< Where
       he actually stands on a given visit is decided by hadads_rest() out of
       FLAG_HADAD_ONE/TWO, and by update_hadads on a FIRST visit where rest has
       never run. Seeding him anywhere but the plinth would make a save rebuild
       disagree with a fresh walk-in.

       At 600 tall his crown clears the room's 500-tall perimeter hedge by 300,
       so unlike Maze Two's Living Statue he is visible from the moment the
       player steps in through the east gate. He is well inside the drawn ceiling
       everywhere he goes: the hedge line is -500 but the south brick wall is
       drawn to -1500, and at the top of the ramp his crown reaches only -640.

       Sound: this room is on SND_BANK_GARDEN (main.c's STATE_LOADING), so
       SFX_RUMBLE sounds here, as do the resident SFX_AXEHIT / SFX_HURT / SFX_DIE.
       His music is CD-DA and needs no bank at all.

       The room holds nothing else. It is on the garden bank, so a rafflesia, a
       mushroom head or a living statue could still be dropped in — rear_gate_draw
       hands every one of those renderers this room's texture window already. */
    if (area == STATE_REAR_GATE) {
        /* THE HATCH KEY THE DRAIN WASHED DOWN HERE, and this is the REBUILD
           path, not the placement one. The key is not a reward this room hands
           out: it started in Maze One's bird cage, and the Valve Puzzle's chain
           dropped it into the drain and its water carried it to the far end of
           the channel (src/valve_puzzle.h). The moment it arrives, the player is
           standing in another room entirely, so it cannot be added live — it is
           spawned by valve_puzzle_apply_flags() on the first entry to this room
           after the wash, and FLAG_DRAIN_KEY_PLACED records that that has
           happened.

           >>> WHICH IS WHY THIS TESTS _PLACED AND NOT _BIRDCAGE_WASHED. <<< This
           line runs on a save rebuild, when the room's WorldDelta already
           carries an items_gone bit describing whether the key was collected.
           Keyed off the wash it could seed a key the live path had not yet
           placed, and the bit would then describe a pickup that never existed.

           It is this room's ONLY pickup on either path, so it takes slot 0 both
           ways and items_gone stays keyed to the same thing. The coordinates are
           VP_DRAIN_KEY_* so the two placements cannot drift apart. AUTHORED, not
           probed — world_seed_room runs for rooms whose geometry is not
           resident. */
        if (game_flag(FLAG_DRAIN_KEY_PLACED))
            item_pickup_spawn_amount(VP_DRAIN_KEY_X, VP_DRAIN_KEY_Y,
                                     VP_DRAIN_KEY_Z, PICKUP_HATCH_KEY, 1);

        hadad_add(HAD_PLINTH_X, HAD_PLINTH_Z, HAD_PLINTH_ANCHOR,
                  STATE_REAR_GATE, HAD_ROLE_PLINTH);
    }

    /* West Corridor: a SECOND HADAD, the corner ambush. Placed in front of the
       north double door, which is where he APPEARS — HAD_ROLE_WEST_CORR seeds
       in HAD_ABSENT, so nothing is in the room until the player walks into the
       corner where the corridor turns, and the whole gate is FLAG_HADAD_ONE set
       with FLAG_HADAD_THREE clear. See THE WEST CORRIDOR AMBUSH in src/hadad.h.

       AUTHORED like the plinth and for the same reason: world_seed_room runs
       for rooms whose geometry is not resident, so no floor may be probed here.
       This room's single floor plane is y=0 and HAD_WC_ANCHOR is the standing
       anchor for it.

       >>> THIS PLACEMENT MUST STAY BELOW THE REAR GATE'S. <<< The save's
       hadads_state indexes instances in the order the room walk in
       world_load_delta() rebuilds them, which is room_areas[] order —
       Reception (2), Rear Gate (18), then West Corridor (19). Seeding this one
       earlier would make a loaded save's `dead`/`spent` bits belong to the
       wrong Hadad.

       Sound: this room takes the default SND_BANK_HOUSE (main.c's
       STATE_LOADING) and SFX_RUMBLE has a house copy, so his arrival sounds.
       The room's own cdaudio_stop() on entry is its baseline, not its whole
       story — update_hadads brings the stalker track up over it. */
    if (area == STATE_WEST_CORRIDOR) {
        hadad_add(HAD_WC_START_X, HAD_WC_START_Z, HAD_WC_ANCHOR,
                  STATE_WEST_CORRIDOR, HAD_ROLE_WEST_CORR);
        /* THE SAME ROOM'S SECOND ENCOUNTER: the RETURN, which is the ambush
           above walked the other way round once FLAG_HADAD_TWO is set. Placed
           on ITS appearance point, which is the ambush's STOP point in front of
           the east single door — HAD_ROLE_WEST_CORR_RET seeds in HAD_ABSENT
           like every other scripted role, so nothing is in the room until the
           same corner is entered, and the two gates are mutually exclusive
           (hadad.c's HAD_ABSENT branch) so only one of the pair can ever answer
           that trigger. See THE WEST CORRIDOR RETURN in src/hadad.h.

           >>> IT MUST STAY IMMEDIATELY BELOW THE AMBUSH. <<< canonical_index()
           ranks whole rooms first and then SEED ORDER WITHIN a room, so these
           two share room 19 and are told apart by nothing except the order of
           these two calls. Swap them and a loaded save's dead bits change
           hands.

           A SEPARATE INSTANCE rather than a second script on the ambush's,
           because `dead` is per instance and saved: a player who spent a
           hundred crucifaxe swings killing the first Hadad would otherwise
           never meet this one. It is the fifth placement in the game, which is
           what widened hadads_state to a uint16_t (world.h) and bumped
           SAVE_VERSION to 17 (savegame.h). */
        hadad_add(HAD_WC_END_X, HAD_WC_END_Z, HAD_WC_ANCHOR,
                  STATE_WEST_CORRIDOR, HAD_ROLE_WEST_CORR_RET);
    }

    /* West Corridor: two boxes of Standard Rounds down the long north-south
       leg, one cylinder each. Both sit on FLOOR 2 of
       west_corridor_mesh_collision.c (x[-2044,-6] z[398,1986]) at x=-833,
       roughly mid-width between that leg's two side walls (-2044 and -6), so
       neither is against a wall the player is pushed off. The 379 of Z between
       them clears the sprites' IP_WORLD_HALF=70 several times over, so they
       read as two separate boxes passed one after the other rather than a pile.

       y=-50 is the floor-level convention for a y=0 room — every floor plane in
       here is y=0 (the room's multi_level is 0) and item_pickup_spawn adds
       IP_FLOAT_Y=50, putting each sprite just above the boards.

       Six each, stated explicitly with the _amount form so a retune of
       ROUNDS_PER_PICKUP cannot silently change the specified quantity. */
    if (area == STATE_WEST_CORRIDOR) {
        item_pickup_spawn_amount(-833, -50,  997, PICKUP_ROUNDS,
                                 GRAVEOLVER_CAPACITY);
        item_pickup_spawn_amount(-833, -50, 1376, PICKUP_ROUNDS,
                                 GRAVEOLVER_CAPACITY);
    }

    /* Library Destroyed: a THIRD HADAD, the U-shaped chase. Placed at the east
       end of the west spur, which is where he APPEARS — HAD_ROLE_LIBRARY seeds
       in HAD_ABSENT, so the room is empty until the player reaches its
       north-west corner. It needs no flag test of its own: this room only
       exists at all while FLAG_HADAD_TWO is set. See THE LIBRARY DESTROYED
       ENCOUNTER in src/hadad.h, and src/hadad_library.c for the escape.

       AUTHORED like the other two and for the same reason: world_seed_room runs
       for rooms whose geometry is not resident, so no floor may be probed here.
       This room's single floor plane is y=0 and HAD_LD_ANCHOR is its anchor.

       >>> THIS PLACEMENT MUST STAY BELOW THE OTHER FOUR. <<< Same rule as the
       West Corridor's above: the save's hadads_state indexes instances in
       room_areas[] order — Reception (2), Rear Gate (18), West Corridor (19,
       TWICE) and Library Destroyed (20) — and this room is last in that table,
       so appending here is what keeps a loaded save's bits on the right Hadad.

       Sound: this room takes the default SND_BANK_HOUSE (main.c's
       STATE_LOADING) and SFX_RUMBLE has a house copy, so his arrival sounds.
       The room now enters in SILENCE (main.c's STATE_LOADING again), so the
       stalker track update_hadads brings up is the only music it ever has. */
    if (area == STATE_LIBRARY_DESTROYED) {
        hadad_add(HAD_LD_APPEAR_X, HAD_LD_APPEAR_Z, HAD_LD_ANCHOR,
                  STATE_LIBRARY_DESTROYED, HAD_ROLE_LIBRARY);
    }

    /* Keystone Maze: a MUSHROOM HEAD pacing the northern lane, and FIVE LIVING
       STATUES, one on each of the room's five SHORT plinths — of which only
       three ever come alive.

       ---- THE MUSHROOM ---------------------------------------------------
       A 1692-unit east-west patrol along z=5012, from (5398, 5012) at the east
       end to (3706, 5012) at the west, in the lane that runs across the top of
       the maze north of the court. The whole line is clear: no collision wall
       in "Keystone Maze mesh.smx" crosses it, and the nearest hedge face to any
       point on it is 288 away (at the east end) against the 195 the player is
       pushed out by — so neither end is a spot the mushroom can be shoved out
       of. Nothing else placed here is anywhere near it: the closest statue is
       the corridor one at (4985, -185), five thousand units south.

       MSH_ALERT_RADIUS (1400) is well inside this room's KM_FOG_FAR, so it
       never wakes to a player it cannot see, and the lane is long enough that
       which way it is walking decides whether it notices them at all (the
       three-part wake in mushroom.h).

       y is the STANDING ANCHOR over this room's single flat y=0 floor zone,
       -149 — the same value Maze One's and Maze Two's take. AUTHORED, not
       probed: world_seed_room runs for rooms whose geometry is not resident.

       >>> THIS IS THE FIFTH AND LAST MUSHROOM. <<< See the Maze Two placement
       above; MAX_MUSHROOMS is now 5.

       ---- THE STATUES ----------------------------------------------------
       Five plinths, and the mesh is what says which five: the SHORT (120-tall)
       ones. "Keystone Maze.smx" has ten plinth-textured blocks and they fall in
       two clean groups — five capped in plinth_diamond and 150-175 tall, which
       are the KEYSTONE PUZZLE's (keystone_plinths.h owns those and nothing may
       stand on them), and five plain `plinth` blocks 120 tall, which are these.
       Four are the court's corners and the fifth stands alone in the corridor
       inside the south-east corner:

         PLINTH             centre XZ      living?
         -----------------  -------------  --------------------------------
         court north-west   (1600, 3200)   0 — masonry
         court north-east   (3200, 3200)   1
         court south-west   (1600, 1600)   1
         court south-east   (3200, 1600)   0 — masonry
         corridor SE        (4985, -185)   1 — the one near the BLUE plinth

       The two `living` = 0 entries are ordinary stone forever (living_statue.h,
       THE DEAD ONES): solid and drawn, never armed, never damageable. They cost
       a slot in the global array like any other statue, which is what took
       MAX_LIVING_STATUES to 6.

       >>> "SOUTH-EAST" IS TWO DIFFERENT PLINTHS AND ONLY ONE OF THEM LIVES.
       <<< The court has a south-east corner at (3200, 1600) and it is masonry;
       the living one is the outlier at (4985, -185), which is the short plinth
       nearest the BLUE puzzle plinth at (4800, 1200) — 1385 south of it, down
       the corridor. They are told apart by nothing but this table, so do not
       "tidy" the two south-easts together.

       ANCHORS. Every one of these five blocks tops out at mesh y = -120 (all
       120 tall on a y=0 floor). A statue's `y` is the STANDING ANCHOR and its
       feet are at y + 150, so the anchor is -120 - 150 = -270 for all five, and
       the body runs from -442 (crown) to -120 (feet, flush with the cap). The
       anchor does not depend on LST_HALF_H — the LST_Y_OFFSET + LST_HALF_H ==
       150 invariant absorbs the body size. AUTHORED, not probed, for the usual
       reason; lst_floor_anchor is only consulted on a teleport, which is the
       first moment a statue leaves its plinth.

       >>> AT 322 TALL THE HEADS DO NOT CLEAR THE HEDGES. <<< They reach -442
       against 500-tall hedge runs, so none of these can be spotted over the
       maze — the court four are seen on walking into the court, and the
       corridor one on turning into its corridor. Same trade as Maze Two's.

       >>> THE CORRIDOR PLINTH HAS NO COLLISION. <<< keystone_maze.h records it:
       it stands on collision floor 10 in open corridor and "Keystone Maze mesh
       .smx" has no walls for it, so the player walks through the STONE. The
       statue on top is still solid in its own right (living_statues_collide),
       so what this reads as is a statue the player can walk up to but whose
       pedestal is a ghost. Add four faces for the block and regenerate the
       collision if that matters — it is a mesh bug, not a placement one.

       SEED ORDER IS LOAD-BEARING. living_statues_dead indexes instances by
       (room, then seed order within the room) — canonical_index() below — and
       this room is index 22, the LAST in room_areas[], so these five append
       after Maze Two's single statue and no existing save's bits move. That is
       why no SAVE_VERSION bump comes with them. Reorder these calls and a
       loaded save's deaths change hands.

       Sound: SND_BANK_GARDEN (main.c's STATE_LOADING keys this room to it), so
       SFX_HISS sounds for the mushroom's scream and SFX_RUMBLE for a statue's
       teleport and death, as do the resident SFX_AXEHIT / SFX_HURT. */
    /* THE GREENHOUSE: the Helluminator, alone in the middle of the WEST ANNEXE
       (x[-4400,-3200] z[-2600,-800], so its centre is (-3800,-1700)) — the room
       behind the vine curtain that the ten pipe buttons wind up.

       >>> IT IS SPAWNED ON THE FIRST VISIT, NOT WHEN THE PUZZLE IS SOLVED. <<<
       The annexe has exactly one way in and the curtain fills it, so an
       unsolved player cannot reach the sprite however long they stand there;
       putting it here rather than behind FLAG_GREENHOUSE_BUTTONS means the
       ORDINARY per-room pickup persistence is what remembers whether it has
       been taken, with no reward-catch-up branch of the kind the Keystone
       Maze needed (see FLAG_KEYSTONE_REWARD). It also means the player can see
       it through the greenery from the gap, which is the point.

       y = -50 is the floor-level convention for this room's y=0 floor:
       item_pickup_spawn adds IP_FLOAT_Y = 50, so the sprite hovers just above
       the boards. AUTHORED, not probed — world_seed_room runs for rooms whose
       geometry is not resident. */
    if (area == STATE_GREENHOUSE) {
        item_pickup_spawn(-3800, -50, -1700, PICKUP_HELLUMINATOR);

        /* A small medipac and six Standard Rounds in the SOUTH BAY, the
           room-height chamber at x[-2400,-500] z[-2700,-3900] reached through
           the 667-wide connector slot at x[-1766,-1099] in the z=-2600/-2700
           wall pair. Both stand on the same z=-2894 line, 194 clear of the
           bay's north wall (walls 35/36 at z=-2700) and 1327 apart in x, so
           they read as two finds in one room rather than a single cache: the
           medipac at x=-2090 in the WEST half, the rounds at x=-763 in the
           EAST, either side of the slot the player enters by.

           Clear of the beds: every waist-high bed wall in this room (walls
           0-11 and 15) sits at z >= -2000, i.e. entirely in the nave and the
           annexe, so nothing in the south bay is inside one. The bay is also
           where the fourth mushroom's patrol ends (-1424,-3336) once the room
           has flooded, which is the point of putting supplies in it.

           y: all FIVE of this room's floor planes are genuinely at y=0, so
           -149 is the body reference every sml_med_spawn call passes (spawn
           adds SML_MED_FLOAT_Y=50) and -50 the matching floor-level value for
           item_pickup_spawn_amount (which adds IP_FLOAT_Y=50). Both AUTHORED,
           not probed: world_seed_room runs for rooms whose geometry is not
           resident.

           The count is stated explicitly rather than left to
           ROUNDS_PER_PICKUP, so a retune of that constant cannot silently
           change the six rounds asked for here. */
        sml_med_spawn(-2090, -149, -2894);
        item_pickup_spawn_amount(-763, -50, -2894, PICKUP_ROUNDS, 6);
        carried_over(PICKUP_HELLUMINATOR, WEAPON_HELLUMINATOR);

        /* THE FLOOD'S FOUR MUSHROOM HEADS, and they are seeded ONLY once the
           room has flooded. Unlike the Helluminator above, these do not exist
           in an un-flooded Greenhouse at all — the player takes the Valve
           Handle off the standing pipe, the roof opens, and they come down out
           of it (src/greenhouse_flood.c, which calls mushroom_add itself on the
           frame that happens).

           >>> THIS BRANCH IS THE SAVE REBUILD, NOT THE EVENT. <<< world_load_delta
           empties the global mushroom array and replays world_seed_room for
           every visited room, so a save made after the flood has to put the
           four back here or they vanish on load. The flag is already restored
           by then — savegame_apply_pending sets game_flags before it stages the
           delta, precisely so seeds may read it.

           SEED ORDER IS LOAD-BEARING, as it is for the Keystone Maze's statues:
           mushrooms_dead indexes instances by (room in room_areas[] order, then
           seed order within the room). The Greenhouse is room 23, the LAST, so
           these four append after every existing mushroom and no older save's
           bits move — which is why widening mushrooms_dead to a uint16_t was the
           only change the field needed.

           The four patrols, all on the -149 standing anchor this room's flat
           y = 0 floor takes (authored, never probed — this runs for rooms whose
           geometry is not resident). Each was checked against the planting beds
           in greenhouse_mesh_collision.c: no leg crosses one, and the fourth
           runs down the 667-wide connector slot at x[-1766,-1099] from the nave
           into the south bay, which is the only route between them. */
        if (game_flag(FLAG_GREENHOUSE_FLOOD)) {
            /* The flowers and the vine curtains first. They are switched on
               rather than built, and this is the ONLY hook that runs after
               world_load_delta's rafflesias_reset()/vines_reset() — see the
               note on greenhouse_flood_seed. */
            greenhouse_flood_seed();

            mushroom_add( -221,  1018,   -221,  -467, -149, STATE_GREENHOUSE);
            mushroom_add(-2748,   874,  -1729,   120, -149, STATE_GREENHOUSE);
            mushroom_add( -424, -1114,  -2116, -1114, -149, STATE_GREENHOUSE);
            mushroom_add(-1424, -2232,  -1424, -3336, -149, STATE_GREENHOUSE);
        }
    }

    if (area == STATE_KEYSTONE_MAZE) {
        mushroom_add(5398, 5012,     /* A: east end of the northern lane */
                     3706, 5012,     /* B: west end of the same lane     */
                     -149, STATE_KEYSTONE_MAZE);

        living_statue_add(1600, 3200, -270, 0, STATE_KEYSTONE_MAZE);
        living_statue_add(3200, 3200, -270, 1, STATE_KEYSTONE_MAZE);
        living_statue_add(1600, 1600, -270, 1, STATE_KEYSTONE_MAZE);
        living_statue_add(3200, 1600, -270, 0, STATE_KEYSTONE_MAZE);
        living_statue_add(4985, -185, -270, 1, STATE_KEYSTONE_MAZE);
    }

    /* The Chain Room, which until now had NO seed branch at all and so fell
       through this function seeding nothing. It still holds no enemies — see
       main.c's update block, whose "the room is seeded empty" note is about
       those — but it does now hold one small medipac, and that is the reason
       this branch exists.

       It sits in the SOUTH-EAST CORNER of the yard, 243 in from the brick east
       wall (collision wall 8, x=1800 over z[-900,500]) and 330 north of the
       south hedge (wall 3, z=-900), just east of the mouth of the south neck
       that leads on into the Keystone Maze. Open gravel, well clear of the
       player's 195 push radius, and flood-checked reachable at that radius from
       the west gate spawn. Nothing else is near it: the standpipe boxed in by
       walls 13/14/15 is diagonally opposite at x[1683,1767] z[556,644], and the
       chains overhead at y=-700 are not collidable.

       Placed here on purpose. This yard is the last breath between Maze Two and
       the Keystone Maze — the first room in the garden that is not itself a
       maze — and the corner it is in is passed on the way to the south gate, so
       it tops the player up going INTO the statues rather than rewarding them
       for coming out.

       y: one flat plane at y=0 throughout (all three collision floor planes
       agree, which is why multi_level is 0), so -149 is the body reference
       every sml_med_spawn call passes and spawn adds SML_MED_FLOAT_Y=50 from
       there. AUTHORED, not probed: world_seed_room runs for rooms whose
       geometry is not resident. Note this is a FLOOR placement, so the y=-700
       caveat in chain_room.h — about anything HUNG in this room taking the
       brick wall's height rather than the -500 collision ceiling — does not
       apply. */
    if (area == STATE_CHAIN_ROOM) {
        sml_med_spawn(1557, -149, -570);
    }

    /* THE HATCH: a Living Statue on each of the yard's FOUR corner plinths, and
       all four of them are alive.

       THE PLINTHS ARE THE MESH'S, not a placement of ours. "The Hatch.smx" has
       four plinth-textured blocks 200 x 200 and 130 tall, one bitten out of each
       corner of the 3000 x 3000 lawn — x[2000,2200] and x[4400,4600] crossed
       with z[-1300,-1100] and z[1100,1300] (the_hatch.h, SET DRESSING) — so the
       centres below are the only four numbers this branch invents, and they are
       the blocks' own midpoints.

       ANCHORS. All four cap at mesh y = -130 on a y=0 lawn, verified against the
       .smx rather than assumed. A statue's `y` is the STANDING ANCHOR and its
       feet are at y + 150, so the anchor is -130 - 150 = -280 for all four and
       the body runs from -452 (crown) to -130 (feet, flush with the cap). Two
       units lower than the Keystone Maze's five, whose blocks are 120 tall.
       AUTHORED, not probed, for the usual reason — world_seed_room runs for
       rooms whose geometry is not resident — and lst_floor_anchor is only ever
       consulted on a teleport, which is the first moment one leaves its plinth.

       >>> ALL FOUR ARM, AND THE CORNER FENCES DO NOT STOP THAT. <<< Unlike the
       Keystone Maze's, these blocks are NOT reachable: the collision mesh fences
       the whole 400 x 400 corner square round each one (the_hatch.h, THE PROXY
       IS THE WHOLE CORNER), so the player is held out at the square's edge plus
       their own 195 push radius. That is nowhere near far enough to matter —
       from the closest standable lawn a corner-plinth centre is about 296 away
       against LST_ACTIVATE_RADIUS's 600, so simply walking the lawn past a
       corner arms the statue on it. Nothing else is needed to "come within
       range": arming is the enemy's own proximity test and it is one-way.

       >>> AND THE PIT CANNOT BE TELEPORTED INTO. <<< This room's single
       FLOOR_FLAT zone deliberately spans the hole at x(3000,4200) z(-300,300)
       (the_hatch.c), so lst_floor_anchor alone would happily place a statue in
       mid-air over the shaft. What refuses it is ls_pick_landing's second test:
       collision walls 20..23 fence the hole facing OUTWARD, so
       apply_flat_entity_collision moves any candidate point inside the rectangle
       and the landing is dropped. The same fences turn a walking statue back at
       the lip.

       SEED ORDER IS LOAD-BEARING, as it is for the Keystone Maze's five.
       living_statues_dead indexes instances by (room, then seed order within the
       room) through canonical_index(), and this room is 25 against the Keystone
       Maze's 22, so these four append at bits 6..9 behind Maze Two's one and the
       maze's five. The BIT WIDTH is what had to move, not the ordering — see the
       SAVE_VERSION 23 note in savegame.h.

       Sound: SND_BANK_GARDEN (main.c's STATE_LOADING keys this room to it), so
       SFX_RUMBLE reaches the teleports and the deaths. */
    if (area == STATE_THE_HATCH) {
        living_statue_add(2100, -1200, -280, 1, STATE_THE_HATCH);
        living_statue_add(2100,  1200, -280, 1, STATE_THE_HATCH);
        living_statue_add(4500, -1200, -280, 1, STATE_THE_HATCH);
        living_statue_add(4500,  1200, -280, 1, STATE_THE_HATCH);
    }

    /* Catacombs Entry: ONE small medipac, the first of Chapter 3's supplies
       (the rest are at the end of this function). It lies OUT ON THE OPEN FLOOR of the burial-niche hall,
       mid-way along it and all but on the line the inner door sits on (that
       door's centre is z=1402), so it is collected in passing on the walk east
       rather than being a detour — unlike the save point, which stays a corner
       errand up at (4606, 2106). Clear of everything: the hall spans
       x[1800,4800] z[502,2302], and the nearest prop is the oil dispenser, away
       in the south-east corner.

       Nothing contests it. There are no enemies down here at all yet, and when
       there are, the middle of the hall is where the player will want it.

       y: the hall floor is flat at 1240 (collision FLOOR 4), so 1091 is the
       floor less the 149 body reference every sml_med_spawn call passes — spawn
       adds SML_MED_FLOAT_Y=50 from there to float it above the flags, leaving
       the standing eye on this floor (1051) reading the documented 90 below it.
       AUTHORED, not probed: world_seed_room runs for rooms whose geometry is
       not resident. */
    if (area == STATE_CATACOMBS_ENTRY) {
        sml_med_spawn(3328, 1091, 1399);
    }

    /* THE UP DOWN MAZE: five crawlers, all on the LOWER maze's floor — the
       corridors between the ten stone blocks, walked at y=0 (up_down_maze.h).
       The upper maze, the block tops at y=-1000, is deliberately left empty:
       the hazard up there is the drop, and a 14-a-frame rusher on a walkway
       with no railing would make it the only hazard anyone ever met.

       FLOOR HEIGHT IS AUTHORED (0, the lower plane) rather than probed, so
       world_seed_room still works for a room whose geometry is not resident —
       which is what lets a save be rebuilt room by room. crawler_add_floor
       applies GROUND_FLOOR_Y itself.

       AND THE LOWER FLOOR IS THE ZONE LIST'S CATCH-ALL, which is why three of
       these five sit under a block top and still spawn downstairs: every block
       top is listed BEFORE the floor plane, and apply_ddog_height skips any
       zone whose surface is above the body (up_down_maze.c's note on the
       ordering). A crawler anchored at 0 - 149 is below every one of them.

       The five are spread over the whole footprint — one in each of the south,
       west, far north-east, east and central regions — so the maze is not
       cleared by learning one route. */
    if (area == STATE_UP_DOWN_MAZE) {
        crawler_add_floor(  -9, -1266, 0, STATE_UP_DOWN_MAZE); /* south-west leg   */
        crawler_add_floor( 554,    -9, 0, STATE_UP_DOWN_MAZE); /* under the west spur */
        crawler_add_floor(2449,  2994, 0, STATE_UP_DOWN_MAZE); /* far north-east   */
        crawler_add_floor(2948,   617, 0, STATE_UP_DOWN_MAZE); /* east corridor    */
        crawler_add_floor(2424,  1788, 0, STATE_UP_DOWN_MAZE); /* centre           */
    }

    /* THE TOMB: one Lumberer, walking the full length of the aisle between the
       middle and eastern columns of loculus blocks and back again.

       IT MAY GO ANYWHERE IN CHAPTER 3, and so may a crawler beside it. That was
       briefly not true: the lumberer's sheet first shipped over the crawler's
       VRAM pages, which made the two mutually exclusive. It has its own blocks
       now, borrowed from the front end — see src/lumberer.h and
       tools/VRAM_MAP_CATACOMBS.txt. The only budget left is MAX_LUMBERERS.

       THE PATROL, both points AUTHORED (world_seed_room runs for rooms whose
       geometry is not resident, which is what lets a save be rebuilt room by
       room — so nothing here may probe the mesh):

         A  (-1482, 3959)   the north end, 241 off the north wall
         B  (-1482,  349)   the south end, 349 off the south wall

       Both sit in the aisle at x = -1482, which is clear of every loculus block
       (they occupy x[-3600,-3000], x[-2400,-1800] and x[-1200,-600] — see
       src/tomb.h): 282 units from the nearest block face and 318 from the other,
       against the 100 LMB_BODY_RADIUS the wall pass holds it off by. So the
       whole 3610-unit leg is walkable and the steering never has to wall-follow
       on an undisturbed patrol.

       y: the chamber is one flat plane at TOMB_FLOOR_Y = 0, so the standing
       anchor is that less GROUND_FLOOR_Y (collision.h, 149) = -149 — written out
       rather than named because this file does not include collision.h, and it
       is the same -149 every zombie_add above passes. Standing there the body's
       top edge is at -519 against a vault drawn at -800 (lumberer.h does that
       arithmetic). */
    if (area == STATE_TOMB) {
        lumberer_add(-1482, 3959,          /* A: the north end of the aisle */
                     -1482,  349,          /* B: the south end              */
                     -149, STATE_TOMB);
    }

    /* THE PIT: two Lumberers, and they are an AMBUSH — seeded here like any
       other placement so their deaths stick and the save keys them, but STOWED
       on every entry (the_pit_after_world_enter) and brought in only when the
       bars have dropped at the bottom of the descent (src/the_pit.c, THE
       AMBUSH). They are never seen patrolling.

       POINT A IS WHERE EACH APPEARS, one either side of the bars across the
       north alcove (x[-130,730] at z~3270), on the pit's side of them:

         west  (-350, 3000)   342 off the west wall  (x=-692), 300 off the
                              north face (z=3300), 220 west of the bars' end
         east  ( 950, 3000)   342 off the east wall  (x=1292), 300 off the
                              north face, 220 east of the bars' other end

       all against the 100 LMB_BODY_RADIUS. Point B is 1000 south of A on the
       open pit floor; it matters only if a living one is ever rested
       (lumberers_rest) and re-stowed, which puts it back on A anyway.

       y: the pit floor is y=0, so the standing anchor is -149 as in the Tomb.

       >>> THE ORDER OF THESE TWO CALLS IS PART OF THE SAVE FORMAT. <<<
       canonical_index() ranks rooms, then seed order within a room. The Pit
       is room index 32, the LAST, so these two append after the Tomb's one and
       no existing save's bits move; swap them and a loaded save's deaths
       change hands between west and east. */
    if (area == STATE_THE_PIT) {
        lumberer_add(-350, 3000, -350, 2000, -149, STATE_THE_PIT);  /* west */
        lumberer_add( 950, 3000,  950, 2000, -149, STATE_THE_PIT);  /* east */

        /* ...and the SECOND WAVE: two Crawlers, stowed like the Lumberers and
           brought in when both of those are dead. They enter down the pit's
           banks on a scripted path (src/the_pit.c, THE WAVES) and these are
           where that path ENDS — on the pit floor at the foot of each bank,
           132 in from the side walls (x=-692 / 1292) against the 90
           CRW_BODY_RADIUS push. Floor surface y=0.

           THE ORDER IS BOTH THE SAVE FORMAT AND THE ENTRY PAIRING. West first:
           canonical_index() ranks seed order within the room, and
           pit_crawler_entry[] in the_pit.c pairs its k-th row with the k-th
           crawler seeded here. The Pit is room 32, the last, so these append
           after the Up Down Maze's five and no existing save's bits move. They
           are the 6th and 7th crawlers in the game. */
        crawler_add_floor(-560, 3000, 0, STATE_THE_PIT);   /* west */
        crawler_add_floor(1160, 3000, 0, STATE_THE_PIT);   /* east */
    }

    /* THE NORTH CHAMBER: two Crawlers on the GROUND floor and one Lumberer on
       the GALLERY (src/north_chamber.h has both storeys).

       THE CRAWLERS, one HANGING FROM THE CEILING of each of the two ground-floor
       alcoves, to drop on the player when woken (crawler.h, CRW_DROPPING):

         west  (-1571, 3319)   alcove x[-1800,-1200] z[3000,3600]: 229 off its
                               west wall, 281 off the north wall
         east  ( 2806, 2730)   alcove x[2400,3000] z[2400,3000]: 194 off its
                               east wall, 270 off its north wall

       all against the 90 CRW_BODY_RADIUS.

       >>> -800 IS THE ALCOVE'S OWN CEILING, NOT THE ROOM'S. <<< Both alcoves
       are roofed at y=-800 in the VISUAL mesh (North Chamber.smx), a low
       ceiling under the -1800 vault the room reports to collision_set_ceiling_y
       — and the collision proxy has no ceiling faces there at all, so nothing
       probed could give the right number. It is authored, and an idle crawler
       never re-reads it: it holds this anchor until woken, then falls on
       apply_ddog_height to the ground plane (y=0), the only floor under either
       alcove — no gallery zone stands over them.

       THE LUMBERER patrols the WEST ARM of the gallery and on into the south
       gallery, a straight north-south leg at x=-919:

         A  (-919, 3335)   the north end of the west arm, 265 off the north wall
         B  (-919,  275)   in the south gallery, 275 off the south wall

       x=-919 is 281 off the arm's outer wall (x=-1200) and 319 off its open
       inner edge (x=-600), and the south gallery spans x[-1200,2400], so the
       whole 3060-unit leg is gallery floor. There is NO RAILING on that inner
       edge: an alerted lumberer walks at the player (this room has no nav
       table in lumberer.c) and will step off it and drop to the ground floor
       like anything else, apply_ddog_height taking it down.

       y: the gallery is y=-1000, so the standing anchor is -1000 - 149 =
       -1149 (the Tomb's -149, one storey up). Its top edge is then at -1519
       against the vault at -1800. The gallery zones come first in the room's
       list, so apply_ddog_height keeps it up there.

       >>> THE ORDER IS THE SAVE FORMAT, as in The Pit. <<< The North Chamber
       is room 33, the last, so these append after The Pit's and no existing
       save's bits move. They are the 8th and 9th crawlers in the game, which
       is why MAX_CRAWLERS is 9 and crawlers_dead became 16 bits wide. */
    if (area == STATE_NORTH_CHAMBER) {
        crawler_add_ceiling(-1571, 3319, -800, STATE_NORTH_CHAMBER); /* west alcove */
        crawler_add_ceiling( 2806, 2730, -800, STATE_NORTH_CHAMBER); /* east alcove */
        lumberer_add(-919, 3335,           /* A: north end of the west arm */
                     -919,  275,           /* B: the south gallery         */
                     -1149, STATE_NORTH_CHAMBER);
    }

    /* THE BLOOD PEARL, on the Cleaver Corridor's cold sconce at the east end
       (src/cleaver_corridor.c, CC_SCONCE_X/Z — keep the two in step). No use
       yet; a flag item waiting for its puzzle.

       y: the sconce stands 180 tall on the y=0 floor (its measured mesh height,
       src/sconce.c), so its coal bed is at -180. The pearl is drawn 22 either
       side of its centre (world_half 22 — the default 70 would be wider than
       the 120 stand) and bobs IP_BOB_AMP = 18, so the centre goes at -222 to
       keep the whole sprite above the bowl at the bottom of the bob. Spawn y is
       that plus IP_FLOAT_Y (50), which item_pickup_spawn_range takes back off.

       REACH 300: sconces_collide holds the player 60 + 75 = 135 short of the
       centre in x, and the 195 wall standoff lets them stand up to 105 off the
       centre line — 240 Manhattan at the worst corner, over the default 200.
       300 covers the whole face of the stand and cannot reach the south door
       (500+ away). AUTHORED, not probed: world_seed_room runs for rooms whose
       geometry is not resident. */
    if (area == STATE_CLEAVER_CORRIDOR) {
        int bp = item_pickup_spawn_range(4500, -222 + 50, 0,
                                         PICKUP_BLOOD_PEARL, 1, 300);
        item_pickup_set_display(bp, 22, 0);
    }

    /* A SECOND BLOOD PEARL, on the Up Down Maze's cold sconce across from the
       door to The Shelf (src/up_down_maze.c, UDM_SCONCE_X/Z — keep the two in step).
       The Cleaver Corridor's exactly, one storey up: the walkway is y=-1000,
       so the coal bed is at -1180 and the centre at -1222, and the spawn y is
       that plus IP_FLOAT_Y. Taking it lights the sconce (src/sconce.c).

       REACH 300, on the same sum: the stand's box holds the player 135 off its
       centre on every open face, and it stands mid-walkway, so all of them are
       open; 300 covers them, and cannot reach it from the lower corridor,
       which ITEM_PICKUP_HEIGHT rules out anyway (1000 below). Slot 0 of a room that had no pickups, so it moves no
       existing items_gone bit. */
    if (area == STATE_UP_DOWN_MAZE) {
        int bp = item_pickup_spawn_range(1200, -1222 + 50, -1800,
                                         PICKUP_BLOOD_PEARL, 1, 300);
        item_pickup_set_display(bp, 22, 0);
    }

    /* THE SLIDING BARS ROOM: two Crawlers and one Lumberer, in the corridors
       of the 7x7 grid (src/sliding_bars_room.c, THE GATES, numbers the
       squares). The room is one flat plane at y=0 under a vault at -800.

       THE CRAWLERS, on the floor:

         (3245,  328)   square 48, the south row: 328 off the south wall, 272
                        off block 41, 355 off the static bars 48|49
         ( 798, 3909)   square 2, the north row: 291 off the north wall, 309
                        off block 9 (gate 2's panel is on its north face)

       THE LUMBERER patrols the corridor row z[2400,3000] (squares 15-21)
       between the two block rows, a straight east-west leg at z=2715:

         A  ( 846, 2715)   square 16, 276 east of gate 2 at its start (x=570)
         B  (3858, 2715)   square 21, 342 off the east wall

       285 off both block rows. >>> GATE 3, ONCE MOVED, CUTS THIS LEG. <<< Its
       moved spot is 19|20, riding at x=2970 across this row, and the lumberer
       has no nav table here: after that press it stalls against the grille
       rather than turning back. Gate 4 rides at z=2970 on the row's north
       edge and clears the 100 LMB_BODY_RADIUS at 2715.

       y: crawler_add_floor takes the floor surface (0); the lumberer takes
       the standing anchor, 0 - 149, as in the Tomb.

       >>> THE ORDER IS THE SAVE FORMAT, as in The Pit. <<< The room is slot
       37 and no room after it places either, so these append: the 10th and
       11th crawlers (MAX_CRAWLERS 11) and the 5th lumberer. */
    if (area == STATE_SLIDING_BARS_ROOM) {
        crawler_add_floor(3245,  328, 0, STATE_SLIDING_BARS_ROOM); /* square 48 */
        crawler_add_floor( 798, 3909, 0, STATE_SLIDING_BARS_ROOM); /* square 2  */
        lumberer_add( 846, 2715,           /* A: square 16 */
                     3858, 2715,           /* B: square 21 */
                     -149, STATE_SLIDING_BARS_ROOM);
    }

    /* THE MEAT SACK, on the floor at the dead centre of the Meat Plant: the
       middle of its x[-3299,3299] z[0,6600] bounds, which is the courtyard
       inside the C of legs (src/meat_plant.h), reached through the mouth on its
       east side. 701 clear of the south arm, 1299 of the spine and the north
       arm. No use yet; a flag item like the Blood Pearl. y=0 floor, so -50. */
    if (area == STATE_MEAT_PLANT) {
        item_pickup_spawn_amount(0, -50, 3300, PICKUP_MEAT_SACK, 1);
    }

    /* THE ZIG ZAG TOMB: two Lumberers, each walking the full width of one of
       the room's east-west lanes (src/zig_zag_tomb.h has the grid). The room is
       one flat plane at y=0 under walls to -800.

         north  A (3915, 2701)  B ( 435, 2701)   the lane z[2400,3000] between
                the middle and northern block rows: the Z's westward leg,
                between the z~3300 and z~2100 bar rows, so no partition
                crosses it. 284 off the east wall at A.
         south  A ( 258,  304)  B (3808,  304)   the lane z[0,600] south of
                the last block row, below the z~900 bars. 258 off the west
                wall at A, 304 off the south wall.

       Measured against every wall in zig_zag_tomb_mesh_collision.c: the
       nearest is 258 away, against the 100 LMB_BODY_RADIUS, so neither leg
       ever wall-follows on an undisturbed patrol. Once alerted it follows the
       zig-zag round to the player rather than walking into the bars: the room
       has its own nav table (lmb_zig_zag_nav_* in src/lumberer.c).

       y: the standing anchor, 0 - 149, as in the Tomb.

       >>> THE ORDER IS THE SAVE FORMAT, as in The Pit. <<< The room is slot
       42, the last, so these append: the 6th and 7th lumberers
       (MAX_LUMBERERS 7). */
    if (area == STATE_ZIG_ZAG_TOMB) {
        lumberer_add(3915, 2701,  435, 2701, -149, STATE_ZIG_ZAG_TOMB); /* north */
        lumberer_add( 258,  304, 3808,  304, -149, STATE_ZIG_ZAG_TOMB); /* south */
    }

    /* THE SHELF: two Lumberers, one in each barred corridor, and two Crawlers
       at the west end (src/the_shelf.h has the plan). The room is one flat
       plane at y=0 under walls to -800.

       LUMBERERS. Each starts at the corridor's EAST end, against the east wall,
       and walks its full length to the WEST end, where the corridor opens into
       the strip x[-4800,-4200] that joins the three lanes:

         north  A ( -858,    67)  B (-4542,    67)   z[-266,400]
         south  A ( -858, -1866)  B (-4542, -1866)   z[-2200,-1533]

       Each is on its corridor's centre line, 333 from the bars and from the
       outer wall, and 258 off the east and west walls at its two ends — the
       Zig Zag Tomb's standoff — so neither wall-follows on an undisturbed
       patrol. They wake on proximity (LMB_ALERT_RADIUS), so a player in the
       middle lane is felt through the bars; the bars block the sightline, so
       the routing takes over and they walk the corridor round the end of the
       bars rather than into them (lmb_shelf_nav_* in src/lumberer.c).

       CRAWLERS. Side by side at the west end, between the two rows of bars:
       x=-4500 (300 off the west wall), z=-750 and z=-1050 — 300 apart across
       the middle lane's centre line (-900), clear of CRW_SEP_RADIUS. The one
       incinerator panel is on the wall behind them.

       y: crawler_add_floor takes the floor surface (0); the lumberer takes the
       standing anchor, 0 - 149, as in the Tomb.

       >>> THE ORDER IS THE SAVE FORMAT. <<< The room is slot 45, the last, so
       these append: the 8th and 9th lumberers (MAX_LUMBERERS 9, which is why
       lumberers_dead is a uint16_t now) and the 12th and 13th crawlers
       (MAX_CRAWLERS 13). */
    if (area == STATE_THE_SHELF) {
        lumberer_add( -858,    67, -4542,    67, -149, STATE_THE_SHELF); /* north */
        lumberer_add( -858, -1866, -4542, -1866, -149, STATE_THE_SHELF); /* south */
        crawler_add_floor(-4500,  -750, 0, STATE_THE_SHELF);
        crawler_add_floor(-4500, -1050, 0, STATE_THE_SHELF);
    }

    /* THE GAOL CELLS: a THIRD BLOOD PEARL and two Lumberers (src/gaol_cells.h
       has the plan). One flat plane at y=0 under walls to -800.

       THE PEARL, on the cold sconce in the north-east cell (src/gaol_cells.c,
       GAC_SCONCE_X/Z — keep the two in step). The Cleaver Corridor's numbers
       exactly, on the same y=0 floor: centre -222, spawn y that plus
       IP_FLOAT_Y, REACH 300. The cell is x[3637,4999] z[1033,1700], so the
       stand is 314+ off every wall and all four faces are open. Slot 0 of a
       room that had no pickups, so it moves no existing items_gone bit.

       THE LUMBERERS, each a straight leg down one of the two long open runs:

         north  A (4720, 2135)  B (1072, 2135)   the north corridor
                z[1799,2399]: 264 off its north wall, 336 off the cells' wall,
                279 off the east wall at A.
         south  A ( 401, -879)  B (2851, -879)   the south strip
                z[-1200,-600]: 321 off the south wall, 279 off the cells'
                wall, 401 off the west wall at A.

       Neither leg crosses a wall, so neither wall-follows on an undisturbed
       patrol. Once alerted they route through the cells' openings on this
       room's nav table (lmb_gaol_nav_* in src/lumberer.c).

       y: the standing anchor, 0 - 149, as in the Tomb.

       >>> THE ORDER IS THE SAVE FORMAT. <<< The room is slot 47, the last, so
       these append: the 10th and 11th lumberers (MAX_LUMBERERS 11). */
    if (area == STATE_GAOL_CELLS) {
        int bp = item_pickup_spawn_range(3999, -222 + 50, 1347,
                                         PICKUP_BLOOD_PEARL, 1, 300);
        item_pickup_set_display(bp, 22, 0);
        lumberer_add(4720, 2135, 1072, 2135, -149, STATE_GAOL_CELLS); /* north */
        lumberer_add( 401, -879, 2851, -879, -149, STATE_GAOL_CELLS); /* south */
    }

    /* THE DEAD ENDS (src/dead_end.h): one occupant each, in the middle of the
       corridor's NORTH square, (0, 900), opposite the door. The corridor is
       x[-300,300] z[0,1200] with its floor at y=0, and the player arrives at
       (0, 220) facing it.

       y: the y=0 floor conventions — -149 the standing anchor for a lumberer,
       0 the floor surface for crawler_add_floor, -50 for a floor-level item
       pickup (item_pickup_spawn raises it IP_FLOAT_Y) and -149 for
       sml_med_spawn (which adds SML_MED_FLOAT_Y), as the East Stairwell's.

       THE LUMBERERS pace a 200-long leg down the middle of that square, A at
       the centre and B toward the door, so each starts there facing the
       player's way. 200 clears LMB_WAYPOINT_REACH (140), and both points are
       200 off the side walls against the body's 100.

       >>> THE ORDER IS THE SAVE FORMAT. <<< These rooms are slots 50-54, the
       last, so their enemies append: Benj's and Mark's are the 12th and 13th
       lumberers (MAX_LUMBERERS 13), Matthew's the 14th crawler
       (MAX_CRAWLERS 14). */
    if (area == STATE_DEAD_END_BENJ)
        lumberer_add(0, 900, 0, 700, -149, STATE_DEAD_END_BENJ);
    if (area == STATE_DEAD_END_MATTHEW)
        crawler_add_floor(0, 900, 0, STATE_DEAD_END_MATTHEW);
    if (area == STATE_DEAD_END_CHRISTOF)
        item_pickup_spawn_amount(0, -50, 900, PICKUP_FLAME_ROUNDS,
                                 GRAVEOLVER_CAPACITY);   /* one full cylinder */
    if (area == STATE_DEAD_END_LUKE)
        sml_med_spawn(0, -149, 900);
    if (area == STATE_DEAD_END_MARK)
        lumberer_add(0, 900, 0, 700, -149, STATE_DEAD_END_MARK);

    /* ---- CHAPTER 3'S SUPPLIES --------------------------------------------
       Ammunition and medipacs through the Catacombs, as authored by the
       designer (room, X/Z, count). LAST in this function, so in a room that
       already seeds a pickup above (the Up Down Maze's and the Gaol Cells'
       pearls, the Meat Sack) these take the slots after it and move no
       existing items_gone bit.

       y: the two floor conventions, on each room's own floor —
         y=0 floors      -50 for a pickup (item_pickup_spawn raises it
                         IP_FLOAT_Y), -149 for a medipac (sml_med_spawn adds
                         SML_MED_FLOAT_Y)
         y=-1000 floors  the same less 1000: -1050 / -1149. The Up Down Maze's
                         block tops, The Pit's gallery and the North Chamber's
                         gallery are all walked at y=-1000 (their headers).
       ITEM_PICKUP_HEIGHT (150) and SML_MED_PICKUP_HEIGHT (300) are both well
       short of the 1000 between storeys, so an upper item is never collected
       from below or a lower one from above.

       Every point was checked against its room's collision proxy: inside the
       bounds and at least 193 off any wall, so none is inside the 195 push
       radius by more than the pickup reach covers. AUTHORED, not probed:
       world_seed_room runs for rooms whose geometry is not resident.

       Each room below now calls item_pickups_update/_draw and/or
       sml_meds_update/_draw for what it holds (tools/ADDING_AN_ITEM.txt
       STEP 8, trap 7). */

    /* THE UP DOWN MAZE: a medipac up on the north-west stub (block top
       x[-300,299] z[2100,2700]), and two lots of Flame Rounds in the lower
       corridors — the far north-east, and the open stretch east of the big
       plateau, neither under a block. */
    if (area == STATE_UP_DOWN_MAZE) {
        sml_med_spawn(69, -1149, 2386);                               /* upper */
        item_pickup_spawn_amount(2348, -50, 2932, PICKUP_FLAME_ROUNDS, 3);
        item_pickup_spawn_amount(2397, -50, 1767, PICKUP_FLAME_ROUNDS, 3);
    }

    /* THE SLIDING BARS ROOM: in the grid's corridors, one flat plane at y=0. */
    if (area == STATE_SLIDING_BARS_ROOM) {
        item_pickup_spawn_amount(2670, -50,  890, PICKUP_SCATTER_ROUNDS, 3);
        sml_med_spawn(1503, -149, 2086);
        item_pickup_spawn_amount(2169, -50, 1496, PICKUP_ROUNDS, 6);
    }

    /* THE MEAT PLANT: Flame Rounds, after the Meat Sack, which keeps slot 0. */
    if (area == STATE_MEAT_PLANT)
        item_pickup_spawn_amount(-854, -50, 3973, PICKUP_FLAME_ROUNDS, 3);

    /* THE SHELF: a row of four along the hall's south side, z=-1883, from the
       east end west. */
    if (area == STATE_THE_SHELF) {
        item_pickup_spawn_amount( -957, -50, -1883, PICKUP_SCATTER_ROUNDS, 3);
        item_pickup_spawn_amount(-1497, -50, -1883, PICKUP_FLAME_ROUNDS,   3);
        item_pickup_spawn_amount(-2121, -50, -1883, PICKUP_ROUNDS,         3);
        sml_med_spawn(-2877, -149, -1883);
    }

    /* THE INCINERATOR ROOM: two boxes near the east wall (x=1000). EXACTLY
       INC_SEEDED_PICKUPS of them (src/incinerator_room.h) — the east tray
       spawns its pickups at run time into the slots after these. */
    if (area == STATE_INCINERATOR_ROOM) {
        item_pickup_spawn_amount(709, -50, -1174, PICKUP_SCATTER_ROUNDS, 3);
        item_pickup_spawn_amount(709, -50, -1506, PICKUP_ROUNDS,         6);
    }

    /* THE PIT: one at the dead end of each gallery arm, up at y=-1000 — the
       medipac on the west arm (x[-2104,-1504]), the Flame Rounds on the east
       (x[2099,2699]). */
    if (area == STATE_THE_PIT) {
        sml_med_spawn(-1772, -1149, 2987);
        item_pickup_spawn_amount(2423, -1050, 2987, PICKUP_FLAME_ROUNDS, 3);
    }

    /* THE NORTH CHAMBER: two on the ground at the north end — the medipac
       under the east gallery arm, the Scattershot in the west alcove — and a
       second Scattershot up on the platform over the cage (y=-1000). */
    if (area == STATE_NORTH_CHAMBER) {
        sml_med_spawn(2095, -149, 3407);                              /* lower */
        item_pickup_spawn_amount(-1480,   -50, 3407, PICKUP_SCATTER_ROUNDS, 3);
        item_pickup_spawn_amount(  620, -1050, 2088, PICKUP_SCATTER_ROUNDS, 3);
    }

    /* THE GAOL ENTRY: a medipac by the north end. */
    if (area == STATE_GAOL_ENTRY)
        sml_med_spawn(641, -149, 1425);

    /* THE GAOL CELLS: three boxes in the cells. After the pearl (slot 0). */
    if (area == STATE_GAOL_CELLS) {
        item_pickup_spawn_amount(1321, -50, 1362, PICKUP_ROUNDS,         3);
        item_pickup_spawn_amount( 291, -50, -136, PICKUP_SCATTER_ROUNDS, 3);
        item_pickup_spawn_amount(2620, -50, -170, PICKUP_FLAME_ROUNDS,   3);
    }

    /* THE KENNELS: the big cache, side by side at the north end, and a
       medipac in each of the two far corners. */
    if (area == STATE_KENNELS) {
        item_pickup_spawn_amount(-286, -50, 3951, PICKUP_ROUNDS,         18);
        item_pickup_spawn_amount( 214, -50, 3951, PICKUP_SCATTER_ROUNDS,  9);
        sml_med_spawn( 1894, -149, 3779);
        sml_med_spawn(-1923, -149, 3679);
    }

    /* THE NECK: a medipac in the aisle between the two pillars. */
    if (area == STATE_NECK)
        sml_med_spawn(1469, -149, 887);

    /* ---- CHAPTER 4'S MONSTERS -------------------------------------------
       SHARUR'S TRIAL: one Nessie in the WEST lava. That lava is two pools, not
       one — a diagonal ridge of outcrops runs from the west rim (z -300..-500)
       down to the south-east rim near (-370,-1900), touching only at its
       corners — and she swims the NORTH-WEST one, which runs along the central
       path (NSS_POOL_SHARUR_NW, tools/gen_nessie_pools.py). (-1300,200) is
       open lava 400 east of the pool's one outcrop, x[-2300,-1900] z[100,500].
       AUTHORED, not probed: this runs for rooms whose geometry is not resident.

       ...and one in each of the other two lavas:
         NORTH  (275,2150), the middle of the northern pool (its centroid is
                (277,2158); NSS_POOL_SHARUR_N).
         EAST   (1950,-200), inside the crevice of the east lava's cobble ruin:
                the ruin is an L, solid x[1500,2300] z[-500,-300] with an arm
                x[2100,2300] running north to z=-100, and the crevice is the
                lava pocket in its inside corner, x[1500,2100] z[-300,-100]. The
                spawn is 100 off its south face and 150 off its east one, clear
                of NSS_BODY_RADIUS (80), so the walls never shove her on arrival
                (NSS_POOL_SHARUR_E - the whole east lava; she swims out of the
                crevice like any other part of it).

       >>> THE ORDER IS THE SAVE FORMAT. <<< nessies_dead is keyed by
       canonical_index (room, then seed order), so the north-west one stays
       first and these two append: a save made with only her in the room still
       means her by bit 0. */
    if (area == STATE_SHARURS_TRIAL) {
        nessie_add(-1300,  200, NSS_POOL_SHARUR_NW, STATE_SHARURS_TRIAL);
        nessie_add(  275, 2150, NSS_POOL_SHARUR_N,  STATE_SHARURS_TRIAL);
        nessie_add( 1950, -200, NSS_POOL_SHARUR_E,  STATE_SHARURS_TRIAL);
    }
    /* LAVA U has NO Nessie (one stood in the west arm's lava until Nov 2026 and
       was removed with her pool, upload and update/draw calls). Removing her
       shifted no one else's save bit: canonical_index keys Nessies by room.

       ONE AHRIMAN (src/ahriman.h), HEIGHT B - at the eye line - in the
       U's SOUTH-WEST corner. That corner is chamfered: the rim runs diagonally
       from (-6900,-3900) to (-5699,-4845), then a short notch down to the south
       wall at z=-5100. (-5500,-4650) is 278 in front of the diagonal, 450 off
       the south wall and east of the notch - clear of AHR_BODY_RADIUS (100)
       on every side, so no wall shoves it on arrival. It floats, so it does
       not care that it is over the lava.
       Same keying as the Nessies: canonical_index over the ahrimans' own areas,
       so this is bit 0 and any later placement appends. */
    if (area == STATE_LAVA_U)
        ahriman_add(-5500, -4650, AHR_HEIGHT_B, STATE_LAVA_U);
    /* TWO MORE, appended so the first keeps bit 0 (bits 1 and 2):
         HEIGHT A - just below the eye line - 800 south of the NORTH-WEST door
         (centre x=-4730, z=300), on the door's own line, in the head of the
         west arm. 800 off the north rim, 1257 off the NW diagonal (wall 7):
         a player arriving through that door faces south straight at it, so it
         is already in range and in view - the gaze starts on arrival.
         HEIGHT C - just above the eye line - in the SOUTH-EAST corner. That
         corner is notched: the east rim steps in to x=1500 below z=-4500
         (walls 2 and 9). (1100,-4700) is 400 off the x=1500 face, 400 off the
         south wall and 447 off the notch's diagonal. */
    if (area == STATE_LAVA_U) {
        ahriman_add(-4730,  -500, AHR_HEIGHT_A, STATE_LAVA_U);
        ahriman_add( 1100, -4700, AHR_HEIGHT_C, STATE_LAVA_U);
    }
    /* WINGSCAPE: ONE GOLEM (src/golem.h), in front of the door FURTHEST FROM
       THE ONE THE PLAYER CAME IN BY - the user's rule (Nov 2026). The seed
       plants it at the WEST door's spot, the one for an arrival from Hell
       Hath No Fury (and for a title load or a debug jump); main.c re-plants
       it on every entry through world_place_wingscape_golem() below.
       canonical_index keys it as bit 0, by seed order, never by position. */
    if (area == STATE_WINGSCAPE)
        golem_set_blocks(golem_add(WS_GOLEM_W_X, WS_GOLEM_W_Z, STATE_WINGSCAPE),
                         GLM_BLOCKS_WINGSCAPE_W_DOOR);
    /* ...and the WINGS TABLET's GUARD (src/wings_tablet.h): a second Golem,
       planted ABSENT in front of the tablet on the terrace, which every wrong
       answer to its puzzle summons. Seeded AFTER the west door's, so that one
       keeps bit 0 (old saves) and this is bit 1. Whether it is standing after
       a load is FLAG_WINGS_GUARD_UP, not its dead bit (player.h): this seed
       always plants it absent, and wings_tablet_apply_flags() brings it back. */
    if (area == STATE_WINGSCAPE)
        golem_set_blocks(golem_add_guard(WT_GUARD_X, WT_GUARD_FLOOR_Y,
                                         WT_GUARD_Z, STATE_WINGSCAPE),
                         GLM_BLOCKS_WINGS_TABLET);   /* the tablet is silent
                                                        while it stands */

    /* A WOMAN SCORNED (the user's placements, Nov 2026). Every one APPENDS to
       its kind's seed order, so no existing save bit moves.

       TWO GOLEMS, guarding nothing (no golem_set_blocks) and only ever at
       these spots - no re-plant:
         (6260,672)  the east side, 339 off the east rim (x=6599) and 460
                     east of the pillar block x[5400,5800].
         (310,3122)  the west side, 310 off the west rim (x=0) and 290 west
                     of the pillar block x[600,1400] z[3000,4000].
       Neither is over lava.

       TWO NESSIES, one at the middle of each lava pool (each pool's area
       centroid, from the visual mesh), each confined to its own pool
       (NSS_POOL_AWS_*, tools/gen_nessie_pools.py):
         (3400,3600) the NORTH pool, x[3000,3800] z[3200,4000];
         (4830,120)  the SOUTH-EAST pool, x[4200,5600] z[-600,1000], 187 off
                     the nearest corner of the pillar block standing in it.

       TWO AHRIMANS: (4485,3082) at HEIGHT B, 314 off the x=4799 wall; and
       (1559,4510) at HEIGHT C, by the north rim - 241 off the x=1800 wall
       and ~190 off the diagonal above it. Both clear of AHR_BODY_RADIUS
       (100). No route table entry: they fly straight and slide along the
       pillars. */
    if (area == STATE_A_WOMAN_SCORNED) {
        golem_add(6260,  672, STATE_A_WOMAN_SCORNED);
        golem_add( 310, 3122, STATE_A_WOMAN_SCORNED);
        nessie_add(3400, 3600, NSS_POOL_AWS_N,  STATE_A_WOMAN_SCORNED);
        nessie_add(4830,  120, NSS_POOL_AWS_SE, STATE_A_WOMAN_SCORNED);
        ahriman_add(4485, 3082, AHR_HEIGHT_B, STATE_A_WOMAN_SCORNED);
        ahriman_add(1559, 4510, AHR_HEIGHT_C, STATE_A_WOMAN_SCORNED);
    }

    /* RIBCAGE (the user's placements, Nov 2026). Every one APPENDS to its
       kind's seed order, so no existing save bit moves.

       FOUR NESSIES, one per lava pool, each confined to its own
       (NSS_POOL_RC_*, tools/gen_nessie_pools.py). The two pools that reach the
       NORTH rim (z=2400) have theirs towards the north, the two that reach the
       SOUTH rim (z=-1200) towards the south:
         (2100,2050)  the NORTH-WEST pool, x[1400,2400] z[800,2400]: 300 off
                      its x=1800 wall, 350 off the north rim;
         (4400,2050)  the NORTH-EAST pool, x[4200,5350] z[800,2400]: 350 off
                      the north rim, 210 off the nearest rock in it;
         (2700,-800)  the SOUTH-WEST pool, x[2400,3550] z[-1200,400]: 300 off
                      its x=3000 wall, 400 off the south rim;
         (6000,-800)  the SOUTH-EAST pool, x[5400,6600] z[-1200,400]: 400 off
                      the south rim.
       All clear of NSS_BODY_RADIUS (80), so no wall shoves one on arrival.

       ONE GOLEM in front of the EAST double door (x=7800, z[200,1000]), on
       its centre line 500 in - Wingscape's door-Golem standoff (see below).
       >>> IT BLOCKS THAT DOOR <<< (GLM_BLOCKS_RIBCAGE_E_DOOR, the user's
       rule, Nov 2026): the way to Lightnings Edge has no prompt and no
       trigger until it is dead. The tag is set here, so a title load's
       re-seed sets it again; a dead one blocks nothing. */
    if (area == STATE_RIBCAGE) {
        nessie_add(2100, 2050, NSS_POOL_RC_NW, STATE_RIBCAGE);
        nessie_add(4400, 2050, NSS_POOL_RC_NE, STATE_RIBCAGE);
        nessie_add(2700, -800, NSS_POOL_RC_SW, STATE_RIBCAGE);
        nessie_add(6000, -800, NSS_POOL_RC_SE, STATE_RIBCAGE);
        golem_set_blocks(golem_add(7300, 600, STATE_RIBCAGE),
                         GLM_BLOCKS_RIBCAGE_E_DOOR);
    }

    /* THE TUBE (the user's placement, Nov 2026). ONE GOLEM in front of the
       NORTH door (z=2400, its post at x[-28,28]), on the tube's centre line
       500 in - Wingscape's door-Golem standoff. The walls leave the player
       x[-105,105] and the Golem holds them 425 off its centre, so nobody
       gets past it to the door.
       >>> IT IS ALERT <<< (golem_set_alert, the user's brief: "alert and
       attacking as soon as the player enters the room") - no IDLE, its laser
       cycle starts on entry. >>> AND IT BLOCKS THAT DOOR <<<
       (GLM_BLOCKS_TUBE_N_DOOR): the door, to Destinys Cabin, has no trigger
       and no sign while it stands (the_tube_n_door_triggered asks). Both
       marks are set here, so a title load's re-seed sets them again. */
    if (area == STATE_THE_TUBE) {
        int g = golem_add(0, 1900, STATE_THE_TUBE);
        golem_set_blocks(g, GLM_BLOCKS_TUBE_N_DOOR);
        golem_set_alert(g);
    }
    /* ...and THE TUBE'S SECOND GOLEM (the user's call, Nov 2026): the Destiny
       Tablet's second consequence. In front of the SOUTH door (z=0), on the
       centre line 500 in - the north one's standoff, mirrored. ALERT, and it
       BLOCKS that door (GLM_BLOCKS_TUBE_S_DOOR), so the way back to Heavens
       Gate is shut until it dies.
       Planted ABSENT, as the Wings Tablet's guard is (golem_add_guard): it
       stands only once FLAG_DESTINY_TABLET_BROKEN is set and
       FLAG_TUBE_S_GOLEM_KILLED is not - the_tube_apply_flags() on every
       entry. Seeded AFTER the north one, so that keeps its golems_dead bit;
       The Tube is the last room with Golems, so no other room's bit moves. */
    if (area == STATE_THE_TUBE) {
        int g = golem_add_guard(0, 0, 500, STATE_THE_TUBE);
        golem_set_blocks(g, GLM_BLOCKS_TUBE_S_DOOR);
        golem_set_alert(g);
    }

    /* DESTINYS CABIN (the user's placements, Nov 2026). Every one APPENDS to
       its kind's seed order, so no existing save bit moves.

       FOUR NESSIES, two in each lava pool at opposite ends of it, each
       confined to its own (NSS_POOL_DC_*, tools/gen_nessie_pools.py):
         (950,6550) / (4250,6550)  the NORTH pool, x[600,4600] z[6400,7000] -
                      a trapezoid narrowing northward; 275 / 275 off its
                      slanted end walls, 150 into it from z=6400;
         (400,300) / (5000,300)    the SOUTH pool, x[0,5400] z[-200,800] -
                      in its two end lobes, 500 off the south rim (z=-199)
                      and 400 off the room's side walls.
       All clear of NSS_BODY_RADIUS (80), so no wall shoves one on arrival.

       TWO AHRIMANS inside the cabin in front of the Destiny Tablet, 650
       south of its face (z=4750), side by side 400 apart:
         (2700,4100)  HEIGHT B (the eye line), on the tablet's centre line;
         (2300,4100)  HEIGHT A (just below it), beside it to the west.
       Both DORMANT until the player steps into the WAKE ZONE in front of the
       cabin's south door (ahr_wake_zones[], src/ahriman.c - the user's
       call: an area, not a sightline), then both hunt, out of the doorway
       and round the cabin by the room's waypoints (ahr_routes[]). */
    if (area == STATE_DESTINYS_CABIN) {
        nessie_add( 950, 6550, NSS_POOL_DC_N, STATE_DESTINYS_CABIN);
        nessie_add(4250, 6550, NSS_POOL_DC_N, STATE_DESTINYS_CABIN);
        nessie_add( 400,  300, NSS_POOL_DC_S, STATE_DESTINYS_CABIN);
        nessie_add(5000,  300, NSS_POOL_DC_S, STATE_DESTINYS_CABIN);
        ahriman_add(2700, 4100, AHR_HEIGHT_B, STATE_DESTINYS_CABIN);
        ahriman_add(2300, 4100, AHR_HEIGHT_A, STATE_DESTINYS_CABIN);
    }

    /* THE LAVA MAZE (the user's placement, Nov 2026). ONE ALIVE COLUMN
       (src/column.h) in the rectangular lava pool all the paths run round -
       x[4000,5800] z[600,2000], mined from the visual mesh - at its middle,
       FACING NORTH/SOUTH (its plane along X, so it faces the south path the
       player arrives along) and stepping east/west. It is not kept to the
       pool (the user's answer): along z=1300 nothing stands between the west
       rim (x=0) and the east rim (x=7800), so it may walk out across the
       paths either side. Its first step from here lands at x=4600 or 5200.

       EIGHT MORE (the user's second placement, Nov 2026): six STATIC (walls:
       no AI, no save bit) and two ALIVE. "Facing north/south" = COL_AXIS_X,
       "facing east/west" = COL_AXIS_Z. Whole room: 9 of MAX_COLUMNS, 3 of
       MAX_ALIVE_COLUMNS. Keep the order - the alive ones' save bits are
       their canonical order among the alive. */
    if (area == STATE_LAVA_MAZE) {
        column_add(4900, 1300, COL_AXIS_X, 1, STATE_LAVA_MAZE);
        column_add(5060, 3379, COL_AXIS_X, 0, STATE_LAVA_MAZE);
        column_add(1997, 3003, COL_AXIS_Z, 0, STATE_LAVA_MAZE);
        column_add(1974, 1055, COL_AXIS_Z, 1, STATE_LAVA_MAZE);
        column_add(1192, -846, COL_AXIS_X, 0, STATE_LAVA_MAZE);
        column_add(3590, -960, COL_AXIS_X, 0, STATE_LAVA_MAZE);
        column_add(5493, -960, COL_AXIS_X, 0, STATE_LAVA_MAZE);
        column_add(7346,  844, COL_AXIS_Z, 0, STATE_LAVA_MAZE);
        column_add(7111, 2934, COL_AXIS_Z, 1, STATE_LAVA_MAZE);
    }

    /* ---- CHAPTER 4'S SUPPLIES --------------------------------------------
       Ammunition and medipacs through the Underworld, the user's placements
       (room, X/Z, count; Dec 2026). y as Chapter 3's supplies above: -50 / -149
       on a y=0 floor, the same less 1000 on Stairway to Heaven's lawn.

       >>> SOME ARE IN THE LAVA, <<< and burn whoever goes for them: both of
       Sharur's Trial's, Ribcage's (6026,-954) medipac and the Lava Maze's.

       >>> SHARUR'S TRIAL AND DESTINYS CABIN ALSO GET A PICKUP AT RUN TIME <<<
       (the tablets' carvings), which must land in a slot AFTER these or it
       takes a collected box's save bit. A box added to or taken from either
       changes SH_SEEDED_PICKUPS (src/sharur_tablet.c) / DT_SEEDED_PICKUPS
       (src/destiny_tablet.c). */
    if (area == STATE_SHARURS_TRIAL) {          /* SH_SEEDED_PICKUPS of them */
        item_pickup_spawn_amount( 1905, -50,  -91, PICKUP_SCATTER_ROUNDS, 3);
        item_pickup_spawn_amount(-1891, -50,  106, PICKUP_ROUNDS,         6);
    }
    if (area == STATE_RIBCAGE) {
        sml_med_spawn(2644, -149, 2207);
        sml_med_spawn(6026, -149, -954);
        item_pickup_spawn_amount(4276, -50, -899, PICKUP_ROUNDS,       6);
        item_pickup_spawn_amount(2189, -50, -992, PICKUP_FLAME_ROUNDS, 6);
    }
    if (area == STATE_A_WOMAN_SCORNED)
        item_pickup_spawn_amount(466, -50, 4393, PICKUP_SCATTER_ROUNDS, 3);
    /* At the foot of the middle pool's ALIVE COLUMN, (4900,1300), on its south
       side: in reach from there past the column's standoff (165 of 200). */
    if (area == STATE_LAVA_MAZE)
        sml_med_spawn(4948, -149, 1270);
    if (area == STATE_HEAVENS_GATE)
        item_pickup_spawn_amount(3805, -50, 634, PICKUP_ROUNDS, 6);
    if (area == STATE_DESTINYS_CABIN) {         /* DT_SEEDED_PICKUPS boxes */
        item_pickup_spawn_amount(4958, -50, 3992, PICKUP_SCATTER_ROUNDS, 3);
        item_pickup_spawn_amount(4958, -50, 3392, PICKUP_ROUNDS,         6);
        sml_med_spawn(4958, -149, 2672);
    }
    if (area == STATE_STAIRWAY_TO_HEAVEN)
        sml_med_spawn(4254, -1149, -2190);
    /* CAGED PILLARS, the Anzu's second arena: one box in the middle of the
       north, east and west sides, 300 off its wall. None on the south: the
       player starts there. The room has no slot (area_untracked), so all
       three are back every time it is entered. */
    if (area == STATE_CAGED_PILLARS) {
        item_pickup_spawn_amount(2400, -50, 4500, PICKUP_ROUNDS, 6);  /* N */
        item_pickup_spawn_amount(4500, -50, 2400, PICKUP_ROUNDS, 6);  /* E */
        item_pickup_spawn_amount( 300, -50, 2400, PICKUP_ROUNDS, 6);  /* W */
    }
}

/* ---- Wingscape's Golem: where it stands depends on the way in --------------
   Both spots are on their door's centre line, 500 in along the door's inward
   normal: the player cannot get between it and the door (425 hold + 195 wall
   standoff > 500), and is held 425 off it on the open side, inside its 500
   punch and the axe's 550.
     WEST door (x=-3300, z[-1500,-1300]), for an arrival from HELL HATH NO
       FURY by the south-east door: (-2800,-1400). Solid rock - the nearest
       lava is 600+ to the south-west - and 900 south of the west ramp's foot.
     SOUTH-EAST door (2900,-2300) on the cut corner, normal (-0.707,+0.707),
       for an arrival from HERO'S PLINTH by the west door: (2546,-1946). Solid
       rock - the south lava pools stop ~800 to the west - and 1850 south of
       the east ramp's foot (z=-100).
   golem_set_spawn() moves the living, non-guard Golem and its spawn (so
   golems_rest brings it back HERE until the next entry re-plants it); a dead
   one stays dead wherever it fell. Called after world_enter.
   >>> IT BLOCKS THE DOOR IT STANDS IN FRONT OF <<< (src/golem.h, BLOCKING):
   the tag is re-set with every re-plant, and wingscape.c's door triggers and
   signs ask golem_blocks() - so that door cannot be used until it dies. */
void world_place_wingscape_golem(int from_plinth) {
    int i;
    for (i = 0; i < golem_count; i++) {
        if (golems[i].area != STATE_WINGSCAPE || golems[i].guard) continue;
        if (from_plinth) {
            golem_set_spawn (i, WS_GOLEM_SE_X, WS_GOLEM_SE_Z);
            golem_set_blocks(i, GLM_BLOCKS_WINGSCAPE_SE_DOOR);
        } else {
            golem_set_spawn (i, WS_GOLEM_W_X,  WS_GOLEM_W_Z);
            golem_set_blocks(i, GLM_BLOCKS_WINGSCAPE_W_DOOR);
        }
        return;
    }
}

void world_enter(GameState area) {
    /* No slot: seed the live arrays afresh every time (only Caged Pillars'
       boxes of rounds; nothing for the other two) and remember nothing. */
    if (area_untracked(area)) { world_seed_room(area); return; }
    RoomState *r = &world.rooms[room_index(area)];
    if (r->visited) {
        restore(room_index(area));
    } else {
        /* First visit: build the room's residents from the seed above. They are
           snapshotted on the next world_leave() and persist (deaths stick). */
        world_seed_room(area);
        r->visited = 1;
        if (room_bits_test(&debug_pearls_taken, room_index(area)))
            take_pearls(item_pickups, item_pickup_count);
    }
}

/* ---- Save delta ------------------------------------------------------------
   See world.h for what this stores and why it can be so much smaller than the
   world it describes.

   ORDERING INVARIANT (both halves depend on it): a room's pickup slots are
   filled by world_seed_room() FIRST and by crate drops SECOND. The *_gone bit
   masks are keyed by slot and describe only the seeded pickups; crate drops are
   keyed by CRATE index instead (crate_drops_gone), because a crate drop lands in
   whichever slot happens to be free and so has no stable slot of its own. No
   room today both seeds pickups and holds crates — Delivery is the only room
   with crates and it seeds none — and if one ever does, the two schemes would
   have to be reconciled rather than simply layered.
   ------------------------------------------------------------------------- */

/* Is a crate's dropped pickup still lying on the floor? Matched on XZ, which is
   the crate's own position: both key_spawn and sml_med_spawn copy x and z
   through untouched and only shift Y. */
static int crate_drop_present(const RoomState *r, const Crate *c) {
    int i;
    switch (c->item) {
        case ITEM_MEDIPAC:
            for (i = 0; i < MAX_SML_MEDS; i++)
                if (r->meds[i].active && r->meds[i].x == c->x && r->meds[i].z == c->z)
                    return 1;
            return 0;
        case ITEM_KEY:
            for (i = 0; i < MAX_KEYS; i++)
                if (r->keys[i].active && r->keys[i].x == c->x && r->keys[i].z == c->z)
                    return 1;
            return 0;
        default:
            return 0;   /* nothing to drop: never "still present" */
    }
}

/* Canonical index of the global array's entry `i`, i.e. where the rebuild in
   world_load_delta() will put it. The global spider/rabisu arrays are appended
   to as rooms are first entered, so a raw index means different things in two
   playthroughs that took different routes; ordering by (room, then position
   within that room) makes it stable. `areas` is the per-entry area tag. */
static int canonical_index(const GameState *areas, int count, int i) {
    int rank = 0, j;
    int my_room = room_index(areas[i]);
    for (j = 0; j < count; j++) {
        int room = room_index(areas[j]);
        if (room < my_room)  rank++;          /* whole earlier rooms first   */
        else if (room == my_room && j < i) rank++;  /* then order within it  */
    }
    return rank;
}

void world_save_delta(WorldDelta *d) {
    int r, i;

    memset(d, 0, sizeof *d);

    for (r = 0; r < WORLD_NUM_ROOMS; r++) {
        const RoomState    *rs = &world.rooms[r];
        const RoomHostiles *hs = hostiles_of(r);
        RoomDelta          *rd = &d->rooms[r];
        if (!rs->visited) continue;
        room_bits_set(&d->visited, r);

        /* Dead dogs and zombies and smashed crates: mansion rooms only. Every
           other room's three fields stay the zero the memset left, which is
           what they always were. */
        if (hs) {
            for (i = 0; i < MAX_ZOMBIES; i++)
                if (hs->zombs[i].state == ZMB_DEAD)
                    rd->zombies_dead |= (uint8_t)(1u << i);
            for (i = 0; i < MAX_DEMON_DOGS; i++)
                if (hs->dogs[i].state == DDOG_DEAD)
                    rd->dogs_dead |= (uint8_t)(1u << i);

            for (i = 0; i < MAX_CRATES; i++) {
                if (!hs->crates[i].active || hs->crates[i].state != CRATE_SMASHED)
                    continue;
                rd->crates_smashed |= (uint16_t)(1u << i);
                if (!crate_drop_present(rs, &hs->crates[i]))
                    rd->crate_drops_gone |= (uint16_t)(1u << i);
            }
        }

        /* An inactive slot is a pickup that was collected (or was never seeded,
           which the rebuild treats the same way: deactivating an empty slot is
           a no-op, and it happens before any crate drop can claim it). */
        for (i = 0; i < MAX_KEYS; i++)
            if (!rs->keys[i].active)  rd->keys_gone  |= (uint8_t)(1u << i);
        for (i = 0; i < MAX_SML_MEDS; i++)
            if (!rs->meds[i].active)  rd->meds_gone  |= (uint8_t)(1u << i);
        for (i = 0; i < MAX_ITEM_PICKUPS; i++)
            if (!rs->items[i].active) rd->items_gone |= (uint8_t)(1u << i);

        rd->door_state = (uint8_t)rs->door_state;
    }

    /* Globals. Fat doors and tentacles are placed once at startup in a fixed
       order, so their array index IS stable and needs no canonical remap. */
    for (i = 0; i < MAX_FATDOORS; i++)
        d->fatdoor_health[i] = (world.fatdoors[i].state == FATDOOR_SMASHED)
                             ? 0 : (uint8_t)world.fatdoors[i].health;
    for (i = 0; i < MAX_TENTACLES; i++)
        d->tentacle_health[i] = (world.tentacles[i].health > 0)
                              ? (uint8_t)world.tentacles[i].health : 0;
    /* Same shape as the fat doors': health, with 0 standing for gone. An
       INDESTRUCTIBLE curtain saves at VINE_MAX_HEALTH and reloads there, which
       is why the load below restores health without touching `destructible` —
       that flag is a property of the placement, not of the run. */
    for (i = 0; i < MAX_VINES; i++)
        d->vine_health[i] = (world.vines[i].state == VINE_CLEARED)
                          ? 0 : (uint8_t)world.vines[i].health;
    d->valve_present = 0;
    for (i = 0; i < MAX_VALVE_MOUNTS; i++)
        if (world.valve_mounts[i].present)
            d->valve_present |= (uint8_t)(1u << i);

    /* THE CRIB ENCOUNTERS. One word, straight out of the module — no per-
       instance walk and no canonical remap, because the set is keyed by ROOM
       and the crib module holds it that way already (src/crib.h). That also
       means it is correct for rooms the player has never entered and for the
       room they are standing in, without this function knowing which is which. */
    crib_solved_mask_get(&d->cribs_solved);

    {
        GameState areas[MAX_SPIDERS];
        for (i = 0; i < world.spider_count; i++) areas[i] = world.spiders[i].area;
        for (i = 0; i < world.spider_count; i++)
            if (world.spiders[i].state == SPD_DEAD)
                d->spiders_dead |= (uint8_t)
                    (1u << canonical_index(areas, world.spider_count, i));
    }
    {
        /* Keyed by canonical_index() and not by raw array slot, for the reason
           the spiders above are: a global area-tagged array is APPENDED TO as
           rooms are first entered, so slot i means different things in two
           playthroughs that took different routes. */
        GameState areas[MAX_CRAWLERS];
        for (i = 0; i < world.crawler_count; i++) areas[i] = world.crawlers[i].area;
        for (i = 0; i < world.crawler_count; i++)
            if (world.crawlers[i].state == CRW_DEAD)
                d->crawlers_dead |= (uint16_t)
                    (1u << canonical_index(areas, world.crawler_count, i));
    }
    {
        /* Same canonical keying as the crawlers above, and for the same reason. */
        GameState areas[MAX_LUMBERERS];
        for (i = 0; i < world.lumberer_count; i++) areas[i] = world.lumberers[i].area;
        for (i = 0; i < world.lumberer_count; i++)
            if (world.lumberers[i].state == LMB_DEAD)
                d->lumberers_dead |= (uint16_t)
                    (1u << canonical_index(areas, world.lumberer_count, i));
    }
    {
        /* Same canonical keying as the crawlers above, and for the same reason. */
        GameState areas[MAX_NESSIES];
        for (i = 0; i < world.nessie_count; i++) areas[i] = world.nessies[i].area;
        for (i = 0; i < world.nessie_count; i++)
            if (world.nessies[i].state == NSS_DEAD)
                d->nessies_dead |= (uint16_t)
                    (1u << canonical_index(areas, world.nessie_count, i));
    }
    {
        /* Same canonical keying as the crawlers above, and for the same reason. */
        GameState areas[MAX_AHRIMANS];
        for (i = 0; i < world.ahriman_count; i++) areas[i] = world.ahrimans[i].area;
        for (i = 0; i < world.ahriman_count; i++)
            if (world.ahrimans[i].state == AHR_DEAD)
                d->ahrimans_dead |= (uint8_t)
                    (1u << canonical_index(areas, world.ahriman_count, i));
    }
    {
        /* Same canonical keying as the Ahrimans above. */
        GameState areas[MAX_GOLEMS];
        for (i = 0; i < world.golem_count; i++) areas[i] = world.golems[i].area;
        for (i = 0; i < world.golem_count; i++)
            if (world.golems[i].state == GLM_DEAD)
                d->golems_dead |= (uint8_t)
                    (1u << canonical_index(areas, world.golem_count, i));
    }
    {
        /* THE COLUMNS: canonical keying over the ALIVE ones only (a static
           Column cannot die and spends no bit). The room walk on load seeds
           them in canonical order, so the decode counts alive ones in array
           order. */
        GameState areas[MAX_COLUMNS];
        int       slot[MAX_COLUMNS];
        int       n = 0;
        for (i = 0; i < world.column_count; i++)
            if (world.columns[i].alive) { areas[n] = world.columns[i].area; slot[n++] = i; }
        for (i = 0; i < n; i++)
            if (world.columns[slot[i]].state == COL_DEAD)
                d->columns_dead |= (uint8_t)(1u << canonical_index(areas, n, i));
    }
    {
        GameState areas[MAX_RABISUS];
        for (i = 0; i < world.rabisu_count; i++) areas[i] = world.rabisus[i].area;
        for (i = 0; i < world.rabisu_count; i++)
            if (world.rabisus[i].dead)
                d->rabisus_dead |= (uint8_t)
                    (1u << canonical_index(areas, world.rabisu_count, i));
    }
    {
        GameState areas[MAX_MUSHROOMS];
        for (i = 0; i < world.mushroom_count; i++) areas[i] = world.mushrooms[i].area;
        for (i = 0; i < world.mushroom_count; i++)
            if (world.mushrooms[i].state == MSH_DEAD)
                d->mushrooms_dead |= (uint16_t)
                    (1u << canonical_index(areas, world.mushroom_count, i));
    }
    {
        GameState areas[MAX_LIVING_STATUES];
        for (i = 0; i < world.living_statue_count; i++)
            areas[i] = world.living_statues[i].area;
        for (i = 0; i < world.living_statue_count; i++)
            if (world.living_statues[i].state == LST_DEAD)
                d->living_statues_dead |= (uint8_t)
                    (1u << canonical_index(areas, world.living_statue_count, i));
    }
    {
        /* TWO bits apiece — dead and spent. `spent` has to ride the save
           because it is the one fact about Hadad that FLAG_HADAD_THREE cannot
           reconstruct: the flag says the third encounter exists, and this says
           it has already been had. */
        GameState areas[MAX_HADADS];
        for (i = 0; i < world.hadad_count; i++) areas[i] = world.hadads[i].area;
        for (i = 0; i < world.hadad_count; i++) {
            int c = canonical_index(areas, world.hadad_count, i);
            if (world.hadads[i].state == HAD_DEAD)
                d->hadads_state |= (uint16_t)(1u << (2 * c));
            if (world.hadads[i].spent)
                d->hadads_state |= (uint16_t)(1u << (2 * c + 1));
        }
    }
}

void world_load_delta(const WorldDelta *d) {
    int r, i;

    memset(&world, 0, sizeof world);

    /* The global area-tagged arrays are rebuilt from scratch by the room walk
       below, so empty them first. These resets touch no player state (unlike
       crates_reset, which cascades into the inventory modules) — the load has
       already restored the inventory by the time this runs. */
    spiders_reset();
    crawlers_reset();
    lumberers_reset();
    rabisus_reset();
    nessies_reset();
    ahrimans_reset();
    golems_reset();
    columns_reset();
    mushrooms_reset();
    living_statues_reset();
    hadads_reset();
    fatdoors_reset();
    tentacles_reset();
    vines_reset();
    valve_handles_reset();
    /* Not rebuilt by the room walk (its placements are fixed at startup, like
       the tentacles'), and nothing about it is in the delta — a load simply puts
       every flower back. */
    rafflesias_reset();

    for (r = 0; r < WORLD_NUM_ROOMS; r++) {
        const RoomDelta *rd = &d->rooms[r];
        if (!room_bits_test(&d->visited, r)) continue;

        /* Rebuild the room as its first visit left it, then subtract what the
           player did to it. Rooms are walked in room_index order so the global
           spider/rabisu arrays come back in canonical_index() order. */
        world_seed_room(room_areas[r]);

        for (i = 0; i < MAX_ZOMBIES; i++)
            if (rd->zombies_dead & (1u << i)) zombies[i].state = ZMB_DEAD;
        for (i = 0; i < MAX_DEMON_DOGS; i++)
            if (rd->dogs_dead & (1u << i)) demon_dogs[i].state = DDOG_DEAD;

        /* Collected seeded pickups, BEFORE the crate drops below — see the
           ordering invariant above. */
        for (i = 0; i < MAX_KEYS; i++)
            if (rd->keys_gone & (1u << i))  keys[i].active = 0;
        for (i = 0; i < MAX_SML_MEDS; i++)
            if (rd->meds_gone & (1u << i))  sml_meds[i].active = 0;
        for (i = 0; i < MAX_ITEM_PICKUPS; i++)
            if (rd->items_gone & (1u << i)) item_pickups[i].active = 0;

        for (i = 0; i < MAX_CRATES; i++) {
            if (!(rd->crates_smashed & (1u << i))) continue;
            crates[i].state = CRATE_SMASHED;
            if (!(rd->crate_drops_gone & (1u << i)))
                crate_drop_contents(&crates[i]);
        }

        door_state = (DoorState)rd->door_state;

        snapshot(r);
        world.rooms[r].visited = 1;
    }

    for (i = 0; i < fatdoor_count; i++) {
        fatdoors[i].health = (int32_t)d->fatdoor_health[i];
        fatdoors[i].state  = d->fatdoor_health[i] ? FATDOOR_INTACT : FATDOOR_SMASHED;
    }
    for (i = 0; i < tentacle_count; i++)
        tentacles[i].health = (int32_t)d->tentacle_health[i];
    for (i = 0; i < vine_count; i++) {
        vines[i].health = (int32_t)d->vine_health[i];
        vines[i].state  = d->vine_health[i] ? VINE_INTACT : VINE_CLEARED;
    }
    /* A mid-turn wheel is NOT saved: valve_handles_reset above put every mount
       back at rest, and only `present` is restored. Freezing a partial spin into
       the blob would mean reloading into an animation nothing is waiting on. */
    for (i = 0; i < valve_mount_count; i++)
        valve_handle_set_present(i, (d->valve_present >> i) & 1);

    /* ...and the crib encounters, likewise as one word. REPLACES the set rather
       than OR-ing into it: world_load_delta is documented as rebuilding the
       whole world over a fresh world_new_game(), and a merge would let a crib
       beaten in the session before the load survive into the loaded one. */
    crib_solved_mask_set(&d->cribs_solved);

    /* The room walk placed these in canonical order, so the delta's bit i and
       array slot i now mean the same thing. */
    for (i = 0; i < spider_count; i++)
        if (d->spiders_dead & (1u << i)) spiders[i].state = SPD_DEAD;
    for (i = 0; i < crawler_count; i++)
        if (d->crawlers_dead & (1u << i)) crawlers[i].state = CRW_DEAD;
    for (i = 0; i < lumberer_count; i++)
        if (d->lumberers_dead & (1u << i)) lumberers[i].state = LMB_DEAD;
    for (i = 0; i < nessie_count; i++)
        if (d->nessies_dead & (1u << i)) nessies[i].state = NSS_DEAD;
    for (i = 0; i < ahriman_count; i++)
        if (d->ahrimans_dead & (1u << i)) ahrimans[i].state = AHR_DEAD;
    for (i = 0; i < golem_count; i++)
        if (d->golems_dead & (1u << i)) golems[i].state = GLM_DEAD;
    {
        int n = 0;   /* the ALIVE ones' ordinal - see the encode */
        for (i = 0; i < column_count; i++) {
            if (!columns[i].alive) continue;
            if (d->columns_dead & (1u << n)) columns[i].state = COL_DEAD;
            n++;
        }
    }
    for (i = 0; i < rabisu_count; i++)
        if (d->rabisus_dead & (1u << i)) { rabisus[i].dead = 1; rabisus[i].dying = 1; }
    for (i = 0; i < mushroom_count; i++)
        if (d->mushrooms_dead & (1u << i)) mushrooms[i].state = MSH_DEAD;
    for (i = 0; i < living_statue_count; i++)
        if (d->living_statues_dead & (1u << i)) living_statues[i].state = LST_DEAD;
    for (i = 0; i < hadad_count; i++) {
        /* `spent` FIRST, because hadads_rest() reads it to decide where he
           stands, and the world_enter() that follows a load runs that path. */
        if (d->hadads_state & (1u << (2 * i + 1))) hadads[i].spent = 1;
        if (d->hadads_state & (1u << (2 * i)))     hadads[i].state = HAD_DEAD;
    }

    snapshot_fatdoors();
}
