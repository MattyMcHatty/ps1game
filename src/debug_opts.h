#ifndef DEBUG_OPTS_H
#define DEBUG_OPTS_H

/*
 * Debug cheat toggles, set from the right-hand column of the title-screen debug
 * menu (Select opens it; rooms are the left column). All default OFF and stay
 * put for the whole session, so backing out to the title keeps your choices.
 *
 * Two flavours:
 *   - Continuous (INFINITE LIFE / STAMINA): the systems that would spend the
 *     resource read the flag every frame, so they can be flipped between runs
 *     and take effect on the next jump with no extra plumbing.
 * The menu shows them grouped (PLAYER, then one group per chapter) through
 * title.c's debug_opt_order table, not in enum order: a new option must be
 * added there too, and the build fails until it is.
 *
 *   - One-shot grants (GRAVE-OLVER / HELLUMINATOR / WAX AND POT / PIANO KEY /
 *     KEY STONES / EXIT DOOR SOLVED / the three HADAD flags / MEAT SACK /
 *     GAOL KEY): they hand the
 *     player things, so they must fire exactly once, AFTER the destination room
 *     has finished initialising (a room init can reset the inventory, and
 *     item_pickups_reset clears the piano key's bit). The debug menu arms
 *     them on the jump; main.c consumes the latch alongside savegame_apply_
 *     pending(), which has the same "after the room is up" requirement.
 */

typedef enum {
    DBG_HAS_GRAVEOLVER = 0,  /* own the Grave-olver, loaded, with a deep reserve */
    /* Own the Helluminator, tank full.
       >>> IT USED TO COME FREE WITH THE GRAVE-OLVER, AND NO LONGER DOES. <<<
       The two ranged weapons were one tick on the argument that "the ranged
       weapons" is a single decision; they are two now because they are not
       interchangeable any more. The lantern is the ONLY thing that can burn a
       stalking Living Statue and it triples against zombies (see damage.h), so
       "jump into the maze with the lantern and nothing else" is a real test of
       an encounter, and it was impossible to set up while the gun carried it.
       Tick both for what the old single option gave. */
    DBG_HAS_HELLUMINATOR,
    DBG_HAS_WAX_AND_POT,     /* both non-key inventory items from the start      */
    DBG_HAS_PIANO_KEY,       /* the Attic Stairwell altar's piano key            */
    DBG_HAS_KEY_STONES,      /* blue + yellow + green: the exit door's inputs    */
    /* The Valve Handle, off the Greenhouse's standing pipe, so the garden's
       three-room Valve Puzzle (src/valve_puzzle.h) can be jumped straight into.
       Without it that puzzle is unreachable from a level jump: the handle is the
       only key to all three pipes and the only place in the game it exists is a
       room at the far end of the garden chain.

       >>> IT IS A ONE-SHOT GRANT AND IT FLOODS THE GREENHOUSE. <<< Taking the
       handle IS what opens that room's roof sprinklers, so "holding the handle"
       and "the Greenhouse is dry" is not a state the game can reach and this
       option does not fabricate it — it sets FLAG_GREENHOUSE_FLOOD and clears
       the Greenhouse mount's wheel, which is what the pipe looks like after the
       player has been there. The same reasoning DBG_HAS_WAX_AND_POT gives for
       setting the flags that say where ITS two items came from.

       KNOWN GAP, and it is the one greenhouse_flood.c's own init note describes:
       jumping DIRECTLY INTO the Greenhouse with this ticked arrives with the
       flag set but the flowers, mushrooms and vine curtains not placed, because
       greenhouse_flood_init() ran in the area init a moment before the grant
       landed. Every other room is unaffected, and walking back into the
       Greenhouse through its door puts it right. */
    DBG_HAS_VALVE_HANDLE,    /* the Greenhouse's wheel; floods that room too     */
    /* BOTH HATCH KEYS, so The Hatch's two keyholes (src/hatch_puzzle.h) and the
       drop into the pit behind them can be jumped straight into. Without it that
       puzzle is unreachable from a level jump by a very long way: the two keys
       are the payoffs of the two LONGEST chains in the garden, and neither is a
       pickup lying anywhere a jump can land.

       >>> IT THEREFORE SOLVES BOTH OF THOSE CHAINS, AND THAT IS THE POINT. <<<
       "Holding two hatch keys" is not a state the game can reach without them,
       so the grant does not fabricate it — it puts the whole of both puzzles
       where a player who had earned the keys would have left them:

         THE KEYSTONE MAZE   all four stones are IN the four alcove plinths (the
                             flags set, the stones cleared from the inventory)
                             and the keystone's reward has been taken.
         THE VALVE PUZZLE    all three garden pipes turned, the Greenhouse
                             flooded and its wheel gone, the handle SPENT out of
                             the inventory (it is consumed on the third pipe),
                             and Maze One's bird cage opened and washed out.

       It SUPERSEDES DBG_HAS_VALVE_HANDLE rather than needing it: that option is
       the handle in hand with the pipes untouched, this one is the same run
       finished. Ticking both is legal and this one wins, because it runs later.

       KNOWN GAP, the same class as the blue key stone's under DBG_HAS_KEY_STONES
       and for the same reason: a first entry into the Rear Gate still lays a
       washed-down Hatch Key out on the path. Nothing records that a key in a
       room the player has never opened was already collected. player_hatch_keys
       caps at HATCH_KEYS_MAX, so it cannot be farmed past two. */
    DBG_HAS_HATCH_KEYS,      /* both keys; the maze and the valves solved with them */
    /* The Attic Exit's exit-door puzzle, already solved: the door stands open,
       carries the xt_dr_cmplt art and its prompt is the way OUT, so the room
       behind it can be walked into without placing a stone.

       It is the SAME grant DBG_HADAD_FLAG_ONE carries below — one helper, two
       callers — because that flag cannot describe a real game state without it
       (his plinth is on the far side of this door). Ticking both is therefore
       legal and idempotent; this one exists so the door can be had on its own,
       with Hadad still unplaced.

       A one-shot grant like the item ones above, and for the stronger reason:
       it sets persistent GameFlags that the Attic Exit DERIVES its door art
       from on entry (attic_exit.c's door_tex_id), so it must land before the
       room reads them. main.c consumes the latch in the right place already.

       >>> IT SPENDS THE THREE STONES AND RETIRES TWO PUZZLES. <<< That is what
       "solved" means — the stones are IN the door, and the stove and the Anzu
       tablets that minted two of them are done. debug_opts.c has the full
       reasoning; the short of it is that granting the door without them leaves
       the burner and the tablets live, ready to mint a second set. */
    DBG_EXIT_DOOR_SOLVED,    /* Attic Exit door open; its three stones spent     */
    DBG_INFINITE_LIFE,       /* enemy damage does not reduce health              */
    DBG_INFINITE_STAMINA,    /* sprinting never drains the bar                   */
    /* Hadad's three encounter flags, so the Rear Gate can be jumped into with
       any of them already armed instead of having to be played up to.
       One-shot grants like the item ones above and for the same reason: they
       set persistent GameFlags, and a room must not be able to init before the
       flag is there — update_hadads reads them on its FIRST frame to decide
       where he is standing (see hadad.h).

       They are NOT mutually exclusive in code, and that is deliberate: flag
       three ignores flag one wherever the two disagree, so ticking both is a
       legal state and the honest way to test that rule.

       >>> THEY ALSO CARRY THE ATTIC EXIT'S EXIT DOOR. <<< Every one of his
       encounters is out in the garden, behind that door, so none of them is
       reachable with it shut — a flag granted without the door would describe a
       game state that cannot exist. Flag ONE therefore also solves the door
       puzzle — the very same grant DBG_EXIT_DOOR_SOLVED above makes, through
       the one helper both call (stones spent, door open, and the two puzzles
       that minted two of those stones retired) — and flag TWO hands all four
       stones back over, which is what that flag means. debug_opts.c has the
       full reasoning.

       FLAG_HADAD_TWO is the odd one in another way too: unlike the other two it
       is not a placement at all, it is the state of that door — both faces
       sealed, all four key stones in the inventory (exit_door_puzzle.h). */
    DBG_HADAD_FLAG_ONE,      /* posted at the corridor foot; door puzzle solved  */
    DBG_HADAD_FLAG_TWO,      /* the exit door is sealed; all four stones held    */
    DBG_HADAD_FLAG_THREE,    /* the third encounter: absent until the ramp       */
    /* ASAG IS DEAD AND HIS DOOR SCENE HAS RUN, so Chapter 3 can be walked into
       from the Outside Catacombs instead of only being jumped to by name.

       It is one bit, FLAG_ASAG_DEAD, and everything the option is FOR is
       somebody else reading it (the list is in src/catacomb_open.h): the two
       leaves stand apart, the fifteen backing polys behind the doorway stay
       lit, and the mouth offers Circle — which is the way through to the
       CATACOMBS ENTRY. The row of that name in the level column jumps straight
       INTO that room; this option is the other half of it, the APPROACH, and
       the only way to exercise the doorway's own prompt and the transition it
       starts without playing the boss.

       A one-shot grant like the items above, and it also POSES THE LEAVES
       itself. catacomb_doors_init() derives the pose from the flag on room
       entry, and on a direct jump INTO the Outside Catacombs that init has
       already run by the time the latch is consumed — so the flag on its own
       would arrive at a lit doorway with two shut doors across it. Setting the
       slide here closes that gap; it is the same call the scene makes a frame
       at a time, and the next entry to the room re-derives it from the flag.

       >>> IT DOES NOT CLAIM THE TWO HATCH KEYS, though strictly it implies
       them. <<< The only route into Asag's arena is the drop in The Hatch,
       behind both keys — but that is DBG_HAS_HATCH_KEYS' whole pair of garden
       chains, which is a great deal to smuggle into a bit about a door, and it
       is the same line that option draws for itself about the Hadad flags. Tick
       both for the honest full run; they are additive and do not fight.

       What the bit does elsewhere is wanted rather than tolerated: The Hatch
       retires its drop (src/hatch_puzzle.c) — no sign over the lip, and Circle
       there does nothing — because the arena is a one-way pocket with nothing
       left at the bottom of it. */
    DBG_ASAG_DEFEATED,       /* Asag dead: the catacomb doors stand open        */
    DBG_HAS_MEAT_SACK,       /* the Meat Plant's sack, in the inventory          */
    DBG_HAS_GAOL_KEY,        /* the key the Incinerator makes of the sack        */
    /* THE SIX CRIB FLAGS, one per crib encounter, so the Nursery's mirror cots
       (src/nursery.c) can be lit without beating six rooms of Creeps first —
       and, all six ticked, so the lifted Gula Tablet can be seen.
       Each banks that room's bit in the solved set — crib_room_solved(STATE_
       <ROOM>), the same bit the encounter sets when its tenth Creep dies — so
       the crib in that room is SOLVED too (one rock when struck, no fight).
       One-shot grants like the items above: a jump straight INTO a crib room
       has already placed its cot by the time the latch is consumed, and
       crib_room_mark_solved() settles it. */
    DBG_CRIB_ARMS,           /* Room of Arms' crib beaten   (Nursery: north)      */
    DBG_CRIB_HEADS,          /* Room of Heads' crib beaten  (Nursery: north-east) */
    DBG_CRIB_LEGS,           /* Room of Legs' crib beaten   (Nursery: south-east) */
    DBG_CRIB_BONES,          /* Room of Bones' crib beaten  (Nursery: south)      */
    DBG_CRIB_TORSOS,         /* Room of Torsos' crib beaten (Nursery: south-west) */
    DBG_CRIB_GUTS,           /* Room of Guts' crib beaten   (Nursery: north-west) */
    /* THE THREE BLOOD PEARLS, one option each, so The Head's arm switches
       (src/arm_puzzle.h) can be played without fetching them. Each is +1
       player_blood_pearls AND that pearl's sconce pickup marked TAKEN
       (world_take_sconce_pearl), so it is not there to collect a second time
       and the sconce stands lit, exactly as after a real pickup. The pickup is
       still SEEDED and then deactivated rather than not seeded at all: its
       inactive record is what lights the sconce (src/sconce.c) and what keeps
       every later pickup in the room on its saved slot. */
    DBG_PEARL_CLEAVER,       /* the Cleaver Corridor's sconce pearl              */
    DBG_PEARL_UP_DOWN,       /* the Up Down Maze's sconce pearl                  */
    DBG_PEARL_GAOL,          /* the Gaol Cells' sconce pearl                     */
    /* SHARUR'S TABLET SOLVED (src/sharur_tablet.h): the slab already shattered
       in Sharur's Trial and Ninurta's Arm in the inventory - the state a player
       who struck it five times and picked the carving up would be in. Both
       flags AND the item bit: the TAKEN flag is what keeps a second arm from
       being laid out where the slab stood, so granting the bit alone would
       put one on the floor as well as one in the pocket. A one-shot grant
       like the items above. The first Chapter 4 option. */
    DBG_SHARUR_TABLET_SOLVED,
    /* THE WINGS TABLET SOLVED (src/wings_tablet.h): its puzzle answered, the
       slab already shattered in Wingscape and Ninurta's Wings in the
       inventory - Sharur's option exactly, on the Wings Tablet's two flags
       and its item bit. */
    DBG_WINGS_TABLET_SOLVED,
    /* DESTINY'S DOOR OPEN (src/heros_plinth.h): Adapa, Hadad and Gula all
       dead and the jewel ceremony already run - the three jewels lit,
       Destiny's Door in the frame's recess and "Press O to enter" in front
       of it. Sets FLAG_ADAPA_DEAD, FLAG_HADAD_DEAD, FLAG_GULA_DEAD and
       FLAG_DESTINY_CEREMONY; nothing else. Hero's Plinth reads those live,
       so a jump straight into the room arrives with it done. It does not
       kill the bodies in their own rooms beyond what the bits say (Hadad's
       placements keep their saved state), the line the Hadad options draw. */
    DBG_DESTINY_DOOR,
    /* THE THREE MINI-BOSSES DEAD, one option each, so Destiny's Door's jewel
       ceremony (src/heros_plinth.h) can be played with any mix of them - none,
       some or all. Each sets only that boss's dead bit (FLAG_ADAPA_DEAD,
       FLAG_HADAD_DEAD, FLAG_GULA_DEAD), the same bit his or her killing blow
       sets; the ceremony is NOT run (that is DBG_DESTINY_DOOR). Listed in the
       CH4 group above DESTINY DOOR through title.c's order table - the enum
       is in the order options were added. */
    DBG_ADAPA_DEAD,
    DBG_HADAD_DEAD,
    DBG_GULA_DEAD,
    /* THE CHAMBER OF DESTINY's two west plinths (src/destiny_plinths.h),
       one option each: the prize in hand and the plinth already bare - the
       TAKEN flag as well as the grant, so the room does not offer a second.
       HAS SHARUR also puts it in the hand, as HAS GRAVE-OLVER does. */
    DBG_HAS_SHARUR,
    DBG_HAS_DESTINY_TABLET,
    /* THE LIGHTNING TABLET SOLVED (src/lightning_tablet.h): its squares
       turned true, the slab already shattered in Lightnings Edge and the
       Lightning Bolt in the inventory - the Wings Tablet's option exactly,
       on the Lightning Tablet's two flags and its item bit. Listed after
       WINGS SOLVED through title.c's order table. */
    DBG_LIGHTNING_TABLET_SOLVED,
    /* THE DESTINY TABLET SOLVED (src/destiny_tablet.h): its words set, the
       slab shattered in Destinys Cabin and the Fake Tablet of Destinies in
       the inventory - the Lightning Tablet's option on the Destiny Tablet's
       two flags and its item bit. "CABIN SOLVED", not "DESTINY ...": the
       Chamber's DESTINY DOOR and HAS DESTINY TAB already use the word. */
    DBG_DESTINY_TABLET_SOLVED,
    /* THE NINURTA STATUE SOLVED (src/ninurta_statue.h): all four tablets
       solved and shattered (each one's BROKEN and TAKEN flags, as their own
       options set them) AND all four carvings already put back into the
       statue - so the four items are NOT in the inventory (the statue spent
       them), the statue stands whole and the gold gate is unlocked. Wins over
       the four tablet options' item grants. */
    DBG_NINURTA_STATUE_SOLVED,
    /* MEDPACKS_MAX small medipacs in the inventory. Listed under the weapons
       through title.c's order table. */
    DBG_MAX_MEDPACKS,
    /* A NEW GAME PLUS ON HARD, from the jump on: every enemy at twice its health
       and Atomic Rounds to be made at any save point. NEW GAME takes no notice of
       it - that is always easy. Listed last under PLAYER in title.c's table. */
    DBG_HARD_MODE,
    DEBUG_OPT_COUNT
} DebugOpt;

/* 0 = off, 1 = on. Indexed by DebugOpt. */
extern int debug_opts[DEBUG_OPT_COUNT];

/* Menu labels, indexed by DebugOpt. Max 16 chars — the menu draws them as
   "*[X] NAME" in a 21-character column (see title_init). */
extern const char *const debug_opt_names[DEBUG_OPT_COUNT];

#define DEBUG_GRAVEOLVER_ROUNDS 999   /* reserve granted by DBG_HAS_GRAVEOLVER */

/* What reset_game() is to start game_flags2 at: the two New Game Plus bits while a
   jump with DBG_HARD_MODE is on its way, else 0. Earlier than the grants, because
   the enemies are spawned in between. */
int  debug_opts_start_flags2(void);
void debug_opts_arm_grants(void);    /* debug menu: a jump is starting */
void debug_opts_apply_grants(void);  /* main.c: room is up — consume the latch */

#endif
