#include "cull_arena.h"

/* The arena itself. See cull_arena.h for why there is one of it. */
CullKey cull_keys[CULL_ARENA_PRIMS];
CullBox cull_boxes[CULL_ARENA_PRIMS];

/* Every room that builds into the arena, checked against its size at compile
   time. A mesh re-export that pushes a room past CULL_ARENA_PRIMS fails HERE,
   loudly, instead of writing past the end of the arena at load — which would
   land in whatever the linker put next and would not be visible until something
   unrelated broke. Add a room to the arena, add it to this list. */
#include "catacombs_entry_tex_map.h"
#include "up_down_maze_tex_map.h"
#include "incinerator_room_tex_map.h"
#include "chain_room_tex_map.h"
#include "garden_courtyard_tex_map.h"
#include "greenhouse_tex_map.h"
#include "keystone_maze_tex_map.h"
#include "master_bedroom_tex_map.h"
#include "maze_one_tex_map.h"
#include "maze_two_tex_map.h"
#include "reception_tex_map.h"
#include "rear_gate_tex_map.h"
#include "stables_tex_map.h"
#include "tomb_tex_map.h"
#include "room_of_arms_tex_map.h"
#include "the_pit_tex_map.h"
#include "north_chamber_tex_map.h"
#include "room_of_heads_tex_map.h"
#include "cleaver_corridor_tex_map.h"
#include "crucifix_corridor_tex_map.h"
#include "sliding_bars_room_tex_map.h"
#include "room_of_legs_tex_map.h"
#include "meat_plant_tex_map.h"
#include "room_of_bones_tex_map.h"
#include "cleaver_l_tex_map.h"
#include "zig_zag_tomb_tex_map.h"
#include "h_corridor_tex_map.h"
#include "room_of_torsos_tex_map.h"
#include "the_shelf_tex_map.h"
#include "gaol_entry_tex_map.h"
#include "gaol_cells_tex_map.h"
#include "nursery_tex_map.h"
#include "room_of_baby_names_tex_map.h"
#include "dead_end_tex_map.h"
#include "throat_tex_map.h"
#include "room_of_guts_tex_map.h"
#include "neck_tex_map.h"
#include "the_head_tex_map.h"
#include "kennels_tex_map.h"
#include "lamashtu_arena_tex_map.h"
#include "seal_tex_map.h"
#include "descent_to_hell_tex_map.h"
#include "hell_hath_no_fury_tex_map.h"
#include "sharurs_trial_tex_map.h"
#include "lava_u_tex_map.h"
#include "wingscape_tex_map.h"
#include "heros_plinth_tex_map.h"
#include "chamber_of_destiny_tex_map.h"
#include "a_woman_scorned_tex_map.h"
#include "ribcage_tex_map.h"
#include "lava_maze_tex_map.h"
#include "lightnings_edge_tex_map.h"
#include "heavens_gate_tex_map.h"
#include "the_tube_tex_map.h"
#include "destinys_cabin_tex_map.h"
#include "stairway_to_heaven_tex_map.h"
#include "bird_cage_tex_map.h"
#include "caged_pillars_tex_map.h"

/* A negative-width bitfield is the portable form of a static assert and needs
   nothing from the C standard the -nostdlib toolchain does not already give. */
#define CULL_ARENA_FITS(name, count) \
    struct cull_arena_fits_##name { int fits : ((count) <= CULL_ARENA_PRIMS) ? 1 : -1; }

CULL_ARENA_FITS(catacombs_entry, CATACOMBS_ENTRY_PRIM_COUNT);
CULL_ARENA_FITS(up_down_maze,    UP_DOWN_MAZE_PRIM_COUNT);
CULL_ARENA_FITS(incinerator_room, INCINERATOR_ROOM_PRIM_COUNT);
CULL_ARENA_FITS(chain_room,    CHAIN_ROOM_PRIM_COUNT);
CULL_ARENA_FITS(garden_courtyard, GARDEN_COURTYARD_PRIM_COUNT);
CULL_ARENA_FITS(greenhouse,    GREENHOUSE_PRIM_COUNT);
CULL_ARENA_FITS(keystone_maze, KEYSTONE_MAZE_PRIM_COUNT);
CULL_ARENA_FITS(master_bedroom, MASTER_BEDROOM_PRIM_COUNT);
CULL_ARENA_FITS(maze_one,      MAZE_ONE_PRIM_COUNT);
CULL_ARENA_FITS(maze_two,      MAZE_TWO_PRIM_COUNT);
CULL_ARENA_FITS(reception,     RECEPTION_PRIM_COUNT);
CULL_ARENA_FITS(rear_gate,     REAR_GATE_PRIM_COUNT);
CULL_ARENA_FITS(stables,       STABLES_PRIM_COUNT);
CULL_ARENA_FITS(tomb,          TOMB_PRIM_COUNT);
CULL_ARENA_FITS(room_of_arms,  ROOM_OF_ARMS_PRIM_COUNT);
CULL_ARENA_FITS(the_pit,       THE_PIT_PRIM_COUNT);
CULL_ARENA_FITS(north_chamber, NORTH_CHAMBER_PRIM_COUNT);
CULL_ARENA_FITS(room_of_heads, ROOM_OF_HEADS_PRIM_COUNT);
CULL_ARENA_FITS(cleaver_corridor, CLEAVER_CORRIDOR_PRIM_COUNT);
CULL_ARENA_FITS(crucifix_corridor, CRUCIFIX_CORRIDOR_PRIM_COUNT);
CULL_ARENA_FITS(sliding_bars_room, SLIDING_BARS_ROOM_PRIM_COUNT);
CULL_ARENA_FITS(room_of_legs,  ROOM_OF_LEGS_PRIM_COUNT);
CULL_ARENA_FITS(meat_plant,    MEAT_PLANT_PRIM_COUNT);
CULL_ARENA_FITS(room_of_bones, ROOM_OF_BONES_PRIM_COUNT);
CULL_ARENA_FITS(cleaver_l,     CLEAVER_L_PRIM_COUNT);
CULL_ARENA_FITS(zig_zag_tomb,  ZIG_ZAG_TOMB_PRIM_COUNT);
CULL_ARENA_FITS(h_corridor,    H_CORRIDOR_PRIM_COUNT);
CULL_ARENA_FITS(room_of_torsos, ROOM_OF_TORSOS_PRIM_COUNT);
CULL_ARENA_FITS(the_shelf,      THE_SHELF_PRIM_COUNT);
CULL_ARENA_FITS(gaol_entry,     GAOL_ENTRY_PRIM_COUNT);
CULL_ARENA_FITS(gaol_cells,     GAOL_CELLS_PRIM_COUNT);
CULL_ARENA_FITS(nursery,        NURSERY_PRIM_COUNT);
CULL_ARENA_FITS(room_of_baby_names, ROOM_OF_BABY_NAMES_PRIM_COUNT);
CULL_ARENA_FITS(dead_end,       DEAD_END_PRIM_COUNT);
CULL_ARENA_FITS(throat,         THROAT_PRIM_COUNT);
CULL_ARENA_FITS(room_of_guts,   ROOM_OF_GUTS_PRIM_COUNT);
CULL_ARENA_FITS(neck,           NECK_PRIM_COUNT);
CULL_ARENA_FITS(the_head,       THE_HEAD_PRIM_COUNT);
CULL_ARENA_FITS(kennels,        KENNELS_PRIM_COUNT);
CULL_ARENA_FITS(lamashtu_arena, LAMASHTU_ARENA_PRIM_COUNT);
CULL_ARENA_FITS(seal, SEAL_PRIM_COUNT);
CULL_ARENA_FITS(descent_to_hell, DESCENT_TO_HELL_PRIM_COUNT);
CULL_ARENA_FITS(hell_hath_no_fury, HELL_HATH_NO_FURY_PRIM_COUNT);
CULL_ARENA_FITS(sharurs_trial,  SHARURS_TRIAL_PRIM_COUNT);
CULL_ARENA_FITS(lava_u,         LAVA_U_PRIM_COUNT);
CULL_ARENA_FITS(wingscape,      WINGSCAPE_PRIM_COUNT);
CULL_ARENA_FITS(heros_plinth,   HEROS_PLINTH_PRIM_COUNT);
CULL_ARENA_FITS(chamber_of_destiny, CHAMBER_OF_DESTINY_PRIM_COUNT);
CULL_ARENA_FITS(a_woman_scorned, A_WOMAN_SCORNED_PRIM_COUNT);
CULL_ARENA_FITS(ribcage,        RIBCAGE_PRIM_COUNT);
CULL_ARENA_FITS(lava_maze,      LAVA_MAZE_PRIM_COUNT);
CULL_ARENA_FITS(lightnings_edge, LIGHTNINGS_EDGE_PRIM_COUNT);
CULL_ARENA_FITS(heavens_gate,   HEAVENS_GATE_PRIM_COUNT);
CULL_ARENA_FITS(the_tube,       THE_TUBE_PRIM_COUNT);
CULL_ARENA_FITS(destinys_cabin, DESTINYS_CABIN_PRIM_COUNT);
CULL_ARENA_FITS(stairway_to_heaven, STAIRWAY_TO_HEAVEN_PRIM_COUNT);
CULL_ARENA_FITS(bird_cage, BIRD_CAGE_PRIM_COUNT);
CULL_ARENA_FITS(caged_pillars, CAGED_PILLARS_PRIM_COUNT);
