#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>

/* -----------------------------------------------------------------------
 * Sound effects, and the SPU-RAM TIMESHARE that lets there be more of them
 * than fit at once.
 *
 * THE PROBLEM
 *   The SPU has 512 KB of sample RAM and no more. The first 0x1000 is the
 *   CD-DA capture area, so 0x1010 upward is ours. The resident effects below
 *   fill ~279 KB of it, and the monsters and set-pieces want far more than the
 *   rest between them. This is the same squeeze
 *   VRAM is under, and it gets the same answer: a shared region that holds
 *   one BANK at a time, swapped on a room transition.
 *
 * THE LAYOUT
 *
 *     0x00000  +---------------------------+
 *              | CD-DA capture + SpuInit   |  reserved
 *     0x01010  +---------------------------+
 *              | RESIDENT effects          |  always loaded, never moves:
 *              |  the player's own kit and |  the weapons, the footsteps, the
 *              |  the three menu blips     |  hurt/die pair, the door, and the
 *              |                           |  cursor/select/back triple
 *     0x46150  +---------------------------+  <- bank_base
 *              | THE BANK REGION           |  232 KB, all that is left:
 *              |   HOUSE  (159 KB) *or*    |  nothing follows it, so it takes
 *              |   BOSS   (186 KB) *or*    |  the whole tail and the slack
 *              |   GARDEN (173 KB) *or*    |  lands in whichever bank is in
 *              |   ASAG   (  0 KB)         |
 *     0x80000  +---------------------------+
 *
 *   Every effect carries a bank tag (see sfx_bank[] in sound.c):
 *     SND_RESIDENT    - loaded once at startup, playable in every room.
 *     SND_BANK_HOUSE  - the monster effects. Loaded at startup, evicted while
 *                       another bank is in.
 *     SND_BANK_BOSS   - the Rabisu's five clips plus the gate. Only ever in
 *                       the Garden Courtyard.
 *     SND_BANK_GARDEN - the outdoor rooms: the gate again, plus the Rafflesia's
 *                       four. Fountain Square and the Outside Catacombs.
 *     SND_BANK_ASAG   - Asag's arena. TWO clips: the demon speech and the
 *                       explosion, both shared with
 *                       the boss bank because both bosses open with it.
 *
 *   The tag is a MASK, not a single value — an effect can be in more than one
 *   bank, at the cost of one copy in each. See the SoundBank enum below.
 *
 * WHY THE RABISU'S FIVE ARE ALL BANKED, AND WHY THREE OF THEM USED TO BE NOT
 *   FIREBALL, BOOM and EXPLODE fire DURING the fight, and a bank swap is a CD
 *   read — it cannot happen mid-room. That is why they were made RESIDENT: at
 *   the time it was the only way to guarantee they would be loaded when the
 *   fight ran. It was 47 KB, and A RESIDENT CLIP IS CHARGED TWICE — once
 *   against the permanent block, and again against the region, which is
 *   whatever is left after it.
 *
 *   >>> IT WAS NEVER NECESSARY, AND ASAG'S ARENA IS WHAT MADE IT WORTH FIXING.
 *   <<< The three are played by src/rabisu.c and src/rabisu_boss.c and by
 *   nothing else, world.c places a Rabisu in the Garden Courtyard and nowhere
 *   else, and the BOSS bank is loaded for the whole of that room — cutscene and
 *   fight alike. So the guarantee the residency was buying was already being
 *   bought by the bank. Moving all three onto SND_BANK_BOSS took bank_base from
 *   0x51C10 to 0x46150 and the region from 185 KB to 232 KB, which is 47 KB
 *   handed to EVERY bank at once. `spare' went from 12.2 KB to 45.8 KB.
 *
 *   THE SAME MISTAKE IS THE EASIEST ONE TO MAKE WITH ASAG. Its arena is a
 *   one-way pocket with a bank of its own that is loaded for the entire room, so
 *   an effect that plays mid-fight belongs in SND_BANK_ASAG, not in the
 *   residents. See the note on that enum value.
 *
 * WHY THE HOUSE BANK IS THE MONSTERS
 *   world.c places nothing in the Garden Courtyard but the Rabisu itself — no
 *   zombies, dogs, spiders, tentacles, crates or pickups. Those nine effects
 *   are therefore dead weight in that one room, and they are the only nine
 *   that are. Everything the boss fight itself needs — SWING, HURT, DIE,
 *   AXEHIT, SMASH, SLAM, the footsteps and the door — is RESIDENT and stays
 *   put. >>> Before banking anything else, check it against the room. <<<
 *   A banked-out effect does not fall back to silence gracefully anywhere
 *   except in the room it was banked out for: sound_play() simply returns.
 *
 * THE SWAP IS A CD READ
 *   Unlike texmgr, which keeps a RAM copy of every streamed texture, banks are
 *   re-read from \SND\ on the transition. 182 KB of resident RAM copies is not
 *   affordable next to the room meshes; half a second of drive time behind the
 *   door fade is. sound_bank_select() suspends CD-DA around the read for the
 *   reason cdaudio_suspend() documents: a CdRead issued while the drive is
 *   streaming audio hangs it.
 *
 * ADDING AN EFFECT: see tools/ADDING_A_SOUND.txt.
 * ----------------------------------------------------------------------- */

typedef enum {
    SFX_SWING   = 0,
    SFX_HURT    = 1,
    SFX_PICKUP  = 2,
    SFX_SMASH   = 3,
    SFX_DOGBARK = 4,
    SFX_AXEHIT  = 5,   /* crucifaxe connects with an enemy (non-fatal hit) */
    SFX_DOGDIE  = 6,
    SFX_UNLOCK  = 7,
    SFX_DOOR     = 8,   /* double-door open/close, used by the level transition */
    SFX_ZOMBIE   = 9,   /* zombie groan, looped while a zombie is alert */
    SFX_ZOMBIEDIE = 10, /* zombie death */
    SFX_DIE       = 11, /* player death */
    SFX_GR_SHOT   = 12, /* grave-olver gunshot */
    SFX_GR_RELOAD = 13, /* grave-olver reload */
    SFX_TNTCL_WRTH = 14, /* tentacle writhe, looped while a tentacle is alert */
    SFX_TNTCL_DIE  = 15, /* tentacle death — also the spider's (see spider.c)
                            and the maggot's (maggot.c, the catacombs copy) */
    SFX_STEP1      = 16, /* footstep A, used by the conservatory<->2F stair transition */
    SFX_STEP2      = 17, /* footstep B */
    SFX_SLAM       = 18, /* drawers slam shut (trick-drawers puzzle fail); also
                            the Rabisu launching a shockwave */
    /* >>> THE THREE HARDWARE-LOOPED CLIPS POISON THEIR VOICES FOR BORROWING.
       <<< This one, SFX_TNTCL_WRTH above and SFX_WATER below are the only
       samples in the game with the ADPCM loop-start flag (0x04) on block 0, and
       the SPU latches that block's address into the voice's REPEAT-ADDRESS
       register when it decodes it. Nothing ever writes that register back —
       sound_play() sets the START address and PSn00bSDK does not even define
       the repeat one — so voices 17, 18 and 19 keep a stale repeat address for
       the rest of the run, and any ONE-SHOT later given one of those voices
       runs off its end into whatever the current bank has at that address.

       It presents as silence, or as a clip that plays only part of itself, with
       no error. Asag's laser and vomit were put on 18 and 17 and did exactly
       that. Borrow 13..15, 20 or 22 instead; full account and the one-line test
       for "is this clip hardware-looped" are in STEP 6 of
       tools/ADDING_A_SOUND.txt. */
    SFX_SPDR_WLK   = 19, /* spider scuttle, HARDWARE-looped while any spider walks */
    SFX_SPIT       = 20, /* spider fires a web (one-shot, once per web)            */
    SFX_MCHNE      = 21, /* grinding machinery — the piano room's sinking bookcase.
                            2.80 s at 11025 Hz; piano_props.c plays it twice back
                            to back and times the descent to match. */
    /* ---- The Rabisu. FOUR of the five are SND_BANK_BOSS; three of them used
       to be resident and did not need to be. See the bank note above. ---- */
    SFX_FIREBALL   = 22, /* RESIDENT AGAIN (Nov 2026), and this time it must be:
                            SHARUR's blade of light (src/sharur.c) plays it on
                            the throw, and Sharur can be in hand in any room.
                            The Rabisu's fireball and Nessie's spit share it.
                            1.08 s, 6,848 SPU bytes, pool voice 7.              */
    SFX_BOOM       = 23, /* BANKED (boss). One poly of the light-beam path erupting (1.1 s).
                            Retriggered every RBS_BEAM_STEP (0.3 s) as the beam
                            walks, so each one is cut short by the next and the
                            attack reads as a chain of detonations — only the
                            last plays its tail out. */
    SFX_EXPLODE    = 24, /* BANKED in BOTH boss banks. The death lights come up
                            and the body starts coming apart. 5.374 s, and BOTH
                            bosses cut their burn plus fade to exactly that, so
                            the lights are lit for the length of this clip and
                            no part of it is left hanging: RBE_T_D_BURN +
                            RBE_T_D_FADE for the Rabisu, ABE_T_D_BURN +
                            ABE_T_D_FADE for Asag. Retrim the clip and BOTH
                            pairs have to move.                                 */
    SFX_EMERGE     = 25, /* BANKED. Light being hauled up out of the ground.
                            11.1 s, which covers the reveal's 3 s of lights plus
                            its 5 s rise. Also the light beam's charge tell,
                            where it is deliberately cut after ~1.5 s by the
                            first poly igniting.                                */
    SFX_DMNSPEAK   = 26, /* BANKED, in BOTH boss banks. One line of scripture;
                            played once per line, the second retriggering over
                            the first. Two bosses now open with it — the
                            Rabisu's reveal and Asag's — and they sit in
                            different banks, so it is tagged BOSS|ASAG and
                            carries a copy in each. It is the whole of
                            SND_BANK_ASAG, which was empty; see sound.c.        */
    /* SFX_SWING's sample on a voice of its own. Not a second clip: no file on
       the disc, no second copy in SPU RAM, just an alias set up by sound_init.
       It exists because the boss's foot-slash wind-up and the player's own axe
       swing are the SAME sound, and on one voice the player's swing silences
       the tell for the only attack that cannot be sidestepped — the parry
       window would then be pure guesswork whenever the player was mid-swing. */
    SFX_RBS_SWING  = 27,
    SFX_NINURTA    = 28, /* BANKED (intro). The Order of Ninurta line, over the
                            white flash that opens the game. 4.82 s at 8000 Hz,
                            deliberately band-limited and 6-bit crushed — see
                            sounds/crush_wav.py. Banked rather than resident
                            because 21.6 KB does not fit the ~16 KB of resident
                            headroom, and it only ever plays on the title. */
    /* ---- The menu blips. RESIDENT, and they have to be: a menu opens on the
       title screen (INTRO bank in), in every room (HOUSE bank in) and in the
       Garden Courtyard (BOSS bank in), so any bank tag would make them silent
       somewhere the player can still move a cursor. They are 8000 Hz rather
       than the house standard 11025 to afford exactly that — 9.8 KB of the
       resident headroom against 13.3 KB. (That left ~6.7 KB spare at the time;
       SFX_RUMBLE's house copy has since taken most of it, so `spare` is 3.3 KB
       — check it rather than quoting this line.) A menu blip is
       short and percussive and loses almost nothing to the lower rate; a longer
       clip would not have fitted at all.

       Each has a voice of its own (see sfx_channel): a menu is the one place
       where the player generates sounds faster than anything else in the game,
       and on shared voices a fast cursor run would chop the confirm that ends
       it. They cost nothing to separate — voices 10..12 were free. ---- */
    SFX_CURSOR     = 29, /* the cursor steps between options. 0.19 s          */
    SFX_SELECT     = 30, /* an option is chosen / a screen is confirmed. 0.71 s.
                            Suppressed where the confirm already has an outcome
                            sound of its own in the same frame — the puzzles'
                            UNLOCK/PICKUP/SLAM — so nothing ever layers.       */
    SFX_BACK       = 31, /* backing out of a screen or cancelling. 1.23 s     */
    /* The wrought-iron garden gate between the Garden Courtyard and Fountain
       Square, played by DOOR_PANEL_GATE's transition. 2.90 s at 11025 Hz, and
       door_anim.c's GATE_SWING_FRAMES is cut to exactly that — retrim this clip
       and that constant has to move with it.

       BANKED, and in TWO banks: BOSS | GARDEN. It is 17.9 KB and the resident
       headroom was 6.6 KB (3.3 KB now), so it cannot be resident; the house
       bank has the same figure spare, so it cannot go there either. It joins the
       gate's three rooms the honest way — a copy in the boss bank for the
       Garden Courtyard and a copy in the garden bank for Fountain Square and
       the Outside Catacombs.

       This used to be BOSS only, which forced Fountain Square onto the boss
       bank purely to hear its own gate, and THAT cost the square every monster
       sound in the game. The garden bank exists to undo that. */
    SFX_GATE       = 32,
    /* The Rafflesia exhaling a cloud of spores. 0.75 s at 11025 Hz — 4.7 KB,
       the smallest effect in the game. GARDEN bank; it is the only one of the
       flower's four sounds that is not borrowed from a house monster. */
    SFX_GAS        = 33,
    /* The Rafflesia seizing the player, on the frame its grip is claimed. This
       is fireball.wav PLAYED BACKWARDS (ffmpeg -af areverse) — a fireball's
       decay run in reverse is a rising suck, which is exactly the read wanted,
       and it costs 6.8 KB rather than a new recording. Same length and rate as
       the original, 1.07 s at 11025 Hz. GARDEN bank. */
    SFX_PULL       = 34,
    /* The Mushroom Head's scream — the wet hiss its cap makes when it splits
       open. 2.00 s at 11025 Hz, 12.3 KB. GARDEN bank, and GARDEN ONLY: the
       house bank is the largest of the four and so sets `spare`, which is now
       3.3 KB — this clip does not fit it, and could not be made resident for
       the same reason. A mushroom placed inside the house would therefore be
       silent; the garden is where it lives. (SFX_RUMBLE below IS in both banks
       now, but only because re-cutting dogdie paid for it — that headroom is
       spent, so this one still cannot follow.) See tools/ADDING_A_SOUND.txt. */
    SFX_HISS       = 35,
    /* The Living Statue: stone grinding on stone. It plays on the frame the
       statue TELEPORTS, and again on the frame it is destroyed — those are the
       only two noises it makes (it is also the one enemy that is silent while
       it stalks, which is the point of it). 2.12 s at 11025 Hz, 13.0 KB.
       It is ALSO Hadad's arrival and death cue (hadad.h), reused deliberately
       because it is the noise stone makes moving and he is stone.

       HOUSE | GARDEN — one copy in each, 13.0 KB apiece. It was GARDEN ONLY
       while Hadad only ever stood on the Rear Gate's plinth; the moment he
       could be placed in the West Corridor, Reception or the Library it had to
       be in the house bank too, or he would have arrived in silence in exactly
       those rooms and nothing would have said so. It did NOT fit: house is the
       largest bank and so sets `spare`, which was 6.6 KB. dogdie.vag was at
       22050 Hz with no reason on record, against the 11025 house standard, and
       re-cutting it freed 9.8 KB. That is what bought this. `spare` is now
       3.3 KB — SMALLER THAN THIS CLIP, so the same trick cannot be repeated
       without finding more room. */
    SFX_RUMBLE     = 36,
    /* The Rear Gate's two grinders driving along their rails, played three
       times back to back on each throw of the corridor lever. 1.76 s at
       11025 Hz, 10.9 KB, and grinder_puzzle.c's GP_TRAVEL_FRAMES is cut to
       exactly three of them — retrim this clip and that constant has to move
       with it, the same contract SFX_GATE has with door_anim.c.

       GARDEN bank, and GARDEN ONLY. Made resident it would push bank_base up by
       its own 10.9 KB and overflow the HOUSE bank — the house bank is the
       largest, so it both sets `spare` (3.3 KB now, which this does not fit) and
       has no room to be squeezed. The garden bank runs to 127 KB of the region's
       185, so a copy there is free and `spare` does not move. A grinder placed
       inside the house would be silent. */
    SFX_GRIND      = 37,
    /* ---- SFX_RUMBLE on four more voices. ALIASES, in the SFX_RBS_SWING sense:
       NULL in sfx_files[], no second copy in SPU RAM, no disc entry — just four
       more slots pointing at the one upload so four more voices can play it.

       They exist for the quake (src/quake.c), which fires the rumble SIX times
       at 30-frame spacing across a 3 s shake. The clip is 127 frames long, so up
       to five are sounding at once and on ONE voice each trigger would simply
       cut the last — a stutter, not an earthquake. Five voices is exactly enough
       for six plays: by the time #6 starts at frame 150, #1 (frames 0..127) has
       finished, so the round-robin in quake.c never lands on a voice still in
       use.

       >>> THESE ARE BORROWED VOICES, AND THAT IS ONLY SAFE IN THE HOUSE. <<<
       The SPU's 24 voices are all spoken for (see sfx_channel), so rather than
       take one from anything that can sound in the rooms that quake these sit on
       top of four that CANNOT: GAS, PULL and HISS are GARDEN-bank monsters and
       EMERGE is a BOSS-bank one. Both quake sites — the Attic Exit's exit door
       and the East Hall's arrival from the wrecked Library — are HOUSE rooms, so
       those four voices are guaranteed idle every time one runs. Playing a quake
       in a garden or courtyard room would cut a flower, a mushroom or the boss's
       charge tell — pick different voices before moving it.

       SFX_RUMBLE itself is BANKED (house|garden), so unlike RBS_SWING these
       cannot be copied once at startup: their source address moves with every
       bank load. load_bank re-copies them on its way out. */
    SFX_RUMBLE_2   = 38,
    SFX_RUMBLE_3   = 39,
    SFX_RUMBLE_4   = 40,
    SFX_RUMBLE_5   = 41,
    /* ---- The Hadad Death Scene's two clips (src/hadad_grinder.c) -----------
       Both GARDEN, and garden only: the scene happens in the Rear Gate and
       nowhere else, and the Rear Gate is the one room in the game that can play
       them. Made resident they would be charged twice over — bank_base up by
       their own 49.5 KB AND the region down by it — which puts the 186 KB house
       bank far outside a 140 KB region. In the garden bank they are free in the
       sense that matters: `spare` is sized by the LARGEST bank, and garden goes
       130 KB -> 180 KB against house's 186 KB, so it is still not the largest
       and `spare` does not move off 3.3 KB. That leaves 6 KB of garden headroom
       before the two banks swap places and `spare` starts shrinking — re-run
       the STEP 3 arithmetic in tools/ADDING_A_SOUND.txt before spending it.

       >>> hadad_die's LENGTH IS LOAD-BEARING. <<< 3.45 s = 207 frames, and
       hadad_grinder.c's HG_T_ROAR is cut to it so the grey burst lands on the
       last frame of the roar. Retrim the clip and that constant must move with
       it — the same contract SFX_GRIND has with GP_TRAVEL_FRAMES.

       spirit_woosh is 4.49 s and is DELIBERATELY longer than the 3 s climb it
       covers: it is still sounding as the camera turns back to the player. */
    SFX_HAD_DIE    = 42,  /* BANKED (garden). Hadad's death roar, 3.45 s      */
    SFX_WOOSH      = 43,  /* BANKED (garden). The spirit flying away, 4.49 s  */
    /* >>> A SECOND COPY OF SFX_MCHNE, RE-CUT TO FIT THE GARDEN BANK. <<< The
       Greenhouse's vine curtain winds up to the same grinding machinery the
       piano-room bookcase and the Attic Exit's cage gate use, but SFX_MCHNE is
       HOUSE-only and 17.3 KB, and the garden bank had 9.2 KB of headroom left.
       A two-bank tag on the existing effect would have overflowed the region by
       8 KB — and an overflow is SILENT (load_vag_at drops the clip and it is
       mute forever), which is why the STEP 3 arithmetic in
       tools/ADDING_A_SOUND.txt comes before the code.

       So this is the same recording at 8000 Hz and trimmed to 1.8 s: 8.1 KB,
       which fits. It is a SEPARATE EFFECT rather than a re-cut of the shared
       one because SFX_MCHNE's 2.8 s length is load-bearing at both its existing
       call sites — chainlink_door.c and piano_props.c each fire it twice back
       to back and time their travel to it — and the runbook's rule is that a
       shared clip is shared.

       >>> ITS LENGTH IS LOAD-BEARING TOO. <<< GHB_RAISE_FRAMES in
       src/greenhouse_puzzle.c is cut to these 1.8 s (108 frames) so the grind
       covers the whole travel and stops with it, the same contract SFX_GRIND
       has with GP_TRAVEL_FRAMES.

       >>> AND IT MAKES GARDEN THE LARGEST BANK. <<< `spare` was 3.3 KB and is
       now 1.2 KB, and it is the GARDEN bank that sets it from here rather than
       HOUSE. Re-run the STEP 3 arithmetic before adding anything at all.
       (That 1.2 KB is history — SFX_WATER below paid the bank back; the numbers
       to trust are the ones in its block, not this one.) */
    SFX_MCHNE_GH   = 44,  /* BANKED (garden). SFX_MCHNE re-cut, 1.8 s          */
    /* RUNNING WATER, and the only HARDWARE-LOOPED effect outside the monsters.
       The Valve Puzzle's Maze One pipe opens a drain and this is what the drain
       sounds like, in Maze One, Fountain Square and the Rear Gate, from the
       moment that pipe is turned until the game is reset. Started and stopped
       by valve_puzzle_area_sound() on every room entry — see src/valve_puzzle.c.

       >>> IT LOOPS IN THE SPU, NOT IN C. <<< water.vag was encoded with
       wav_to_vag.py's --loop, which marks the first ADPCM block 0x06 and the
       last 0x03, so the voice repeats the sample forever once keyed on and one
       sound_play() is the whole of "start it". sound_stop() is therefore
       MANDATORY on the way out of those three rooms: nothing else ever ends it,
       and a loop left running would go on reading whatever the next bank load
       puts at that address (the note above load_bank in sound.c is about
       exactly this trap, which the spider scuttle found first).

       BANKED (garden). All three rooms it plays in are on SND_BANK_GARDEN —
       check main.c's sound_bank_select if a fourth is ever added, because a
       banked loop is silent, not broken, in a room whose bank lacks it.

       >>> IT COST TWO OTHER CLIPS THEIR TOP OCTAVE. <<< At 1.98 s / 11025 Hz it
       is 12.5 KB and the garden bank had 1.2 KB free. spdr_wlk.vag and
       tntcl_die.vag were the last two clips still at 22050 Hz for no recorded
       reason; re-cutting both to the house 11025 freed 23.5 KB — from HOUSE as
       well as GARDEN, since both are in both banks. After it:

           bank_base 0x51C10   region 189424
           house 162560   boss 142528   garden 177216   intro 22080
           spare 12208

       so GARDEN is the largest bank still, but with real headroom for the first
       time since the Hadad death scene. Nothing else is left off the standard —
       the next clip that does not fit has to be trimmed or banked, not
       re-sampled. */
    SFX_WATER      = 45,  /* BANKED (garden). HARDWARE-LOOPED, 1.98 s          */

    /* ---- ASAG'S THREE ATTACKS. ALL BANKED (asag), and that is forced ------
       SND_BANK_ASAG is the only bank his arena loads, so an effect that plays
       DURING his fight has nowhere else to be: resident costs permanent RAM in
       all twenty-seven rooms and a clip in any other bank is silent here. This
       is the rule STEP 3 of tools/ADDING_A_SOUND.txt draws out of the Rabisu's
       fireball and boom, applied to the second boss the first time it had a
       fight to apply it to.

       THEY WERE FREE. The three take the asag bank 87,872 -> 158,400 of the
       region's 237,232, and BOSS is still the largest at 190,336, so `spare`
       stayed at 46,896. Filling a bank that is not the largest costs nothing,
       which is the whole point of the note above SFX_DMNSPEAK.

       >>> AND THE BOULDERS BORROW SFX_RUMBLE, which is why that one is now
       HOUSE|GARDEN|ASAG. <<< A third copy at the asag bank's own address; a
       two-bank tag is a mask and costs its own bytes each time (STEP 5). It was
       already the right sound for rock hitting a floor and the alternative was
       a fourth clip saying the same thing. */
    SFX_VOMIT      = 46,  /* BANKED (asag). Asag starts spewing. 2.21 s        */
    SFX_SLAM_ASAG  = 47,  /* BANKED (asag). His head hits the floor. 2.40 s    */
    SFX_LASER      = 48,  /* BANKED (asag). The beam leaves him. 4.44 s, which
                             covers the 3 s sweep and its tail; the clip is
                             longer than the beam on purpose, so it does not cut
                             out while the floor is still burning.             */
    /* ---- THE CATACOMBS ----------------------------------------------------
       CHAPTER 3's first sound, and as of now the whole of SND_BANK_CATACOMBS.
       Oil leaving the dispenser in the Catacombs Entry's burial hall and going
       into the Helluminator — see src/oil_dispenser.c, which is the only thing
       that fires it and fires it only on a pour that actually moved oil.

       IT WAS FREE, and the note above SND_BANK_CATACOMBS predicted exactly this:
       4160 SPU bytes into a bank that was empty, in a region whose ceiling BOSS
       sets at 190,336, so `spare` did not move off 46,896. That bank has about
       186 KB before it starts costing the other five anything.

       OFF THE POOL, ON VOICE 13 — see the note in sound.c. */
    SFX_GLUG       = 49,  /* BANKED (catacombs). Oil pouring. 0.65 s           */
    /* ---- THE CATACOMB DOOR ------------------------------------------------
       CHAPTER 3's second sound, and the door sound for every transition INSIDE
       the chapter - starting with the Catacombs Entry's burial hall <-> the Up
       Down Maze. It is fired by src/door_anim.c's DOOR_PANEL_CATACOMB variant
       and by nothing else, the same one-caller contract SFX_GATE has with
       DOOR_PANEL_GATE.

       BANKED (catacombs), AND THAT IS THE EASY HALF OF THE ARGUMENT: a door
       sound plays during the transition, i.e. BEFORE main.c's STATE_LOADING has
       swapped any bank, so what matters is the bank the room the player is
       LEAVING had loaded. Both ends of every transition this plays on are inside
       Chapter 3, so that bank is SND_BANK_CATACOMBS either way. Compare
       SFX_GATE, which had to be in TWO banks precisely because it plays on the
       way out of rooms on both sides of a bank boundary.

       IT WAS FREE, like the glug before it. 34,240 SPU bytes into a bank that
       held 4,160, in a region whose ceiling BOSS sets at 190,336; the catacombs
       bank is now 38,400 and `spare` did not move off 46,896. That bank still
       has about 150 KB before it costs any other bank anything.

       5.43 s, WHICH IS LONGER THAN THE TRANSITION IT PLAYS UNDER (4.0 s, see
       CAT_TOTAL_FRAMES in src/door_anim.c) - deliberately, and the same way
       round as SFX_DOOR's 5.07 s under the shared clock's 5.0 s. The tail runs
       on under the loading screen rather than being cut off at the fade, which
       is what stops the black screen being silent.

       >>> ITS LENGTH IS NOT LOAD-BEARING THE WAY SFX_GATE'S IS. <<< That clip's
       length sets GATE_SWING_FRAMES, so retrimming it desynchronises the leaf
       from the creak. This one's swing is set by the BRIEF (3 s) and not by the
       clip, so trimming it only shortens what is heard.

       OFF THE POOL, ON VOICE 14 - see the note in sound.c. */
    SFX_CTCMBDR    = 50,  /* BANKED (catacombs). The catacomb door. 5.43 s     */
    /* ---- THE CRAWLER ------------------------------------------------------
       CHAPTER 3's first MONSTER, and the first thing to put a third and fourth
       clip in SND_BANK_CATACOMBS. Both are fired by src/crawler.c and nothing
       else. It has a third sound and it is NOT here: the crawler walks on
       SFX_SPDR_WLK, which already exists, and that entry simply gained
       SND_BANK_CATACOMBS in sfx_bank[] — a third copy of an 11.4 KB sample
       against a bank with ~150 KB spare, which is far cheaper than a fourth
       clip and is why the spider's scuttle is deliberately reused rather than
       re-recorded. Say so at the call site too; see crawler.c.

       STILL FREE, on the arithmetic the glug and the door both recorded:
       the catacombs bank goes 38,400 -> 73,664, and the region's ceiling is set
       by BOSS at 190,336, so `spare` does not move off 46,896. That bank has
       about 116 KB left before it costs any other bank anything.

       OFF THE POOL, ON VOICES 15 AND 9 - see the note in sound.c. Voices 13 and
       14, the usual "free block" this chapter has been drawing on, are NOT
       available: SFX_GLUG and SFX_CTCMBDR are already on them and both are
       SND_BANK_CATACOMBS, so a crawler could key one on over a pour or a door. */
    SFX_CRWL_SCRM  = 51,  /* BANKED (catacombs). The crawler's scream: on
                             waking, at the top of each fresh rush after a
                             retreat, and on death. 1.90 s                     */
    SFX_CRWL_WHSP  = 52,  /* BANKED (catacombs). The idle whisper, re-triggered
                             on an interval while the player stands inside an
                             idle crawler's listening radius. 1.82 s           */
    /* ---- THE LUMBERER ----------------------------------------------------
       Chapter 3's second MONSTER (src/lumberer.c), and the first enemy in it to
       get a voice of its own rather than borrowing the crawler's. Both clips
       are SND_BANK_CATACOMBS and nothing outside src/lumberer.c plays either.

       FREE, on the arithmetic of STEP 3: the catacombs bank goes 96,192 ->
       126,400 and the region's ceiling is still BOSS at 190,336, so `spare`
       stays at 46,896. That bank has about 111 KB left before it costs any
       other bank anything.

       ON VOICES 16 AND 21, BOTH BORROWED, both on the eviction argument the
       glug and the door spell out in sound.c: SFX_ZOMBIE is SND_BANK_HOUSE and
       SFX_EXPLODE is SND_BANK_BOSS|SND_BANK_ASAG, none of those three banks can
       be loaded while SND_BANK_CATACOMBS is, and neither clip is resident. The
       chapter's own voices - 13 the glug, 14 the door, 15 and 9 the crawler's
       two - were all spoken for, which is why this pair had to go further out.
       NEITHER 16 NOR 21 IS POISONED: checked with STEP 6's script rather than
       assumed, zombie_2.vag carries its loop flag on block 1181 of 1182 and
       explode.vag on 2115 of 2116, so both are ordinary one-shots that have
       never moved a repeat address. (17, 18 and 19 remain untouchable, and note
       18 is in this very bank - it is the crawler's scuttle.) */
    SFX_LMBR_MOAN  = 53,  /* BANKED (catacombs). The walking moan, re-triggered
                             from C on an interval while the body TRAVELS, the
                             way zombie.c re-triggers SFX_ZOMBIE - it is not a
                             hardware loop and must not become one, or it would
                             poison voice 16 for everyone. 2.96 s              */
    SFX_LMBR_YELL  = 54,  /* BANKED (catacombs). The shockwave going out, on the
                             first frame of the strike. Replaces the borrowed
                             SFX_CRWL_SCRM at that call site. 1.82 s           */
    /* ---- THE CRIB'S LOOP, AND IT IS THE CHAPTER'S SIXTH BORROWED VOICE.
       The glug has 13, the door 14, the crawler's scream 15 and its whisper 9,
       the Lumberer's moan 16 and its yell 21 - all six SND_BANK_CATACOMBS, so
       none of them can be borrowed again. A cot pouring Creeps while a crawler
       screams, or while the player pours oil in the room behind, are both
       ordinary moments in this chapter.

       SO IT TAKES 20, one voice further out on exactly the argument the moan
       and the yell use:
         20  SFX_DMNSPEAK (BOSS | ASAG) and SFX_HAD_DIE (GARDEN)
       Neither is resident, and none of BOSS, ASAG or GARDEN can be loaded while
       SND_BANK_CATACOMBS is - the catacomb mouth is a one-way door - so neither
       can sound down here at all.

       AND THE POOL WAS NEVER AN OPTION, on the rule rather than a judgement:
       this clip is re-keyed for the WHOLE of a thirty-second-plus encounter, and
       its raw slot would be FIRST_VOICE + (55 % 8) = 8 - which is outside the
       1..8 pool's own arithmetic only by luck, and every other id in the pool is
       a weapon or a footstep the player is firing continuously while fighting
       ten Creeps. A looped cue must be alone (STEP 6).

       20 IS NOT POISONED, checked with STEP 6's script rather than assumed:
       dmnspeak.vag carries its loop flag on block 3375 of 3376 and hadad_die.vag
       on 1358 of 1359, so both are ordinary one-shots and neither has ever moved
       that voice's repeat address.

       >>> AND THIS CLIP MUST STAY A C-SIDE RETRIGGER, for the reason the
       Lumberer's moan must. <<< crib.c re-keys it every CRIB_LOOP_FRAMES while
       the cot is in CRIB_ACTIVE, the way zombie.c re-keys SFX_ZOMBIE. Giving it
       a hardware loop instead would put 0x04 on its block 0 and poison voice 20
       for good - which is what happened to 17, 18 and 19 and cost a session to
       find. Verified a one-shot on the same test: block 2301 of 2302.

       THE BANK WAS FREE. 36,864 bytes takes SND_BANK_CATACOMBS to 163,264
       against the 190,336 BOSS sets `spare` by, so it cost no other bank a byte
       and `spare` stayed on 46,896. About 27 KB left in the chapter before this
       becomes the largest bank; re-run STEP 3 before spending it. */
    SFX_CREEP      = 55,  /* BANKED (catacombs). The crib's encounter loop: keyed
                             on when a swing wakes the cot and re-keyed every
                             CRIB_LOOP_FRAMES until all ten Creeps are dead.
                             5.85 s, which is where CRIB_LOOP_FRAMES comes from */
    /* ---- THE MAGGOT'S BUZZ ------------------------------------------------
       Chapter 3's fourth monster (src/maggot.c), its only sound and its only
       caller: one voice for the whole swarm, keyed while any maggot is alive
       in the room and re-keyed from C every MGT_BUZZ_FRAMES (130), the clip's
       own length.

       FREE, on STEP 3's arithmetic: 13,696 SPU bytes takes SND_BANK_CATACOMBS
       163,264 -> 176,960, still under the 190,336 BOSS sets `spare` by, so no
       other bank lost a byte and `spare` stays on 46,896. That leaves about
       13 KB in the chapter before it becomes the largest bank.

       ON VOICE 22, BORROWED. The chapter's own 9, 13, 14, 15, 16, 20 and 21
       are all taken by SND_BANK_CATACOMBS effects. 22 belongs to SFX_BOOM
       (BOSS) and SFX_WOOSH (GARDEN), and neither bank can be loaded while
       CATACOMBS is. NOT POISONED: boom.vag carries its loop flag on block 443
       of 444 and spirit_woosh.vag on 1769 of 1770, and buzz.vag itself on 854
       of 855. It must stay a one-shot re-keyed from C; a hardware loop would
       put 0x04 on block 0 and poison 22 the way 17, 18 and 19 are. */
    SFX_BUZZ       = 56,  /* BANKED (catacombs). The maggots' wings, re-keyed
                             from C while any is alive. 2.17 s, which is where
                             MGT_BUZZ_FRAMES comes from                        */
    /* ---- THE ARM SWITCHES' GRIND ------------------------------------------
       The Head's stone arms (src/arm_puzzle.c): played once, as an arm starts
       to turn — hand DOWN when a Blood Pearl has been put in it, hand UP when
       one has been taken out. Its only caller, and The Head is Chapter 3, so
       SND_BANK_CATACOMBS only. 4,736 SPU bytes.

       ON VOICE 23, BORROWED from SFX_RBS_SWING. Every voice the chapter
       already uses (9, 13, 14, 15, 16, 20, 21, 22) is a CATACOMBS effect, and
       its pool slot (FIRST_VOICE + 57 % 8 = 2) is SFX_STEP2's — the player
       walks off the moment the board closes, so the first footstep would chop
       it. The Rabisu's swing is played by the Rabisu alone, which is placed
       in the Garden Courtyard alone. NOT POISONED: swing.vag carries its loop
       flag on block 964 of 965 and stone_slide.vag on 295 of 296. */
    SFX_STONE_SLIDE = 57, /* BANKED (catacombs). An arm switch turning. 0.75 s,
                             which is where AP_TURN_FRAMES comes from          */
    /* ---- ADAPA ------------------------------------------------------------
       The mini-boss (src/adapa.c), its only sound: on each arrival, on each
       hit — he fades out for exactly this clip's length, which is where
       ADP_FADE_FRAMES comes from — and on his death. HOUSE bank, because the
       Library and the Piano Room are. 26,368 SPU bytes.

       His death also plays SFX_WOOSH, which is now HOUSE|GARDEN for it. The two
       together take HOUSE 162,560 -> 217,280, which makes it the LARGEST bank:
       `spare` falls from 43,696 to 19,952. Ask before spending much more.

       ON VOICE 21, BORROWED from SFX_EXPLODE (BOSS|ASAG) and SFX_LMBR_YELL
       (CATACOMBS) — see sfx_channel() for the poison check. */
    SFX_ADAPA      = 58,  /* BANKED (house). Adapa's cry, 4.18 s               */
    /* ---- GULA ---------------------------------------------------------------
       The Kennels' one-off (src/gula.c): her howl, played on a C-side loop -
       howl, one second of silence, howl - from the moment she starts to fade
       in until the killing blow, which plays it once more as her death cry
       (src/gula_death.c, Adapa's beat). 11025 Hz mono, 1330 blocks = 3.38 s =
       203 frames, which is where GULA_HOWL_FRAMES comes from. 21,280 SPU bytes.

       SND_BANK_KENNELS ONLY, the bank made for her (below): the CATACOMBS bank
       had 12,080 bytes spare and this clip plus the spirit's woosh are 49 KB.

       ON VOICE 20, BORROWED from SFX_DMNSPEAK (BOSS|ASAG), SFX_HAD_DIE
       (GARDEN) and SFX_CREEP (CATACOMBS): none of the three is in the Kennels
       bank, and all three are one-shots, so none has ever moved voice 20's
       repeat address (sound.h's poison note; howl.vag carries its loop flag on
       block 1329 of 1330, so it does not poison it either). Off the pool
       because 3.4 s is far too long for it: FIRST_VOICE + 59 % 8 is SFX_HURT's
       slot, and the shockwave plays SFX_HURT on every hit. */
    SFX_HOWL       = 59,  /* BANKED (kennels). Gula's howl, 3.38 s              */
    /* ---- LAMASHTU ----------------------------------------------------------
       Her three, for the fight in the Lamashtu Arena (src/lamashtu.h). Nothing
       plays them yet - the fight is not built - but they are in the arena's
       bank so it can. 11025 Hz mono, all three ordinary one-shots (loop flag
       on the last block only: 529/530, 1766/1767, 1099/1100).

       SND_BANK_LAMASHTU ONLY, the bank made for this room (below): 54 KB
       between them against the CATACOMBS bank's 12 KB of headroom.

       EACH ON A BORROWED VOICE, none of whose other claimants is in that
       bank: 13 (GAS, GLUG, RUMBLE_2, VOMIT), 15 (HISS, LASER, CRWL_SCRM) and
       21 (EXPLODE, LMBR_YELL, ADAPA). Off the pool because the crying and the
       scream are 4.5 s and 2.8 s and every pool slot is a weapon or a
       footstep the player fires all through a fight; the chime goes with them
       so the three never cut one another. None of 13/15/21 is poisoned
       (sound.c's sfx_channel notes). */
    SFX_LMS_CHIME  = 60,  /* BANKED (lamashtu). lamashtu chime,  1.35 s         */
    SFX_LMS_CRY    = 61,  /* BANKED (lamashtu). lamashtu crying, 4.49 s         */
    SFX_LMS_SCREAM = 62,  /* BANKED (lamashtu). lamashtu scream, 2.79 s         */
    /* Nessie's death (src/nessie.c), as the lava bursts. BANKED (underworld)
       and nowhere else: she is Underworld-only. 2.58 s at 11025 Hz, 16.3 KB.
       It stays in the one-shot POOL (FIRST_VOICE + 63 % 8 = voice 8) though it
       is long, because nothing that shares that slot can sound in her room:
       UNLOCK (resident) needs a lock and Sharur's Trial has none, and every
       other id at % 8 == 7 is either off the pool or banked out down here. */
    SFX_NSS_DIE    = 63,  /* BANKED (underworld). nessie die, 2.58 s            */
    /* The AHRIMAN's (src/ahriman.c). BANKED (underworld) and nowhere else:
       it is Underworld-only. An 11025 Hz mono ONE-SHOT.
         FLASH     the eye going off, 0.59 s, 3,776 SPU bytes. Re-gained TWICE
                   (gain_wav.py): x7 on the way in - the source peaked at
                   -19.7 dBFS, twenty below every other clip - then x2.21 more
                   (asked 2.5) when it was still lost under the music. RMS
                   -39.2 -> -15.4 dBFS, peaks now AT full scale, so there is no
                   headroom left: louder from here means a hotter source clip
                   or quieter music (CD_MIX_UNDERWORLD). Voice 20, off the pool
                   - see sound.c. */
    SFX_AHR_FLASH  = 64,  /* BANKED (underworld). flash, 0.59 s                  */
    /* DESTINY'S DOOR's jewel ceremony (src/heros_plinth.c). BANKED (plinth)
       and nowhere else: the ceremony is its one caller. 11025 Hz mono
       ONE-SHOTS, all with the loop flag on their last block.
         SPIRIT_DESC  4.40 s (264 frames), 27,776 SPU bytes. The spirits'
                      descent, then SFX_WOOSH straight after it; the pair is
                      timed so the woosh ENDS on Adapa's hit. Voice 21,
                      SFX_EXPLODE's (BOSS/ASAG/...), nothing of the plinth's.
         TWINKLE1-3   0.94 s each, 5,952 SPU bytes. Adapa's, Hadad's and
                      Gula's jewel catching. Pool voices 3/4/5 (ids 66-68),
                      and the player is anchored while they play, so the
                      footsteps (ids 16/17, voices 1/2) cannot cut them. */
    SFX_SPIRIT_DESC = 65, /* BANKED (plinth). spirit_decend, 4.40 s            */
    SFX_TWINKLE1   = 66,  /* BANKED (plinth, anzu sky). twinkle1, 0.94 s       */
    SFX_TWINKLE2   = 67,  /* BANKED (plinth, anzu sky). twinkle2, 0.94 s       */
    SFX_TWINKLE3   = 68,  /* BANKED (plinth, anzu sky). twinkle3, 0.94 s       */
    /* DESTINY'S DOOR's transition (src/door_anim.c, DOOR_PANEL_DESTINY), both
       ways between Hero's Plinth and the Chamber of Destiny. BANKED (plinth)
       and nowhere else - both rooms load it. 11025 Hz mono ONE-SHOTS, loop
       flag on the last block.
         DESTINY1  1.50 s, 9,472 SPU bytes. The door first appears: frame 1,
                   as the fade up from black begins. Pool voice 6.
         DESTINY2  1.80 s, 11,392 SPU bytes. The leaves begin to open:
                   DST_SWING_START (270). Pool voice 7.
         DESTINY3  3.27 s, 20,608 SPU bytes. The camera is through: the last
                   frame of the dolly/fade (DST_TOTAL_FRAMES, 900), before
                   STATE_LOADING. Voice 20, off the pool - see sound.c. */
    SFX_DESTINY1   = 69,  /* BANKED (plinth). destiny1, 1.50 s                 */
    SFX_DESTINY2   = 70,  /* BANKED (plinth). destiny2, 1.80 s                 */
    SFX_DESTINY3   = 71,  /* BANKED (plinth). destiny3, 3.27 s                 */
    /* SHARUR'S CHARGE HUM (src/sharur.c). RESIDENT: Sharur can be in hand in
       any room, and a New Game+ carries it through every chapter. 1.76 s
       (SHR_HUM_FRAMES), 11025 Hz mono, 11,136 SPU bytes, loop flag on its
       LAST block (695 of 696) - a one-shot, RE-KEYED FROM C every
       SHR_HUM_FRAMES while Square is held past the tap threshold, and keyed
       off on release. Voice 0, SFX_GRIND's (GARDEN): see sound.c.
       Paid for by trimming the near-silent tails off five residents (gr_shot,
       unlock, swing, axehit, DIE; sounds/trim_wav.py), which freed 65,664
       bytes in every bank - tools/ADDING_A_SOUND.txt STEP 3. */
    SFX_SHARUR     = 72,  /* RESIDENT. sharur, 1.76 s, C-looped, voice 0       */
    /* THE LIGHTNING TABLET's scene (src/lightning_tablet.c), BANKED
       (underworld): Lightnings Edge is the only room that plays them, and it
       loads SND_BANK_UNDERWORLD. 24,448 bytes between them, which leaves the
       bank at 161,280 - still under CATACOMBS, the largest, so `spare` did
       not move (tools/spu_budget.py).
         FUSE      the lit line burning along the carving. A one-shot (loop
                   flag on its LAST block, 465 of 466) RE-KEYED FROM C every
                   LT_FUSE_FRAMES for as long as the line is burning - never a
                   hardware loop, so its voice is not poisoned (ADDING_A_SOUND
                   STEP 6). Seamless: the clip has no silent lead or tail.
                   Voice 16, SFX_ZOMBIE's (HOUSE) / SFX_LMBR_MOAN's (CATACOMBS).
         LIGHTNING the line reaching the bolt. Voice 21, SFX_EXPLODE's
                   (BOSS|ASAG|LAMASHTU|SEAL): off the pool, because it rings on
                   past the return of control, when footsteps and the pickup
                   chime start. Loop flag on its last block, 1057 of 1058. */
    SFX_FUSE       = 73,  /* BANKED (underworld). fuse, 1.18 s, C-looped, v16 */
    SFX_LIGHTNING  = 74,  /* BANKED (underworld). lightning, 2.68 s, voice 21  */
    /* THE ANZU ENRAGED'S TWO, both SND_BANK_ANZU and off the pool, for the
       footsteps' sake (loop flags on their last blocks: neither poisons its voice).
         CLMN_RUMBLE  a pillar rising. RE-KEYED FROM C every B2_RUMBLE_LOOP frames
                      (src/anzu_boss2.c), never a hardware loop. sounds/
                      make_rumble_column.py cut it to that length: 1.60 s of loop and
                      0.1 s of its own start again. Voice 16, SFX_ZOMBIE's (HOUSE).
         ROAR         into the dive, and into the spin before the shockwave.
                      Voice 13, SFX_GAS's (GARDEN). */
    SFX_CLMN_RUMBLE = 75, /* BANKED (anzu). rumble column, 1.70 s, C-looped, v16 */
    SFX_ROAR       = 76,  /* BANKED (anzu). roar, 1.64 s, voice 13             */
    /* THE ANZU ENLIGHTENED'S THREE, SND_BANK_ANZU_SKY (src/anzu_boss3.c, anzu_enlightened_fight.c).
       Each on the voice of a clip the earlier stages play and this one does not;
       loop flags on their last blocks.
         SNARE        every jump cut. 22050 Hz: it is all top. Voice 13, SFX_ROAR's.
         ENL_SPEECH   its first and third lines, and AS LONG AS ONE: B3_T_LINE is its
                      length in frames. In the fight, each time it glides across.
                      Voice 20, SFX_DMNSPEAK's.
         LIGHT_BEAM   the light coming up, in both attacks that have it: 220 frames, which
                      is E_L_WHITE + E_L_TURN + E_L_RED. Voice 15, SFX_LASER's. */
    SFX_SNARE      = 77,  /* BANKED (anzu sky). snare, 1.03 s, voice 13        */
    SFX_ENL_SPEECH = 78,  /* BANKED (anzu sky). enlightened speech, 4.01 s, voice 20 */
    SFX_LIGHT_BEAM = 79,  /* BANKED (anzu sky). light beam, 3.66 s, voice 15   */
    /* AN ATOMIC ROUND GOING OFF (src/graveolver.c). RESIDENT: New Game Plus fires
       them in every room. 16,128 SPU bytes. Voice 12, SFX_BACK's, which only a menu
       plays: its own pool slot is the footsteps', and one step would cut it. */
    SFX_ATOMIC     = 80,  /* RESIDENT. atomic, 2.55 s, voice 12                */
    SFX_COUNT      = 81,
} SfxID;

/* Which set of effects the shared SPU region currently holds.
 *
 * >>> THESE ARE BIT FLAGS, AND sfx_bank[] IS A MASK. <<< An effect may belong
 * to SEVERAL banks — it is then loaded into each of them, at whatever address
 * that bank's pass happens to reach, and costs its own SPU bytes once per bank.
 * That is what lets the garden gate live in both the BOSS and GARDEN banks (it
 * plays on the way out of rooms on both), and the tentacle writhe, the tentacle
 * death and the spider scuttle live in both HOUSE and GARDEN (the Rafflesia
 * borrows all three). Duplicating a sample is far cheaper than the alternative
 * of making it resident, which would cost permanent RAM in every room.
 *
 * Zero — the value an effect left out of sound.c's sfx_bank[] would get — still
 * means SND_RESIDENT: a missed entry then costs permanent SPU RAM, which the
 * startup arithmetic catches, instead of going silently mute in one room. */
typedef enum {
    SND_BANK_HOUSE = 1,   /* the monsters — the house, and the Garden Stairs    */
    SND_BANK_BOSS  = 2,   /* the Rabisu's reveal — the Garden Courtyard only     */
    /* The outdoor rooms: Fountain Square and the Outside Catacombs. Added when
       the Rafflesia needed sounds in a room that was on the BOSS bank purely to
       reach SFX_GATE, and so had no monster effects at all. It holds the gate
       plus the flower's four, 83.9 KB against the region's 185 — the roomiest
       bank in the game.

       >>> THE GARDEN COURTYARD IS NOT ON IT AND CANNOT BE. <<< It needs the
       boss bank for the fight, and the flower's four sounds are 66.1 KB against
       the 45.8 KB the boss bank has spare. A rafflesia placed in the courtyard
       would be mute. The Garden Stairs is deliberately left on HOUSE so that
       house monsters remain placeable there; the price is that a rafflesia on
       the stairs would be silent on SFX_GAS alone (its other three are in both
       banks). */
    SND_BANK_GARDEN = 4,
    SND_BANK_INTRO = 8,   /* the opening sequence's voice line. Loaded by
                             intro_start() and gone by the time any room is
                             entered: every path out of the intro reaches
                             main.c's title-exit hook, which asks for the house
                             bank back. Safe to swap in from the title because
                             nothing is playing there yet — this is the one bank
                             load that is NOT behind a door transition, and it
                             is legal for the same reason those are: the drive
                             is idle. */
    /* ASAG'S ARENA, and NOTHING ELSE IS ON IT. It started EMPTY — and that
       empty bank was the point of it: the room
       is reached only by a one-way drop (src/asag_arena.h), so no monster in the
       game can be heard down there and not one shared effect has to be carried.
       The whole 232 KB bank region is Asag's, which is by a wide margin the
       largest sound budget any room in this game has ever had.

       WHAT PLAYS DOWN THERE WITHOUT BEING IN IT: everything the player brings.
       SWING, AXEHIT, GR_SHOT, GR_RELOAD, HURT, DIE, STEP1/STEP2, PICKUP, DOOR,
       UNLOCK, SLAM and the three menu blips are all RESIDENT and stay put under
       every bank. That is the list the arena was designed around and it is
       already complete — nothing needs adding to this bank to make the player
       work.

       >>> ANYTHING THE FIGHT PLAYS MUST BE IN HERE OR RESIDENT, AND HERE IS THE
       RIGHT ANSWER. <<< A bank swap is a CD read and cannot happen inside a
       room, so an effect in another bank is simply silent down there — the
       Rabisu's FIREBALL/BOOM/EXPLODE were made RESIDENT for exactly that reason
       and it cost the whole game 47 KB of permanent SPU RAM. It does not have to
       cost that again: the arena's bank is loaded for the WHOLE of the room,
       cutscene and fight alike, and the fight cannot happen anywhere else. Put
       Asag's clips HERE, not in the residents.

       >>> IT IS NO LONGER EMPTY: SFX_DMNSPEAK AND SFX_EXPLODE ARE IN IT. <<<
       Asag's opening puts one line of the demon speech over each of its two
       subtitles the way the Rabisu's reveal does, and his DEATH is the Rabisu's
       death with the same explosion clip under it. Both are tagged BOSS|ASAG,
       so a copy of each sits in both banks.

       >>> AND THE FIGHT HAS NOW SPENT SOME OF IT, EXACTLY AS THE PARAGRAPH
       ABOVE SAID TO. <<< SFX_VOMIT, SFX_SLAM_ASAG and SFX_LASER are Asag's own
       three attack sounds and SFX_RUMBLE is tagged ASAG for the boulders, so
       the bank now holds six clips:

           dmnspeak  explode  rumble  vomit  slam_asag  laser

       158,400 of the region's 237,232, and BOSS still sets `spare` at 190,336 —
       so all four cost nothing. There are ~32 KB left before this bank becomes
       the largest and starts eating `spare` for real.

       Re-run STEP 3 of tools/ADDING_A_SOUND.txt before spending more, and re-do
       the arena door's HEAP peak with it (PART 6
       of tools/ADDING_THE_ASAG_FIGHT.txt) — the SPU is not the binding
       constraint down there and the heap is. */
    SND_BANK_ASAG  = 16,
    /* THE CATACOMBS - CHAPTER 3, AND IT IS EMPTY, exactly as SND_BANK_ASAG was
       on the day the arena landed and for a stronger version of the same
       reason. The catacomb mouth is a ONE-WAY door: nothing in the mansion or
       the garden can be walked back to, so no monster in the game today can be
       heard down there and none of their clips has to be carried in. Everything
       the PLAYER makes a noise with - the axe, the gun, the lantern, the
       footsteps, the hurt and the death, the menu blips - is SND_RESIDENT and
       is unaffected by which bank is in.

       So the whole shared region, about 232 KB, belongs to Chapter 3, and every
       clip it gains should be tagged SND_BANK_CATACOMBS and nothing else. The
       ceiling to watch is the point at which this becomes the LARGEST bank:
       `spare` is the region less the largest, BOSS sets it today at 190 KB, and
       a catacombs bank has that much before it starts costing the other four
       anything. Re-run STEP 3 of tools/ADDING_A_SOUND.txt before spending it.

       >>> AND UNLIKE EVERY BANK ABOVE, THIS ONE IS NOT ONLY AN SPU DECISION.
       <<< The transition that loads it also hands back the mansion's and the
       garden's texture RAM (src/area_bank.h). The two halves are deliberately
       separate - main.c's sound_bank_select line does this one, and
       chapter_enter_catacombs() does the other - because they are needed at
       different points in STATE_LOADING's ordering. */
    SND_BANK_CATACOMBS = 32,
    /* THE KENNELS, AND NOTHING ELSE IS ON IT. Split off the CATACOMBS bank for
       GULA (src/gula.h): her howl and the spirit's woosh are 49 KB between
       them, and CATACOMBS had 12 KB spare under the largest bank - so they fit
       nowhere the Kennels already loaded. A room-sized bank instead holds
       EVERYTHING the Kennels plays that is not resident:

           DOGBARK  DOGDIE   the eight caged dogs (src/kennels_puzzle.c)
           MCHNE             the cell gates winching (src/bars.c)
           CTCMBDR           the catacomb door, played on the way OUT of here
                             (a door sound's bank is the room being LEFT)
           WOOSH  HOWL       Gula, and her spirit

       Every clip is a SECOND copy of its tag; that is the deal sfx_bank[]'s
       mask makes. 133,248 bytes (py tools/spu_budget.py), far under the
       largest bank, so `spare` does not move from 12,080.

       >>> THE PRICE IS A BANK SWAP ON BOTH SIDES OF THE KENNELS' ONE DOOR. <<<
       The Nursery is CATACOMBS, so going in reads this bank and coming out
       reads that one back (~225 KB, about a second behind the door's black
       screen). And it is a placement rule: a Chapter 3 enemy put in the
       Kennels later is MUTE until its clips are tagged here as well. The next
       free bit is 128, and sfx_bank[] is a uint8_t, so it is the last one. */
    SND_BANK_KENNELS = 64,
    /* THE LAMASHTU ARENA, and nothing else is on it - the Kennels' move again,
       for the same reason. Lamashtu's three clips are 54 KB and CATACOMBS had
       12 KB under the largest bank, so the arena got a bank of its own holding
       EVERYTHING the room plays that is not resident:

           CTCMBDR           the catacomb door, on the way OUT of here
           CREEP             the cribs' baby cry, when a Creep closes in
           DMNSPEAK          the opening's two lines (the bosses' voice)
           EXPLODE           her death (the Rabisu's and Asag's)
           LMS_CHIME  LMS_CRY  LMS_SCREAM   hers

       213,376 bytes (py tools/spu_budget.py), under CATACOMBS' 225,152, so
       `spare` does not move. NO MCHNE: the arena's gates pop up out of the
       floor (bars_pop_up), they do not winch.

       THE SAME PRICE AND THE SAME RULE: a bank read on both sides of the
       arena's one door (The Head is CATACOMBS), and a Chapter 3 enemy placed
       in here later - a crawler, a lumberer, a maggot - is MUTE until its
       clips are tagged here too. The Creep makes no sound of its own.

       It was the last bit of a uint8_t; sfx_bank[] is a uint16_t now (the
       Seal's bank, below, is what widened it). */
    SND_BANK_LAMASHTU = 128,
    /* SND_BANK_SEAL — THE SEAL (src/seal.h), where the arena fades to on her
       death. Two clips, both for its scene:

           EMERGE    as the seal's lines light (70 KB, 11.1 s)
           EXPLODE   the first of its blasts   (34 KB)

       A BANK OF ITS OWN because EMERGE does not fit Lamashtu's: 70 KB against
       her bank's ~23 KB of headroom. 104 KB, far under CATACOMBS' 225 KB, so
       `spare` does not move. Nothing else in that room makes a sound but the
       player, whose clips are resident. The swap is read in the black of the
       arena's silent hand-off, after her model is freed. */
    SND_BANK_SEAL     = 256,
    /* THE UNDERWORLD - CHAPTER 4, AND IT IS EMPTY, as SND_BANK_CATACOMBS was
       on the day Chapter 3 opened and for the same reason, more strongly: the
       chapter is reached through the Seal's white and Descent to Hell, one way,
       and nothing of Chapters 1-3 can follow the player in. Everything the
       PLAYER makes a noise with is SND_RESIDENT and plays here regardless.

       So the whole shared region, about 232 KB, is Chapter 4's, and every clip
       its rooms and enemies gain should be tagged SND_BANK_UNDERWORLD (and,
       like the Kennels' and Lamashtu's, given a bank of their own only if one
       room outgrows it). Re-run STEP 3 of tools/ADDING_A_SOUND.txt before
       spending it: it is free until it is the LARGEST bank.

       Selected for every area_is_underworld() room but DESCENT TO HELL, which
       keeps the Seal's bank so its silent hand-off reads no sound at all. The
       swap to this one is read under the Descent's white, on the way into
       Hell Hath No Fury. */
    SND_BANK_UNDERWORLD = 512,
    /* HERO'S PLINTH - and, later, the room behind Destiny's Door - split off
       the Underworld's so the two can have sounds of their own without
       spending the chapter's. It holds ONLY what the room plays: the catacomb
       door (its NE door is one, and a door's sound is the bank of the room
       being LEFT), the spirits' woosh, and the ceremony's descent and three
       twinkles. No Underworld monster or tablet sound: none of them can
       sound here (no enemies, no props). Everything the player makes a noise
       with - steps, axe, gun, hurt (the lava), die, the wooden door, the
       menus - is SND_RESIDENT and plays regardless. */
    SND_BANK_PLINTH     = 1024,
    /* THE BIRD CAGE - the Anzu's arena (src/bird_cage.h), and NOTHING ELSE IS
       ON IT. Asag's arena's move: the room is reached one way, through the
       anzu gate's "no turning back", so no Underworld monster can be heard in
       there and not one shared effect has to be carried in.

       >>> THE GLOBAL SOUNDS ARE ALREADY IN IT, BY BEING RESIDENT. <<< The
       weapons (SWING, AXEHIT, GR_SHOT, GR_RELOAD, Sharur's charge and
       FIREBALL), the menus (CURSOR, SELECT, BACK), HURT, DIE, the footsteps,
       PICKUP, DOOR, UNLOCK and SLAM are SND_RESIDENT and play under every
       bank, so the bank holds only what the fight adds: DMNSPEAK (the
       opening's two lines), SLAM_ASAG (its paws landing), EXPLODE (its
       death), and the second stage's LASER, CLMN_RUMBLE and ROAR. CAGED
       PILLARS, its second arena, is on it too. Tag any more
       clips SND_BANK_ANZU as they are added, and re-run
       tools/spu_budget.py: free until it is the largest bank.

       Selected in main.c's STATE_LOADING for STATE_BIRD_CAGE, before the
       chapter test it would otherwise match. The swap is read behind the
       anzu gate's transition. */
    SND_BANK_ANZU       = 2048,
    /* THE SKY, the Anzu fight's third arena, alone: with SFX_EMERGE (70 KB, the death)
       the three stages did not fit one bank. SNARE, ENL_SPEECH, LIGHT_BEAM, TWINKLE1-3
       and EMERGE; the rest of what is heard there is resident. Read behind the white
       the second stage ends in. */
    SND_BANK_ANZU_SKY   = 4096,
} SoundBank;

void sound_init(void);

/* Bring the SPU up and upload SFX_GR_SHOT alone, so the boot splash's yellow
   flash has a gunshot to fire (src/splash.h). Call after CdInit() and before
   splash_prelude(); sound_init() below still runs in its usual place at the end
   of the startup block and re-lays the sample properly. See the note on the
   definition for why the double upload is the right trade. */
void sound_splash_init(void);

void sound_play(SfxID id);
void sound_stop(SfxID id);
/* As sound_play, keyed on at `vol` (0..SOUND_VOL_MAX) instead of full. */
#define SOUND_VOL_MAX 0x3fff
void sound_play_vol(SfxID id, int vol);
/* Re-level a voice that is ALREADY playing, live: writes the effect's voice's
   volume registers and nothing else, so it is safe every frame. The voice is
   the EFFECT's (sfx_channel), so this also re-levels whatever else was last
   keyed on it - only call it for an effect that owns its voice in the room it
   plays in. */
void sound_set_volume(SfxID id, int vol);

/* Swap the shared region over to `bank`. A no-op if it is already loaded, so
   this can be called unconditionally on every room transition — which is what
   main.c's STATE_LOADING does, keyed on pending_area.

   >>> ONLY SAFE DURING A ROOM TRANSITION. <<< It stops CD-DA, issues blocking
   CdReads and keys off every voice in the region first (the spider scuttle is
   hardware-looped and would otherwise read the boss's samples forever). Costs
   roughly half a second of drive time, which is why it lives behind the door
   animation's black screen. */
void sound_bank_select(SoundBank bank);

#endif
