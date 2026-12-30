#!/usr/bin/env python3
"""
check_tex_banks.py - verify every texture bank mask against the real call graph.

WHY THIS EXISTS
---------------
src/texmgr.c holds one texture BANK at a time instead of the whole map (see the
long note in src/texmgr.h, and src/area_bank.h for which room is in which bank).
Each registering module declares the banks its textures belong to with a
texmgr_set_bank() call at the top of its *_load_assets().

>>> GETTING THAT MASK WRONG IS SILENT. <<< texmgr_upload() on an entry whose
bank is not loaded does nothing at all: no crash, no message. The room simply
draws with whatever the PREVIOUS room left in that VRAM page, which looks like a
texturing bug and sends you to tools/VRAM_MAP.txt, which will tell you
everything is fine. It is the same failure sound_play() has on an evicted clip
and it needs the same answer: do not reason about the masks, check them.

AND THE MASKS ARE NOT GUESSABLE. Rooms borrow each other's textures through
narrow uploaders and those chains cross the map:

    garden_stairs_upload_textures() -> delivery_upload_brick_wall()
                                    -> east_stairwell_upload_chnlnk()
    delivery_restore_textures()     -> garden_stairs_upload_grss_gs()
    outside_catacombs_upload_...()  -> conservatory_upload_con_tile()

So the DELIVERY AREA's registrations are needed in the garden's bank, the GARDEN
STAIRS' in the mansion's, and the CONSERVATORY's in both. Three of the six banks
contain modules from the other side of the map.

WHAT IT DOES
------------
  1. Parses every function in src/*.c that calls texmgr_upload() or another
     upload/restore function, building a call graph.
  2. For each AREA, walks that graph from the entry points listed in AREAS
     below and collects the MODULES whose own registrations get uploaded.
  3. Reads the declared texmgr_set_bank(...) mask out of each module.
  4. Fails if a declared mask does not cover every area that reaches it.

It also prints what each bank's set adds up to, from the .tim sizes on disc.
That used to be the number to watch (the PEAK bank set free-at-rest). Since
November 2026 texmgr STREAMS each TIM at its upload and holds only pinned ones
(src/texmgr.h STREAMING), so the figures are now the bytes each area may read
across its doors, not RAM held, and a short mask only misplaces a PINNED
texture. tools/heap_budget.py charges what is really held.

RUN IT AFTER TOUCHING ANY *_upload_* OR *_restore_* FUNCTION, and after adding
a room. Exit status is non-zero on a mismatch, so it can gate a build.

    py tools/check_tex_banks.py

MAINTENANCE: AREAS below is hand-kept and must match area_bank_of() in
src/area_bank.c. There is no way to derive it - which room is in which bank is
a design decision, not a fact about the code - so a new room needs a line in
both. The script checks that every *_upload_textures() in src/ is listed in
SOME area and complains if one is orphaned, which is the half that can be
automated.
"""
import os
import re
import sys
import glob
import struct
import xml.etree.ElementTree as ET

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC = os.path.join(ROOT, "src")

# --- the areas, and the uploader each of their rooms runs on entry ----------
# Keep in step with area_bank_of() in src/area_bank.c.
AREAS = {
    "MANSION": [
        "delivery_restore_textures", "delivery_upload_brick_wall",
        "kitchen_restore_textures", "reception_upload_textures",
        "piano_room_upload_textures", "conservatory_upload_textures",
        "hall_2f_upload_textures", "master_bedroom_upload_textures",
        "east_hall_upload_textures", "library_upload_textures",
        "library_destroyed_upload_textures", "east_stairwell_upload_textures",
        "attic_stairwell_upload_textures", "attic_exit_upload_textures",
        "west_corridor_upload_textures",
        # main.c streams the spider pair into every room but the flower rooms
        # and the arena.
        "spiders_upload_textures",
        # ...and the ZOMBIE pair, on its own line because it is its own pair of
        # slots (x704/x768 y128, which the crawler's second sheet takes). It is
        # listed under MANSION and nowhere else, and that is exact rather than
        # approximate: main.c gates the call on
        # area_bank_of(pending_area) & TEXBANK_MANSION, so it genuinely does not
        # run in the garden, the arena or the Catacombs. Widening that gate
        # means widening this list AND the mask in zombies_load_textures, which
        # would make ~34 KB of zombie sprites resident in banks that never draw
        # one.
        "zombies_upload_textures",
        # ...and ADAPA (src/adapa.c), which main.c uploads on entry to the
        # Piano Room and the Library and nowhere else. Both are MANSION rooms.
        "adapas_upload_textures",
    ],
    "GARDEN": [
        "garden_stairs_upload_textures", "fountain_square_upload_textures",
        "outside_catacombs_upload_textures", "maze_one_upload_textures",
        "maze_two_upload_textures", "keystone_maze_upload_textures",
        "chain_room_upload_textures", "the_hatch_upload_textures",
        "rear_gate_upload_textures",
        "spiders_upload_textures", "rafflesias_upload_textures",
    ],
    "RABISU": ["garden_courtyard_upload_textures", "spiders_upload_textures"],
    "WEST_GARDEN": ["stables_upload_textures", "greenhouse_upload_textures",
                    "rafflesias_upload_textures"],
    "ASAG": ["asag_arena_upload_textures"],
    # Chapter 3. The Up Down Maze registers nothing of its own: its uploader
    # calls the Catacombs Entry's two NARROW ones, so listing it here is what
    # makes the walk below reach them from this area as well.
    # main.c streams the CRAWLER's sheet into both Catacombs rooms, in the same
    # line and on the same terms that it streams the spider pair everywhere else
    # and the flowers into the garden rooms — one enemy's art per room entry into
    # the shared x320 y128 slot.
    "CATACOMBS": ["catacombs_entry_upload_textures",
                  "up_down_maze_upload_textures",
                  "incinerator_room_upload_textures",
                  # The Tomb registers nothing of its own either, and it is the
                  # first room besides the burial hall to draw the LOCULUS -
                  # hence the third narrow uploader on catacombs_entry.c that
                  # the walk below reaches through this entry.
                  "tomb_upload_textures",
                  "room_of_arms_upload_textures",
                  # THE PIT, the chapter's sixth room, and the SECOND to own a
                  # texture rather than only borrow: rusty.tim, the ironwork
                  # lining the shaft, on x704 y0. The walk reaches
                  # catacombs_entry.c's cobble and inner-door uploaders through
                  # this entry as the four rooms above do, and it is also what
                  # proves the_pit.c's own texmgr_set_bank(TEXBANK_CATACOMBS) is
                  # the right mask rather than a guess.
                  "the_pit_upload_textures",
                  # THE NORTH CHAMBER, the chapter's seventh room: owns
                  # ladder.tim (on the incinerator's page) and borrows cobble,
                  # the inner door and the bars through their narrow uploaders.
                  "north_chamber_upload_textures",
                  # THE ROOM OF HEADS, the chapter's eighth room: owns heads.tim
                  # (on the arms' page) and borrows cobble and the inner door.
                  "room_of_heads_upload_textures",
                  # THE CLEAVER CORRIDOR, the chapter's ninth room, at the top of
                  # the North Chamber's ladder: owns nothing, borrows cobble and
                  # the inner door, and the ladder through
                  # north_chamber_upload_ladder().
                  "cleaver_corridor_upload_textures",
                  # THE CRUCIFIX CORRIDOR, the chapter's tenth room, off the Up
                  # Down Maze's lower storey: owns nothing, borrows cobble, the
                  # inner door and the sconce's page.
                  "crucifix_corridor_upload_textures",
                  # THE SLIDING BARS ROOM, the chapter's eleventh room, off the
                  # Crucifix Corridor's cross arm: owns nothing, borrows cobble,
                  # the inner door, the loculus, the incinerator panel and the
                  # bars.
                  "sliding_bars_room_upload_textures",
                  # THE ROOM OF LEGS, the chapter's twelfth room, off the Sliding
                  # Bars Room's north-east door: owns legs.tim (on the arms'
                  # page, the heads' terms) and borrows cobble and the inner door.
                  "room_of_legs_upload_textures",
                  # THE MEAT PLANT, the chapter's thirteenth room, off the Sliding
                  # Bars Room's south-east door: owns nothing, and borrows rusty
                  # (The Pit's), the legs (the Room of Legs') and the inner door.
                  "meat_plant_upload_textures",
                  # THE ROOM OF BONES, the chapter's fourteenth room, off the Meat
                  # Plant's west alcove: owns bones.tim (on the arms' page, the
                  # legs' terms) and borrows cobble and the inner door.
                  "room_of_bones_upload_textures",
                  # CLEAVER L, the chapter's fifteenth room, off the Meat Plant's
                  # south alcove: owns nothing, and borrows cobble, the inner
                  # door and rusty (The Pit's, for the blades).
                  "cleaver_l_upload_textures",
                  # THE ZIG ZAG TOMB, the chapter's sixteenth room, off the
                  # Crucifix Corridor's south door: owns nothing, and borrows
                  # cobble, the inner door, the loculus and the bars.
                  "zig_zag_tomb_upload_textures",
                  # THE H CORRIDOR, the chapter's seventeenth room, off the Zig
                  # Zag Tomb's south door: owns nothing, and borrows cobble,
                  # the inner door and the ladder (the North Chamber's).
                  "h_corridor_upload_textures",
                  # THE ROOM OF TORSOS, the chapter's eighteenth room, off the H
                  # Corridor's south door: owns torsos.tim (on the arms' page,
                  # the legs' and bones' terms) and borrows cobble and the inner
                  # door.
                  "room_of_torsos_upload_textures",
                  # THE SHELF, the chapter's nineteenth room, up the H
                  # Corridor's ladder: owns shelf_incinerator.tim (the
                  # incinerator's art on the arms' page) and borrows cobble, the
                  # inner door, the ladder and the bars.
                  "the_shelf_upload_textures",
                  # THE GAOL ENTRY, the chapter's twentieth room, off the Up
                  # Down Maze's east-upper door: owns gaol door.tim (4bpp on
                  # the arms' page, its own palette) and borrows cobble, the
                  # inner door and the bars.
                  "gaol_entry_upload_textures",
                  # THE GAOL CELLS, the chapter's twenty-first room, through
                  # the Gaol Entry's gaol door: owns gaol_mud.tim (Asag's mud
                  # again, on the crib's page and palette) and borrows cobble,
                  # the inner door, the bars and the gaol door.
                  "gaol_cells_upload_textures",
                  # THE NURSERY, the chapter's twenty-second room, through the
                  # Gaol Cells' south door: owns nothing. Borrows cobble and the
                  # inner door, the gula tablet through the Gula Tablet prop's
                  # uploader (gula tablet.tim, 4bpp on the arms' page, its own
                  # palette) and the crib's page through the crib's.
                  "nursery_upload_textures",
                  # THE ROOM OF BABY NAMES, the chapter's twenty-third room,
                  # through the Gaol Cells' east door: owns baby names.tim
                  # (4bpp on the arms' page, its own palette) and borrows
                  # cobble, the inner door and the sconce's gold.
                  "room_of_baby_names_upload_textures",
                  # THE DEAD END, five rooms on one module behind the Room of
                  # Baby Names' named doors: cobble and the inner door only.
                  "dead_end_upload_textures",
                  # THE THROAT, behind the Room of Baby Names' ANTONI door:
                  # the Dead End's corridor, cobble and the inner door only.
                  "throat_upload_textures",
                  # THE ROOM OF GUTS, behind the Throat's south door: owns
                  # guts.tim (4bpp on the arms' page, its own palette).
                  "room_of_guts_upload_textures",
                  # THE NECK, behind the Room of Baby Names' blank-plate door:
                  # cobble and the inner door only.
                  "neck_upload_textures",
                  # THE HEAD, behind the Neck's east door: owns lamashtu
                  # pearl.tim, and reaches arm_switch_upload_texture().
                  "the_head_upload_textures",
                  # THE KENNELS, behind the Nursery's west door: owns gula
                  # codes.tim, and reaches the gula tablet's and the bars'.
                  "kennels_upload_textures",
                  # THE LAMASHTU ARENA, behind The Head's east door: the
                  # Tomb's three, cobble, the loculus and the inner door.
                  "lamashtu_arena_upload_textures",
                  # THE SEAL, where the arena fades to on her death: owns
                  # seal.tim (4bpp on the crib's page, Lamashtu's palette).
                  "seal_upload_textures",
                  "crawlers_upload_textures",
                  # ...and the LUMBERER, which main.c streams into the TOMB in
                  # the crawler's place rather than beside it: the two share
                  # every VRAM rectangle, so exactly one of them is in the pages
                  # at a time and no Catacombs room may hold both. Listed here
                  # for the same reason the crawler is - the module registers its
                  # own art, so this entry is what puts it in this area's bank.
                  "lumberers_upload_textures",
                  # ...and the MAGGOT (src/maggot.c), uploaded by main.c on entry
                  # to every room in this bank. Its page is owned outright, so
                  # unlike the two above there is no donor to arbitrate with.
                  "maggots_upload_textures"],
    # CHAPTER 4, behind the Seal's white.
    "UNDERWORLD": [
                  # DESCENT TO HELL, where the Seal's white lands: owns lava.tim
                  # and hell bg.tim (both 4bpp) and borrows nothing.
                  "descent_to_hell_upload_textures",
                  # HELL HATH NO FURY, where the Descent's white lands: owns
                  # volcanic.tim, borrows the Descent's lava and (through the
                  # sky, underworld_sky.c) its hell bg, cobble and the inner
                  # door (the Catacombs Entry's) and the seal (the Seal's).
                  "hell_hath_no_fury_upload_textures",
                  # SHARUR'S TRIAL, behind its south-west door: owns rocks.tim,
                  # borrows HHNF's volcanic, the Descent's lava, cobble and the
                  # inner door (the Catacombs Entry's) and the sky's hell bg.
                  "sharurs_trial_upload_textures",
                  # LAVA U, behind Sharur's south and south-west doors: owns
                  # nothing - HHNF's volcanic, the Descent's lava, Sharur's
                  # rocks (sharurs_trial_upload_rocks) and the sky's hell bg.
                  "lava_u_upload_textures",
                  # WINGSCAPE, behind HHNF's north-west door: owns no room
                  # texture - Lava U's three plus the Catacombs Entry's inner
                  # door - and uploads the Wings Tablet's own art.
                  "wingscape_upload_textures",
                  # HERO'S PLINTH, between Sharur's Trial and Wingscape: owns
                  # Destiny's Door's frame and the door; borrows the volcanic,
                  # the lava and the inner door.
                  "heros_plinth_upload_textures",
                  # THE CHAMBER OF DESTINY, behind Destiny's Door: owns the
                  # marble, the night sky and the Ninurta tablet; borrows the
                  # door through heros_plinth_upload_destiny_door.
                  "chamber_of_destiny_upload_textures",
                  # A WOMAN SCORNED, behind HHNF's north-east door: owns
                  # nothing - Lava U's three plus the Catacombs Entry's inner
                  # door; inr_dbl_dr is the kitchen's, resident.
                  "a_woman_scorned_upload_textures",
                  # RIBCAGE, behind HHNF's south-east door: owns its copy of
                  # the double door (DBLDRUW); borrows volcanic, lava, rocks
                  # and the inner door; wd_dr is the fat door's, resident.
                  "ribcage_upload_textures",
                  # THE LAVA MAZE, behind Ribcage's north door: owns its copy
                  # of the gaol door (GAOLDRUW); borrows cobble, lava and the
                  # inner door; wd_dr is the fat door's, resident.
                  "lava_maze_upload_textures",
                  # LIGHTNINGS EDGE, behind Ribcage's east door: owns
                  # nothing; borrows volcanic and the garden gate.
                  "lightnings_edge_upload_textures",
                  # HEAVENS GATE, behind the Lava Maze's south-east door: owns
                  # five; borrows grss, the inner door and the greenhouse door.
                  "heavens_gate_upload_textures",
                  # THE TUBE, behind Heavens Gate's east door: owns nothing;
                  # borrows the rocks and the inner door.
                  "the_tube_upload_textures",
                  # DESTINYS CABIN, behind The Tube's north door: owns
                  # nothing; borrows the lava, volcanic, the stable wood,
                  # grss and the garden gate.
                  "destinys_cabin_upload_textures",
                  # STAIRWAY TO HEAVEN, behind Heavens Gate's gold gate: owns
                  # four (the anzu gate halves, the rocks and bars copies);
                  # borrows grss and Heavens Gate's bricks, stairs and leaves.
                  "stairway_to_heaven_upload_textures",
                  # THE BIRD CAGE, behind Stairway's anzu gate: owns the hay;
                  # borrows Stairway's bars and anzu gate halves.
                  "bird_cage_upload_textures",
                  # CAGED PILLARS, its second arena: owns the pillar; borrows
                  # volcanic; uploads the Anzu Enraged's skin itself.
                  "caged_pillars_upload_textures",
                  # THE SKY, its third: owns the clouds; uploads the Anzu
                  # Enlightened's skin itself.
                  "anzu_sky_upload_textures",
                  # ...and NESSIE (src/nessie.c), which main.c uploads on entry
                  # to the rooms nessie_room_has_sheet() names - Sharur's Trial
                  # today. Underworld rooms only.
                  "nessies_upload_textures",
                  # ...and the AHRIMAN (src/ahriman.c), likewise, for the rooms
                  # ahriman_room_has_sheet() names - Lava U today.
                  "ahrimans_upload_textures",
                  # ...and the GOLEM (src/golem.c), likewise, for the rooms
                  # golem_room_has_sheet() names - Wingscape today.
                  "golems_upload_textures",
                  # ...and the COLUMN (src/column.c), likewise, for the rooms
                  # column_room_has_sheet() names - the Lava Maze today.
                  "columns_upload_textures"],
    # THE END CREDITS (src/credits.c): not a room, but main.c's begin_credits()
    # runs its uploader in the same window.
    "CREDITS": ["credits_upload_textures"],
}

BIT = {"MANSION": 1 << 0, "GARDEN": 1 << 1, "RABISU": 1 << 2,
       "WEST_GARDEN": 1 << 3, "ASAG": 1 << 4, "CATACOMBS": 1 << 5,
       "UNDERWORLD": 1 << 6, "CREDITS": 1 << 7}
NAME = {v: k for k, v in BIT.items()}
CONST = {"TEXBANK_MANSION": BIT["MANSION"], "TEXBANK_GARDEN": BIT["GARDEN"],
         "TEXBANK_RABISU": BIT["RABISU"], "TEXBANK_WEST_GARDEN": BIT["WEST_GARDEN"],
         "TEXBANK_ASAG": BIT["ASAG"], "TEXBANK_CATACOMBS": BIT["CATACOMBS"],
         "TEXBANK_UNDERWORLD": BIT["UNDERWORLD"],
         "TEXBANK_CREDITS": BIT["CREDITS"],
         "TEXBANK_RESIDENT": 0}


def strip_comments(s):
    s = re.sub(r'/\*.*?\*/', ' ', s, flags=re.S)
    return re.sub(r'//[^\n]*', ' ', s)


def scan():
    """-> (fn -> module, fn -> [called fns], fn -> uploads_own_regs,
            module -> declared mask or None)"""
    fn_mod, fn_calls, fn_up, declared = {}, {}, {}, {}
    for path in sorted(glob.glob(os.path.join(SRC, "*.c"))):
        raw = open(path, encoding="utf-8", errors="replace").read()
        src = strip_comments(raw)
        mod = os.path.basename(path)[:-2]

        m = re.search(r'texmgr_set_bank\s*\(([^)]*)\)', src)
        if m:
            mask, bad = 0, []
            for tok in re.findall(r'TEXBANK_\w+', m.group(1)):
                if tok not in CONST:
                    bad.append(tok)
                mask |= CONST.get(tok, 0)
            if bad:
                sys.exit("%s: unknown bank constant %s" % (mod, ", ".join(bad)))
            declared[mod] = mask

        # Every function body at file scope. Brace-matched from the signature so
        # a nested block does not end it early.
        for sig in re.finditer(r'^[A-Za-z_][\w \*]*?\b(\w+)\s*\([^;{]*\)\s*\{', src, re.M):
            name, i, depth = sig.group(1), sig.end() - 1, 0
            while i < len(src):
                if src[i] == '{':
                    depth += 1
                elif src[i] == '}':
                    depth -= 1
                    if depth == 0:
                        break
                i += 1
            body = src[sig.end():i]
            if 'texmgr_upload' not in body and '_upload' not in body and '_restore' not in body:
                continue
            fn_mod[name] = mod
            fn_up[name] = 'texmgr_upload' in body
            fn_calls[name] = [c for c in re.findall(r'(\w+)\s*\(', body)
                              if c != 'texmgr_upload'
                              and ('_upload' in c or '_restore' in c)]
    return fn_mod, fn_calls, fn_up, declared


def closure(entries, fn_mod, fn_calls, fn_up):
    seen, mods, stack = set(), set(), list(entries)
    while stack:
        f = stack.pop()
        if f in seen or f not in fn_mod:
            continue
        seen.add(f)
        if fn_up[f]:
            mods.add(fn_mod[f])
        stack += fn_calls[f]
    return mods


def tim_sizes():
    """disc name -> resident bytes, rounded to whole sectors as CdRead reads."""
    tree = ET.parse(os.path.join(ROOT, "disc.xml"))
    out = {}

    def walk(node):
        for child in node:
            if child.tag == "dir":
                walk(child)
            elif child.tag == "file" and child.get("name", "").upper().endswith(".TIM"):
                src = child.get("source")
                if src and os.path.exists(src):
                    n = os.path.getsize(src)
                    out[child.get("name").upper()] = ((n + 2047) // 2048) * 2048
    walk(tree.find(".//directory_tree"))
    return out


def module_bytes():
    """module -> bytes its registrations hold when its bank is in."""
    sizes, out = tim_sizes(), {}
    LIT = re.compile(r'"(\\\\(?:[A-Za-z0-9_]+\\\\)?[A-Za-z0-9_ ]+\.TIM)(?:;1)?"')
    for path in sorted(glob.glob(os.path.join(SRC, "*.c"))):
        src = strip_comments(open(path, encoding="utf-8", errors="replace").read())
        mod = os.path.basename(path)[:-2]
        names = []
        for m in re.finditer(r'texmgr_register\s*\(\s*"([^"]+)"', src):
            names.append(m.group(1))
        if re.search(r'texmgr_register\s*\(\s*(?:new_tex|shared_tex|raf_tex)', src):
            for m in re.finditer(
                    r'(?:new_tex|shared_tex|raf_tex)[a-z_]*\[[^\]]*\]\s*=\s*\{(.*?)\};',
                    src, re.S):
                names += LIT.findall(m.group(1))
        tot = 0
        for n in names:
            base = n.replace('\\\\', '\\').split('\\')[-1].split(';')[0].upper()
            tot += sizes.get(base, 0)
        if tot:
            out[mod] = tot
    return out


def main():
    fn_mod, fn_calls, fn_up, declared = scan()
    sizes = module_bytes()

    # An orphan is a room-entry uploader no area runs. A PROP's uploader
    # (concrete_props_upload_textures, piano_props_upload_textures) is not one:
    # it is reached from the room uploaders that borrow it, so it shows up in
    # some area's closure. Test reachability, not the name.
    listed, reached = set(), set()
    for fns in AREAS.values():
        listed |= set(fns)
        stack, seen = list(fns), set()
        while stack:
            f = stack.pop()
            if f in seen or f not in fn_mod:
                continue
            seen.add(f)
            reached.add(f)
            stack += fn_calls[f]
    orphans = sorted(f for f in fn_mod
                     if f.endswith("_upload_textures") and f not in reached)

    needed = {}   # module -> mask of areas that reach it
    print("=" * 74)
    print(" TEXTURE BANKS   generated by tools/check_tex_banks.py")
    print("=" * 74)
    print()
    print("PER-AREA SET  (streamed at each door since Nov 2026 - NOT held in RAM;")
    print("               tools/heap_budget.py charges the pinned bytes that are)")
    peak = 0
    for area, fns in AREAS.items():
        mods = closure(fns, fn_mod, fn_calls, fn_up)
        total = sum(sizes.get(m, 0) for m in mods)
        peak = max(peak, total)
        print("  %-12s %7d bytes (%3d KB)  %2d modules"
              % (area, total, total // 1024, len(mods)))
        for m in mods:
            needed[m] = needed.get(m, 0) | BIT[area]
    every = sum(sizes.values())
    print()
    print("  peak bank        %7d bytes (%3d KB)  <- set free-at-rest before streaming"
          % (peak, peak // 1024))
    print("  all at once      %7d bytes (%3d KB)  <- what the pre-bank design held"
          % (every, every // 1024))
    print()

    print("DECLARED vs REQUIRED")
    bad = 0
    for mod in sorted(needed, key=lambda m: -sizes.get(m, 0)):
        req = needed[mod]
        dec = declared.get(mod)
        req_s = "|".join(NAME[b] for b in sorted(NAME) if req & b)
        if dec is None:
            print("  %-20s %7d  *** NO texmgr_set_bank() - needs %s ***"
                  % (mod, sizes.get(mod, 0), req_s))
            bad += 1
            continue
        missing = req & ~dec
        if missing:
            print("  %-20s %7d  *** MISSING %s ***"
                  % (mod, sizes.get(mod, 0),
                     "|".join(NAME[b] for b in sorted(NAME) if missing & b)))
            bad += 1
        else:
            extra = dec & ~req
            note = ""
            if extra:
                note = "   (wider than needed: +%s)" % "|".join(
                    NAME[b] for b in sorted(NAME) if extra & b)
            print("  %-20s %7d  %s%s" % (mod, sizes.get(mod, 0), req_s, note))

    # A module that declares a bank but is reached by nobody: dead weight, or a
    # missing AREAS entry. Either way, say so.
    for mod in sorted(declared):
        if mod not in needed and sizes.get(mod):
            print("  %-20s %7d  *** declared, but NO area's uploaders reach it ***"
                  % (mod, sizes[mod]))
            bad += 1

    if orphans:
        print()
        print("ORPHANED UPLOADERS  (not listed in any area above)")
        for f in orphans:
            print("  %s  in %s" % (f, fn_mod[f]))
        bad += len(orphans)

    print()
    if bad:
        print("*** %d problem(s). A missing bank is a SILENT wrong texture at" % bad)
        print("    runtime - see the head of this file. Fix the mask in the")
        print("    module's *_load_assets(), or add the room to AREAS here and")
        print("    to area_bank_of() in src/area_bank.c.")
        return 1
    print("OK: every module's declared bank mask covers every area that reaches it.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
