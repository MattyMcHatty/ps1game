#ifndef SAVEGAME_H
#define SAVEGAME_H

#include <stdint.h>
#include "player.h"   /* MAX_AMMO_TYPES: the per-type reserve array below */
#include "menu.h"     /* MENU_ITEM_CELLS: the inventory arrangement below */
#include "world.h"    /* WorldDelta */

/* The game's on-card save, plus the helpers that manage the PlayStation
   directory structure around it.

   ONE BLOCK. A save is a header frame, an icon frame, the SaveData frame and
   then the WorldDelta, which is a few hundred bytes — so it all fits in the 61
   frames a single block has left over. Up to v11 the world went on the card as
   a raw 37,920-byte memcpy of every room's entity arrays and took FIVE blocks;
   see the note at the top of the WorldDelta declaration in world.h for why
   almost none of that carried any information. */

#define SAVE_MAGIC     0x47524F56u   /* 'VORG' — our save signature */
#define SAVE_VERSION   40            /* v40: nessies_dead is a uint16_t.
                                        Ribcage's four Nessies took the
                                        whole-game total to nine, past the
                                        byte; widening it moves every later
                                        WorldDelta field, so the bump
                                        rejects a v39 save rather than
                                        misreading it.
                                        v39: a third tank, Hell Hath No
                                        Fury's (OD_TANK_HHNF). Same layout,
                                        but a v38 save holds 0 in that byte
                                        and would load the tank dry, so the
                                        bump rejects it rather than
                                        misreading it.
                                        v38: a tank per oil dispenser. The
                                        Neck has a second tank with its own
                                        oil, so disp_oil is a byte per OdTank
                                        now instead of one int32 - the same
                                        four bytes, but no longer one number.
                                        v37: Scattershot Rounds. A third
                                        AmmoType makes ammo[] one int longer,
                                        which moves every field after it (and
                                        loaded/loaded_type shrink to int16 to
                                        pay for it); the bump rejects a v36
                                        save rather than misreading it.
                                        v36: kennels. Which of the
                                        Kennels' four levers are down, and
                                        which of its eight caged dogs are dead
                                        (src/kennels_puzzle.h), packed into one
                                        field - a second would not fit the
                                        frame. The cell gates are derived from
                                        the levers on entry. SaveData grew by
                                        one field after arm_pearls, so the bump
                                        rejects a v35 save rather than
                                        misreading it.
                                        v35: arm_pearls. Which of The
                                        Head's eight arm switches hold a Blood
                                        Pearl (src/arm_puzzle.h). SaveData
                                        grew by one field at its end-of-world
                                        group, so the bump rejects a v34 save
                                        rather than misreading it.
                                        v34: blood_pearls. The Blood Pearl
                                        was a bit in `items`; there are three
                                        to find now, so it is a counter beside
                                        hatch_keys. SaveData grew, which moves
                                        every field after it; the bump is what
                                        rejects a v33 save rather than
                                        misreading one.
                                        v33: lumberers_dead is a uint16_t.
                                        The Shelf's two Lumberers take the
                                        whole-game total to nine against the
                                        eight bits the field had, so
                                        WD_MAX_LUMBERERS went 8 -> 16 and
                                        MAX_LUMBERERS 7 -> 9 - v29's widening
                                        of crawlers_dead, again. The delta
                                        grew, so delta_size already rejects a
                                        v32 save; the bump makes the reason
                                        legible. The Shelf is room 45, the
                                        last, so its placements append and no
                                        older bit moves.
                                        v32: flags2. game_flags filled at bit
                                        31 and the Zig Zag Tomb's east door
                                        needed a 33rd, so GameFlags 32..63
                                        ride in a second word beside `flags`
                                        (player.h, "BIT 32 ON"). SaveData
                                        grew, which moves every field after
                                        it; the bump is what rejects a v31
                                        save rather than misreading one.
                                        v31: sb_gates. The Sliding Bars Room's
                                        four sliding gates stay where the player
                                        left them, and a room placed by its own
                                        init has nowhere in the world delta to
                                        keep that. The WorldDelta is unchanged
                                        in SHAPE, so the bump is the only thing
                                        that rejects a v30 save.
                                        v30: incin_tray_pearl. The Blood Pearl
                                        will not burn; the Incinerator spits it
                                        onto its east tray instead, as a pickup
                                        spawned at run time. The world delta
                                        only records what world_seed_room()
                                        placed, so without this a save made
                                        before picking it up would lose it. The
                                        WorldDelta is unchanged in SHAPE, so the
                                        bump is the only thing that rejects a
                                        v29 save.
                                        v29: crawlers_dead is a uint16_t. The
                                        North Chamber's two Crawlers take the
                                        whole-game total to nine against the
                                        eight bits the field had, so
                                        WD_MAX_CRAWLERS went 8 -> 16 and
                                        MAX_CRAWLERS 7 -> 9 — v23's widening of
                                        living_statues_dead, again. The delta
                                        grew, so delta_size already rejects a
                                        v28 save; the bump makes the reason
                                        legible. The North Chamber is room 33,
                                        the last, so its placements append and
                                        no older bit moves;
                                    v28: WorldDelta.cribs_solved — WHICH ROOMS'
                                        CRIB ENCOUNTERS HAVE BEEN BEATEN. A new
                                        word in the delta, so delta_size already
                                        rejects a v27 save (savegame.c checks
                                        it); the bump is beside it so the reason
                                        is written down where a reader looks.

                                        >>> IT IS THE FIRST PERSISTENT THING IN
                                        THIS GAME THAT COULD NOT BE A GameFlag,
                                        AND THAT IS WORTH READING BEFORE THE
                                        NEXT PUZZLE. <<< SaveData.flags is 32
                                        bits and 31 are spent — FLAG_ASAG_DEAD
                                        is bit 30 and player.h's _Static_assert
                                        is one flag from firing. The crib
                                        mechanic is going into several rooms, so
                                        it needs a SET of bits rather than one,
                                        and the WorldDelta is where sets of bits
                                        live. Keyed by room_index() and NOT by
                                        canonical_index() like every entity
                                        field, because a crib is placed by its
                                        room's init and has no stable whole-game
                                        ordinal; src/crib.h has the argument.
                                        Its Creeps cost the format NOTHING —
                                        they are transient, like the spider's
                                        webs, and carry no save state at all
                                        (src/creep.h);
                                    v27: WorldDelta.lumberers_dead — the Tomb's
                                        Lumberers are a new global area-tagged
                                        ENTITY CATEGORY, so the delta grew a
                                        byte and delta_size moved with it,
                                        exactly as v25's crawlers_dead did. That
                                        alone already rejects older saves
                                        (savegame.c checks it); the version is
                                        bumped beside it so the reason is
                                        written down where a reader looks.
                                        v26: incin_slot/incin_count — what the
                                        Incinerator is holding. It is the only
                                        machine in the game that takes an item
                                        OUT of the inventory and can give it
                                        back, so a save that forgot it would
                                        destroy the item on a load without ever
                                        burning it. Two fields because ammo goes
                                        in as a QUANTITY (up to INC_AMMO_MAX)
                                        and the slot alone cannot say how much.
                                        v25: WorldDelta.crawlers_dead — the
                                        Catacombs' crawlers are a new global
                                        area-tagged ENTITY CATEGORY, so the
                                        delta grew a byte and delta_size moved
                                        with it. That alone already rejects
                                        older saves (savegame.c checks it), but
                                        the version is bumped beside it the way
                                        v5's tentacle array was, so the reason
                                        is written down where a reader looks.
                                        v24: disp_oil — what is left in the
                                        Catacombs oil dispenser. It refills the
                                        Helluminator out of a hundred-unit tank
                                        that does not come back, so a save that
                                        forgot it would make the resource free:
                                        save in the room, load, and the tank is
                                        full again. A SECOND scalar rather than
                                        a WorldDelta field, on v20's reasoning
                                        for `oil` itself — it is one number for
                                        the one refill point in the game, not a
                                        per-instance entity state, and
                                        src/oil_dispenser.h says what has to
                                        change the day a second dispenser ships.
                                        The WorldDelta is unchanged in SHAPE, so
                                        the delta_size check cannot catch a v23
                                        save: the bump is the only thing that
                                        does;
                                    v23: living_statues_dead is a uint16_t.
                                        THE HATCH stands a Living Statue on each
                                        of its four corner plinths, taking the
                                        whole-game total to ten against the eight
                                        bits the field had, so
                                        WD_MAX_LIVING_STATUES went 8 -> 16 with
                                        it and MAX_LIVING_STATUES 6 -> 10. The
                                        WorldDelta grew a byte, so delta_size
                                        would already reject a v22 save; the bump
                                        makes the reason legible. The four
                                        placements themselves needed no format
                                        change — The Hatch is room 25, AFTER the
                                        Keystone Maze, so canonical_index appends
                                        them at bits 6..9 and no older save's
                                        bits move;
                                    v22: ASAG'S ARENA. Two shape changes,
                                        both of them reservations rather than
                                        features, and taken TOGETHER on purpose
                                        so the fight itself costs no third bump:
                                          - WORLD_NUM_ROOMS 26 -> 27, which grows
                                            the delta by one 10-byte RoomDelta;
                                          - a new `asags_dead' byte, which is
                                            written as zero until there is a boss
                                            to kill. Adding the entity later then
                                            fills in the encode and decode halves
                                            of world.c and changes NOTHING about
                                            the card format.
                                        delta_size would already reject a v21
                                        save on the first of those; the bump
                                        makes the reason legible;
                                    v21: mushrooms_dead is a uint16_t. The
                                        Greenhouse's flood puts FOUR more
                                        Mushroom Heads in the game, taking the
                                        whole-game total to nine against the
                                        eight bits the field had, so
                                        WD_MAX_MUSHROOMS went 8 -> 16 with it.
                                        The WorldDelta grew a byte, so
                                        delta_size would already reject a v20
                                        save; the bump makes the reason
                                        legible. Nothing else about the flood
                                        needed a format change — the Valve
                                        Handle is a bit in the `items` word,
                                        FLAG_GREENHOUSE_FLOOD a bit in the
                                        `flags` word, and the five new vine
                                        curtains fit the eight vine_health
                                        bytes that already existed;
                                    v20: oil — the Helluminator's fuel. It is
                                        NOT an AmmoType (see player.h), so it
                                        could not ride in the existing ammo[]
                                        array and SaveData grew a field. The
                                        WorldDelta is unchanged in SHAPE, so the
                                        delta_size check cannot catch a v19 save:
                                        the bump is the only thing that does.
                                        The new weapon itself needed nothing —
                                        `weapons` is a bitmask and a third bit is
                                        free — and the Greenhouse's button puzzle
                                        needed nothing either, since its flag is
                                        a bit in the `flags` word that is already
                                        saved wholesale;
                                    v19: vine_health + valve_present. Both
                                        widen the WorldDelta, so delta_size
                                        already rejects a v18 save; the bump is
                                        what makes the reason legible.
                                    v18: hatch_keys — the Keystone Maze's
                                        plinth reward is a Hatch Key now, not a
                                        box of Flame Rounds, and it is COUNTED
                                        (two keys share one inventory slot), so
                                        SaveData grew a field. Nothing about the
                                        WorldDelta changed, so the delta_size
                                        check cannot catch a v17 save: the bump
                                        is the only thing that does;
                                        v17: a FIFTH Hadad — the West Corridor's
                                        RETURN, the corner ambush walked the
                                        other way round under FLAG_HADAD_TWO. It
                                        shares its room with the ambush, so it
                                        takes the bit pair immediately after it
                                        (world.c's seed order IS the tie-break
                                        inside a room) and every LATER Hadad's
                                        pair moves one to the right — the v16
                                        reorder again. It also overflowed
                                        hadads_state, which is now a uint16_t,
                                        so this time the delta_size check would
                                        catch a v16 save on its own; the bump
                                        still makes the reason legible;
                                        v16: a FOURTH Hadad — the Reception's
                                        ceiling drop. The WorldDelta did not
                                        change SHAPE, so the delta_size check
                                        cannot catch this one and the bump is
                                        the only thing that does: hadads_state
                                        indexes instances in room_areas[] order
                                        and Reception (room 2) is EARLIER than
                                        every other Hadad's room, so every
                                        existing save's dead/spent bits now sit
                                        one pair to the left of what they
                                        describe. >>> A SILENT REORDER OF AN
                                        EXISTING FIELD NEEDS A BUMP JUST AS
                                        MUCH AS A NEW ONE DOES. <<<
                                        v15: the WorldDelta gained hadads_state
                                        — TWO bits per instance rather than the
                                        usual one, because Hadad can be spent as
                                        well as dead (see world.h and hadad.h).
                                        Same reasoning as the v14 bump below:
                                        the delta_size check would already have
                                        rejected a v14 save, and the bump makes
                                        the reason legible;
                                        v14: the WorldDelta gained
                                        mushrooms_dead (the Mushroom Head, one
                                        bit per instance of a global
                                        area-tagged array — see world.h). The
                                        delta_size check alone would already
                                        have rejected a v13 save, since the
                                        struct grew a byte; the bump makes the
                                        reason legible rather than implicit;
                                        v13: the inventory GRID ARRANGEMENT
                                        (item_order) — items now land in the
                                        first free cell and the player can
                                        rearrange them, so where each one sits is
                                        no longer implied by its item ID;
                                        v12: one block — the raw world blob is
                                        replaced by a WorldDelta rebuilt through
                                        world_seed_room();
                                        v11: 5-block chain (the garden stairs,
                                        room 12, outgrew four);
                                        v10: persistent puzzle/world flag word
                                        (game_flags — the piano puzzle);
                                        v9: per-type ammo reserves + chambered
                                        type (Flame Rounds); v8: 4-block chain
                                        (the library, room 9, outgrew three);
                                        v7: ItemPickup carries a per-pickup
                                        rounds amount; v6: chain generalised to N
                                        blocks (the 7th room outgrew two);
                                        v5: tentacle array; v4: item inventory;
                                        v3: two blocks */
#define SAVE_MAX_SLOTS 15            /* blocks 1..15 are usable for saves */

/* Bytes a single block has left for the world delta, after the title, icon and
   SaveData frames. savegame.c static-asserts sizeof(WorldDelta) against this —
   at ~160 bytes there is room for roughly fifty times the current world. */
#define SAVE_DELTA_MAX_BYTES  (61 * 128)

typedef struct {
    uint32_t magic;
    uint32_t version;
    int32_t  area;                  /* GameState of the room being saved in */
    int32_t  cam_x, cam_y, cam_z, cam_rot;
    int32_t  health;
#define SAVE_AMMO_TYPES 3
    int32_t  ammo[SAVE_AMMO_TYPES]; /* reserve ammo: Standard, Flame, Scattershot.
                                       The Atomic Rounds are in ammo_atomic. */
    /* 16 bits each, not 32: SaveData fills its 128-byte frame exactly, and the
       third AmmoType's slot in ammo[] above had to come from somewhere. Both
       are tiny (0..GRAVEOLVER_CAPACITY, 0..MAX_AMMO_TYPES-1), and the pair
       still occupies one aligned word. */
    int16_t  loaded;                /* rounds in the Grave-olver cylinder */
    int16_t  loaded_type;           /* AmmoType currently chambered */
    int32_t  weapons;               /* owned-weapon bitmask */
    int32_t  keys;                  /* held-key bitmask */
    int32_t  items;                 /* held non-key item bitmask (player_items) */
    int16_t  hatch_keys;            /* hatch keys carried, 0..HATCH_KEYS_MAX */
    int16_t  ammo_atomic;           /* Atomic Rounds in reserve. The high half of
                                       what was an int32 hatch_keys (0..2), so a
                                       v40 save from before it reads as none and
                                       no version bump was needed. */
    int16_t  blood_pearls;          /* Blood Pearls carried, 0..BLOOD_PEARLS_MAX */
    int16_t  medpacks;              /* small medipacs carried, 0..MEDPACKS_MAX.
                                       Taken from the high half of what was an
                                       int32 blood_pearls (0..3), so a v40 save
                                       from before it reads as 0 medipacs and
                                       no version bump was needed. */
    int32_t  oil;                   /* Helluminator oil, 0..HELL_OIL_MAX      */
    uint8_t  disp_oil[4];           /* what is left in each oil dispenser's
                                       tank, 0..OD_OIL_MAX, indexed by OdTank
                                       (src/oil_dispenser.h; savegame.c asserts
                                       OD_TANK_COUNT fits). Bytes, not an
                                       int32 each: SaveData fills its frame,
                                       and 100 fits a byte. Beside `oil`
                                       because the two are the same substance in
                                       two places, and a reader checking one
                                       should trip over the other. */
    int32_t  incin_slot;            /* MENU_SLOT_* sitting on the Incinerator's
                                       conveyor, or -1 when it is empty.       */
    int32_t  incin_count;           /* how many of it: rounds for the three ammo
                                       slots (1..INC_AMMO_MAX), else 1. Beside
                                       `incin_slot` and meaningless without it —
                                       see src/incinerator.h's hopper note.    */
    int32_t  incin_tray;            /* what is waiting on the Incinerator's
                                       EAST tray: bit INC_TRAY_* (the Blood
                                       Pearl, the Gaol Key). The pickups they
                                       show as are spawned at run time, which
                                       the world delta cannot record, so this
                                       is what brings them back. Was the 0/1
                                       incin_tray_pearl; the pearl is bit 0, so
                                       v31 saves read the same without a bump. */
    int32_t  sb_gates;              /* the Sliding Bars Room's four gates: bit
                                       i = gate i+1 is at its MOVED spot. See
                                       THE GATES in src/sliding_bars_room.c.  */
    int32_t  arm_pearls;            /* The Head's arm switches: bit i = switch
                                       i (south to north) holds a Blood Pearl.
                                       The pearls are out of the inventory, so
                                       without this a save would lose them.  */
    int32_t  kennels;               /* the Kennels (src/kennels_puzzle.h):
                                       bits 0..3  lever i+1 (north to south)
                                                  is DOWN;
                                       bits 8..15 demon_dogs[i] is dead. The
                                       room is not a world.c hostile room, so
                                       the world delta never sees its dogs.
                                       ONE field because SaveData is at its
                                       128-byte frame (the assert in
                                       savegame.c); the next room-owned byte
                                       has room in bits 16..31 here.          */
    int32_t  flags;                 /* persistent GameFlag bitmask (game_flags) */
    int32_t  flags2;                /* ...and GameFlags 32..63 (game_flags2).
                                       See "BIT 32 ON" in player.h.          */
    uint8_t  item_order[MENU_ITEM_CELLS];  /* inventory grid: cell -> item ID + 1,
                                       0 = empty. Purely the ARRANGEMENT; what is
                                       held still comes from keys/items/ammo
                                       above, and menu_inventory_load reconciles
                                       the two. */
    uint32_t counter;               /* playthrough save count INCLUDING this save
                                       (mirrors player_save_count; restored on load) */
    uint32_t delta_size;            /* byte size of the WorldDelta in the frames
                                       after this one; must equal
                                       sizeof(WorldDelta) for the save to load.
                                       Unlike the old world_size this only moves
                                       when a ROOM or an entity CATEGORY is
                                       added — growing an entity struct no longer
                                       invalidates saves. */
} SaveData;                          /* well under 128 bytes */

/* The title of the save the end credits write. The menus that list saves draw it
   in rainbow (rainbow_text_draw), and every save made from it: SaveSlotInfo.ngp. */
#define SAVE_TITLE_NEW_GAME_PLUS "NEW GAME PLUS"

typedef struct {
    int  used;                      /* 1 if this entry holds one of our saves */
    int  block;                     /* card block 1..15 */
    char title[33];                 /* human title shown in the menu */
    int  ngp;                       /* 1 = a New Game Plus, or a continuation */
} SaveSlotInfo;

/* FLAG_HARD_MODE as the staged load will have it, as a game_flags2 mask; 0 when no
   load is staged. For reset_game(), which runs before the save is applied but has
   to set every enemy's health down at the right difficulty. */
int savegame_pending_hard(void);

/* Snapshot the live game state into sd. */
void savegame_capture(SaveData *sd);

/* Enumerate our saves on the card in `port` into out[0..max-1].
   Returns the count (>= 0) or a negative MC_* error. */
int  savegame_list(int port, SaveSlotInfo *out, int max);

/* Lowest unused block (1..15), 0 if the card is full, or a negative MC_* error. */
int  savegame_free_block(int port);

/* Write sd into `block` (1..15) with the given display title.
   Returns MC_OK or a negative MC_* error. */
int  savegame_write(int port, int block, const SaveData *sd, const char *title);

/* Read the SaveData stored in `block` (1..15), validating magic/version.
   Returns MC_OK or a negative MC_* error. */
int  savegame_read(int port, int block, SaveData *sd);

/* Loading happens in two steps because entering an area overwrites the camera
   and player state: stage_load() stashes a SaveData at selection time (title
   screen), then apply_pending() — called by main.c once the destination area
   is fully initialised — copies it over the live game state. apply_pending()
   is a no-op when nothing is staged, so normal transitions are unaffected. */
void savegame_stage_load(const SaveData *sd);
void savegame_apply_pending(void);

#endif
