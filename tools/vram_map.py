#!/usr/bin/env python3
"""
vram_map.py - authoritative VRAM occupancy map for the PS1 horror game.

VRAM is 1024x512 16-bit words. It is the game's tightest resource (see
tools/TEXTURING_NOTES.txt). This script is the SINGLE SOURCE OF TRUTH for what
lives where: it reads the real rects out of every textures/*.tim, adds the fixed
regions (framebuffers, font, CLUT band), detects overlaps, and prints a sorted
map. Regenerate tools/VRAM_MAP.txt after adding/moving any texture:

    python tools/vram_map.py > tools/VRAM_MAP.txt

KEY COLUMN FOR RENDERING BUGS: "Voff" = the texture's y within its 256-tall
tpage (VRAM y % 256). A texture with Voff >= 128 drawn while a 128x128 texture
window is active gets its V wrapped mod-128 and samples the WRONG region (this
was the crucifaxe menu-icon bug). Such textures must be drawn with the window
reset/adjusted (see tools/TEXTURING_NOTES.txt, PART on texture windows).

OVERLAPS are NOT necessarily bugs: several slots are intentionally time-shared
via texture streaming (e.g. reception uploads strs/bnnstr/frnt_dr over the
kitchen's stn_stl/kchn_tile/red_crpt, and the dresser prop streams over kchn_wl
while in reception). Those pairs are listed under "time-shared".
"""
import struct, glob, os

TEXDIR = os.path.join(os.path.dirname(__file__), "..", "textures")

# Slots that are deliberately time-shared by streaming (physical, logical-a, logical-b).
# The map flags overlaps between these as expected rather than a collision.
KNOWN_STREAM_PAIRS = [
    ("stn_stl.tim",  "strs.tim"),      # reception streams strs over stn_stl
    ("red_crpt.tim", "frnt_dr.tim"),   # reception streams frnt_dr over red_crpt
    ("kchn_wl.tim",  "dresser.tim"),   # dresser prop streams over kchn_wl in reception
    ("stove.tim",    "prpl_wlppr.tim"),# piano room streams prpl_wlppr over stove
    ("stn_stl.tim",  "bookshelf.tim"), # piano room streams bookshelf over stn_stl...
    ("strs.tim",     "bookshelf.tim"), # ...which reception also time-shares (strs)
    ("kchn_tile.tim","piano_keys.tim"),# piano room streams piano_keys over kchn_tile
    ("kchn_tile.tim","cncrte.tim"),    # conservatory concrete props stream cncrte over kchn_tile
    ("piano_keys.tim","cncrte.tim"),   # ...same slot the piano room uses for piano_keys
    ("kchn_tile.tim","clsd_drwr.tim"), # 2F hall trick-drawers prop streams over kchn_tile...
    ("cncrte.tim",   "clsd_drwr.tim"), # ...the same slot the conservatory uses for cncrte
    ("piano_keys.tim","clsd_drwr.tim"),# ...and the piano room uses for piano_keys
    # The repaired keyboard is a straight re-upload of the piano_keys slot (same
    # rect AND same CLUT rect), swapped in when the piano puzzle is solved, so it
    # inherits every one of piano_keys' sharing relationships.
    ("piano_keys.tim","piano_keys_full.tim"),
    ("kchn_tile.tim", "piano_keys_full.tim"),
    ("cncrte.tim",    "piano_keys_full.tim"),
    ("clsd_drwr.tim", "piano_keys_full.tim"),
    ("con_tile.tim", "opn_drwr.tim"),  # open-drawer texture streams over con_tile...
    ("double_door.tim","opn_drwr.tim"),# ...the same slot delivery/kitchen use for double_door
    ("key.tim",      "cppr_pt.tim"),   # copper pot time-shares the (spent) key slot
    ("gravel_texture.tim", "trees.tim"),   # conservatory streams over delivery slots...
    ("rusty_fence.tim",    "upstairs.tim"),
    ("brick_wall.tim",     "grss.tim"),
    ("double_door.tim",    "con_tile.tim"),# ...double_door is kitchen+delivery
    ("brick_wall.tim",     "bed.tim"),     # master bedroom streams bed over the...
    ("grss.tim",           "bed.tim"),     # ...same delivery slot the conservatory uses for grss
    # chnlnk_dl is the Delivery Area's clone of chnlnk (the room draws chnlnk
    # AND gravel, which share x640). It is parked on the clsd_drwr/cncrte page,
    # none of whose textures the Delivery Area draws, and every one of which its
    # own room re-uploads on entry. Delivery re-uploads chnlnk_dl the same way.
    ("chnlnk_dl.tim", "clsd_drwr.tim"),
    ("chnlnk_dl.tim", "cncrte.tim"),
    ("chnlnk_dl.tim", "kchn_tile.tim"),
    ("chnlnk_dl.tim", "piano_keys.tim"),
    ("chnlnk_dl.tim", "piano_keys_full.tim"),
    ("chnlnk_dl.tim", "xt_dr_outr.tim"),
    ("gravel_texture.tim", "chnlnk.tim"),  # east stairwell streams chnlnk over the...
    ("trees.tim",          "chnlnk.tim"),  # ...same delivery slot the conservatory uses for trees
    ("gravel_texture.tim", "trck_clue.tim"),# attic stairwell streams trck_clue over that
    ("trees.tim",          "trck_clue.tim"),# same slot (8bpp, so it covers x[640,704),
    ("chnlnk.tim",         "trck_clue.tim"),# a whole tpage — the 4bpp trio only use half)
    ("brick_wall.tim",     "xt_dr_lckd.tim"),# attic exit streams its locked exit door
    ("grss.tim",           "xt_dr_lckd.tim"),# over the same delivery slot that already
    ("bed.tim",            "xt_dr_lckd.tim"),# holds brick_wall / grss / bed
    # The unlocked exit door is a straight re-upload of the xt_dr_lckd slot (same
    # rect AND same CLUT rect), swapped in when the exit-door puzzle is solved,
    # so it inherits every one of xt_dr_lckd's sharing relationships — exactly as
    # piano_keys_full does for piano_keys above.
    ("xt_dr_lckd.tim",     "xt_dr_cmplt.tim"),
    ("brick_wall.tim",     "xt_dr_cmplt.tim"),
    ("grss.tim",           "xt_dr_cmplt.tim"),
    ("bed.tim",            "xt_dr_cmplt.tim"),
    # Garden Stairs streams its two new door faces over slots that are already
    # time-shared, so neither adds a restore obligation. Note it could NOT take
    # the obvious delivery pages: it draws brick_wall itself (x768 y0) and chnlnk
    # itself (x640 y0), and the rusty_fence page's right half is anzu3/anzu6,
    # which are resident for the whole run and never re-uploaded.
    #   xt_dr_outr -> the clsd_drwr page (x384 y0), shared with cncrte /
    #   kchn_tile / piano_keys; every consumer re-uploads on room entry.
    #   xt_dr_cg   -> the opn_drwr page (x832 y0), shared with double_door
    #   (delivery/kitchen) and con_tile (conservatory/attic stairwell).
    ("clsd_drwr.tim",      "xt_dr_outr.tim"),
    ("cncrte.tim",         "xt_dr_outr.tim"),
    ("kchn_tile.tim",      "xt_dr_outr.tim"),
    ("piano_keys.tim",     "xt_dr_outr.tim"),
    ("piano_keys_full.tim","xt_dr_outr.tim"),
    ("double_door.tim",    "xt_dr_cg.tim"),
    ("con_tile.tim",       "xt_dr_cg.tim"),
    ("opn_drwr.tim",       "xt_dr_cg.tim"),
    # ...and the garden it looks out over needs grss and gravel_texture, whose
    # OWN slots this room fills with brick_wall (x768) and chnlnk (x640). Both
    # are byte-for-byte clones at pages the room does not touch (see
    # tools/retarget_tim.py), so each inherits its host page's sharing:
    #   grss_gs   -> the stn_stl page (x320 y0), shared with strs / bookshelf
    #   gravel_gs -> the rusty_fence page (x704 y0), shared with upstairs
    ("stn_stl.tim",        "grss_gs.tim"),
    ("strs.tim",           "grss_gs.tim"),
    ("bookshelf.tim",      "grss_gs.tim"),
    ("rusty_fence.tim",    "gravel_gs.tim"),
    ("upstairs.tim",       "gravel_gs.tim"),
    # The Garden Courtyard's re-exported north wall: a hedge with a gate in it,
    # replacing most of the chainlink run. Every delivery/outdoor page was
    # already spoken for by this room (brick_wall x768, chnlnk x640, gravel_gs
    # x704, grss_gs x320, xt_dr_cg x832), so the two new textures took the only
    # 8bpp-wide pages this room draws nothing from, both already time-shared:
    #   hedge    -> the clsd_drwr page (x384 y0). The room DOES upload
    #               xt_dr_outr here (it reuses the Garden Stairs' uploader
    #               wholesale) but never draws it, so hedge simply lands on top
    #               — see the upload order in garden_courtyard_upload_textures.
    #   grdn_gte -> the kchn_wl page (x512 y0), which the dresser prop already
    #               streams over in reception; kitchen_restore_textures puts
    #               kchn_wl back, reception re-uploads the dresser.
    ("clsd_drwr.tim",      "hedge.tim"),
    ("cncrte.tim",         "hedge.tim"),
    ("kchn_tile.tim",      "hedge.tim"),
    ("piano_keys.tim",     "hedge.tim"),
    ("piano_keys_full.tim","hedge.tim"),
    ("chnlnk_dl.tim",      "hedge.tim"),
    ("xt_dr_outr.tim",     "hedge.tim"),
    ("kchn_wl.tim",        "grdn_gte.tim"),
    ("dresser.tim",        "grdn_gte.tim"),
    # Fountain Square, the walled garden north of the courtyard. It draws hedge,
    # grdn_gte, grss_gs and gravel_gs from the Garden Courtyard's slots verbatim
    # (it reuses that room's uploader wholesale), so only its two OWN textures
    # needed homes — and, like the courtyard's, both went to pages this room
    # draws nothing from and that were already time-shared:
    #   fountain -> the brick_wall page (x768 y0), shared with grss / bed /
    #               xt_dr_lckd / xt_dr_cmplt. The Garden Stairs uploader puts
    #               brick_wall here on the way in, so fountain must go up AFTER
    #               it — see fountain_square_upload_textures.
    #   drain    -> the opn_drwr page (x832 y0), shared with double_door /
    #               con_tile / xt_dr_cg. Same ordering rule, same uploader.
    ("brick_wall.tim",     "fountain.tim"),
    ("grss.tim",           "fountain.tim"),
    ("bed.tim",            "fountain.tim"),
    ("xt_dr_lckd.tim",     "fountain.tim"),
    ("xt_dr_cmplt.tim",    "fountain.tim"),
    ("con_tile.tim",       "drain.tim"),
    ("double_door.tim",    "drain.tim"),
    ("opn_drwr.tim",       "drain.tim"),
    ("xt_dr_cg.tim",       "drain.tim"),
    # Outside Catacombs, north of Fountain Square through the same kind of gate.
    # It draws hedge, grdn_gte, grss_gs and gravel_gs from the Garden Courtyard's
    # slots (it reuses that room's uploader wholesale) plus con_tile from the
    # conservatory's narrow upload, so again only its two OWN textures needed
    # homes, and again both went to pages it draws nothing from that were
    # already time-shared:
    #   lamashtu tablet    -> the brick_wall page (x768 y0), shared with grss /
    #               bed / xt_dr_lckd / xt_dr_cmplt / fountain. The Garden Stairs
    #               uploader puts brick_wall here on the way in, so the tablet
    #               must go up AFTER it — see outside_catacombs_upload_textures.
    #   poison_flower_base -> the trck_clue page (x640 y0), an 8bpp full-page
    #               slot shared with gravel_texture / trees / chnlnk (all 4bpp,
    #               using only its left half). Everyone re-uploads on entry:
    #               delivery restores gravel_texture+trees, the east stairwell
    #               and garden stairs chnlnk, the attic stairwell trck_clue.
    ("brick_wall.tim",     "lamashtu tablet.tim"),
    ("grss.tim",           "lamashtu tablet.tim"),
    ("bed.tim",            "lamashtu tablet.tim"),
    ("xt_dr_lckd.tim",     "lamashtu tablet.tim"),
    ("xt_dr_cmplt.tim",    "lamashtu tablet.tim"),
    ("fountain.tim",       "lamashtu tablet.tim"),
    ("gravel_texture.tim", "poison_flower_base.tim"),
    ("trees.tim",          "poison_flower_base.tim"),
    ("chnlnk.tim",         "poison_flower_base.tim"),
    ("trck_clue.tim",      "poison_flower_base.tim"),
    # The Rafflesia (Outside Catacombs) takes the SPIDERS' two sprite slots
    # outright — x320 y128 and x384 y128. This is the first ENEMY-on-enemy
    # timeshare and it is forced: by the time the garden was built there was no
    # 128-row hole left anywhere in VRAM for another pair of 128x128 sprites (the
    # only free band, y[384,480) at x>=800, is 96 rows and runs into the CLUT
    # band at y=480). It is safe because the two never share a room — spiders are
    # house-interior, rafflesias are garden — and main.c streams exactly one of
    # the two pairs in on EVERY room entry, keyed on pending_area. The CLUTs are
    # NOT shared (there was room for two more lines), so only the pixels collide.
    ("spdr_rst.tim",       "rafflesia1.tim"),
    ("spdr_wk.tim",        "rafflesia2.tim"),
    # ...and the CRAWLER (Chapter 3) makes BOTH of those slots a three-way
    # share, and takes the ZOMBIES' pair beside them as well. Same argument one
    # enemy further out: crawlers are Catacombs-only, so no spider, no flower
    # and no zombie can ever be in a room with one, and main.c streams exactly
    # one of the three sets on every room entry.
    #
    # >>> IT NEEDS FOUR SLOTS BECAUSE 256 ROWS DOES NOT EXIST IN THIS VRAM. <<<
    # The art is one 256x256 sheet quartered into four 128x128 frames. An 8bpp
    # texture 256 rows tall has to start at a VRAM y of 0 or 256 - V is eight
    # bits, so y%256 + height <= 256 - and y=0 is solid art right across
    # x[320,960) while y=256 runs into the CLUT band at 480. So the sheet ships
    # as TWO 256x128 halves: crawler_a (frames 0 and 1) over the spider/flower
    # pair at x[320,448), crawler_b (frames 2 and 3) over the zombie pair at
    # x[704,832). One CLUT line each, and the halves are quantised against ONE
    # master palette (see disc.xml) so the cycle does not shift colour crossing
    # from frame 1 to frame 2.
    #
    # THE ZOMBIE PAIR ONLY BECAME BORROWABLE FOR THIS. It was a startup-only
    # LoadImage with no uploader, i.e. overwriting it was permanent for the
    # run; zombies_upload_textures() (src/zombie.c) is what makes the restore
    # real. Do NOT take a slot here without checking its occupant has an
    # uploader - wd_dr at x[768,896) y256 still does not, and graveolver and
    # stnd_rnds at x[352,384)/x[416,448) y256 are inventory icons that Chapter
    # 3 draws in its own rooms.
    ("spdr_rst.tim",       "crawler_a.tim"),
    ("rafflesia1.tim",     "crawler_a.tim"),
    ("spdr_wk.tim",        "crawler_a.tim"),
    ("rafflesia2.tim",     "crawler_a.tim"),
    ("zombie_sleep.tim",   "crawler_b.tim"),
    ("zombie_alert.tim",   "crawler_b.tim"),
    # er_logo_128 is 4bpp at x[672,736) and already overlaps zombie_sleep; the
    # crawler's second half lands on it on the same terms - the splash plays
    # once at boot, before any room exists.
    ("er_logo_128.tim",    "crawler_b.tim"),
    # ...and the LUMBERER (Chapter 3's second monster, src/lumberer.c), whose
    # two 256x128 halves take x[448,576) and x[832,960) y128. It is the only
    # enemy in this list that borrows from the FRONT END rather than from
    # another enemy, and the distinction is the whole reason it is here:
    #
    #   lumberer_a -> mansion.tim (the New Game opening still) + dbl_dr_hlf and
    #                 grdngtl (two door-panel leaves), plus mansion's CLUT line
    #   lumberer_b -> xt_dr_lft_hlf + xt_dr_rt_hlf (the exit door's two leaves),
    #                 plus xt_dr_lft_hlf's CLUT line
    #
    # >>> ALL FIVE WERE STARTUP-ONLY LoadImages, i.e. NOT BORROWABLE AT ALL, AND
    # THAT WAS A FACT ABOUT THE CODE RATHER THAN ABOUT VRAM. <<< It is the same
    # finding the Crawler made about the zombie pair one chapter earlier, and it
    # is worth making again before accepting that a slot is unavailable: the two
    # owners were each given a way back (door_anim_restore_panels(), and
    # intro_start() reading the still on demand instead of main() at boot), which
    # turned two untouchable 128-row blocks into ordinary time-shares.
    #
    # WHAT THAT BOUGHT: the lumberer briefly shared the CRAWLER's pages, which
    # worked but meant the two enemies could never be in the same room — a
    # restriction on the game's design in exchange for VRAM that turned out not
    # to be scarce. tools/vram_map_catacombs.py is the sweep that showed it was
    # not: Chapter 3 draws seven textures across four rooms, and both blocks
    # above were holding art it cannot reach. They are independent now.
    #
    # The separating rooms here are the ordinary kind: the opening still is the
    # front end, and the four leaves belong to the Attic Exit, the Garden Stairs
    # and the Garden Courtyard. None is in Chapter 3.
    ("mansion.tim",        "lumberer_a.tim"),
    ("dbl_dr_hlf.tim",     "lumberer_a.tim"),
    ("grdngtl.tim",        "lumberer_a.tim"),
    ("xt_dr_lft_hlf.tim",  "lumberer_b.tim"),
    ("xt_dr_rt_hlf.tim",   "lumberer_b.tim"),
    # ...and ADAPA (src/adapa.c), the mini-boss, on the lumberer's SECOND block
    # x[832,960) y128: two 4bpp 256x128 halves, adapa_a at x[832,896) (frames
    # 0-1) and adapa_b at x[896,960) (frames 2-3). He exists only in the Library
    # (before it is destroyed) and the Piano Room. Neither is in Chapter 3, so
    # he never meets a lumberer, and neither opens the exit door, so the two
    # leaves are never wanted while he is up. adapas_upload_textures() calls
    # door_anim_panels_taken() exactly as the lumberer does, so the leaves come
    # back on entry to the next room through the same restore.
    ("xt_dr_lft_hlf.tim",  "adapa_a.tim"),
    ("xt_dr_rt_hlf.tim",   "adapa_b.tim"),
    ("lumberer_b.tim",     "adapa_a.tim"),
    ("lumberer_b.tim",     "adapa_b.tim"),
    # ...and NESSIE (src/nessie.c), Chapter 4's lava monster, on ADAPA's exact
    # footprint: nessie_a over adapa_a at x[832,896), nessie_b over adapa_b at
    # x[896,960), y128, and both of his CLUT lines (80,480)/(96,480). He is
    # mansion-only and she is Underworld-only - a chapter the player reaches one
    # way and leaves only through the title - so the two are never drawn in the
    # same room. The exit door's leaves come back through door_anim's restore,
    # which nessies_upload_textures() arms exactly as adapa's uploader does.
    ("adapa_a.tim",        "nessie_a.tim"),
    ("adapa_b.tim",        "nessie_b.tim"),
    ("lumberer_b.tim",     "nessie_a.tim"),
    ("lumberer_b.tim",     "nessie_b.tim"),
    ("xt_dr_lft_hlf.tim",  "nessie_a.tim"),
    ("xt_dr_rt_hlf.tim",   "nessie_b.tim"),
    # Maze One, east of Fountain Square through that room's east gate. It draws
    # hedge, grdn_gte and grss_gs from the Garden Courtyard's slots, drain from
    # Fountain Square's narrow upload and poison_flower_base from the Outside
    # Catacombs' — so of its SEVEN textures exactly TWO needed a home of their
    # own:
    #   pipe -> the brick_wall page (x768 y0), shared with grss / bed /
    #           xt_dr_lckd / xt_dr_cmplt / fountain / lamashtu tablet. Note this
    #           room draws NO gravel at all, so unlike every other garden room
    #           the gravel_gs page (x704) was free too; brick_wall was chosen to
    #           keep the pipe with the rest of the already-shared 8bpp set. The
    #           Garden Stairs uploader puts brick_wall here on the way in, so
    #           pipe must go up AFTER it — see maze_one_upload_textures.
    #   chain -> and this is where that spare gravel_gs page finally went, at the
    #           ONE width it can take: 4bpp. Read Maze Two's note below before
    #           touching this — gravel_gs, rusty_fence, upstairs and the two
    #           4bpp clones are all 32 VRAM columns and cover x[704,736) only,
    #           while anzu3/anzu6 sit in the right half at x736, so an 8bpp
    #           chain here would have landed on the Anzu exactly as a full-page
    #           plinth would have. The art is pure greyscale (25 distinct 5-bit
    #           levels), so 16 colours costs it nothing visible. Same ordering
    #           rule as pipe: the courtyard's uploader puts gravel_gs here on the
    #           way in, so chain must go up AFTER it.
    ("brick_wall.tim",     "pipe.tim"),
    ("grss.tim",           "pipe.tim"),
    ("bed.tim",            "pipe.tim"),
    ("xt_dr_lckd.tim",     "pipe.tim"),
    ("xt_dr_cmplt.tim",    "pipe.tim"),
    ("fountain.tim",       "pipe.tim"),
    ("lamashtu tablet.tim","pipe.tim"),
    ("gravel_gs.tim",      "chain.tim"),
    ("rusty_fence.tim",    "chain.tim"),
    ("upstairs.tim",       "chain.tim"),
    ("stable glyphs.tim",  "chain.tim"),
    ("poison_flower_base_gh.tim", "chain.tim"),
    # Maze Two, north of Maze One through that room's north gate. It draws
    # hedge, grdn_gte and grss_gs from the Garden Courtyard's slots,
    # poison_flower_base from the Outside Catacombs' narrow upload and pipe from
    # Maze One's — so of its six textures exactly ONE needed a home of its own:
    #   plinth -> the opn_drwr page (x832 y0), shared with con_tile /
    #             double_door / drain / xt_dr_cg. Maze One's note said the
    #             gravel_gs page (x704 y0) was free for a maze, and for a 4bpp
    #             texture it is — but only its LEFT half. gravel_gs, rusty_fence
    #             and upstairs are all 4bpp and occupy 32 VRAM columns each,
    #             while anzu3/anzu6 sit in the right half at x736; a full-page
    #             8bpp texture there lands on the Anzu. x832 is the page this
    #             room genuinely draws nothing from — it has no drain, the one
    #             texture Maze One took from Fountain Square and this room does
    #             not. It adds no restore obligation: the conservatory re-uploads
    #             con_tile, delivery double_door, and the garden chain puts
    #             xt_dr_cg back through the courtyard's uploader. That uploader
    #             runs on the way in here too, so plinth must go up AFTER it —
    #             see maze_two_upload_textures.
    ("con_tile.tim",       "plinth.tim"),
    ("double_door.tim",    "plinth.tim"),
    ("drain.tim",          "plinth.tim"),
    ("opn_drwr.tim",       "plinth.tim"),
    ("xt_dr_cg.tim",       "plinth.tim"),
    # Rear Gate, west of Fountain Square through that room's west gate. NINE mesh
    # textures — the most of any room in the game — and the first room to want
    # THREE of the opn_drwr page's occupants at once: it draws drain, plinth and
    # double_door together, and all three live at x832 y0. Two therefore had to
    # move, and both moved as byte-for-byte RETARGETS (tools/retarget_tim.py)
    # rather than as new art, exactly as grss_gs/gravel_gs/trees_dl did:
    #   plinth_rg   -> the trck_clue page (x640 y0), an 8bpp FULL page this room
    #               draws nothing from — no flower beds, no chnlnk, and its
    #               gravel and trees resolve elsewhere (see below). Already
    #               time-shared five ways and everyone re-uploads on their own
    #               entry: delivery restores gravel_texture+trees, the east
    #               stairwell and garden stairs chnlnk, the attic stairwell
    #               trck_clue, the catacombs and both mazes poison_flower_base.
    #               The courtyard's uploader puts chnlnk here on the way in, so
    #               plinth_rg must go up AFTER it — see rear_gate_upload_textures.
    #   dbl_dr_rg   -> the frnt_dr/red_crpt page (x320 y256). 4bpp, so it needs
    #               only 32 VRAM columns and stays inside that page's left half —
    #               nothing sits in the right half at x352 y256 but graveolver,
    #               and this does not reach it. frnt_dr and red_crpt are already
    #               an intentional streaming pair (reception over the kitchen's)
    #               and both rooms re-upload on entry, so a third sharer adds no
    #               restore obligation.
    # The room's other seven cost nothing at all: hedge, grdn_gte, grss_gs and
    # gravel_gs through the courtyard's uploader, brick_wall with them via the
    # Garden Stairs', drain through fountain_square_upload_drain(), and its
    # 'trees' resolved to the delivery area's TREES_DL clone, which owns its page
    # outright and is resident from startup.
    ("chnlnk.tim",             "plinth_rg.tim"),
    ("gravel_texture.tim",     "plinth_rg.tim"),
    ("trees.tim",              "plinth_rg.tim"),
    ("poison_flower_base.tim", "plinth_rg.tim"),
    ("trck_clue.tim",          "plinth_rg.tim"),
    ("frnt_dr.tim",            "dbl_dr_rg.tim"),
    ("red_crpt.tim",           "dbl_dr_rg.tim"),
    # ---- THE GARDEN-WEST BANK: Stables (and the Greenhouse behind it) -------
    # These two rooms are reached ONLY through the Rear Gate's west gate, and
    # nothing else is drawn while the player is in them. That is what makes them
    # a BANK rather than one more room squeezing into the shared map: the whole
    # room-art region of VRAM is theirs to re-lay-out, and the four pages the
    # Stables takes are restored for free by whichever room needs them next,
    # because every one of their occupants is already streamed on room entry.
    # See tools/VRAM_MAP_GARDEN_WEST.txt for the bank's own map.
    #   greenhouse      -> the trck_clue page (x640 y0), 8bpp FULL page. Shared
    #                      with chnlnk / gravel_texture / trees / trck_clue /
    #                      poison_flower_base / plinth_rg; delivery restores
    #                      gravel_texture+trees, the stairwells chnlnk, the attic
    #                      stairwell trck_clue, the catacombs and mazes the
    #                      flower bed, the Rear Gate its own plinth_rg.
    #   stables wood    -> the opn_drwr page (x832 y0), 8bpp FULL page. Shared
    #                      with con_tile / double_door / drain / plinth /
    #                      xt_dr_cg; conservatory, delivery, Fountain Square,
    #                      Maze Two and the courtyard chain each put theirs back.
    #   stable glyphs   -> the rusty_fence page (x704 y0), 4bpp so it occupies
    #                      only x[704,736) and stays clear of anzu3/anzu6 at
    #                      x736 — the trap Maze Two fell into with an 8bpp
    #                      plinth. Shared with gravel_gs / upstairs.
    #   greenhouse door -> the frnt_dr/red_crpt page (x320 y256), 4bpp, left half
    #                      only, clear of graveolver at x352 — the same slot and
    #                      the same reasoning as the Rear Gate's dbl_dr_rg, which
    #                      is now its third sharer.
    # The Stables draws NONE of the displaced textures, which is the whole test.
    ("chnlnk.tim",             "greenhouse.tim"),
    ("gravel_texture.tim",     "greenhouse.tim"),
    ("trees.tim",              "greenhouse.tim"),
    ("trck_clue.tim",          "greenhouse.tim"),
    ("poison_flower_base.tim", "greenhouse.tim"),
    ("plinth_rg.tim",          "greenhouse.tim"),
    ("con_tile.tim",           "stables wood.tim"),
    ("double_door.tim",        "stables wood.tim"),
    ("drain.tim",              "stables wood.tim"),
    ("opn_drwr.tim",           "stables wood.tim"),
    ("plinth.tim",             "stables wood.tim"),
    ("xt_dr_cg.tim",           "stables wood.tim"),
    ("gravel_gs.tim",          "stable glyphs.tim"),
    ("rusty_fence.tim",        "stable glyphs.tim"),
    ("upstairs.tim",           "stable glyphs.tim"),
    ("frnt_dr.tim",            "greenhouse door.tim"),
    ("red_crpt.tim",           "greenhouse door.tim"),
    ("dbl_dr_rg.tim",          "greenhouse door.tim"),
    # Keystone Maze, east of Maze One through that room's east gate. Six mesh
    # textures and five of them cost nothing: hedge, grdn_gte, grss_gs and
    # gravel_gs come through the Garden Courtyard's uploader wholesale, and
    # plinth through maze_two_upload_plinth() — the narrow accessor added for
    # this room, because Maze Two's full uploader would also drop its borrowed
    # pipe on x768 y0, which is exactly where this room's own texture goes.
    #   plinth_diamond -> the brick_wall page (x768 y0), an 8bpp FULL page this
    #               room draws nothing from: no fountain, no drain, no flower
    #               bed, no pipe, no bed. Already time-shared seven ways (grss /
    #               brick_wall / bed / fountain / lamashtu tablet / pipe /
    #               xt_dr_lckd / xt_dr_cmplt) and every consumer re-uploads on
    #               its own entry, so it adds no restore obligation. The Garden
    #               Stairs uploader (reached through the courtyard's) puts
    #               brick_wall here on the way in, so plinth_diamond must go up
    #               AFTER it — see keystone_maze_upload_textures.
    ("brick_wall.tim",         "plinth_diamond.tim"),
    ("grss.tim",               "plinth_diamond.tim"),
    ("bed.tim",                "plinth_diamond.tim"),
    ("xt_dr_lckd.tim",         "plinth_diamond.tim"),
    ("xt_dr_cmplt.tim",        "plinth_diamond.tim"),
    ("fountain.tim",           "plinth_diamond.tim"),
    ("lamashtu tablet.tim",    "plinth_diamond.tim"),
    ("pipe.tim",               "plinth_diamond.tim"),
    # ---- THE GARDEN-WEST BANK, second room: the Greenhouse -----------------
    # West of the Stables through the greenhouse door in that room's west wall,
    # and the end of the line — nothing leads on from it. Ten mesh textures, of
    # which FIVE come free: grss_gs and brick_wall through the Garden Courtyard's
    # uploader, and greenhouse / stables wood / greenhouse door through the
    # Stables' (this room calls stables_upload_textures wholesale, so the door
    # panel for its own transition is in VRAM whichever side it is triggered
    # from). The other five are this room's own, and they take pages the STABLES
    # has just stamped and this room draws nothing from — hedge, grdn_gte and
    # stable glyphs — plus two 4bpp left-halves of mansion pages.
    #
    # >>> CLUTS ARE TIME-SHARED HERE TOO, WHICH IS NEW. <<< There is exactly ONE
    # free 256-word CLUT run left in the whole map (y=511, x[288,544)) and
    # spending it on garden decoration would have been the last of it. So the two
    # 8bpp textures take the CLUT of the very texture whose PIXELS they replace:
    # flowerbed sits on hedge's page AND on hedge's palette row, cuneiform _symbols
    # on grdn_gte's. A CLUT is only words in VRAM and it streams with the pixels
    # (texmgr_upload uploads both), so "replaces hedge, palette and all" restores
    # for free the moment garden_courtyard_upload_textures runs again. Same trick
    # for the 4bpp flower-bed clone over stable glyphs.
    #   flowerbed             -> hedge's page      (x384 y0) + hedge's CLUT
    #   cuneiform _symbols    -> grdn_gte's page   (x512 y0) + grdn_gte's CLUT
    #   poison_flower_base_gh -> stable glyphs'    (x704 y0) + its CLUT. A 4bpp
    #                            CLONE of poison_flower_base, which cannot be
    #                            used as it stands: its own TIM is at x640 y0,
    #                            which is where `greenhouse` lives and this room
    #                            draws both at once.
    #   pipe_gh               -> the prpl_wlppr/stove page (x384 y256), 4bpp left
    #                            half, clear of stnd_rnds at x416. Also a clone,
    #                            for the same reason: pipe.tim is on brick_wall's
    #                            page and this room draws brick_wall.
    #   pipe_button_off       -> the wd_dr_crk page (x512 y256), 4bpp left half,
    #                            clear of wx_cb at x544.
    #   pipe_button_on        -> THE SAME PAGE, immediately to its right at
    #                            x[520,528). The lit half of the greenhouse
    #                            button puzzle. It shares pipe_button_off's page
    #                            ON PURPOSE rather than taking one of its own:
    #                            the button polys' UVs are baked at u 0..31 by
    #                            tools/subpack_uvs.py, so a texture one sub-rect
    #                            to the right is reachable from the SAME tpage by
    #                            adding 32 to u at draw time (src/greenhouse.c),
    #                            and the page already carried a restore
    #                            obligation that pipe_button_off had paid.
    # The last three take 16-word CLUTs at y=502 x[512,560) — a 128-word gap that
    # could never have held a 256-word CLUT anyway, so y=511's run survives whole.
    ("chnlnk_dl.tim",          "flowerbed.tim"),
    ("clsd_drwr.tim",          "flowerbed.tim"),
    ("cncrte.tim",             "flowerbed.tim"),
    ("hedge.tim",              "flowerbed.tim"),
    ("kchn_tile.tim",          "flowerbed.tim"),
    ("piano_keys.tim",         "flowerbed.tim"),
    ("piano_keys_full.tim",    "flowerbed.tim"),
    ("xt_dr_outr.tim",         "flowerbed.tim"),
    ("dresser.tim",            "cuneiform _symbols.tim"),
    ("grdn_gte.tim",           "cuneiform _symbols.tim"),
    ("kchn_wl.tim",            "cuneiform _symbols.tim"),
    ("gravel_gs.tim",          "poison_flower_base_gh.tim"),
    ("rusty_fence.tim",        "poison_flower_base_gh.tim"),
    ("stable glyphs.tim",      "poison_flower_base_gh.tim"),
    ("upstairs.tim",           "poison_flower_base_gh.tim"),
    ("prpl_wlppr.tim",         "pipe_gh.tim"),
    ("stove.tim",              "pipe_gh.tim"),
    ("wd_dr_crk.tim",          "pipe_button_off.tim"),
    ("wd_dr_crk.tim",          "pipe_button_on.tim"),
    # ---- THE GREENHOUSE'S VINES PROP ---------------------------------------
    # vines.tim is an 8bpp 128x128 and the only NON-mesh art in this bank, so it
    # could not go on a 4bpp left-half the way pipe_gh and pipe_button_off did.
    # It takes x704 y256 - the Rabisu's skin - which was the cheapest full 8bpp
    # page left in the bank: every other one carried either the Anzu tiles, the
    # kitchen's resident set, wd_dr (which is also the GLOBAL door-panel art) or
    # stn_gls, and stn_gls in particular is captured-not-uploaded by reception
    # and the master bedroom, so clobbering it breaks two mansion rooms that
    # never put it back.
    #
    # THE RABISU IS THE ONE RESTORE THIS BANK'S PROPS COST. Its skin is a texmgr
    # registration uploaded ONCE, inside rabisus_load_assets, and the boss fights
    # in the Garden Courtyard - which the player reaches by walking back out of
    # here. So garden_courtyard_upload_textures() now re-uploads it, one
    # LoadImage off a RAM copy that already exists. That call also sits at the
    # HEAD of this room's own uploader chain (greenhouse -> stables -> courtyard),
    # so entering the Greenhouse restores the Rabisu and then immediately
    # replaces it again, which is exactly the behaviour every other slot in this
    # bank already has.
    #
    # Its 256-word CLUT is a fresh run at y=509 x[672,928) rather than a borrowed
    # palette row: the pixels it displaces belong to a texmgr texture, and
    # texmgr_upload puts pixels AND palette back together, so borrowing the
    # Rabisu's CLUT line would have worked too - but the y=499..511 x[672,1024)
    # band still had free runs and a prop that is drawn every frame is worth one.
    ("Rabisu tex.tim",         "vines.tim"),
    # ---- THE HATCH, east of the Keystone Maze through that room's east gate --
    # SEVEN mesh textures and six of them cost nothing: hedge, grdn_gte, grss_gs
    # and brick_wall come through the Garden Courtyard's uploader (brick_wall via
    # the Garden Stairs' inside it), plinth through maze_two_upload_plinth() and
    # chain through maze_one_upload_chain() - the same two narrow accessors the
    # Keystone Maze and the Chain Room already use, for the same reason: either
    # module's FULL uploader would also stamp a page this room draws.
    #
    #   hatch -> the trck_clue page (x640 y0), an 8bpp FULL page this room draws
    #            NOTHING from. It is the one big page left over once the six
    #            borrowed slots are accounted for: no chnlnk, no gravel of any
    #            kind (this room is grass and brick throughout), no flower bed,
    #            no trees, no plinth_rg, no greenhouse. Already time-shared seven
    #            ways and every consumer re-uploads on its own entry - delivery
    #            restores gravel_texture+trees, the stairwells chnlnk, the attic
    #            stairwell trck_clue, the catacombs and all three mazes the
    #            flower bed, the Rear Gate plinth_rg, the Stables greenhouse - so
    #            it adds no restore obligation. The courtyard's uploader puts
    #            chnlnk here on the way in, so hatch must go up AFTER it; it is
    #            streamed last of all in the_hatch_upload_textures.
    #
    # ITS CLUT IS BORROWED TOO, on the Greenhouse's argument: y=511 x[288,544)
    # is still the ONLY free 256-word run in the map and a hatch lid is not what
    # to spend it on. hatch takes plinth_rg's row at (256,506) - a texture whose
    # PIXELS it is already displacing on x640 y0, so the pair is restored
    # together the moment rear_gate_upload_textures runs again, palette and all.
    ("chnlnk.tim",             "hatch.tim"),
    ("gravel_texture.tim",     "hatch.tim"),
    ("trees.tim",              "hatch.tim"),
    ("trck_clue.tim",          "hatch.tim"),
    ("poison_flower_base.tim", "hatch.tim"),
    ("plinth_rg.tim",          "hatch.tim"),
    ("greenhouse.tim",         "hatch.tim"),
    # ============ ASAG'S ARENA ============================================
    # Seven textures, and EVERY ONE of them lands on a page some other room
    # already uses. That is not carelessness, it is the whole design of this
    # bank: the arena is reached only by a one-way drop, nothing else in the
    # game is drawn while the player is in it, and its only exit is a transition
    # that runs the destination room's own uploader. So it may overwrite
    # anything that is re-uploaded on entry somewhere, and it owes nobody a
    # restore. tools/VRAM_MAP_ASAG.txt is the map that says which pages those
    # are; this list is that decision written where the collision checker can
    # see it. asag_arena_upload_textures() streams all seven.
    #   mud.tim
    ("chnlnk_dl.tim", "mud.tim"),
    ("clsd_drwr.tim", "mud.tim"),
    ("cncrte.tim", "mud.tim"),
    ("flowerbed.tim", "mud.tim"),
    ("hedge.tim", "mud.tim"),
    ("kchn_tile.tim", "mud.tim"),
    ("piano_keys.tim", "mud.tim"),
    ("piano_keys_full.tim", "mud.tim"),
    ("xt_dr_outr.tim", "mud.tim"),
    #   Boss Wall.tim
    ("cuneiform _symbols.tim", "Boss Wall.tim"),
    ("dresser.tim", "Boss Wall.tim"),
    ("grdn_gte.tim", "Boss Wall.tim"),
    ("kchn_wl.tim", "Boss Wall.tim"),
    #   asag.tim
    ("chnlnk.tim", "asag.tim"),
    ("gravel_texture.tim", "asag.tim"),
    ("greenhouse.tim", "asag.tim"),
    ("hatch.tim", "asag.tim"),
    ("plinth_rg.tim", "asag.tim"),
    ("poison_flower_base.tim", "asag.tim"),
    ("trck_clue.tim", "asag.tim"),
    ("trees.tim", "asag.tim"),
    #   chain_128.tim
    ("dbl_dr_rg.tim", "chain_128.tim"),
    ("frnt_dr.tim", "chain_128.tim"),
    ("greenhouse door.tim", "chain_128.tim"),
    ("red_crpt.tim", "chain_128.tim"),
    # ============ THE CATACOMBS (Chapter 3) ===============================
    # The same argument as Asag's arena above, one chapter wide. The Catacombs
    # are entered through the mouth in the Outside Catacombs and there is NO WAY
    # BACK: nothing in the mansion or the garden is ever drawn again in that
    # run, so the whole room-art half of VRAM is the chapter's to re-lay-out and
    # it owes nobody a restore. (The way back is a title-screen load, which
    # rebuilds every room it lands in from that room's own uploader.) See
    # tools/VRAM_MAP_CATACOMBS.txt.
    #
    # The ONE texture it does not displace is `lamashtu tablet`, which it shares
    # with the Outside Catacombs on purpose: the tablet is the face of the door
    # the player walks through, it is what the transition draws, and it is what
    # is carved on the entry chamber's south wall on the far side.
    #   cobblestones.tim  -> the clsd_drwr page (x384 y0)
    ("chnlnk_dl.tim", "cobblestones.tim"),
    ("clsd_drwr.tim", "cobblestones.tim"),
    ("cncrte.tim", "cobblestones.tim"),
    ("flowerbed.tim", "cobblestones.tim"),
    ("hedge.tim", "cobblestones.tim"),
    ("kchn_tile.tim", "cobblestones.tim"),
    ("piano_keys.tim", "cobblestones.tim"),
    ("piano_keys_full.tim", "cobblestones.tim"),
    ("xt_dr_outr.tim", "cobblestones.tim"),
    ("mud.tim", "cobblestones.tim"),          # pixels AND clut (672,499)
    #   loculus.tim       -> the kchn_wl page (x512 y0)
    ("cuneiform _symbols.tim", "loculus.tim"),
    ("dresser.tim", "loculus.tim"),
    ("grdn_gte.tim", "loculus.tim"),
    ("kchn_wl.tim", "loculus.tim"),
    ("Boss Wall.tim", "loculus.tim"),         # pixels AND clut (672,500)
    #   catacomb inner door.tim -> the opn_drwr page (x832 y0)
    ("con_tile.tim", "catacomb inner door.tim"),
    ("double_door.tim", "catacomb inner door.tim"),
    ("drain.tim", "catacomb inner door.tim"),
    ("opn_drwr.tim", "catacomb inner door.tim"),
    ("plinth.tim", "catacomb inner door.tim"),
    ("stables wood.tim", "catacomb inner door.tim"),   # pixels AND clut (672,498)
    ("xt_dr_cg.tim", "catacomb inner door.tim"),
    #   sconce.tim        -> the wd_flr page (x448 y0), the Chapter 3 prop's own
    # art. wd_flr is the kitchen/reception wood floor and the two anzu frames
    # are the piano room's puzzle tiles parked in the same page. Its CLUT is
    # NOT shared - (672,502) was genuinely free.
    #
    # THE ORIGINAL JUSTIFICATION HERE WAS "none is drawn again once the mouth
    # closes", AND THAT WAS WRONG. The mouth is one-way in the FICTION only: the
    # player can quit to the title and load a Chapter 1 save without restarting
    # the executable (src/area_bank.h says so at length), and then the kitchen
    # floor and two frames of the Anzu puzzle are lit sconces until the console
    # is reset. Both halves have a restore path now and the pair is sound on the
    # ordinary terms - kitchen_stream_owned_textures() puts wd_flr back on
    # kitchen entry, anzu_tex_stream() puts the tiles back on piano-room entry.
    # A "nothing goes back there" argument needs a title load to survive it.
    ("wd_flr.tim", "sconce.tim"),
    ("anzu1.tim", "sconce.tim"),
    ("anzu4.tim", "sconce.tim"),
    #   anzu_tab.tim -> the left half of page 832 at y0 (October 2026). The whole
    # Anzu tablet in one 4bpp texture, and the piano room's puzzle draws it under
    # the room's 128 window, so it needs U < 128 at Voff 0. Every occupant of
    # that slot is texmgr-owned room art that the piano room never draws, and
    # texmgr_upload always LoadImages, so each owner is put back on entry to its
    # own room; anzu_tex_stream() puts the tablet back on piano-room entry. The
    # slot it left (x832 y256) holds four pickup sprites, which are resident.
    ("anzu_tab.tim", "catacomb inner door.tim"),
    ("anzu_tab.tim", "con_tile.tim"),
    ("anzu_tab.tim", "double_door.tim"),
    ("anzu_tab.tim", "drain.tim"),
    ("anzu_tab.tim", "opn_drwr.tim"),
    ("anzu_tab.tim", "plinth.tim"),
    ("anzu_tab.tim", "stables wood.tim"),
    ("anzu_tab.tim", "xt_dr_cg.tim"),
    #   oil_container.tim -> the stn_gls page (x896 y256), the Chapter 3 oil
    # dispenser's art. An exact 128x128 8bpp fit on a page with ONE occupant, and
    # the first use of a page the "way back" commit made borrowable: stn_gls is
    # one of the five the kitchen owns outright, and kitchen_stream_owned_
    # textures() re-reads it off the CD on kitchen entry. So this pair is sound
    # on the ordinary terms, not on the "nothing goes back there" argument the
    # sconce's note above records as WRONG — a title load into a Chapter 1 save
    # walks back into the kitchen and the stained glass goes up again.
    #
    # Its CLUT is NOT shared: (512,504) was genuinely free.
    ("stn_gls.tim", "oil_container.tim"),
    #   incinerator.tim -> the Rabisu tex / vines page (x704 y256), the Chapter 3
    # Incinerator prop's art. An exact 128x128 8bpp fit on a page with TWO
    # occupants, and like the oil dispenser's it is sound on the ORDINARY terms
    # rather than on the "nothing goes back there" argument the sconce's note
    # above records as wrong. Both occupants re-upload themselves out of their
    # own deferred bank on the route that would need them:
    #   Rabisu tex -> rabisu_upload_texture(), on arena entry (src/rabisu.c)
    #   vines      -> the greenhouse's uploader, on room entry (src/greenhouse.c)
    # So a title load into a Chapter 1 or 2 save that walks back into either
    # room puts the right pixels up again. CHECK THAT BEFORE TAKING A THIRD
    # SLICE OF THIS PAGE — it is now the most-shared 8bpp page in the game.
    #
    # Its CLUT is NOT shared: (304,511) was genuinely free, and it is the ONLY
    # 256-word line left that clears both the other CLUTs and every texture's
    # PIXELS. The first attempt took (512,481), which no CLUT occupied but
    # ddog_alert.tim's pixel data did — the CLUT OVERLAP CHECK below is what
    # caught it, and it is why that check exists.
    ("Rabisu tex.tim", "incinerator.tim"),
    ("incinerator.tim", "vines.tim"),
    # ---- THE ROOM OF ARMS, Chapter 3's fifth room, through the Tomb's west door
    #   arms2.tim -> the trck_clue / hatch page (x640 y0), the field of grasping
    # arms in the sealed pocket behind that room's north-west screen wall. It is
    # the chapter's FIRST room texture that is not the Catacombs Entry's, and the
    # page it takes is the one tools/VRAM_MAP_CATACOMBS.txt marks "x640  FREE -
    # costs nothing": the only 8bpp mesh-art page in that bank with no occupant
    # that needs a way back written for it. Nine share it already and every one
    # re-uploads itself out of its own module on the entry that draws it —
    #   asag                -> asag_arena_upload_textures()   (arena entry)
    #   chnlnk              -> the stairwells' uploaders
    #   gravel_texture      -> delivery_restore_textures()
    #   greenhouse          -> the Stables' uploader
    #   hatch               -> the_hatch_upload_textures()
    #   plinth_rg           -> rear_gate_upload_textures()
    #   poison_flower_base  -> the mazes' and the catacombs' uploaders
    #   trck_clue           -> the attic stairwell's uploader
    #   trees               -> delivery_restore_textures()
    # — so a title load into a Chapter 1 or 2 save that walks back into any of
    # those rooms puts the right pixels up again, which is the ORDINARY terms
    # this bank's other three slices are sound on and NOT the "nothing goes back
    # there" argument the sconce's note above records as wrong.
    #
    # ITS CLUT IS BORROWED, on the Greenhouse's and the Hatch's argument: there
    # is one 256-word run left in the whole map (y=511, x[672,1024), after the
    # Incinerator took x[304,560) off the run this file used to call the last
    # one) and a floor of arms is not what to spend it on. arms takes ASAG'S row
    # at (672,501) — a texture whose PIXELS it is already displacing on x640 y0,
    # so the pair is restored together, palette and all, by the one stream in
    # asag_arena_load_assets(). Chapter 3 and Asag's arena are also the two
    # places in the game that can never be resident at once.
    ("asag.tim",               "arms2.tim"),
    ("chnlnk.tim",             "arms2.tim"),
    ("gravel_texture.tim",     "arms2.tim"),
    ("greenhouse.tim",         "arms2.tim"),
    ("hatch.tim",              "arms2.tim"),
    ("plinth_rg.tim",          "arms2.tim"),
    ("poison_flower_base.tim", "arms2.tim"),
    ("trck_clue.tim",          "arms2.tim"),
    ("trees.tim",              "arms2.tim"),
    #   crib.tim -> the anzu2 / anzu5 / red_wlppr page (x576 y0), the Room of
    # Arms' cot. An exact 128x128 8bpp fit, and the FIRST use of a page
    # src/anzu_tex.c's anzu_tex_stream() note has been holding open: "it unlocks
    # three half-page columns - x480, x608 and x736 ... which makes x576 y0 and
    # x704 y0 whole 64-column pages that a 128x128 8bpp texture could take.
    # NOTHING BORROWS THEM YET - this is the restore path the borrowing needs.
    # When something takes one, add the pair to KNOWN_STREAM_PAIRS in
    # tools/vram_map.py." This is that something and these are those pairs.
    #
    # >>> IT IS x576 AND NOT x704, AND THE DIFFERENCE IS WHAT THIS CHECK IS FOR.
    # <<< The two pages are equally "available" in tools/VRAM_MAP_CATACOMBS.txt,
    # because that view lists only the occupants it knows need a way back. x704's
    # LEFT half is six 4bpp garden textures (chain, gravel_gs,
    # poison_flower_base_gh, rusty_fence, stable glyphs, upstairs) that the view
    # does not print at all; an 8bpp 128 texture takes all 64 columns, so it lands
    # on every one of them. x576's left half is red_wlppr and nothing else. The
    # first attempt went to x704 and this check caught the six.
    #
    # So it is sound on the ORDINARY terms and not on the "nothing goes back
    # there" argument the sconce's note above records as WRONG. Both halves have a
    # live restore path:
    #   anzu2, anzu5 -> anzu_tex_stream(),                on piano-room entry
    #   red_wlppr    -> kitchen_stream_owned_textures(),  on kitchen entry
    # A title load into a Chapter 1 save that walks back into either room puts the
    # right pixels up again. BOTH CALLS ARE NOW LOAD-BEARING for this prop.
    #
    # Its CLUT is BORROWED, on the arms field's argument: from anzu2.tim at
    # (256,484), a palette belonging to a texture whose PIXELS it is already
    # displacing on x576 y0, so the two go back together in the one stream. The
    # 256-word runs left in this map are not what a cot should spend.
    ("anzu2.tim",     "crib.tim"),
    ("anzu5.tim",     "crib.tim"),
    ("red_wlppr.tim", "crib.tim"),
    #   rusty.tim -> x704 y0, THE PIT's corroded ironwork. This is the OTHER page
    # the anzu_tex_stream() note held open, and the crib's entry above is a
    # written-down warning about taking it: "x704's LEFT half is six 4bpp garden
    # textures that the [Catacombs] view does not print at all; an 8bpp 128
    # texture takes all 64 columns, so it lands on every one of them. The first
    # attempt went to x704 and this check caught the six."
    #
    # >>> IT IS TAKEN DELIBERATELY THIS TIME, AND ALL EIGHT OCCUPANTS WERE WALKED
    # BACK TO A LIVE RESTORE BEFORE THE PAIRS WERE WRITTEN. <<< That is the only
    # thing that separates this from the mistake that note records — the page is
    # not safer than it was, the eight restores are simply all present:
    #   anzu3, anzu6              -> anzu_tex_stream(),                piano room
    #   rusty_fence               -> delivery_restore_textures(),      delivery
    #   upstairs                  -> hall_2f_upload_upstairs(),        2F hall
    #   gravel_gs                 -> garden_stairs' uploader,          stairs
    #   chain                     -> chain_room's uploader,            chain room
    #   stable glyphs             -> stables' uploader,                stables
    #   poison_flower_base_gh     -> greenhouse's uploader,            greenhouse
    # Every one of them is a room the player walks INTO, so a title load straight
    # into a Chapter 1/2 save puts the right pixels up on arrival. Seven calls are
    # now load-bearing for this one wall texture, which is six more than the
    # crib's page cost — the price of the last whole page in the chapter's bank.
    #
    # Its CLUT is BORROWED on the arms field's and the crib's argument: from
    # anzu3.tim at (256,485), a palette belonging to a texture whose PIXELS it is
    # already displacing on this very page, so the two go back together in the one
    # anzu stream. The 256-word runs left in this map are not what a wall spends.
    ("anzu3.tim",                 "rusty.tim"),
    ("anzu6.tim",                 "rusty.tim"),
    ("chain.tim",                 "rusty.tim"),
    ("gravel_gs.tim",             "rusty.tim"),
    ("poison_flower_base_gh.tim", "rusty.tim"),
    ("rusty_fence.tim",           "rusty.tim"),
    ("stable glyphs.tim",         "rusty.tim"),
    ("upstairs.tim",              "rusty.tim"),
    #   bars.tim -> x512 y256, LEFT HALF: The Pit's dropping portcullis. After
    # rusty there was no whole Voff-0 page left in the Catacombs bank, and this
    # one did not need one — a grille is fifteen colours and a hole, so it is
    # 4bpp and 32 columns wide, and the left half of the wd_dr_crk page is
    # already a time-share with a live way back for everything in it:
    #   wd_dr_crk                 -> kitchen_restore_textures(),       kitchen
    #   pipe_button_off / _on     -> greenhouse's uploader,            greenhouse
    # wd_dr_crk is drawn only by the kitchen's fat doors (area-gated), so the
    # kitchen's own entry is the only restore it needs. Its CLUT line (0,497) is
    # BORROWED on the crib's argument and goes back in the same upload.
    #
    # NOT x448/x576 y256 (din_cl, inr_dbl_dr), though both look the same shape
    # here: those are drawn by the library, the East Hall and the 2F hall too,
    # and only the KITCHEN streams them back, so a title load straight into the
    # library would draw someone else's pixels on its door.
    ("wd_dr_crk.tim",             "bars.tim"),
    ("pipe_button_off.tim",       "bars.tim"),
    ("pipe_button_on.tim",        "bars.tim"),
    #   ladder.tim -> x704 y256, THE NORTH CHAMBER's ladder, ON THE INCINERATOR'S
    # PAGE AND PALETTE. After bars there was no page left that was free in the
    # Catacombs bank, so this is the first time-share INSIDE Chapter 3: the ladder
    # is drawn only in the North Chamber, the incinerator only in the Incinerator
    # Room, and incinerator_room_upload_textures() puts the machine's pixels AND
    # its CLUT line (304,511) back on every entry there. The ladder's own palette
    # is written to that same line, on the crib's argument, so it spends none of
    # the CLUT space the note above calls the last. Rabisu tex and vines, the
    # page's two older occupants, keep the restores listed above.
    ("incinerator.tim",           "ladder.tim"),
    ("Rabisu tex.tim",            "ladder.tim"),
    ("ladder.tim",                "vines.tim"),
    #   heads.tim -> x640 y0, THE ROOM OF HEADS' piles, ON THE ARMS' PAGE AND
    # PALETTE (672,501). The second time-share inside Chapter 3, on the ladder's
    # terms: heads are drawn only in the Room of Heads, arms only in the Room of
    # Arms, and each room's uploader puts its own pixels and CLUT line back on
    # every entry. The page's nine older occupants were already displaced by the
    # arms and keep the restores listed beside the arms pairs above.
    ("arms2.tim",                  "heads.tim"),
    ("asag.tim",                  "heads.tim"),
    ("chnlnk.tim",                "heads.tim"),
    ("gravel_texture.tim",        "heads.tim"),
    ("greenhouse.tim",            "heads.tim"),
    ("hatch.tim",                 "heads.tim"),
    ("plinth_rg.tim",             "heads.tim"),
    ("poison_flower_base.tim",    "heads.tim"),
    ("trck_clue.tim",             "heads.tim"),
    ("trees.tim",                 "heads.tim"),
    #   legs.tim -> x640 y0, THE ROOM OF LEGS' pile, ON THE SAME PAGE AND
    # PALETTE (672,501) - the heads' terms exactly, and a third owner taking
    # turns. Legs are drawn only in the Room of Legs, and the Rooms of Arms,
    # Heads and Legs each put their own pixels and CLUT line back on entry.
    ("arms2.tim",                  "legs.tim"),
    ("heads.tim",                 "legs.tim"),
    ("asag.tim",                  "legs.tim"),
    ("chnlnk.tim",                "legs.tim"),
    ("gravel_texture.tim",        "legs.tim"),
    ("greenhouse.tim",            "legs.tim"),
    ("hatch.tim",                 "legs.tim"),
    ("plinth_rg.tim",             "legs.tim"),
    ("poison_flower_base.tim",    "legs.tim"),
    ("trck_clue.tim",             "legs.tim"),
    ("trees.tim",                 "legs.tim"),
    #   bones.tim -> x640 y0, THE ROOM OF BONES' mound, ON THE SAME PAGE AND
    # PALETTE (672,501) - the legs' terms exactly, and a fourth owner taking
    # turns. Bones are drawn only in the Room of Bones, and the Rooms of Arms,
    # Heads and Legs (and the Meat Plant, for the legs) each put their own
    # pixels and CLUT line back on entry.
    ("arms2.tim",                  "bones.tim"),
    ("heads.tim",                 "bones.tim"),
    ("legs.tim",                  "bones.tim"),
    ("asag.tim",                  "bones.tim"),
    ("chnlnk.tim",                "bones.tim"),
    ("gravel_texture.tim",        "bones.tim"),
    ("greenhouse.tim",            "bones.tim"),
    ("hatch.tim",                 "bones.tim"),
    ("plinth_rg.tim",             "bones.tim"),
    ("poison_flower_base.tim",    "bones.tim"),
    ("trck_clue.tim",             "bones.tim"),
    ("trees.tim",                 "bones.tim"),
    #   torsos.tim -> x640 y0, THE ROOM OF TORSOS' piles, ON THE SAME PAGE AND
    # PALETTE (672,501) - the bones' terms exactly, and a fifth owner taking
    # turns. Torsos are drawn only in the Room of Torsos, and the Rooms of Arms,
    # Heads, Legs and Bones (and the Meat Plant, for the legs) each put their
    # own pixels and CLUT line back on entry.
    ("arms2.tim",                  "torsos.tim"),
    ("heads.tim",                 "torsos.tim"),
    ("legs.tim",                  "torsos.tim"),
    ("bones.tim",                 "torsos.tim"),
    ("asag.tim",                  "torsos.tim"),
    ("chnlnk.tim",                "torsos.tim"),
    ("gravel_texture.tim",        "torsos.tim"),
    ("greenhouse.tim",            "torsos.tim"),
    ("hatch.tim",                 "torsos.tim"),
    ("plinth_rg.tim",             "torsos.tim"),
    ("poison_flower_base.tim",    "torsos.tim"),
    ("trck_clue.tim",             "torsos.tim"),
    ("trees.tim",                 "torsos.tim"),
    #   shelf_incinerator.tim -> x640 y0, THE SHELF's one incinerator panel, ON
    # THE SAME PAGE AND PALETTE (672,501) - a sixth owner taking turns, on the
    # torsos' terms. It is incinerator.tim byte for byte with only the two
    # header addresses moved, because the Shelf ALSO draws the ladder and the
    # ladder lives on the incinerator's own page (x704 y256) and CLUT line
    # (304,511). Drawn only in the Shelf; every room that draws x640 y0 puts its
    # own pixels and CLUT line back on entry.
    ("arms2.tim",                   "shelf_incinerator.tim"),
    ("heads.tim",                  "shelf_incinerator.tim"),
    ("legs.tim",                   "shelf_incinerator.tim"),
    ("bones.tim",                  "shelf_incinerator.tim"),
    ("torsos.tim",                 "shelf_incinerator.tim"),
    ("asag.tim",                   "shelf_incinerator.tim"),
    ("chnlnk.tim",                 "shelf_incinerator.tim"),
    ("gravel_texture.tim",         "shelf_incinerator.tim"),
    ("greenhouse.tim",             "shelf_incinerator.tim"),
    ("hatch.tim",                  "shelf_incinerator.tim"),
    ("plinth_rg.tim",              "shelf_incinerator.tim"),
    ("poison_flower_base.tim",     "shelf_incinerator.tim"),
    ("trck_clue.tim",              "shelf_incinerator.tim"),
    ("trees.tim",                  "shelf_incinerator.tim"),
    #   gaol door.tim -> x640 y0, THE GAOL ENTRY's barred door, 4bpp, ON THE
    # SAME PAGE (it covers x[640,672) only) - a seventh owner taking turns, on
    # the torsos' terms, but with a CLUT of its own at (576,502), so the arms'
    # palette line is untouched. Drawn only in the Gaol Entry; every room that
    # draws x640 y0 puts its own pixels back on entry.
    ("arms2.tim",                    "gaol door.tim"),
    ("heads.tim",                   "gaol door.tim"),
    ("legs.tim",                    "gaol door.tim"),
    ("bones.tim",                   "gaol door.tim"),
    ("torsos.tim",                  "gaol door.tim"),
    ("shelf_incinerator.tim",       "gaol door.tim"),
    ("asag.tim",                    "gaol door.tim"),
    ("chnlnk.tim",                  "gaol door.tim"),
    ("gravel_texture.tim",          "gaol door.tim"),
    ("greenhouse.tim",              "gaol door.tim"),
    ("hatch.tim",                   "gaol door.tim"),
    ("plinth_rg.tim",               "gaol door.tim"),
    ("poison_flower_base.tim",      "gaol door.tim"),
    ("trck_clue.tim",               "gaol door.tim"),
    ("trees.tim",                   "gaol door.tim"),
    #   gaol_mud.tim -> x576 y0, THE GAOL CELLS' mud, 8bpp, ON THE CRIB'S PAGE
    # AND PALETTE (256,484) - the ladder's terms, a time-share inside Chapter 3.
    # It is Asag's mud (textures/mud.png) converted again, because the
    # Catacombs borrow nothing from another area's bank and ASGMUD sits on
    # cobblestone's page. The crib is drawn only in the five crib rooms, the mud
    # only in the Gaol Cells, and crib_upload_texture() puts the crib's pixels
    # AND palette back on every crib-room entry. The page's three older
    # occupants were already displaced by the crib and keep its restores:
    #   anzu2, anzu5 -> anzu_tex_stream(), red_wlppr -> kitchen's stream.
    ("crib.tim",                    "gaol_mud.tim"),
    ("anzu2.tim",                   "gaol_mud.tim"),
    ("anzu5.tim",                   "gaol_mud.tim"),
    ("red_wlppr.tim",               "gaol_mud.tim"),
    #   lamashtu.tim -> x576 y0, LAMASHTU's skin, 4bpp 128x128 (x[576,608)),
    # ON THE CRIB'S PAGE with a CLUT of its own at (640,502) - the gaol mud's
    # terms, one more owner taking turns inside Chapter 3. She is drawn only in
    # the Lamashtu Arena, which has no crib and no mud; crib_upload_texture()
    # and the Gaol Cells' uploader put theirs back on entry to their rooms. The
    # page's older occupants keep the crib's restores.
    ("crib.tim",                    "lamashtu.tim"),
    #   lamashtu creep.tim -> x640 y320, THE LAMASHTU CREEP, 8bpp 64x64 ON THE
    # CREEP'S OWN SLOT AND CLUT LINE (672,511): drawn only in the Lamashtu
    # Arena, which has no crib; every crib room's uploader puts the Creep back.
    ("creep.tim",                   "lamashtu creep.tim"),
    ("gaol_mud.tim",                "lamashtu.tim"),
    ("red_wlppr.tim",               "lamashtu.tim"),
    #   seal.tim -> x576 y0, THE SEAL's floor, 4bpp 128x128 (x[576,608)), ON
    # THE CRIB'S PAGE AND ON LAMASHTU'S OWN CLUT LINE (640,502). Drawn only in
    # the Seal, which has no crib, no mud and no Lamashtu; the arena puts her
    # skin and palette back on entry and every crib room puts the crib back.
    ("lamashtu.tim",                "seal.tim"),
    ("crib.tim",                    "seal.tim"),
    ("gaol_mud.tim",                "seal.tim"),
    ("red_wlppr.tim",               "seal.tim"),
    #   double_door_uw.tim -> x576 y0, RIBCAGE's copy of double_door (Chapter
    # 4), on the seal's page with double_door's own CLUT (768,480). Drawn only
    # in Ribcage, which has no seal, crib, mud, Lamashtu or wallpaper; Hell
    # Hath No Fury puts the seal back on every entry, and the rest are put
    # back exactly as they are after the seal.
    ("seal.tim",                    "double_door_uw.tim"),
    ("crib.tim",                    "double_door_uw.tim"),
    ("gaol_mud.tim",                "double_door_uw.tim"),
    ("red_wlppr.tim",               "double_door_uw.tim"),
    ("lamashtu.tim",                "double_door_uw.tim"),
    #   gaol_door_uw.tim -> x576 y0, the LAVA MAZE's copy of gaol door
    # (Chapter 4), on the seal's page AND the seal's CLUT (640,502): the
    # original's x640 y0 and CLUT (576,502) are hell bg's down here. Drawn
    # only in the Lava Maze (and by the gaol panel out of it), which has no
    # seal, double door copy, crib, mud, Lamashtu or wallpaper; Hell Hath No
    # Fury and Ribcage put theirs back on every entry.
    ("seal.tim",                    "gaol_door_uw.tim"),
    ("double_door_uw.tim",          "gaol_door_uw.tim"),
    ("crib.tim",                    "gaol_door_uw.tim"),
    ("gaol_mud.tim",                "gaol_door_uw.tim"),
    ("red_wlppr.tim",               "gaol_door_uw.tim"),
    ("lamashtu.tim",                "gaol_door_uw.tim"),
    ("anzu2.tim",                   "seal.tim"),
    ("anzu5.tim",                   "seal.tim"),
    #   gula tablet.tim -> x640 y0, THE NURSERY's floor tiles and the Gula
    # Tablet prop, 4bpp, ON THE ARMS' PAGE (it covers x[640,672) only) - the
    # gaol door's terms exactly, an eighth owner taking turns, with a CLUT of
    # its own at (592,502). Drawn only in the Nursery; every room that draws
    # x640 y0 puts its own pixels back on entry, and the Nursery puts this
    # back on its own.
    ("arms2.tim",                    "gula tablet.tim"),
    ("heads.tim",                   "gula tablet.tim"),
    ("legs.tim",                    "gula tablet.tim"),
    ("bones.tim",                   "gula tablet.tim"),
    ("torsos.tim",                  "gula tablet.tim"),
    ("shelf_incinerator.tim",       "gula tablet.tim"),
    ("gaol door.tim",               "gula tablet.tim"),
    ("asag.tim",                    "gula tablet.tim"),
    ("chnlnk.tim",                  "gula tablet.tim"),
    ("gravel_texture.tim",          "gula tablet.tim"),
    ("greenhouse.tim",              "gula tablet.tim"),
    ("hatch.tim",                   "gula tablet.tim"),
    ("plinth_rg.tim",               "gula tablet.tim"),
    ("poison_flower_base.tim",      "gula tablet.tim"),
    ("trck_clue.tim",               "gula tablet.tim"),
    ("trees.tim",                   "gula tablet.tim"),
    #   baby names.tim -> x640 y0, THE ROOM OF BABY NAMES' eight name plates,
    # 4bpp, ON THE ARMS' PAGE (it covers x[640,672) only) - the gula tablet's
    # terms exactly, a ninth owner taking turns, with a CLUT of its own at
    # (608,502). Drawn only in that room; every room that draws x640 y0 puts
    # its own pixels back on entry, and the Room of Baby Names puts this back
    # on its own.
    ("arms2.tim",                     "baby names.tim"),
    ("heads.tim",                    "baby names.tim"),
    ("legs.tim",                     "baby names.tim"),
    ("bones.tim",                    "baby names.tim"),
    ("torsos.tim",                   "baby names.tim"),
    ("shelf_incinerator.tim",        "baby names.tim"),
    ("gaol door.tim",                "baby names.tim"),
    ("gula tablet.tim",              "baby names.tim"),
    ("asag.tim",                     "baby names.tim"),
    ("chnlnk.tim",                   "baby names.tim"),
    ("gravel_texture.tim",           "baby names.tim"),
    ("greenhouse.tim",               "baby names.tim"),
    ("hatch.tim",                    "baby names.tim"),
    ("plinth_rg.tim",                "baby names.tim"),
    ("poison_flower_base.tim",       "baby names.tim"),
    ("trck_clue.tim",                "baby names.tim"),
    ("trees.tim",                    "baby names.tim"),
    #   guts.tim -> x640 y0, THE ROOM OF GUTS' floor, 4bpp, ON THE ARMS' PAGE
    # (it covers x[640,672) only) - the baby names' terms exactly, a tenth
    # owner taking turns, with a CLUT of its own at (624,502). Drawn only in
    # that room; every room that draws x640 y0 puts its own pixels back on
    # entry, and the Room of Guts puts this back on its own.
    ("arms2.tim",                    "guts.tim"),
    ("heads.tim",                   "guts.tim"),
    ("legs.tim",                    "guts.tim"),
    ("bones.tim",                   "guts.tim"),
    ("torsos.tim",                  "guts.tim"),
    ("shelf_incinerator.tim",       "guts.tim"),
    ("gaol door.tim",               "guts.tim"),
    ("gula tablet.tim",             "guts.tim"),
    ("baby names.tim",              "guts.tim"),
    ("asag.tim",                    "guts.tim"),
    ("chnlnk.tim",                  "guts.tim"),
    ("gravel_texture.tim",          "guts.tim"),
    ("greenhouse.tim",              "guts.tim"),
    ("hatch.tim",                   "guts.tim"),
    ("plinth_rg.tim",               "guts.tim"),
    ("poison_flower_base.tim",      "guts.tim"),
    ("trck_clue.tim",               "guts.tim"),
    ("trees.tim",                   "guts.tim"),
    #   lamashtu pearl.tim -> x640 y0, THE HEAD's east-wall relief, 4bpp, ON
    # THE ARMS' PAGE (it covers x[640,672) only) - the guts' terms exactly, one
    # more owner taking turns, with a CLUT of its own at (704,480). Drawn only
    # in The Head; every room that draws x640 y0 puts its own pixels back on
    # entry, and The Head puts this back on its own.
    ("arms2.tim",                    "lamashtu pearl.tim"),
    ("heads.tim",                    "lamashtu pearl.tim"),
    ("legs.tim",                     "lamashtu pearl.tim"),
    ("bones.tim",                    "lamashtu pearl.tim"),
    ("torsos.tim",                   "lamashtu pearl.tim"),
    ("shelf_incinerator.tim",        "lamashtu pearl.tim"),
    ("gaol door.tim",                "lamashtu pearl.tim"),
    ("gula tablet.tim",              "lamashtu pearl.tim"),
    ("baby names.tim",               "lamashtu pearl.tim"),
    ("guts.tim",                     "lamashtu pearl.tim"),
    ("asag.tim",                     "lamashtu pearl.tim"),
    ("chnlnk.tim",                   "lamashtu pearl.tim"),
    ("gravel_texture.tim",           "lamashtu pearl.tim"),
    ("greenhouse.tim",               "lamashtu pearl.tim"),
    ("hatch.tim",                    "lamashtu pearl.tim"),
    ("plinth_rg.tim",                "lamashtu pearl.tim"),
    ("poison_flower_base.tim",       "lamashtu pearl.tim"),
    ("trck_clue.tim",                "lamashtu pearl.tim"),
    ("trees.tim",                    "lamashtu pearl.tim"),
    #   lamashtu arm.tim -> x768 y0, THE ARM SWITCH (The Head's eight, src/
    # arm_switch.h), 4bpp, on the brick_wall / lamashtu tablet page (it covers
    # x[768,800) only), with a CLUT of its own at (720,480). Drawn only in The
    # Head, whose uploader puts it back. The one other Chapter 3 tenant, the
    # lamashtu tablet, is drawn only in the Catacombs Entry and the Outside
    # Catacombs, and both put it back with their own full uploaders on entry;
    # the mansion and garden tenants are re-uploaded by their own rooms.
    ("lamashtu tablet.tim",          "lamashtu arm.tim"),
    ("brick_wall.tim",               "lamashtu arm.tim"),
    ("grss.tim",                     "lamashtu arm.tim"),
    ("bed.tim",                      "lamashtu arm.tim"),
    ("fountain.tim",                 "lamashtu arm.tim"),
    ("pipe.tim",                     "lamashtu arm.tim"),
    ("plinth_diamond.tim",           "lamashtu arm.tim"),
    ("xt_dr_cmplt.tim",              "lamashtu arm.tim"),
    ("xt_dr_lckd.tim",               "lamashtu arm.tim"),
    #   gula codes.tim -> x768 y0, THE KENNELS' fourteen wall panels, 4bpp, on
    # the arm switch's page AND its CLUT (720,480) - one texture displaced and
    # one uploader restoring it: the arm switch is drawn only in The Head, and
    # the_head_upload_textures() puts it back. The page's other tenants are
    # re-uploaded by their own rooms, as the arm switch's note above says.
    ("lamashtu arm.tim",             "gula codes.tim"),
    ("lamashtu tablet.tim",          "gula codes.tim"),
    ("brick_wall.tim",               "gula codes.tim"),
    ("grss.tim",                     "gula codes.tim"),
    ("bed.tim",                      "gula codes.tim"),
    ("fountain.tim",                 "gula codes.tim"),
    ("pipe.tim",                     "gula codes.tim"),
    ("plinth_diamond.tim",           "gula codes.tim"),
    ("xt_dr_cmplt.tim",              "gula codes.tim"),
    ("xt_dr_lckd.tim",               "gula codes.tim"),
    # ...and GULA (src/gula.c), the Kennels' one-off, over the CRAWLER's two
    # blocks: gula_a (frames 0-1) at x[320,448) y128 and gula_b (frames 2-3) at
    # x[704,832) y128, both 8bpp 256x128 on ONE palette at crawler_a's CLUT line
    # (672,506). The brief was the full 256x256 sheet at more than 16 colours,
    # and this is the only 8bpp 256x256 that fits: no crawler is ever placed in
    # the Kennels, main.c skips the crawler upload for that room alone, and
    # every other Chapter 3 room's entry re-uploads the crawler (pixels and
    # CLUTs). STREAMED off the disc on entry, so it costs no heap at rest. The
    # crawler's own sharers (spider, flower, zombies, the logo) are listed so
    # the overlaps read as the same three-way share one tenant further out.
    ("crawler_a.tim",      "gula_a.tim"),
    ("crawler_b.tim",      "gula_b.tim"),
    ("spdr_rst.tim",       "gula_a.tim"),
    ("spdr_wk.tim",        "gula_a.tim"),
    ("rafflesia1.tim",     "gula_a.tim"),
    ("rafflesia2.tim",     "gula_a.tim"),
    ("zombie_sleep.tim",   "gula_b.tim"),
    ("zombie_alert.tim",   "gula_b.tim"),
    ("er_logo_128.tim",    "gula_b.tim"),
    # The palette: both halves carry the SAME 256 words at (672,506), so their
    # CLUTs coincide by design, and crawler_a's is the line they borrow.
    ("gula_a.tim",         "gula_b.tim"),
    ("crawler_a.tim",      "gula_b.tim"),
    # ============ CHAPTER 4: THE UNDERWORLD =================================
    #   hell bg.tim -> x640 y0, DESCENT TO HELL's backdrop walls, 4bpp
    # 128x128, ON THE GAOL DOOR'S PAGE AND CLUT LINE (576,502) - its terms,
    # one more owner taking turns. Mirrors every pair gaol door.tim has.
    ("arms2.tim",                      "hell bg.tim"),
    ("heads.tim",                      "hell bg.tim"),
    ("legs.tim",                       "hell bg.tim"),
    ("bones.tim",                      "hell bg.tim"),
    ("torsos.tim",                     "hell bg.tim"),
    ("shelf_incinerator.tim",          "hell bg.tim"),
    ("asag.tim",                       "hell bg.tim"),
    ("chnlnk.tim",                     "hell bg.tim"),
    ("gravel_texture.tim",             "hell bg.tim"),
    ("greenhouse.tim",                 "hell bg.tim"),
    ("hatch.tim",                      "hell bg.tim"),
    ("plinth_rg.tim",                  "hell bg.tim"),
    ("poison_flower_base.tim",         "hell bg.tim"),
    ("trck_clue.tim",                  "hell bg.tim"),
    ("trees.tim",                      "hell bg.tim"),
    ("gula tablet.tim",                "hell bg.tim"),
    ("baby names.tim",                 "hell bg.tim"),
    ("guts.tim",                       "hell bg.tim"),
    ("lamashtu pearl.tim",             "hell bg.tim"),
    ("gaol door.tim",                  "hell bg.tim"),
    #   lava.tim -> x320 y256, DESCENT TO HELL's lava (the floor and the tube),
    # lent to HELL HATH NO FURY, 4bpp 128x128, CLUT (944,502). A page start
    # tools/VRAM_MAP_CATACOMBS.txt calls FREE - every tenant is re-uploaded by
    # its own room on entry, and the chapter is only ever left for the title.
    # It sat on the Seal's slot until Hell Hath No Fury came to draw both.
    ("chain_128.tim",                  "lava.tim"),
    ("dbl_dr_rg.tim",                  "lava.tim"),
    ("frnt_dr.tim",                    "lava.tim"),
    ("greenhouse door.tim",            "lava.tim"),
    ("red_crpt.tim",                   "lava.tim"),
    #   volcanic.tim -> x384 y256, HELL HATH NO FURY's floor: the other FREE
    # page's start, under the room's 128 window. Over pipe_gh, prpl_wlppr and
    # stove (the kitchen restores stove on every entry).
    ("pipe_gh.tim",                    "volcanic.tim"),
    ("prpl_wlppr.tim",                 "volcanic.tim"),
    ("stove.tim",                      "volcanic.tim"),
    #   rocks.tim -> x512 y0, SHARUR'S TRIAL's outcrops, 4bpp, CLUT (960,502).
    # A page start tools/VRAM_MAP_UNDERWORLD.txt calls FREE: every tenant is
    # re-uploaded by its own room on entry, and none is drawn in Chapter 4.
    ("Boss Wall.tim",                  "rocks.tim"),
    ("cuneiform _symbols.tim",         "rocks.tim"),
    ("dresser.tim",                    "rocks.tim"),
    ("grdn_gte.tim",                   "rocks.tim"),
    ("kchn_wl.tim",                    "rocks.tim"),
    ("loculus.tim",                    "rocks.tim"),
    #   ahriman_a / ahriman_b -> the AHRIMAN (src/ahriman.c), the floating eye,
    # 4bpp 256x128 halves on the CRAWLER's two blocks: ahriman_a (frames 0-1) at
    # x[320,384) y128, ahriman_b (frames 2-3) at x[704,768) y128, CLUTs
    # (144,480)/(160,480) of its own. Gula's terms one chapter on: nothing in the
    # Underworld draws a crawler, spider, flower or zombie, and the Underworld
    # is left only through the title, whose load passes through main.c's
    # STATE_LOADING block - which puts the crawler / flowers / spiders back over
    # x320 and the zombies over x704 on entry to every room that holds them.
    ("crawler_a.tim",      "ahriman_a.tim"),
    ("gula_a.tim",         "ahriman_a.tim"),
    ("spdr_rst.tim",       "ahriman_a.tim"),
    ("rafflesia1.tim",     "ahriman_a.tim"),
    ("crawler_b.tim",      "ahriman_b.tim"),
    ("gula_b.tim",         "ahriman_b.tim"),
    ("zombie_sleep.tim",   "ahriman_b.tim"),
    #   golem_a / golem_b -> the GOLEM (src/golem.c), 4bpp 256x128 halves on
    # the SECOND halves of the same two blocks: golem_a (frames 1-3) at
    # x[384,448) y128, golem_b (frames 4-6) at x[768,832) y128, CLUTs
    # (176,480)/(192,480) of its own. The Ahriman's terms exactly: the tenants
    # (spdr_wk, rafflesia2, gula_a/b, zombie_alert) are re-uploaded by main.c's
    # destination-keyed lines on entry to every room that draws them, and the
    # Underworld is left only through the title. Beside the Ahriman, not over it.
    ("gula_a.tim",         "golem_a.tim"),
    ("spdr_wk.tim",        "golem_a.tim"),
    ("rafflesia2.tim",     "golem_a.tim"),
    ("gula_b.tim",         "golem_b.tim"),
    ("zombie_alert.tim",   "golem_b.tim"),
    #   column.tim -> the COLUMN (src/column.c), 8bpp 128x128 at x[448,512)
    # y128, CLUT (256,487) of its own. The intro still (mansion.tim) is read by
    # intro_start() itself and lumberer_a is re-uploaded on entry to every
    # Catacombs room; the Underworld is left only through the title.
    ("mansion.tim",        "column.tim"),
    ("lumberer_a.tim",     "column.tim"),
    #   ninurta statue bottom.tim / ninurta statue top.tim -> HEAVENS GATE's
    # Ninurta Statue (src/ninurta_statue.c), both 8bpp 128x128. The bottom on
    # the Column's block (x448 y128, Voff 128 - drawn with the window off),
    # CLUT (672,499); the top on the Chamber tablet bottom-left's page and
    # CLUT (x896 y256, CLUT 672,490). Heavens Gate draws none of the tenants
    # below, and every one is re-uploaded on entry by its own room (or, for
    # mansion/lumberer_a, as column.tim's own pairs above say).
    ("mansion.tim",                         "ninurta statue bottom.tim"),
    ("lumberer_a.tim",                      "ninurta statue bottom.tim"),
    ("column.tim",                          "ninurta statue bottom.tim"),
    ("cobblestones.tim",                    "ninurta statue bottom.tim"),
    ("destiny door frame top left.tim",     "ninurta statue bottom.tim"),
    ("mud.tim",                             "ninurta statue bottom.tim"),
    ("ninurta tablet top left.tim",         "ninurta statue bottom.tim"),
    ("oil_container.tim",                   "ninurta statue top.tim"),
    ("stn_gls.tim",                         "ninurta statue top.tim"),
    ("destinys door frame bottom left.tim", "ninurta statue top.tim"),
    ("ninurta tablet bottom left.tim",      "ninurta statue top.tim"),
    ("cuneiform _symbols.tim",              "ninurta statue top.tim"),
    ("grdn_gte.tim",                        "ninurta statue top.tim"),
    #   sharur tablet.tim / sharur tablet cracked.tim -> SHARUR'S TRIAL's
    # tablet prop (src/sharur_tablet.c), both 4bpp 128x128, CLUTs (976,502)
    # and (992,502) of their own. Two page STARTS tools/VRAM_MAP_UNDERWORLD.txt
    # calls FREE - x704 y0 and x768 y0 - so the room's 128 window serves both:
    # every tenant is re-uploaded by its own Chapter 1-3 room on entry, none is
    # drawn in Chapter 4, and the chapter is left only through the title. 4bpp,
    # so each covers only the LEFT 32 columns of its page.
    #   Two slots rather than one re-uploaded slot (piano_keys_full's trick)
    # because the cracked art goes on the FRONT faces only; the back and the
    # edges keep the plain art, so both are drawn in the same frame.
    ("chain.tim",                 "sharur tablet.tim"),
    ("gravel_gs.tim",             "sharur tablet.tim"),
    ("poison_flower_base_gh.tim", "sharur tablet.tim"),
    ("rusty.tim",                 "sharur tablet.tim"),
    ("rusty_fence.tim",           "sharur tablet.tim"),
    ("stable glyphs.tim",         "sharur tablet.tim"),
    ("upstairs.tim",              "sharur tablet.tim"),
    ("bed.tim",                   "sharur tablet cracked.tim"),
    ("brick_wall.tim",            "sharur tablet cracked.tim"),
    ("fountain.tim",              "sharur tablet cracked.tim"),
    ("grss.tim",                  "sharur tablet cracked.tim"),
    ("gula codes.tim",            "sharur tablet cracked.tim"),
    ("lamashtu arm.tim",          "sharur tablet cracked.tim"),
    ("lamashtu tablet.tim",       "sharur tablet cracked.tim"),
    ("pipe.tim",                  "sharur tablet cracked.tim"),
    ("plinth_diamond.tim",        "sharur tablet cracked.tim"),
    ("xt_dr_cmplt.tim",           "sharur tablet cracked.tim"),
    ("xt_dr_lckd.tim",            "sharur tablet cracked.tim"),
    #   wing tablet.tim -> WINGSCAPE's tablet prop (src/wings_tablet.c), 4bpp
    # 128x128 on SHARUR'S TABLET's page AND its CLUT (976,502): x704 y0. The
    # two tablets stand in different rooms and each room uploads its own on
    # entry, so they never share a frame; the page's Chapter 1-3 tenants are
    # the same as Sharur's and are free down here for the same reason.
    ("sharur tablet.tim",         "wing tablet.tim"),
    ("chain.tim",                 "wing tablet.tim"),
    ("gravel_gs.tim",             "wing tablet.tim"),
    ("poison_flower_base_gh.tim", "wing tablet.tim"),
    ("rusty.tim",                 "wing tablet.tim"),
    ("rusty_fence.tim",           "wing tablet.tim"),
    ("stable glyphs.tim",         "wing tablet.tim"),
    ("upstairs.tim",              "wing tablet.tim"),
    #   nnrt_arm.tim -> NINURTA'S ARM, the first CHAPTER-SCOPED item
    # (tools/ADDING_AN_ITEM.txt STEP 2-0): 64x64 4bpp at x704 y256, CLUT
    # (1008,502) of its own. Held only in the Underworld, so it shares a page
    # with Chapter 1-3 room art, every tenant re-uploaded by its own room on
    # entry; the arm is re-stamped on entry to every Underworld room by
    # underworld_sky_upload_textures() -> item_pickups_upload_underworld().
    ("Rabisu tex.tim",            "nnrt_arm.tim"),
    ("incinerator.tim",           "nnrt_arm.tim"),
    ("ladder.tim",                "nnrt_arm.tim"),
    ("vines.tim",                 "nnrt_arm.tim"),
    #   wings tablet question and answers.tim -> THE WINGS TABLET PUZZLE's
    # cuneiform (src/wings_tablet.c), 4bpp 128x128 on SHARUR'S CRACKED
    # TABLET's page AND CLUT (992,502): x768 y0. Sharur's Trial never draws
    # the puzzle and Wingscape never draws the cracked tablet, and each room
    # uploads its own on entry - the wing tablet's terms on the next page.
    ("sharur tablet cracked.tim",  "wings tablet question and answers.tim"),
    ("bed.tim",                    "wings tablet question and answers.tim"),
    ("brick_wall.tim",             "wings tablet question and answers.tim"),
    ("fountain.tim",               "wings tablet question and answers.tim"),
    ("grss.tim",                   "wings tablet question and answers.tim"),
    ("gula codes.tim",             "wings tablet question and answers.tim"),
    ("lamashtu arm.tim",           "wings tablet question and answers.tim"),
    ("lamashtu tablet.tim",        "wings tablet question and answers.tim"),
    ("pipe.tim",                   "wings tablet question and answers.tim"),
    ("plinth_diamond.tim",         "wings tablet question and answers.tim"),
    ("xt_dr_cmplt.tim",            "wings tablet question and answers.tim"),
    ("xt_dr_lckd.tim",             "wings tablet question and answers.tim"),
    #   nnrt_wngs.tim -> NINURTA'S WINGS, the second chapter-scoped item: 64x64
    # 4bpp at x720 y256 - the right half of Ninurta's Arm's 32-word strip of
    # the page, u 64..127 - CLUT (1008,503) of its own. Ninurta's Arm's
    # terms: re-stamped by item_pickups_upload_underworld().
    ("Rabisu tex.tim",            "nnrt_wngs.tim"),
    ("incinerator.tim",           "nnrt_wngs.tim"),
    ("ladder.tim",                "nnrt_wngs.tim"),
    ("vines.tim",                 "nnrt_wngs.tim"),
    #   tblt_dst.tim -> the TABLET OF DESTINIES, the fourth chapter-scoped
    # item: 64x64 8bpp on the rest of the arm's page, x704 y320 (Voff 64),
    # CLUT (272,483), a genuinely free run. Ninurta's Arm's terms: re-stamped
    # by item_pickups_upload_underworld().
    #   >>> sharur.tim IS NOT IN THIS LIST, AND MUST NEVER BE. <<< It was the
    # third chapter-scoped item (x736 y256, under Rabisu) until Nov 2026. New
    # Game+ carries Sharur into EVERY room, and Rabisu's upload in the Garden
    # Courtyard wrecked its icon for the rest of the run. It now sits at
    # x864 y256 (CLUT 272,482) - the right half of the page the Helluminator
    # and Flame Rounds icons already reserve in every chapter, so no bank lost
    # a page to it - a slot no TIM in any chapter touches, uploaded
    # once by menu_init(). Anything that overlaps it is a real collision.
    ("Rabisu tex.tim",            "tblt_dst.tim"),
    ("incinerator.tim",           "tblt_dst.tim"),
    ("ladder.tim",                "tblt_dst.tim"),
    ("vines.tim",                 "tblt_dst.tim"),
    #   HERO'S PLINTH's five (src/heros_plinth.c): Destiny's Door's frame
    # (four quarters) and the door itself, all 8bpp 128x128 - FULL 256-colour
    # art, never cut to 16 without the user's say-so (tools/ADDING_A_ROOM.txt
    # 3d). Each takes a Voff-0 page whose Underworld tenant Hero's Plinth
    # never draws and whose own room re-uploads it on entry: the cobblestones
    # (x384 y0), Sharur's rocks (x512 y0), the two tablets (x704 y0), the
    # cracked tablet / the puzzle's cuneiform (x768 y0) and HHNF's oil tank
    # (x896 y256, whose stn_gls tenant the kitchen streams back - see the oil
    # tank's note). x576 y0 (the Seal's) was NOT usable at 8bpp: its right
    # half is hadad_idle_64, uploaded once at boot. Each 256-word CLUT is a
    # Chapter 1-3 room texture's (mud, Boss Wall, cuneiform _symbols,
    # xt_dr_outr, xt_dr_cmplt/lckd), all re-uploaded by their own rooms and
    # none drawn down here. Every partner below is one of those, or one the
    # displaced tenant was already paired with.
    ("cobblestones.tim"                          , "destiny door frame top left.tim"),
    ("chnlnk_dl.tim"                             , "destiny door frame top left.tim"),
    ("clsd_drwr.tim"                             , "destiny door frame top left.tim"),
    ("cncrte.tim"                                , "destiny door frame top left.tim"),
    ("flowerbed.tim"                             , "destiny door frame top left.tim"),
    ("hedge.tim"                                 , "destiny door frame top left.tim"),
    ("kchn_tile.tim"                             , "destiny door frame top left.tim"),
    ("mud.tim"                                   , "destiny door frame top left.tim"),
    ("piano_keys.tim"                            , "destiny door frame top left.tim"),
    ("piano_keys_full.tim"                       , "destiny door frame top left.tim"),
    ("xt_dr_outr.tim"                            , "destiny door frame top left.tim"),
    ("rocks.tim"                                 , "destinys door frame top right.tim"),
    ("Boss Wall.tim"                             , "destinys door frame top right.tim"),
    ("cuneiform _symbols.tim"                    , "destinys door frame top right.tim"),
    ("dresser.tim"                               , "destinys door frame top right.tim"),
    ("grdn_gte.tim"                              , "destinys door frame top right.tim"),
    ("kchn_wl.tim"                               , "destinys door frame top right.tim"),
    ("loculus.tim"                               , "destinys door frame top right.tim"),
    ("oil_container.tim"                         , "destinys door frame bottom left.tim"),
    ("stn_gls.tim"                               , "destinys door frame bottom left.tim"),
    ("cuneiform _symbols.tim"                    , "destinys door frame bottom left.tim"),
    ("grdn_gte.tim"                              , "destinys door frame bottom left.tim"),
    ("sharur tablet.tim"                         , "destinys door frame bottom right.tim"),
    ("wing tablet.tim"                           , "destinys door frame bottom right.tim"),
    ("chain.tim"                                 , "destinys door frame bottom right.tim"),
    ("gravel_gs.tim"                             , "destinys door frame bottom right.tim"),
    ("poison_flower_base_gh.tim"                 , "destinys door frame bottom right.tim"),
    ("rusty.tim"                                 , "destinys door frame bottom right.tim"),
    ("rusty_fence.tim"                           , "destinys door frame bottom right.tim"),
    ("stable glyphs.tim"                         , "destinys door frame bottom right.tim"),
    ("upstairs.tim"                              , "destinys door frame bottom right.tim"),
    ("xt_dr_outr.tim"                            , "destinys door frame bottom right.tim"),
    ("sharur tablet cracked.tim"                 , "destinys door.tim"),
    ("wings tablet question and answers.tim"     , "destinys door.tim"),
    ("bed.tim"                                   , "destinys door.tim"),
    ("brick_wall.tim"                            , "destinys door.tim"),
    ("fountain.tim"                              , "destinys door.tim"),
    ("grss.tim"                                  , "destinys door.tim"),
    ("gula codes.tim"                            , "destinys door.tim"),
    ("lamashtu arm.tim"                          , "destinys door.tim"),
    ("lamashtu tablet.tim"                       , "destinys door.tim"),
    ("pipe.tim"                                  , "destinys door.tim"),
    ("plinth_diamond.tim"                        , "destinys door.tim"),
    ("xt_dr_cmplt.tim"                           , "destinys door.tim"),
    ("xt_dr_lckd.tim"                            , "destinys door.tim"),
    # THE CHAMBER OF DESTINY (src/chamber_of_destiny.c): the Ninurta tablet's
    # four quarters on Destiny's Door frame's four pages AND CLUTs (the frame is
    # never drawn there; Hero's Plinth, the only way out, re-uploads it), the
    # marble on the lava's page with clsd_drwr's CLUT line, the night sky on the
    # volcanic's page and CLUT. Every displaced tenant is re-uploaded by its
    # own room on entry. Pixel and CLUT pairs both.
    ("chain_128.tim"                              , "marble.tim"),
    ("clsd_drwr.tim"                              , "marble.tim"),
    ("dbl_dr_rg.tim"                              , "marble.tim"),
    ("frnt_dr.tim"                                , "marble.tim"),
    ("greenhouse door.tim"                        , "marble.tim"),
    ("lava.tim"                                   , "marble.tim"),
    ("red_crpt.tim"                               , "marble.tim"),
    ("pipe_gh.tim"                                , "night sky.tim"),
    ("prpl_wlppr.tim"                             , "night sky.tim"),
    ("stove.tim"                                  , "night sky.tim"),
    ("volcanic.tim"                               , "night sky.tim"),
    ("cuneiform _symbols.tim"                     , "ninurta tablet bottom left.tim"),
    ("destinys door frame bottom left.tim"        , "ninurta tablet bottom left.tim"),
    ("grdn_gte.tim"                               , "ninurta tablet bottom left.tim"),
    ("oil_container.tim"                          , "ninurta tablet bottom left.tim"),
    ("stn_gls.tim"                                , "ninurta tablet bottom left.tim"),
    ("chain.tim"                                  , "ninurta tablet bottom right.tim"),
    ("destinys door frame bottom right.tim"       , "ninurta tablet bottom right.tim"),
    ("gravel_gs.tim"                              , "ninurta tablet bottom right.tim"),
    ("poison_flower_base_gh.tim"                  , "ninurta tablet bottom right.tim"),
    ("rusty.tim"                                  , "ninurta tablet bottom right.tim"),
    ("rusty_fence.tim"                            , "ninurta tablet bottom right.tim"),
    ("sharur tablet.tim"                          , "ninurta tablet bottom right.tim"),
    ("stable glyphs.tim"                          , "ninurta tablet bottom right.tim"),
    ("upstairs.tim"                               , "ninurta tablet bottom right.tim"),
    ("wing tablet.tim"                            , "ninurta tablet bottom right.tim"),
    ("xt_dr_outr.tim"                             , "ninurta tablet bottom right.tim"),
    ("chnlnk_dl.tim"                              , "ninurta tablet top left.tim"),
    ("clsd_drwr.tim"                              , "ninurta tablet top left.tim"),
    ("cncrte.tim"                                 , "ninurta tablet top left.tim"),
    ("cobblestones.tim"                           , "ninurta tablet top left.tim"),
    ("destiny door frame top left.tim"            , "ninurta tablet top left.tim"),
    ("flowerbed.tim"                              , "ninurta tablet top left.tim"),
    ("hedge.tim"                                  , "ninurta tablet top left.tim"),
    ("kchn_tile.tim"                              , "ninurta tablet top left.tim"),
    ("mud.tim"                                    , "ninurta tablet top left.tim"),
    ("piano_keys.tim"                             , "ninurta tablet top left.tim"),
    ("piano_keys_full.tim"                        , "ninurta tablet top left.tim"),
    ("xt_dr_outr.tim"                             , "ninurta tablet top left.tim"),
    ("Boss Wall.tim"                              , "ninurta tablet top right.tim"),
    ("cuneiform _symbols.tim"                     , "ninurta tablet top right.tim"),
    ("destinys door frame top right.tim"          , "ninurta tablet top right.tim"),
    ("dresser.tim"                                , "ninurta tablet top right.tim"),
    ("grdn_gte.tim"                               , "ninurta tablet top right.tim"),
    ("kchn_wl.tim"                                , "ninurta tablet top right.tim"),
    ("loculus.tim"                                , "ninurta tablet top right.tim"),
    ("rocks.tim"                                  , "ninurta tablet top right.tim"),
    #   lightning tablet puzzle.tim -> LIGHTNINGS EDGE's tablet prop, its grid half
    # (src/lightning_tablet.c), 8bpp 128x128 on THE TABLETS' PAGE, x704 y0,
    # with a CLUT of its own (272,484), a genuinely free run. Every tenant of
    # the page is re-uploaded by its own room on entry - Sharur's Tablet, the
    # Wings Tablet, Destiny's Door's frame, the Chamber's tablet and the
    # Chapter 1-3 art they already displace - and Lightnings Edge draws none
    # of them, so taking it costs no restore.
    ("chain.tim"                                  , "lightning tablet puzzle.tim"),
    ("gravel_gs.tim"                              , "lightning tablet puzzle.tim"),
    ("poison_flower_base_gh.tim"                  , "lightning tablet puzzle.tim"),
    ("rusty.tim"                                  , "lightning tablet puzzle.tim"),
    ("rusty_fence.tim"                            , "lightning tablet puzzle.tim"),
    ("stable glyphs.tim"                          , "lightning tablet puzzle.tim"),
    ("upstairs.tim"                               , "lightning tablet puzzle.tim"),
    ("sharur tablet.tim"                          , "lightning tablet puzzle.tim"),
    ("wing tablet.tim"                            , "lightning tablet puzzle.tim"),
    ("destinys door frame bottom right.tim"       , "lightning tablet puzzle.tim"),
    ("ninurta tablet bottom right.tim"            , "lightning tablet puzzle.tim"),
    #   lightning tablet ninurta.tim -> the same tablet's Ninurta half, 8bpp
    # 128x128 on the CRACKED TABLET's page, x768 y0, CLUT (272,486) of its own
    # (a free run). Sharur's Trial, Wingscape, Hero's Plinth and the Chamber
    # re-upload their art here on entry; Lightnings Edge draws none of it.
    ("bed.tim"                                     , "lightning tablet ninurta.tim"),
    ("brick_wall.tim"                              , "lightning tablet ninurta.tim"),
    ("fountain.tim"                                , "lightning tablet ninurta.tim"),
    ("grss.tim"                                    , "lightning tablet ninurta.tim"),
    ("gula codes.tim"                              , "lightning tablet ninurta.tim"),
    ("lamashtu arm.tim"                            , "lightning tablet ninurta.tim"),
    ("lamashtu tablet.tim"                         , "lightning tablet ninurta.tim"),
    ("pipe.tim"                                    , "lightning tablet ninurta.tim"),
    ("plinth_diamond.tim"                          , "lightning tablet ninurta.tim"),
    ("destinys door.tim"                           , "lightning tablet ninurta.tim"),
    ("sharur tablet cracked.tim"                   , "lightning tablet ninurta.tim"),
    ("wings tablet question and answers.tim"       , "lightning tablet ninurta.tim"),
    ("xt_dr_cmplt.tim"                             , "lightning tablet ninurta.tim"),
    ("xt_dr_lckd.tim"                              , "lightning tablet ninurta.tim"),
    #   ltng_bolt.tim -> THE LIGHTNING BOLT, the fifth chapter-scoped item:
    # 64x64 8bpp at x736 y320 (Voff 64, u 64..127 - beside the Tablet of
    # Destinies), CLUT (272,485), a genuinely free run. Ninurta's Arm's terms:
    # re-stamped by item_pickups_upload_underworld().
    ("Rabisu tex.tim"                             , "ltng_bolt.tim"),
    ("incinerator.tim"                            , "ltng_bolt.tim"),
    #   destiny tablet.tim -> DESTINYS CABIN's tablet prop (src/destiny_tablet.c),
    # 8bpp 128x128 on THE TABLETS' PAGE, x704 y0 - the Lightning Tablet's grid
    # footprint exactly - with a CLUT of its own (272,488), a genuinely free
    # run. Every tenant of the page is re-uploaded by its own room on entry,
    # and Destinys Cabin draws none of them, so taking it costs no restore.
    ("chain.tim"                                  , "destiny tablet.tim"),
    ("gravel_gs.tim"                              , "destiny tablet.tim"),
    ("poison_flower_base_gh.tim"                  , "destiny tablet.tim"),
    ("rusty.tim"                                  , "destiny tablet.tim"),
    ("rusty_fence.tim"                            , "destiny tablet.tim"),
    ("stable glyphs.tim"                          , "destiny tablet.tim"),
    ("upstairs.tim"                               , "destiny tablet.tim"),
    ("destiny tablet.tim"                         , "destinys door frame bottom right.tim"),
    ("destiny tablet.tim"                         , "heavens gate right.tim"),
    ("destiny tablet.tim"                         , "lightning tablet puzzle.tim"),
    ("destiny tablet.tim"                         , "ninurta tablet bottom right.tim"),
    ("destiny tablet.tim"                         , "sharur tablet.tim"),
    ("destiny tablet.tim"                         , "wing tablet.tim"),
    #   fk_tblt_dst.tim -> THE FAKE TABLET OF DESTINIES, the sixth chapter-scoped
    # item: 64x64 8bpp at x736 y256 (Voff 0, u 64..127 - Sharur's old slot,
    # beside Ninurta's Arm and Wings), CLUT (272,489), a genuinely free run.
    # Ninurta's Arm's terms: re-stamped by item_pickups_upload_underworld().
    ("Rabisu tex.tim"                             , "fk_tblt_dst.tim"),
    ("incinerator.tim"                            , "fk_tblt_dst.tim"),
    #   HEAVENS GATE (src/heavens_gate.c), Nov 2026: five owned 4bpp textures,
    # each on a Voff-0 page start in the Underworld bank whose every other
    # tenant is re-uploaded by its own room on entry (tools/VRAM_MAP_UNDERWORLD.txt
    # calls all five pages IN USE by this bank, not reserved), and Heavens Gate
    # draws none of them, so taking them costs no restore. CLUTs are free
    # 16-word runs on y=511 (928..992). The pages:
    #     heavens bricks.tim       x384 y0
    #     heavens stairs.tim       x512 y0
    #     heavens gate left.tim    x576 y0
    #     heavens gate right.tim   x704 y0
    #     greenhouse door_128.tim  x384 y256
    ("chnlnk_dl.tim"                               , "heavens bricks.tim"),
    ("clsd_drwr.tim"                               , "heavens bricks.tim"),
    ("cncrte.tim"                                  , "heavens bricks.tim"),
    ("cobblestones.tim"                            , "heavens bricks.tim"),
    ("destiny door frame top left.tim"             , "heavens bricks.tim"),
    ("flowerbed.tim"                               , "heavens bricks.tim"),
    ("hedge.tim"                                   , "heavens bricks.tim"),
    ("kchn_tile.tim"                               , "heavens bricks.tim"),
    ("mud.tim"                                     , "heavens bricks.tim"),
    ("ninurta tablet top left.tim"                 , "heavens bricks.tim"),
    ("piano_keys.tim"                              , "heavens bricks.tim"),
    ("piano_keys_full.tim"                         , "heavens bricks.tim"),
    ("xt_dr_outr.tim"                              , "heavens bricks.tim"),
    ("Boss Wall.tim"                               , "heavens stairs.tim"),
    ("cuneiform _symbols.tim"                      , "heavens stairs.tim"),
    ("destinys door frame top right.tim"           , "heavens stairs.tim"),
    ("dresser.tim"                                 , "heavens stairs.tim"),
    ("grdn_gte.tim"                                , "heavens stairs.tim"),
    ("kchn_wl.tim"                                 , "heavens stairs.tim"),
    ("loculus.tim"                                 , "heavens stairs.tim"),
    ("ninurta tablet top right.tim"                , "heavens stairs.tim"),
    ("rocks.tim"                                   , "heavens stairs.tim"),
    ("crib.tim"                                    , "heavens gate left.tim"),
    ("double_door_uw.tim"                          , "heavens gate left.tim"),
    ("gaol_door_uw.tim"                            , "heavens gate left.tim"),
    ("gaol_mud.tim"                                , "heavens gate left.tim"),
    ("lamashtu.tim"                                , "heavens gate left.tim"),
    ("red_wlppr.tim"                               , "heavens gate left.tim"),
    ("seal.tim"                                    , "heavens gate left.tim"),
    ("chain.tim"                                   , "heavens gate right.tim"),
    ("destinys door frame bottom right.tim"        , "heavens gate right.tim"),
    ("gravel_gs.tim"                               , "heavens gate right.tim"),
    ("lightning tablet puzzle.tim"                 , "heavens gate right.tim"),
    ("ninurta tablet bottom right.tim"             , "heavens gate right.tim"),
    ("poison_flower_base_gh.tim"                   , "heavens gate right.tim"),
    ("rusty.tim"                                   , "heavens gate right.tim"),
    ("rusty_fence.tim"                             , "heavens gate right.tim"),
    ("sharur tablet.tim"                           , "heavens gate right.tim"),
    ("stable glyphs.tim"                           , "heavens gate right.tim"),
    ("upstairs.tim"                                , "heavens gate right.tim"),
    ("wing tablet.tim"                             , "heavens gate right.tim"),
    ("night sky.tim"                               , "greenhouse door_128.tim"),
    ("pipe_gh.tim"                                 , "greenhouse door_128.tim"),
    ("prpl_wlppr.tim"                              , "greenhouse door_128.tim"),
    ("stove.tim"                                   , "greenhouse door_128.tim"),
    ("volcanic.tim"                                , "greenhouse door_128.tim"),
    #   STAIRWAY TO HEAVEN (src/stairway_to_heaven.c), Nov 2026: four owned, each
    # on a Voff-0 page start in the Underworld bank whose every other tenant is
    # re-uploaded by its own room on entry, and which Stairway draws none of.
    # The two 8bpp anzu halves take their page's 8bpp tenant's 256-word CLUT
    # too (the greenhouse/hedge trick, ADDING_A_ROOM.txt 3c); the rocks and
    # bars copies are their originals' bytes moved off pages this room also
    # needs (rocks' own x512 y0 is heavens stairs'), on a page tenant's CLUT.
    #     anzu gate top.tim     x896 y256  CLUT (672,490) - the statue top's
    #     anzu gate bottom.tim  x320 y256  CLUT (256,490) - marble's
    #     rocks_stw.tim         x832 y0    CLUT (672,498) - the inner door's
    #     bars_stw.tim          x384 y256  CLUT (928,502) - volcanic's
    ("destinys door frame bottom left.tim"          , "anzu gate top.tim"),
    ("ninurta statue top.tim"                       , "anzu gate top.tim"),
    ("ninurta tablet bottom left.tim"               , "anzu gate top.tim"),
    ("oil_container.tim"                            , "anzu gate top.tim"),
    ("stn_gls.tim"                                  , "anzu gate top.tim"),
    ("chain_128.tim"                                , "anzu gate bottom.tim"),
    ("dbl_dr_rg.tim"                                , "anzu gate bottom.tim"),
    ("frnt_dr.tim"                                  , "anzu gate bottom.tim"),
    ("greenhouse door.tim"                          , "anzu gate bottom.tim"),
    ("lava.tim"                                     , "anzu gate bottom.tim"),
    ("marble.tim"                                   , "anzu gate bottom.tim"),
    ("red_crpt.tim"                                 , "anzu gate bottom.tim"),
    ("anzu_tab.tim"                                 , "rocks_stw.tim"),
    ("catacomb inner door.tim"                      , "rocks_stw.tim"),
    ("con_tile.tim"                                 , "rocks_stw.tim"),
    ("double_door.tim"                              , "rocks_stw.tim"),
    ("drain.tim"                                    , "rocks_stw.tim"),
    ("opn_drwr.tim"                                 , "rocks_stw.tim"),
    ("plinth.tim"                                   , "rocks_stw.tim"),
    ("stables wood.tim"                             , "rocks_stw.tim"),
    ("xt_dr_cg.tim"                                 , "rocks_stw.tim"),
    ("greenhouse door_128.tim"                      , "bars_stw.tim"),
    ("night sky.tim"                                , "bars_stw.tim"),
    ("pipe_gh.tim"                                  , "bars_stw.tim"),
    ("prpl_wlppr.tim"                               , "bars_stw.tim"),
    ("stove.tim"                                    , "bars_stw.tim"),
    ("volcanic.tim"                                 , "bars_stw.tim"),
    # ...and the CLUT-only overlaps their borrowed palettes bring with them.
    ("clsd_drwr.tim"                                , "anzu gate bottom.tim"),
    ("cuneiform _symbols.tim"                       , "anzu gate top.tim"),
    ("grdn_gte.tim"                                 , "anzu gate top.tim"),
    #   THE BIRD CAGE (src/bird_cage.c), Dec 2026: ONE owned, the hay, 4bpp as
    # supplied on grss's page start AND its CLUT (80,511) in the Underworld
    # bank - the cage draws no grss, and every tenant of the page below is
    # re-uploaded by its own room on entry. The CLUT pair is grss's alone.
    ("bed.tim"                                       , "hay.tim"),
    ("brick_wall.tim"                                , "hay.tim"),
    ("fountain.tim"                                  , "hay.tim"),
    ("grss.tim"                                      , "hay.tim"),
    ("gula codes.tim"                                , "hay.tim"),
    ("lamashtu arm.tim"                              , "hay.tim"),
    ("lamashtu tablet.tim"                           , "hay.tim"),
    ("pipe.tim"                                      , "hay.tim"),
    ("plinth_diamond.tim"                            , "hay.tim"),
    ("destinys door.tim"                             , "hay.tim"),
    ("lightning tablet ninurta.tim"                  , "hay.tim"),
    ("sharur tablet cracked.tim"                     , "hay.tim"),
    ("wings tablet question and answers.tim"         , "hay.tim"),
    ("xt_dr_cmplt.tim"                               , "hay.tim"),
    ("xt_dr_lckd.tim"                                , "hay.tim"),
    #   THE ANZU EMERGENT (src/anzu.h), Dec 2026: its skin, 8bpp, on rocks'
    # page start (x512 y0) with the Ninurta tablet top-right's CLUT (672,500)
    # in the Underworld bank. The Bird Cage draws none of the page's tenants,
    # and every one is re-uploaded by its own room on entry; Boss Wall's and
    # the loculus's are the CLUT row they already share with that palette.
    ("Boss Wall.tim"                                  , "anzu emergent.tim"),
    ("cuneiform _symbols.tim"                         , "anzu emergent.tim"),
    ("dresser.tim"                                    , "anzu emergent.tim"),
    ("grdn_gte.tim"                                   , "anzu emergent.tim"),
    ("kchn_wl.tim"                                    , "anzu emergent.tim"),
    ("loculus.tim"                                    , "anzu emergent.tim"),
    ("destinys door frame top right.tim"              , "anzu emergent.tim"),
    ("heavens stairs.tim"                             , "anzu emergent.tim"),
    ("ninurta tablet top right.tim"                   , "anzu emergent.tim"),
    ("rocks.tim"                                      , "anzu emergent.tim"),
    #   CAGED PILLARS (src/caged_pillars.h), Dec 2026: the Anzu Enraged's skin at the
    # Emergent's own place, and the pillar - the mansion's column art, 8bpp - on
    # the hay's page (x768 y0) with Destiny's Door's CLUT (672,483). That room
    # draws none of these, and every one is re-uploaded by its own on entry.
    ("Boss Wall.tim"                                   , "anzu enraged.tim"),
    ("anzu emergent.tim"                               , "anzu enraged.tim"),
    ("anzu enraged.tim"                                , "cuneiform _symbols.tim"),
    ("anzu enraged.tim"                                , "dresser.tim"),
    ("anzu enraged.tim"                                , "grdn_gte.tim"),
    ("anzu enraged.tim"                                , "kchn_wl.tim"),
    ("anzu enraged.tim"                                , "loculus.tim"),
    ("anzu enraged.tim"                                , "destinys door frame top right.tim"),
    ("anzu enraged.tim"                                , "heavens stairs.tim"),
    ("anzu enraged.tim"                                , "ninurta tablet top right.tim"),
    ("anzu enraged.tim"                                , "rocks.tim"),
    ("anzu pillar.tim"                                 , "hay.tim"),
    ("anzu pillar.tim"                                 , "bed.tim"),
    ("anzu pillar.tim"                                 , "brick_wall.tim"),
    ("anzu pillar.tim"                                 , "fountain.tim"),
    ("anzu pillar.tim"                                 , "grss.tim"),
    ("anzu pillar.tim"                                 , "gula codes.tim"),
    ("anzu pillar.tim"                                 , "lamashtu arm.tim"),
    ("anzu pillar.tim"                                 , "lamashtu tablet.tim"),
    ("anzu pillar.tim"                                 , "pipe.tim"),
    ("anzu pillar.tim"                                 , "plinth_diamond.tim"),
    ("anzu pillar.tim"                                 , "destinys door.tim"),
    ("anzu pillar.tim"                                 , "lightning tablet ninurta.tim"),
    ("anzu pillar.tim"                                 , "sharur tablet cracked.tim"),
    ("anzu pillar.tim"                                 , "wings tablet question and answers.tim"),
    ("anzu pillar.tim"                                 , "xt_dr_cmplt.tim"),
    ("anzu pillar.tim"                                 , "xt_dr_lckd.tim"),
    #   THE SKY (src/anzu_sky.h), Dec 2026: the Anzu Enlightened's skin at the
    # other two stages' place, and the clouds at the hay's. It draws nothing else,
    # and every tenant is re-uploaded by its own room on entry.
    ("Boss Wall.tim", "anzu enlightened.tim"),
    ("anzu emergent.tim", "anzu enlightened.tim"),
    ("cuneiform _symbols.tim", "anzu enlightened.tim"),
    ("destinys door frame top right.tim", "anzu enlightened.tim"),
    ("dresser.tim", "anzu enlightened.tim"),
    ("grdn_gte.tim", "anzu enlightened.tim"),
    ("heavens stairs.tim", "anzu enlightened.tim"),
    ("kchn_wl.tim", "anzu enlightened.tim"),
    ("loculus.tim", "anzu enlightened.tim"),
    ("ninurta tablet top right.tim", "anzu enlightened.tim"),
    ("rocks.tim", "anzu enlightened.tim"),
    ("anzu enraged.tim", "anzu enlightened.tim"),
    ("anzu pillar.tim", "clouds.tim"),
    ("bed.tim", "clouds.tim"),
    ("brick_wall.tim", "clouds.tim"),
    ("destinys door.tim", "clouds.tim"),
    ("fountain.tim", "clouds.tim"),
    ("grss.tim", "clouds.tim"),
    ("gula codes.tim", "clouds.tim"),
    ("lamashtu arm.tim", "clouds.tim"),
    ("lamashtu tablet.tim", "clouds.tim"),
    ("lightning tablet ninurta.tim", "clouds.tim"),
    ("pipe.tim", "clouds.tim"),
    ("plinth_diamond.tim", "clouds.tim"),
    ("sharur tablet cracked.tim", "clouds.tim"),
    ("wings tablet question and answers.tim", "clouds.tim"),
    ("xt_dr_cmplt.tim", "clouds.tim"),
    ("xt_dr_lckd.tim", "clouds.tim"),
    ("hay.tim", "clouds.tim"),
    #   THE TITLE SCREEN'S LOGO (src/title.c title_load_logo), Dec 2026: _a is on Boss
    # Wall's exact slot and CLUT. Every tenant is uploaded by its own room on
    # entry, and the title re-reads the logo every time it comes up.
    ("Boss Wall.tim"                     , "title_logo_a.tim"),
    ("anzu emergent.tim"                 , "title_logo_a.tim"),
    ("anzu enlightened.tim"              , "title_logo_a.tim"),
    ("anzu enraged.tim"                  , "title_logo_a.tim"),
    ("cuneiform _symbols.tim"            , "title_logo_a.tim"),
    ("dresser.tim"                       , "title_logo_a.tim"),
    ("grdn_gte.tim"                      , "title_logo_a.tim"),
    ("kchn_wl.tim"                       , "title_logo_a.tim"),
    ("loculus.tim"                       , "title_logo_a.tim"),
    ("destinys door frame top right.tim" , "title_logo_a.tim"),
    ("heavens stairs.tim"                , "title_logo_a.tim"),
    ("ninurta tablet top right.tim"      , "title_logo_a.tim"),
    ("rocks.tim"                         , "title_logo_a.tim"),
    # ...and its last 16 rows on nobody's space, sharing _a's CLUT:
    ("title_logo_a.tim"              , "title_logo_b.tim"),
    ("Boss Wall.tim"                 , "title_logo_b.tim"),
    ("anzu emergent.tim"             , "title_logo_b.tim"),
    ("anzu enlightened.tim"          , "title_logo_b.tim"),
    ("anzu enraged.tim"              , "title_logo_b.tim"),
    ("loculus.tim"                   , "title_logo_b.tim"),
    ("destinys door frame top right.tim", "title_logo_b.tim"),
    ("ninurta tablet top right.tim"  , "title_logo_b.tim"),
]

# VRAM the hardware or the SDK owns, which no TIM may be placed in. Checked, not
# just printed — see the FIXED-REGION CHECK in main() for what it cost to learn
# that the difference matters. Each entry is (name, (x, y, w, h)) in 16-bit words.
#
# THE FONT IS THE ONE THAT IS EASY TO GET WRONG, and it is the one that bit.
# main() calls FntLoad(960, 0); the SDK uploads its glyph texture AND its CLUT
# from there, and every FntOpen stream in the game draws out of it — the debug
# overlay, the inventory menu's three columns, and the GAME OVER screen. Nothing
# in the game re-uploads it, so overwriting it is permanent for the run and the
# symptom is text turning into noise in a completely unrelated place.
#
# The height is the conservative figure the prose here has always quoted. The
# SDK does not document the exact rect and it is not worth the 64 columns to
# find out: x[960,1024) is the right-hand edge of VRAM, nothing else wants it,
# and reserving all 256 rows costs a band no texture in this game has ever been
# placed in.
FIXED_REGIONS = [
    ("Framebuffer 0",        (0,   0,   320, 240)),
    ("Framebuffer 1",        (0,   240, 320, 240)),
    ("Font (FntLoad(960,0))", (960, 0,   64,  256)),
]


# Uploaded ONCE, at boot, and put back by nobody - the RESERVED lists of the
# chapter maps, plus the other chapters' items. Nothing in the credits may land here.
BOOT_ONLY = {
    "atomic_rnds.tim",
    "bl_ky_stn.tim", "bld_prl.tim", "cppr_pt.tim", "crucifaxe.tim", "er_logo_128.tim",
    "fk_tblt_dst.tim", "flm_rnds.tim", "ghit.tim", "gl_ky.tim", "graveolver.tim",
    "grn_ky_stn.tim", "hatch_key.tim", "helluminator.tim", "hud.tim", "inr_dbl_dr.tim",
    "key.tim", "ltng_bolt.tim", "mgn_ky_stn.tim", "mt_sck.tim", "nnrt_arm.tim",
    "nnrt_wngs.tim", "pno_key.tim", "scat_rnds.tim", "shadow.tim", "sharur.tim",
    "sml_med.tim", "stnd_rnds.tim", "tblt_dst.tim", "tntcl_actv.tim", "tntcl_idle.tim",
    "wd_dr.tim", "wx_cb.tim", "ylw_ky_stn.tim",
}


def read_tim(path):
    with open(path, "rb") as f: d = f.read()
    if d[0] != 0x10: return None
    flags = struct.unpack("<I", d[4:8])[0]
    bpp = {0: 4, 1: 8, 2: 16, 3: 16}[flags & 3]
    off = 8; clut = None
    if flags & 8:
        bs = struct.unpack("<I", d[off:off+4])[0]
        cx, cy, cw, ch = struct.unpack("<HHHH", d[off+4:off+12]); clut = (cx, cy, cw, ch); off += bs
    bs = struct.unpack("<I", d[off:off+4])[0]
    px, py, pw, ph = struct.unpack("<HHHH", d[off+4:off+12])   # pw = VRAM columns
    return {"bpp": bpp, "x": px, "y": py, "cols": pw,
            "wpx": pw * (16 // bpp), "h": ph, "clut": clut}

def rects_overlap(a, b):
    ax, ay, aw, ah = a; bx, by, bw, bh = b
    return not (ax+aw <= bx or bx+bw <= ax or ay+ah <= by or by+bh <= ay)


# The report. Wrapped in main() rather than left at module scope so that other
# tools can `from vram_map import read_tim, KNOWN_STREAM_PAIRS` without this
# file printing the whole map at them — tools/vram_map_garden_west.py does
# exactly that, so the two maps read the same TIMs through the same parser.
# EXPORTER ALIASES: files that exist in textures/ ONLY so smxlink can resolve a
# Blender material NAME to a .tim, and which are byte-identical copies of a
# texture that IS on the disc. They are not shipped and never occupy VRAM of
# their own, so counting them here would report a collision with their own
# original on every run. Each entry names the file it duplicates.
EXPORTER_ALIASES = {
    "pipe_128.tim":  "pipe_gh.tim",   # Chain Room's 'pipe_128' material
    "rusty_128.tim": "rusty.tim",     # the Cleaver prop's 'rusty_128' material
    "ladder_128.tim": "ladder.tim",   # The Shelf's 'ladder_128' material
    "bars_128.tim":  "bars.tim",      # the Kennels' 'bars_128' material
    # chain_128.tim STOPPED BEING AN ALIAS when Asag's arena shipped. Its mesh
    # uses the same Blender material name, but the arena cannot take chain.tim's
    # page (x704 y0 is a RESTORE page in that bank), so chain_128.tim was
    # retargeted to x320 y256, added to disc.xml as ASGCHN.TIM and is now a real
    # shipped texture with a VRAM footprint of its own. The Chain Room is
    # unaffected: it reads its tpage from TIM_SLOT, not from the .smd, and both
    # x values are 64-aligned so the UVs smxlink baked are identical either way.
}


def main():
    tims = {}
    # RECURSIVE: textures/ has subdirectories now (menus/ holds the boot
    # splash's logo), and a TIM that this scan cannot see is a TIM whose slot
    # this map will happily hand to something else.
    for p in sorted(glob.glob(os.path.join(TEXDIR, "**", "*.tim"), recursive=True)):
        if os.path.basename(p) in EXPORTER_ALIASES:
            continue
        r = read_tim(p)
        if r: tims[os.path.basename(p)] = r

    print("=" * 78)
    print(" VRAM MAP  (1024 x 512 16-bit words)   generated by tools/vram_map.py")
    print("=" * 78)
    print(__doc__.strip().split("\n\n", 1)[1])   # print the explanatory prose
    print()
    print("FIXED REGIONS")
    for fname, fr in FIXED_REGIONS:
        print("  %-22s x[%d,%d) y[%d,%d)" % (fname, fr[0], fr[0] + fr[2],
                                             fr[1], fr[1] + fr[3]))
    print("  CLUT band              x[0,256)   y[480,512)  (256-word CLUTs, 1 line each)")
    print()

    # >>> AND NOW THEY ARE CHECKED, NOT MERELY PRINTED. <<< Up to September 2026
    # the three lines above were PROSE: the region a TIM must not be placed in was
    # documented here and tested nowhere, so a texture dropped on the FONT passed
    # this script with "No unexpected pixel collisions" and the bug surfaced as a
    # garbled game-over screen. (creep.tim, placed at x960 y0, straight through
    # FntLoad(960,0).) A map whose fixed regions are a comment is a map that will
    # tell you the console's own scratch space is free.
    print("FIXED-REGION CHECK  (a TIM's pixels or CLUT landing on VRAM the")
    print("                     hardware and the SDK already own)")
    fixed_bad = []
    for name, r in sorted(tims.items()):
        prect = (r["x"], r["y"], r["cols"], r["h"])
        for fname, fr in FIXED_REGIONS:
            if rects_overlap(prect, fr):
                print("  !! %s's PIXELS x[%d,%d) y[%d,%d) land in %s"
                      % (name, r["x"], r["x"] + r["cols"], r["y"], r["y"] + r["h"], fname))
                fixed_bad.append(name)
            if r["clut"] and rects_overlap(r["clut"], fr):
                print("  !! %s's CLUT x[%d,%d) y=%d lands in %s"
                      % (name, r["clut"][0], r["clut"][0] + r["clut"][2],
                         r["clut"][1], fname))
                fixed_bad.append(name)
    if not fixed_bad:
        print("  No TIM lands in a fixed region.")
    print()

    # Texture pixel slots, sorted by (y, x).
    hdr = "  %-20s %-5s %5s %5s %5s %5s %5s   %s" % (
        "texture", "bpp", "x", "y", "wpx", "h", "Voff", "clut(x,y)")
    print("TEXTURE PIXEL SLOTS  (Voff = y %% 256; Voff>=128 is window-sensitive)")
    print(hdr)
    print("  " + "-" * 74)
    for name, r in sorted(tims.items(), key=lambda kv: (kv[1]["y"], kv[1]["x"])):
        voff = r["y"] % 256
        warn = "  <-- Voff>=128" if voff >= 128 else ""
        clut = "%d,%d" % (r["clut"][0], r["clut"][1]) if r["clut"] else "-"
        print("  %-20s %-5d %5d %5d %5d %5d %5d   %s%s" %
              (name, r["bpp"], r["x"], r["y"], r["wpx"], r["h"], voff, clut, warn))
    print()

    # CLUT slots, sorted by y.
    print("CLUT SLOTS  (8bpp = 256 words wide, 4bpp = 16)")
    for name, r in sorted(tims.items(), key=lambda kv: (kv[1]["clut"][1] if kv[1]["clut"] else 0)):
        if not r["clut"]: continue
        cx, cy, cw, ch = r["clut"]
        print("  y=%-4d x[%d,%d)  %s" % (cy, cx, cx + cw, name))
    print()

    # Overlap detection.
    print("OVERLAP CHECK")
    def pair_is_known(a, b):
        # THE END CREDITS' own TIMs (src/credits.c, THE CREDITS' VRAM) go where
        # any ROOM's art may, because no room is loaded and none is coming back.
        # Only what is loaded once at boot is out of bounds to them.
        for c, other in ((a, b), (b, a)):
            if c.startswith("credits_") and other not in BOOT_ONLY: return True
        for x, y in KNOWN_STREAM_PAIRS:
            if {a, b} == {x, y}: return True
        return False
    names = list(tims.keys())
    unexpected = []
    for i in range(len(names)):
        for j in range(i+1, len(names)):
            a, b = names[i], names[j]
            ra, rb = tims[a], tims[b]
            ta = (ra["x"], ra["y"], ra["cols"], ra["h"])
            tb = (rb["x"], rb["y"], rb["cols"], rb["h"])
            if rects_overlap(ta, tb):
                tag = "time-shared (streaming)" if pair_is_known(a, b) else "!! UNEXPECTED COLLISION"
                print("  %-40s %-20s %s" % (a, b, tag))
                if not pair_is_known(a, b): unexpected.append((a, b))
    if not unexpected:
        print("  No unexpected pixel collisions.")
    print()

    # CLUT overlap detection. A CLUT is just words in VRAM: drop one on top of a
    # texture's pixels and those scanlines display the palette as image data — a
    # bright band across the sprite, in every room, with no crash and no warning.
    # This bit the demon dog once (trck_clue's and bl_ky_stn's 256-word CLUTs were
    # placed at x[512,768) on y=481/482, straight through ddog_alert's
    # x[640,672) y[448,512) body). Pixel-vs-pixel checking alone does NOT see it.
    print("CLUT OVERLAP CHECK  (CLUT words landing in pixel data, or on each other)")
    clut_bad = []
    for name, r in sorted(tims.items()):
        if not r["clut"]: continue
        cx, cy, cw, ch = r["clut"]
        crect = (cx, cy, cw, ch)
        for other, ro in sorted(tims.items()):
            prect = (ro["x"], ro["y"], ro["cols"], ro["h"])
            if name.startswith("credits_") and other not in BOOT_ONLY:
                continue      # over room art, as pair_is_known says
            if rects_overlap(crect, prect):
                print("  !! %s's CLUT x[%d,%d) y=%d lands in %s's PIXELS x[%d,%d) y[%d,%d)"
                      % (name, cx, cx + cw, cy, other,
                         ro["x"], ro["x"] + ro["cols"], ro["y"], ro["y"] + ro["h"]))
                clut_bad.append((name, other))

    names_c = [n for n in sorted(tims) if tims[n]["clut"]]
    for i in range(len(names_c)):
        for j in range(i + 1, len(names_c)):
            a, b = names_c[i], names_c[j]
            ca, cb = tims[a]["clut"], tims[b]["clut"]
            if rects_overlap(ca, cb) and not pair_is_known(a, b):
                print("  !! %s's CLUT overlaps %s's CLUT (both at y=%d)" % (a, b, ca[1]))
                clut_bad.append((a, b))

    if not clut_bad:
        print("  No CLUT collisions.")
    print()
    print("Regenerate with:  python tools/vram_map.py > tools/VRAM_MAP.txt")



if __name__ == "__main__":
    main()