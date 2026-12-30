#include <stdint.h>
#include <stdlib.h>
#include <psxspu.h>
#include <psxcd.h>
#include "cdaudio.h"
#include "sound.h"

/* SPU RAM layout — first 0x1000 reserved, SpuInit uploads dummy at 0x1000.
   The whole layout, and why there is a bank region at all, is in sound.h. */
#define ALLOC_START 0x1010
#define SPU_RAM_END 0x80000
#define FIRST_VOICE 1

typedef struct {
    int spu_addr;
    int sample_rate;
    int loaded;
} SfxSlot;

static SfxSlot sfx_slots[SFX_COUNT];
static int     next_spu_addr = ALLOC_START;

/* The shared region: where it starts, how big it is, and what is in it.
   bank_base is fixed by sound_init once the residents are down; bank_bytes is
   the extent the HOUSE bank occupied, which is the larger of the two and so
   the region's true size. */
static int       bank_base   = 0;
static int       bank_bytes  = 0;
static SoundBank bank_loaded = SND_BANK_HOUSE;

/* VAGs live in the \SND subdirectory (see disc.xml): keeping them out of the
   root directory stops it spilling into a second sector, which the PS1 boot ROM
   can't follow to find SYSTEM.CNF (the disc would freeze at the BIOS logo). */
static const char *sfx_files[SFX_COUNT] = {
    "\\SND\\SWING.VAG;1",
    "\\SND\\HURT.VAG;1",
    "\\SND\\PICKUP.VAG;1",
    "\\SND\\SMASH.VAG;1",
    "\\SND\\DOGBARK.VAG;1",
    "\\SND\\AXEHIT.VAG;1",
    "\\SND\\DOGDIE.VAG;1",
    "\\SND\\UNLOCK.VAG;1",
    "\\SND\\DROPEN.VAG;1",
    "\\SND\\ZOMBIE.VAG;1",
    "\\SND\\ZOMBDIE.VAG;1",
    "\\SND\\DIE.VAG;1",
    "\\SND\\GRSHOT.VAG;1",
    "\\SND\\GRRELOAD.VAG;1",
    "\\SND\\TNTCLWRT.VAG;1",
    "\\SND\\TNTCLDIE.VAG;1",
    "\\SND\\STEP1.VAG;1",
    "\\SND\\STEP2.VAG;1",
    "\\SND\\SLAM.VAG;1",
    "\\SND\\SPDRWLK.VAG;1",
    "\\SND\\SPIT.VAG;1",
    "\\SND\\MCHNE.VAG;1",
    "\\SND\\FIREBALL.VAG;1",
    "\\SND\\BOOM.VAG;1",
    "\\SND\\EXPLODE.VAG;1",
    "\\SND\\EMERGE.VAG;1",
    "\\SND\\DMNSPEK.VAG;1",
    NULL,                       /* SFX_RBS_SWING: an alias, not a file         */
    "\\SND\\NINURTA.VAG;1",
    "\\SND\\CURSOR.VAG;1",
    "\\SND\\SELECT.VAG;1",
    "\\SND\\BACK.VAG;1",
    "\\SND\\GATE.VAG;1",
    "\\SND\\GAS.VAG;1",
    "\\SND\\PULLIN.VAG;1",
    "\\SND\\HISS.VAG;1",
    "\\SND\\RUMBLE.VAG;1",
    "\\SND\\GRIND.VAG;1",
    NULL,                       /* SFX_RUMBLE_2: an alias, not a file          */
    NULL,                       /* SFX_RUMBLE_3                                */
    NULL,                       /* SFX_RUMBLE_4                                */
    NULL,                       /* SFX_RUMBLE_5                                */
    "\\SND\\HADDIE.VAG;1",
    "\\SND\\WOOSH.VAG;1",
    "\\SND\\MCHNEGH.VAG;1",
    "\\SND\\WATER.VAG;1",
    "\\SND\\VOMIT.VAG;1",
    "\\SND\\SLAMASAG.VAG;1",
    "\\SND\\LASER.VAG;1",
    "\\SND\\GLUG.VAG;1",
    "\\SND\\CTCMBDR.VAG;1",
    "\\SND\\CRWLSCRM.VAG;1",
    "\\SND\\CRWLWHSP.VAG;1",
    "\\SND\\LMBRMOAN.VAG;1",
    "\\SND\\LMBRYELL.VAG;1",
    "\\SND\\CREEP.VAG;1",
    "\\SND\\BUZZ.VAG;1",
    "\\SND\\STNSLIDE.VAG;1",
    "\\SND\\ADAPA.VAG;1",
    "\\SND\\HOWL.VAG;1",
    "\\SND\\LMSCHIME.VAG;1",
    "\\SND\\LMSCRY.VAG;1",
    "\\SND\\LMSSCRM.VAG;1",
    "\\SND\\NSSDIE.VAG;1",
    "\\SND\\FLASH.VAG;1",
    "\\SND\\SPRTDESC.VAG;1",
    "\\SND\\TWINKLE1.VAG;1",
    "\\SND\\TWINKLE2.VAG;1",
    "\\SND\\TWINKLE3.VAG;1",
    "\\SND\\DESTINY1.VAG;1",
    "\\SND\\DESTINY2.VAG;1",
    "\\SND\\DESTINY3.VAG;1",
    "\\SND\\SHARUR.VAG;1",
    "\\SND\\FUSE.VAG;1",
    "\\SND\\LIGHTNG.VAG;1",
    "\\SND\\CLMNRMBL.VAG;1",
    "\\SND\\ROAR.VAG;1",
    "\\SND\\SNARE.VAG;1",
    "\\SND\\ENLSPEK.VAG;1",
    "\\SND\\LGHTBEAM.VAG;1",
    "\\SND\\ATOMIC.VAG;1",
};

/* Which bank(s) each effect belongs to — a MASK of SoundBank bits, so an effect
   can be in more than one and is then loaded once into each (see sound.h).
   SND_RESIDENT is 0, i.e. "no bank": those effects are allocated OUTSIDE the
   shared region and are never evicted, which is a real third case rather than a
   fourth flag.

   Read sound.h before adding to this list — banking an effect a room actually
   uses makes it silently disappear in that room, and the check that matters is
   world.c's placement block plus main.c's sound_bank_select mapping, not
   intuition. Zero, and so the default for anything omitted here, is
   SND_RESIDENT: see the note on SoundBank. */
#define SND_RESIDENT 0

static const uint16_t sfx_bank[SFX_COUNT] = {   /* eleven banks: 16 bits */
    [SFX_SWING]      = SND_RESIDENT,   /* the boss's foot-slash windup uses it */
    [SFX_HURT]       = SND_RESIDENT,
    [SFX_PICKUP]     = SND_RESIDENT,
    [SFX_SMASH]      = SND_RESIDENT,   /* the boss's shockwave hit / parry     */
    /* ...and both dog clips in the CATACOMBS bank too, for the Kennels' eight
       caged dogs (src/kennels_puzzle.c). 31.6 KB between them, and it makes
       CATACOMBS the largest bank: 193,536 -> 225,152, so `spare` falls 19,952
       -> 12,080 (py tools/spu_budget.py). The next Catacombs clip comes out of
       that 12 KB directly. */
    [SFX_DOGBARK]    = SND_BANK_HOUSE | SND_BANK_CATACOMBS | SND_BANK_KENNELS,
    [SFX_AXEHIT]     = SND_RESIDENT,
    /* Re-cut from 22050 Hz to the 11025 house standard (20.1 KB -> 9.8 KB) to
       pay for SFX_RUMBLE's house copy below. Nothing times off its length. */
    [SFX_DOGDIE]     = SND_BANK_HOUSE | SND_BANK_CATACOMBS | SND_BANK_KENNELS,
    [SFX_UNLOCK]     = SND_RESIDENT,
    [SFX_DOOR]       = SND_RESIDENT,   /* plays on the way OUT of the courtyard,
                                          while the BOSS bank is still in       */
    [SFX_ZOMBIE]     = SND_BANK_HOUSE,
    [SFX_ZOMBIEDIE]  = SND_BANK_HOUSE,
    [SFX_DIE]        = SND_RESIDENT,
    [SFX_GR_SHOT]    = SND_RESIDENT,
    [SFX_GR_RELOAD]  = SND_RESIDENT,
    /* Both also in GARDEN: the Rafflesia borrows the writhe for its idle loop
       and the tentacle's death cry for its own (rafflesia.c). One copy per
       bank — 15.4 KB and 23.1 KB again in the garden's roomy 101 KB spare. */
    [SFX_TNTCL_WRTH] = SND_BANK_HOUSE | SND_BANK_GARDEN,
    /* ...and the DEATH CRY is in ASAG'S bank as well, for the same reason the
       Rafflesia borrows it: a boil bursting is an organ dying, and this is the
       wet pop the game already uses for one. SND_BANK_ASAG is the only bank
       that arena ever loads, so without the third tag sound_play() would return
       silently in the one room the fight happens in — the trap sound.h's bank
       note opens with. It is 11,840 bytes and takes asag to 170,240, still
       20 KB under BOSS, which is the bank that sizes `spare`; `spare` does not
       move. (tools/ADDING_A_SOUND.txt STEP 3, re-run with this added.)

       ...and in the CATACOMBS bank, a fourth copy, as the MAGGOT's death cry
       (src/maggot.c). It takes catacombs 176,960 -> 188,800, still 1.5 KB
       under BOSS's 190,336, so `spare` stays 46,896 — but it is now within a
       whisker of being the largest bank, and the next Catacombs clip of any
       size WILL move `spare`.

       ...and in the UNDERWORLD bank, a fifth copy, as the AHRIMAN's death cry
       (src/ahriman.c) - a borrowed stand-in until it has a clip of its own. It
       takes underworld 68,352 -> 80,192, nowhere near HOUSE's 217,280, which
       sizes `spare` now; `spare` stays 12,080 (tools/spu_budget.py, run with
       SFX_TNTCL_DIE:UNDERWORLD before the tag went in). It plays on pool voice
       7 alongside SFX_NSS_DIE; the two cut each other only if a Nessie and an
       Ahriman die within 2.6 s of each other in Lava U, which is a clipped cry,
       not a lost one. */
    [SFX_TNTCL_DIE]  = SND_BANK_HOUSE | SND_BANK_GARDEN | SND_BANK_ASAG |
                       SND_BANK_CATACOMBS | SND_BANK_UNDERWORLD,
    [SFX_STEP1]      = SND_RESIDENT,   /* the player walks in every room        */
    [SFX_STEP2]      = SND_RESIDENT,
    [SFX_SLAM]       = SND_RESIDENT,   /* the boss launching a shockwave        */
    /* THREE banks. The spider's scuttle in the house, the Rafflesia's bite in
       the garden, and the CRAWLER's scuttle in the Catacombs (src/crawler.c).
       A third 11.4 KB copy into a bank that had ~150 KB spare, and it is why
       the crawler needed TWO new clips and not three: reusing this one is
       deliberate, not an oversight. */
    [SFX_SPDR_WLK]   = SND_BANK_HOUSE | SND_BANK_GARDEN | SND_BANK_CATACOMBS,
    [SFX_SPIT]       = SND_BANK_HOUSE,
    /* HOUSE for the piano room's sinking bookcase and the chain room's winch;
       CATACOMBS for the Incinerator's button, which grinds twice on every press
       (src/incinerator.c). Nothing was re-cut for the second bank the way
       SFX_MCHNE_GH was for the garden's — that clip exists because the garden
       bank was the one with no room in it. THIS bank has room: it is 91 KB
       against a 231 KB largest, so the 17.3 KB second copy does not move
       `spare` at all (tools/ADDING_A_SOUND.txt STEP 3 — `spare` is the region
       less the LARGEST bank, and CATACOMBS is nowhere near it). */
    [SFX_MCHNE]      = SND_BANK_HOUSE | SND_BANK_CATACOMBS |
                       SND_BANK_KENNELS,   /* the Kennels' cell gates */
    /* >>> THESE THREE WERE SND_RESIDENT AND DID NOT NEED TO BE. <<< They fire
       mid-fight and a bank swap is a CD read, so residency looked like the only
       way to guarantee they were loaded. It was not: they are played by
       src/rabisu.c and src/rabisu_boss.c alone, world.c places a Rabisu in the
       Garden Courtyard alone, and the BOSS bank is in for the whole of that
       room. The bank was already making the guarantee the residency was paying
       for — 47 KB of permanent SPU RAM, charged twice over (see sound.h). */
    /* (It then gained a copy in the UNDERWORLD bank for NESSIE, src/nessie.h,
       whose spit is this same clip.)
       >>> AND THEN FIREBALL WENT BACK TO RESIDENT, FOR A REASON THE ABOVE
       DOES NOT COVER (Nov 2026). <<< SHARUR's blade of light (src/sharur.c)
       plays it on the throw, and Sharur can be in hand in ANY room, so no set
       of banks can promise it. Resident costs what a copy in every bank
       would, and drops the two banked copies. The Rabisu and Nessie get it
       from here too. Paid for by the tail trims noted at SFX_SHARUR. */
    [SFX_FIREBALL]   = SND_RESIDENT,
    [SFX_BOOM]       = SND_BANK_BOSS,
    /* >>> BOTH BOSSES BLOW UP, SO EXPLODE IS IN BOTH BANKS. <<< Asag's death
       is the Rabisu's death — red glow, shaking, light pouring out of the body,
       and this clip under all of it — and SND_BANK_ASAG is the ONLY bank loaded
       in that arena, so a BOSS-only tag would have played the whole sequence in
       silence. That is the failure mode at the head of this table: sound_play()
       on an evicted clip returns without a sound and without a complaint.

       IT IS FREE, and the STEP 3 arithmetic is re-run and recorded in
       tools/ADDING_A_SOUND.txt: asag goes 54,016 -> 87,872 and BOSS at 190,336
       still sets `spare` at 46,896, because `spare` is the region less the
       LARGEST bank. Asag's bank has about 100 KB of headroom before it becomes
       that bank and starts costing something.

       AND IT DOES NOT MOVE THE ARENA'S HEAP PEAK EITHER, which is the
       constraint that actually binds down there. sound_bank_select's read grows
       from a 55,296-byte malloc to an 88,064-byte one, and it is FREED before
       main.c loads the boss model - main.c sequences the frees before the bank
       swap and the loads after it, deliberately - so the door's peak is still
       the 100,352-byte model read and not the sum. See PART 6 of
       tools/ADDING_THE_ASAG_FIGHT.txt, which is where that sequencing is
       defended and where it cost a crash to find. */
    [SFX_EXPLODE]    = SND_BANK_BOSS | SND_BANK_ASAG |
                       SND_BANK_LAMASHTU |  /* ...and Lamashtu's death */
                       SND_BANK_ANZU |      /* ...and the Anzu's */
                       SND_BANK_SEAL,       /* ...and the Seal's blasts */
    /* ...and THE SEAL's lines lighting (src/seal.c), in that room's own bank:
       70 KB did not fit Lamashtu's. And the Anzu Enlightened's death, whose
       arena has a bank to itself for the same reason. */
    [SFX_EMERGE]     = SND_BANK_BOSS | SND_BANK_SEAL | SND_BANK_ANZU_SKY,
    /* THE DEMON SPEAKS IN BOTH BOSS ROOMS, so it is in both banks — the same
       two-copies answer SFX_GATE and SFX_RUMBLE below already take. Asag's
       opening puts one line of it over each of its two subtitles, exactly as
       the Rabisu's reveal does, and SND_BANK_ASAG is the ONLY bank loaded in
       that arena: a BOSS-only tag would have left the speech silently mute
       there, which is the failure mode at the head of this table.

       IT IS FREE. The arena's bank was EMPTY, so this is the whole of it —
       54,016 bytes against a 237,232-byte region, and BOSS at 190,336 still
       sets `spare` at 46,896. The STEP 3 arithmetic is re-run and recorded in
       tools/ADDING_A_SOUND.txt.

       AND IT DOES NOT MOVE THE ARENA'S HEAP PEAK, which is the constraint that
       actually binds down there (tools/ADDING_THE_ASAG_FIGHT.txt PART 6).
       sound_bank_select's read is a 55,296-byte malloc that is freed before
       main.c loads the boss model, and main.c sequences the two deliberately,
       so the door's peak is still the 108,544-byte model read and not the sum. */
    [SFX_DMNSPEAK]   = SND_BANK_BOSS | SND_BANK_ASAG |
                       SND_BANK_LAMASHTU |  /* ...and Lamashtu's opening */
                       SND_BANK_ANZU,       /* ...and the Anzu's          */
    [SFX_RBS_SWING]  = SND_RESIDENT,   /* aliases a resident, so: resident      */
    [SFX_NINURTA]    = SND_BANK_INTRO, /* title screen only; see sound.h        */
    [SFX_CURSOR]     = SND_RESIDENT,   /* the menus open under every bank there */
    [SFX_SELECT]     = SND_RESIDENT,   /* is — title, rooms, courtyard — so all */
    [SFX_BACK]       = SND_RESIDENT,   /* three must be. See sound.h.           */
    /* The garden gate, in BOTH garden-side banks: it plays on the way out of
       the Garden Courtyard (boss bank) and out of Fountain Square and the
       Outside Catacombs (garden bank). It fits in neither the resident headroom
       nor the house bank — 17.9 KB against 6.6 KB spare in each — so two copies
       is what it takes. Full reasoning in sound.h.
       ...AND A THIRD, IN THE UNDERWORLD: DOOR_PANEL_GATE plays it on the way
       out of Lightnings Edge through its south gate, back to Ribcage. A
       banked clip missing from the chapter's mask would play SILENCE. */
    [SFX_GATE]       = SND_BANK_BOSS | SND_BANK_GARDEN | SND_BANK_UNDERWORLD,
    /* GARDEN for the Rafflesia's spore puff; CATACOMBS because the Incinerator
       vents with it at the end of its cycle (src/incinerator.c). Borrowed
       rather than re-cut - it is 0.80 s of pressurised hiss and costs 4800
       bytes in a bank with 135 KB of headroom under the largest.

       >>> AND IT NOW SHARES VOICE 13 WITH SFX_GLUG INSIDE ONE BANK. <<< Read
       the glug's note in sfx_channel() below before moving either: the reason
       it was allowed onto 13 was that every other claimant was banked OUT down
       here, and this bit is what makes that no longer strictly true. It is
       still safe, and the note below says on what grounds. */
    [SFX_GAS]        = SND_BANK_GARDEN | SND_BANK_CATACOMBS,
    [SFX_PULL]       = SND_BANK_GARDEN |     /* ...and its grab (fireball reversed) */
                       SND_BANK_UNDERWORLD,  /* ...and Nessie's wind-up, the breath
                                                in before her spit (nessie.h) */
    /* The Mushroom Head's scream. GARDEN only — it is 12.3 KB and the house
       bank, which is the largest and so sets `spare`, has 6.6 KB free. The
       garden bank runs to 105 KB of the region's 185, so this is free there.
       Placing a mushroom in a house room would leave it mute. */
    [SFX_HISS]       = SND_BANK_GARDEN,
    /* The Living Statue's teleport/death grind, 13.0 KB — and Hadad's, which is
       what put it in BOTH banks. He was GARDEN-only while he was only ever on
       the Rear Gate's plinth; once he could also be placed in the West Corridor,
       Reception and the Library (all HOUSE), a GARDEN-only tag would have left
       his arrival and death cue silently mute in exactly those rooms.
       >>> IT DID NOT FIT UNTIL dogdie WAS RE-CUT. <<< House is the largest bank
       and so sets `spare`, which was 6.6 KB against this clip's 13.0. dogdie was
       at 22050 Hz — off the 11025 house standard, with no reason recorded — and
       re-converting it to 11025 freed 9.8 KB, which pays for this copy and
       leaves 3.3 KB. House 178 KB -> 182 KB, garden unmoved at 127 KB, both
       inside the region's 185. Re-run the STEP 3 arithmetic in
       tools/ADDING_A_SOUND.txt before spending the rest.

       >>> AND ASAG'S BOULDERS MADE IT A THREE-BANK CLIP. <<< The two rocks that
       fall after his slam land on stone, and this is already the sound of that;
       SND_BANK_ASAG is the only bank his arena loads, so a third copy is what it
       takes. 13.4 KB into a bank with ~100 KB spare, and that bank is not the
       largest, so it cost nothing. Note the four ALIASES below are deliberately
       NOT tagged ASAG: they exist for the quake, which only runs in two HOUSE
       rooms, and tagging them would key four more voices off on every arena bank
       swap for no gain. */
    /* ...and UNDERWORLD: Sharur's Tablet rumbles on its fourth and fifth
       blows (src/sharur_tablet.c). Free there: the chapter's bank is the
       smallest in the region (84 KB of 237 KB), so `spare` does not move, and
       voice 9 has no other claimant down here (sound.h's Ahriman audit). */
    [SFX_RUMBLE]     = SND_BANK_HOUSE | SND_BANK_GARDEN | SND_BANK_ASAG |
                       SND_BANK_UNDERWORLD,
    /* The Rear Gate grinders' travel, 10.9 KB. GARDEN only, and unlike HISS and
       RUMBLE above it could not have been resident even if the headroom were
       there: a resident clip is charged twice, pushing bank_base up by its own
       size AND shrinking the region, which puts the 178 KB house bank 4.3 KB
       over. Garden goes 119 KB -> 130 KB of the region's 185. */
    [SFX_GRIND]      = SND_BANK_GARDEN,
    /* The four extra rumble voices. Aliases, so they cost no SPU bytes — but
       unlike SFX_RBS_SWING they alias a BANKED clip, so they are tagged with the
       source's own banks rather than SND_RESIDENT. That is what makes load_bank
       key their voices off and mark them unloaded on a bank swap, which is
       exactly right: the sample under them is about to move or disappear. The
       re-copy at the bottom of load_bank then restores them (or leaves them
       unloaded, in a bank RUMBLE is not in). See sound.h. */
    [SFX_RUMBLE_2]   = SND_BANK_HOUSE | SND_BANK_GARDEN,
    [SFX_RUMBLE_3]   = SND_BANK_HOUSE | SND_BANK_GARDEN,
    /* ...and the fourth is the tablet's FIFTH blow, in the Underworld, so the
       shatter's rumble does not cut off the crack's still sounding on voice 9
       (a swing is 41 frames, the clip 127). Voice 15 has no Underworld
       claimant either: HISS is GARDEN and LMS_CRY is LAMASHTU. */
    [SFX_RUMBLE_4]   = SND_BANK_HOUSE | SND_BANK_GARDEN | SND_BANK_UNDERWORLD,
    [SFX_RUMBLE_5]   = SND_BANK_HOUSE | SND_BANK_GARDEN,
    /* The death scene's roar and its spirit, 21.3 KB and 27.7 KB. GARDEN only —
       the Rear Gate is the only room either can sound in, and both are far too
       big for the 3.3 KB of resident headroom. Full reasoning in sound.h. */
    [SFX_HAD_DIE]    = SND_BANK_GARDEN,
    /* ...and HOUSE as well, for ADAPA's spirit (src/adapa.c): his death in the
       Library or the Piano Room ends on Hadad's own rise, woosh and all, and
       both rooms are on the house bank. A second copy at 28,352 SPU bytes. */
    [SFX_WOOSH]      = SND_BANK_GARDEN | SND_BANK_HOUSE |
                       SND_BANK_KENNELS |  /* ...and GULA's spirit, src/gula_death.c */
                       SND_BANK_PLINTH,    /* ...and Destiny's Door's ceremony      */
    /* The Greenhouse vine curtain's grind: SFX_MCHNE re-cut for this bank,
       because the original is HOUSE-only and too big to copy here. See the
       block on SFX_MCHNE_GH in sound.h — it is what makes GARDEN the
       largest bank, so `spare` is now sized by this list. */
    [SFX_MCHNE_GH]   = SND_BANK_GARDEN,
    /* The Valve Puzzle's running water. GARDEN because all three rooms it plays
       in — Maze One, Fountain Square and the Rear Gate — are on that bank in
       main.c's sound_bank_select. It is HARDWARE-looped (see sound.h), so the
       eviction pass at the top of load_bank is what keeps it from reading the
       next bank's samples; valve_puzzle_area_sound() stops it properly on every
       room exit and does not rely on that. */
    [SFX_WATER]      = SND_BANK_GARDEN,
    /* ---- ASAG'S THREE. SND_BANK_ASAG, and there was never a choice ---------
       They play in the middle of his fight, a bank swap is a CD read and cannot
       happen inside a room, and SND_BANK_ASAG is the only bank that arena ever
       loads. So: here, or resident at the cost of permanent SPU RAM in all
       twenty-seven rooms. This is the rule the Rabisu's FIREBALL/BOOM/EXPLODE
       block above had to learn the expensive way.

       FREE, and the STEP 3 arithmetic is recorded in tools/ADDING_A_SOUND.txt:
       the asag bank goes 87,872 -> 158,400 of a 237,232-byte region, and BOSS at
       190,336 still sets `spare` at 46,896. ~32 KB left before this bank takes
       over as the largest and starts costing real headroom. */
    [SFX_VOMIT]      = SND_BANK_ASAG,
    [SFX_SLAM_ASAG]  = SND_BANK_ASAG |
                       SND_BANK_ANZU,   /* the Anzu's front paws landing */
    /* ...and UNDERWORLD for the GOLEM's beam (src/golem.c), which is Asag's
       laser by design. Free: the Underworld bank is the smallest in the region
       and stays well under the largest, so `spare` does not move (run
       tools/spu_budget.py). Voice 15: RUMBLE_4 (Sharur's Tablet's shatter) is
       its only other Underworld claimant, in a room with no Golem. */
    [SFX_LASER]      = SND_BANK_ASAG | SND_BANK_UNDERWORLD |
                       SND_BANK_ANZU,   /* ...and the Anzu Enraged's five */
    /* CHAPTER 3, and CHAPTER 4: Hell Hath No Fury stands an oil tank in
       its ruin, and the Underworld's bank is the only one loaded there.
       The second bit costs a second 4 KB copy in a bank that was nearly
       empty (tools/spu_budget.py: 4,160 of 237,232). */
    [SFX_GLUG]       = SND_BANK_CATACOMBS | SND_BANK_UNDERWORLD,
    [SFX_CTCMBDR]    = SND_BANK_CATACOMBS | SND_BANK_KENNELS |  /* leaving the Kennels */
                       SND_BANK_LAMASHTU |                     /* ...and the arena  */
                       SND_BANK_UNDERWORLD | /* Hell Hath No Fury's SW door: 11.4 KB,
                                                38,400 of 237,232 (spu_budget.py) */
                       SND_BANK_PLINTH,      /* Hero's Plinth's NE door, out */
    [SFX_CRWL_SCRM]  = SND_BANK_CATACOMBS,
    [SFX_CRWL_WHSP]  = SND_BANK_CATACOMBS,
    /* The Lumberer's two, CATACOMBS and nothing else: src/lumberer.c is their
       only caller and it only ever runs in the Tomb. 30.2 KB takes that bank to
       126,400 against a 190,336 ceiling, so they cost no other bank anything —
       see sound.h and tools/ADDING_A_SOUND.txt STEP 3. */
    [SFX_LMBR_MOAN]  = SND_BANK_CATACOMBS,
    [SFX_LMBR_YELL]  = SND_BANK_CATACOMBS,
    /* The crib's encounter loop, CATACOMBS and nothing else: src/crib.c is its
       only caller and a crib encounter only ever runs in a Chapter 3 room.
       36,864 B takes that bank to 163,264 against the 190,336 BOSS sets `spare`
       by, so it cost no other bank anything and `spare` stayed on 46,896 - see
       sound.h and tools/ADDING_A_SOUND.txt STEP 3. ~27 KB left in the chapter. */
    [SFX_CREEP]      = SND_BANK_CATACOMBS | SND_BANK_LAMASHTU,   /* + the arena */
    /* The maggots' buzz, CATACOMBS only: src/maggot.c is its only caller and
       its texture is Chapter-3-only too. 13,696 B takes the bank to 176,960
       against BOSS's 190,336, so `spare` stays on 46,896 - see sound.h.
       ~13 KB left in the chapter. */
    [SFX_BUZZ]       = SND_BANK_CATACOMBS,
    /* The arm switches' grind, CATACOMBS only: src/arm_puzzle.c is its only
       caller and The Head is a Chapter 3 room. See sound.h for its voice. */
    [SFX_STONE_SLIDE] = SND_BANK_CATACOMBS,
    /* Adapa's cry, HOUSE only: src/adapa.c is its only caller and he is only
       ever in the Library or the Piano Room. See sound.h for its voice. */
    [SFX_ADAPA]      = SND_BANK_HOUSE,
    /* Gula's howl, KENNELS only: src/gula.c and src/gula_death.c are its only
       callers and she is only ever in the Kennels. The bank exists for her -
       see SND_BANK_KENNELS in sound.h for what else had to come with her. */
    [SFX_HOWL]       = SND_BANK_KENNELS,
    /* Lamashtu's three, LAMASHTU only: the bank exists for them - see
       SND_BANK_LAMASHTU in sound.h for what else had to come with them. */
    [SFX_LMS_CHIME]  = SND_BANK_LAMASHTU,
    [SFX_LMS_CRY]    = SND_BANK_LAMASHTU,
    [SFX_LMS_SCREAM] = SND_BANK_LAMASHTU,
    /* Nessie's death, UNDERWORLD only: src/nessie.c is its one caller and she
       is only ever in Chapter 4. Pool voice - see sound.h. */
    [SFX_NSS_DIE]    = SND_BANK_UNDERWORLD,
    /* The Ahriman's flash, UNDERWORLD only: src/ahriman.c is its one caller
       and it is only ever placed in Chapter 4. 3.7 KB, and the Underworld bank
       is nowhere near the largest, so `spare` does not move
       (tools/spu_budget.py). */
    [SFX_AHR_FLASH]  = SND_BANK_UNDERWORLD,
    /* Destiny's Door's ceremony, PLINTH only: src/heros_plinth.c is the one
       caller. See sound.h for lengths and voices. */
    [SFX_SPIRIT_DESC] = SND_BANK_PLINTH,
    /* ...and ANZU_SKY: the Tablet of Destinies at the end of the game
       (src/anzu_boss3.c). */
    [SFX_TWINKLE1]   = SND_BANK_PLINTH | SND_BANK_ANZU_SKY,
    [SFX_TWINKLE2]   = SND_BANK_PLINTH | SND_BANK_ANZU_SKY,
    [SFX_TWINKLE3]   = SND_BANK_PLINTH | SND_BANK_ANZU_SKY,
    /* Destiny's Door's transition (src/door_anim.c, DOOR_PANEL_DESTINY),
       PLINTH only. A door sound's bank is the bank of the room being LEFT,
       and the door runs both ways between Hero's Plinth and the Chamber of
       Destiny - both of which main.c puts on SND_BANK_PLINTH - so one tag
       covers both directions, and sound_bank_select is a no-op across it
       (same bank), which is what lets DESTINY3 ring on through the load. */
    [SFX_DESTINY1]   = SND_BANK_PLINTH,
    [SFX_DESTINY2]   = SND_BANK_PLINTH,
    [SFX_DESTINY3]   = SND_BANK_PLINTH,
    /* Sharur's charge hum: in hand anywhere, so RESIDENT (see sound.h). */
    [SFX_SHARUR]     = SND_RESIDENT,
    /* The Lightning Tablet's scene: Lightnings Edge only (sound.h). */
    [SFX_FUSE]       = SND_BANK_UNDERWORLD,
    [SFX_LIGHTNING]  = SND_BANK_UNDERWORLD,
    /* The Anzu Enraged's: Caged Pillars only (sound.h). */
    [SFX_CLMN_RUMBLE] = SND_BANK_ANZU,
    [SFX_ROAR]       = SND_BANK_ANZU,
    /* The Anzu Enlightened's: the Sky only (sound.h). */
    [SFX_SNARE]      = SND_BANK_ANZU_SKY,
    [SFX_ENL_SPEECH] = SND_BANK_ANZU_SKY,
    [SFX_LIGHT_BEAM] = SND_BANK_ANZU_SKY,
    /* An Atomic Round: the gun goes everywhere, so RESIDENT (see sound.h). */
    [SFX_ATOMIC]     = SND_RESIDENT,
};

/* Which SPU voice a sound plays on. Short one-shot effects share a small pool
   (FIRST_VOICE + id%8). Anything long enough that a one-shot cutting it would
   be heard gets a voice of its own, clear of that pool:
     - the zombie groan, the tentacle writhe and the spider scuttle are
       continuous ambiences (the scuttle is HARDWARE-looped);
     - EMERGE (11 s), DMNSPEAK (8.6 s) and EXPLODE (5.4 s) are all far longer
       than the pool can protect: the footsteps and the weapon sounds share it
       and would chop them. EMERGE needs its own voice most of all, because
       unlike the other two it also plays DURING the fight, as the light beam's
       charge tell, where the player is free to swing and run over it;
     - BOOM gets one so the beam's detonations are cut only by the NEXT
       detonation, which is the intended read (see sound.h).
   FIREBALL stays in the pool deliberately: it is a 1.1 s one-shot, and the
   only other id in its slot (DOGDIE) is banked out wherever a Rabisu is.
   (Since Sharur throws it too, it CAN now meet a dog's death on voice 7 in
   the house or the Kennels; two 1 s one-shots, one cutting the other, which
   was judged not worth a voice.) */
static int sfx_channel(SfxID id) {
    if (id == SFX_ZOMBIE)      return 16;
    if (id == SFX_TNTCL_WRTH)  return 17;   /* continuous loop; own voice too */
    if (id == SFX_SPDR_WLK)    return 18;   /* ditto: the spider scuttle loop  */
    if (id == SFX_EMERGE)      return 19;
    if (id == SFX_DMNSPEAK)    return 20;
    if (id == SFX_EXPLODE)     return 21;
    if (id == SFX_BOOM)        return 22;
    if (id == SFX_RBS_SWING)   return 23;   /* clear of SFX_SWING's pool slot */
    if (id == SFX_NINURTA)     return 9;    /* 4.8 s, and the intro's only sound */
    /* The Rafflesia's spore puff, off the pool on purpose. Its pool slot would
       be FIRST_VOICE + (33 % 8) = 2, shared with SFX_HURT — and the one moment
       the puff matters most is the frame a cloud lands on a player already
       standing in range, which fires HURT in the same frame and would cut it. */
    if (id == SFX_GAS)         return 13;
    /* The grab, likewise off the pool. It fires on the frame a flower seizes
       the player, which is a busy one — the haul starts, the player is very
       likely already gassed and taking damage — and its pool slot would be
       shared with PICKUP and SLAM. It is the cue that tells you what just
       happened to you, so nothing may cut it. */
    if (id == SFX_PULL)        return 14;
    /* The Mushroom Head's scream, off the pool for the same reason: it is 2 s
       long and it is a TELL — the leap comes out of the end of it, and a player
       who cannot hear it finish cannot read the wind-up. Its pool slot would be
       FIRST_VOICE + (35 % 8) = 4, shared with SFX_SMASH and SFX_DIE, and the
       scream is followed within the second by a lunge that may well kill. 15 is
       the last of the free 13..15 block. */
    if (id == SFX_HISS)        return 15;
    /* The Living Statue's grind, 2.12 s, and the ONLY cue that it has moved —
       the player is meant to hear it appear behind them. Its pool slot would be
       FIRST_VOICE + (36 % 8) = 5, shared with SFX_GR_SHOT, which is resident and
       which the player is free to fire while running away; a gunshot cutting the
       teleport cue would delete the enemy's only tell.
       Voices 13..15 are spoken for, so it SHARES voice 9 with SFX_NINURTA. That
       still costs nothing now the clip is in the HOUSE bank as well as GARDEN:
       NINURTA is SND_BANK_INTRO, which main.c selects on the TITLE SCREEN and
       nowhere else, while HOUSE, GARDEN and BOSS are the three a room can ask
       for. INTRO is never loaded alongside any of them, so the intro line and
       this grind can never sound in the same place whatever bank a room is on.
       Widening the mask again is the thing to re-check here — a second GARDEN
       or HOUSE clip landing on voice 9 would cut this one. */
    if (id == SFX_RUMBLE)      return 9;
    /* The quake's four extra rumble voices, borrowed from sounds that cannot be
       in a HOUSE room: GAS, PULL and HISS are the garden's flower and mushroom,
       EMERGE is the boss's. The quake only ever runs in the Attic Exit and the
       East Hall, both HOUSE rooms, so those four are idle every time it does.
       Full reasoning on SFX_RUMBLE_2 in sound.h — and read it before playing a
       rumble anywhere else. */
    if (id == SFX_RUMBLE_2)    return 13;   /* SFX_GAS's    (GARDEN) */
    if (id == SFX_RUMBLE_3)    return 14;   /* SFX_PULL's   (GARDEN) */
    if (id == SFX_RUMBLE_4)    return 15;   /* SFX_HISS's   (GARDEN) */
    if (id == SFX_RUMBLE_5)    return 19;   /* SFX_EMERGE's (BOSS)   */
    /* The grinders' travel. Off the pool because it runs 1.76 s and is played
       three times WITHOUT a gap — the sequence is 5.3 s long and the player is
       free to walk, shoot and reload right through it. Its pool slot would be
       FIRST_VOICE + (37 % 8) = 6, shared with SFX_AXEHIT and SFX_GR_RELOAD, and
       a reload is exactly the sort of thing a player does while watching a door
       close. VOICE 0, which FIRST_VOICE = 1 has always left out of the pool and
       which nothing else in the game has ever claimed; 13..15 are spoken for by
       the flower and the mushroom, and 9 is shared by the intro line and the
       Living Statue — and the statue is GARDEN too, so it could sound in this
       very room the day one is placed here. */
    if (id == SFX_GRIND)       return 0;
    /* SHARUR'S CHARGE HUM shares voice 0 with the grind, and it is the
       least-bad voice in the game, not a free one: NO voice is unclaimed.
       The hum is resident and wanted in every room, so a voice is only as
       good as its rarest claimant, and GRIND (GARDEN, the grinders' 5.3 s
       sequence in one room) is the rarest. 10..12 looked free - they are
       the menu blips - but graveolver.c and weapon.c play those mid-game.
       Not poisoned: sharur.vag's loop flag is on its last block (695 of
       696), and sharur.c re-keys it from C rather than looping it in
       hardware, so it must stay that way (STEP 6 of tools/ADDING_A_SOUND). */
    if (id == SFX_SHARUR)      return 0;    /* SFX_GRIND's (GARDEN)   one-shot */
    /* The death scene's two clips, both off the pool: they are 3.45 s and
       4.49 s, they are the whole soundtrack of the moment, and nothing may cut
       either. Their pool slots would be FIRST_VOICE + (42 % 8) = 3 and
       (43 % 8) = 4 — SFX_SMASH and SFX_DIE among others — and the grinders'
       three-play travel is running under both of them.
       >>> BORROWED VOICES, LEGAL FOR THE REASON SFX_RUMBLE_2's ARE. <<< 20 is
       SFX_DMNSPEAK's and 22 is SFX_BOOM's; both are guaranteed idle in a GARDEN
       room. (BOOM was resident-but-boss-only when this was written, which was a
       weaker guarantee than the one it now has.) DMNSPEAK is BOSS *and ASAG*
       bank as of Asag's opening, and the guarantee survives that: what this
       borrowing needs is only that DMNSPEAK cannot be loaded in the rooms
       SFX_HAD_DIE plays in, and Hadad is not placeable in a sealed arena
       reached by a one-way drop. Voices 13..15 and 9 are NOT available
       here the way they are to the quake: those belong to the flower, the
       mushroom and the Living Statue, all three of which are garden-bank
       monsters and any of which may one day be placed in this very corridor. */
    if (id == SFX_HAD_DIE)     return 20;   /* SFX_DMNSPEAK's (BOSS)          */
    if (id == SFX_WOOSH)       return 22;   /* SFX_BOOM's (BOSS bank)           */
    /* The menu blips, one voice each out of the free 10..15. They are short
       enough for the pool, but a menu is the one place the player fires sounds
       back to back at speed, and in the pool a cursor run would cut the confirm
       that ends it (BACK, at 1.23 s, would be cut by almost anything). Off the
       pool they also stay clear of the footsteps and the weapon sounds, which
       keep playing under the pause menu's frozen room. */
    /* THE RUNNING WATER, and it needs a voice NOTHING ELSE CAN TOUCH. It is
       hardware-looped and stays keyed on for as long as the player is in one of
       its three rooms, so any other effect sharing its voice would not merely
       cut it — it would end the loop for good and the drain would go silent
       until the next room change. The pool is therefore out on principle, not
       on length.
       19 is SFX_EMERGE's, and borrowing it is legal for the reason SFX_HAD_DIE
       borrows SFX_DMNSPEAK's: EMERGE is BOSS-bank, fired only by the Rabisu
       (src/rabisu.c and src/rabisu_boss.c), and the boss bank is loaded in the
       Garden Courtyard alone — a room the water never plays in. Voices 13..15
       and 9 are NOT available here, for the same reason they are not available
       to the Hadad's death: they belong to garden-bank monsters that may be
       placed in any of these three rooms. */
    if (id == SFX_WATER)       return 19;   /* SFX_EMERGE's (BOSS-bank only)  */
    /* ---- ASAG'S THREE ATTACKS, ALL OFF THE POOL ---------------------------
       Every one of them is over two seconds and every one of them is the sound
       of an attack the player is meant to be DODGING — which means running,
       which means footsteps, which means the pool would chop all three. That is
       the classic bug at the foot of STEP 6 in tools/ADDING_A_SOUND.txt wearing
       its worst possible hat: the laser is 4.44 s and its raw pool slot is
       FIRST_VOICE + (48 % 8) = 1, which is SFX_STEP1's and SFX_SWING's, so it
       would be cut several times a second for the whole sweep.

       >>> THEY BORROW THE FLOWER'S, THE FLOWER'S GRAB AND THE MUSHROOM'S, which
       is legal for the reason SFX_HAD_DIE and SFX_WOOSH borrow theirs. <<<
       Voices 13, 14 and 15 belong to SFX_GAS, SFX_PULL and SFX_HISS, all three
       SND_BANK_GARDEN and none of them loaded in SND_BANK_ASAG. The arena is
       reached only by a one-way drop (src/asag_arena.h), so no monster of any
       kind can be placed down there to key one on, and the quake — the other
       claimant on 13..15, through SFX_RUMBLE_2/3/4 — only ever runs in the
       Attic Exit and the East Hall, both HOUSE rooms.

       >>> AND THEY MUST NOT BORROW 17, 18 OR 19, WHICH IS THE TRAP THIS FIGHT
       FOUND. <<< They were on 16, 17 and 18 first — the three looped ambiences —
       and the laser was SILENT and the vomit played only part of itself, while
       the slam on 16 was perfect. The cause is the ADPCM REPEAT ADDRESS:

         A hardware-looped sample carries the loop-start flag (0x04) on its
         FIRST block, and the SPU latches that block's address into the voice's
         repeat-address register as it decodes it. A one-shot carries 0x04 only
         on its LAST block, so it never moves that register at all.

         sound_play() below writes SPU_CH_ADDR — the START address — and nothing
         anywhere writes the repeat address. PSn00bSDK does not even define the
         register (0x1F801C0E); hwregs_c.h stops at ADSR_VOL. So a voice that
         has ever played a hardware-looped sample keeps that sample's repeat
         address FOREVER, and the next one-shot on it runs off into whatever the
         current bank has laid down at that address.

         tntcl_wrth_2.vag, spdr_wlk.vag and water.vag are the three clips in the
         game with 0x04 on block 0. Their voices are 17, 18 and 19. Those three
         are POISONED for borrowing; 16 is not, because SFX_ZOMBIE's groan is
         retriggered in C (zombie.c) rather than looped in hardware, so its flags
         sit on the last block like any one-shot's.

       A CHEAPER FIX EXISTS AND WAS NOT TAKEN: writing repeat = start at key-on
       in sound_play() would immunise every voice at once, and it is correct for
       hardware loops too, since their loop start IS block 0. It was left alone
       because sound_play() is on the path of every sound in the game and this
       needed three lines instead. Worth revisiting if a fourth voice runs out. */
    if (id == SFX_VOMIT)       return 13;   /* SFX_GAS's  (GARDEN)  one-shot   */
    if (id == SFX_SLAM_ASAG)   return 14;   /* SFX_PULL's (GARDEN)  one-shot   */
    if (id == SFX_LASER)       return 15;   /* SFX_HISS's (GARDEN)  one-shot   */
    /* ---- THE OIL DISPENSER, AND THE ONE SHORT CLIP THAT IS STILL OFF THE POOL
       Its raw pool slot would be FIRST_VOICE + (49 % 8) = 2, which is
       SFX_STEP2's — and STEP 6's classic bug is footsteps chopping a pool clip.
       At 0.65 s the glug is well under the "over 2 s" bar that rule is written
       around, so this is a judgement rather than the rule firing: the press that
       plays it is made STANDING STILL at the dispenser, and the very next thing
       the player does is walk away, which lands a footstep inside 20-odd frames
       and cuts the pour in half. Every time, in the one place it plays.

       SO IT BORROWS 13, A FOURTH CLAIMANT on the voice Asag's vomit already
       shares with the Rafflesia's spore puff, and it is legal on the same
       eviction argument: all three of the others are BANKED — SFX_GAS is
       GARDEN, SFX_RUMBLE_2 is HOUSE|GARDEN, SFX_VOMIT is ASAG — and none of
       those banks can be in while SND_BANK_CATACOMBS is, because the catacomb
       mouth is a one-way door. None of them is resident, so none of them can
       sound down here at all.

       AND 13 IS NOT ONE OF THE POISONED THREE. Checked rather than assumed:
       gas.vag carries its loop flag on block 299 of 300, i.e. it is an ordinary
       one-shot and has never moved that voice's repeat address.

       >>> THE EVICTION ARGUMENT NO LONGER COVERS SFX_GAS, AND THAT IS DELIBERATE.
       <<< The Incinerator vents with the spore puff, so SFX_GAS carries
       SND_BANK_CATACOMBS as well as SND_BANK_GARDEN and the two clips are now
       loaded together, on one voice, for the first time. What keeps it sound is
       not the bank any more but the MAP: the glug is the oil dispenser's pour in
       the Catacombs Entry and the puff is the Incinerator's vent two rooms on,
       each fired by a button press the player makes standing at that prop. There
       is no position in the game from which both can be started, and neither
       outlives the transition between them (0.65 s and 0.80 s against a door
       animation several times longer).

       SO THE RULE FOR A THIRD CATACOMBS CLAIMANT ON 13 IS A ROOM TEST, NOT A
       BANK TEST: it may share only if no room can fire it and one of these two.
       Anything that can sound in the Catacombs Entry or the Incinerator Room
       needs a different voice, and every voice 0..23 is already spoken for -
       so it would mean taking one off the pool, the way these two were. */
    if (id == SFX_GLUG)        return 13;   /* shares with SFX_GAS: see above  */
    /* ---- THE CATACOMB DOOR, AND IT IS OFF THE POOL ON THE RULE, NOT ON A
       JUDGEMENT. At 5.43 s it is the second longest clip in the game after
       DMNSPEAK, which is exactly what STEP 6 of tools/ADDING_A_SOUND.txt means
       by "LONG, and something in the pool can fire over it". Its raw pool slot
       would be FIRST_VOICE + (50 % 8) = 3, shared with SFX_PICKUP, SFX_ZOMBIEDIE
       and SFX_SLAM - and SFX_PICKUP is resident, so the first thing the player
       picked up on the far side of the door would chop the door shutting behind
       them. Every time, since this clip runs a second and a half past the
       transition on purpose.

       SO IT BORROWS 14, SFX_PULL's, a fourth claimant on the voice Asag's head
       slam and the quake's third rumble already share, and it is legal on the
       eviction argument the glug spells out one line above: all three of the
       others are BANKED - SFX_PULL is GARDEN, SFX_RUMBLE_3 is HOUSE|GARDEN,
       SFX_SLAM_ASAG is ASAG - and none of those banks can be in while
       SND_BANK_CATACOMBS is, because the catacomb mouth is a one-way door. None
       of them is resident, so none of them can sound down here at all.

       AND 14 IS NOT ONE OF THE POISONED THREE. Checked rather than assumed, with
       the script in STEP 6: ctcmbdr.vag carries its loop flag on block 2138 of
       2139, i.e. it is an ordinary one-shot and will not move that voice's
       repeat address either.

       >>> SINCE NESSIE, THE EVICTION ARGUMENT NO LONGER COVERS THE UNDERWORLD.
       <<< SFX_PULL is UNDERWORLD too now (her wind-up), and so is this door, so
       both are loaded in Chapter 4 at once. They still cannot cut each other,
       on a ROOM argument instead: the door plays only on the way OUT of Hell
       Hath No Fury, and the only Nessie is in Sharur's Trial, whose own way out
       is the wooden door (SFX_DOOR). A Nessie placed in Hell Hath No Fury
       would break that — give one of the two its own voice first. */
    if (id == SFX_CTCMBDR)     return 14;   /* SFX_PULL's (GARDEN)  one-shot   */
    /* ---- THE CRAWLER'S TWO CLIPS, AND THE CHAPTER HAS RUN OUT OF 13 AND 14.
       Both of the voices this chapter has been borrowing are now spoken for by
       SND_BANK_CATACOMBS effects of its own - the glug on 13, the door on 14 -
       so the eviction argument those two lean on no longer covers a third
       catacombs clip. A crawler waking while the player pours oil, or screaming
       over the door closing behind them, are both ordinary moments.

       SO THEY TAKE 15 AND 9, on the same argument one voice further out:
         15  SFX_HISS (GARDEN) and SFX_LASER (ASAG)
          9  SFX_NINURTA (INTRO) and SFX_GRIND (GARDEN|HOUSE)
       Not one of those four is resident, and none of GARDEN, ASAG, INTRO or
       HOUSE can be loaded while SND_BANK_CATACOMBS is, so none of them can
       sound down here at all.

       AND THE POOL WAS NOT AN OPTION FOR EITHER. The scream's raw slot would be
       FIRST_VOICE + (51 % 8) = 4 and the whisper's FIRST_VOICE + (52 % 8) = 5,
       and 5 is SFX_GR_SHOT's - resident, and fired as fast as the player can
       pull the trigger. The whisper is an idle crawler's ONLY tell, which is the
       Living Statue's grind argument above almost word for word.

       NEITHER 15 NOR 9 IS POISONED. Checked with STEP 6's script rather than
       assumed: hiss.vag carries its loop flag on block 787 of 788, grind.vag on
       695 of 696 and ninurta.vag on 1377 of 1378 - all ordinary one-shots, so
       none of them has ever moved either voice's repeat address. The two new
       clips are one-shots on the same test (748/749 and 717/718), so they do
       not poison these voices for anyone borrowing them later either. */
    if (id == SFX_CRWL_SCRM)   return 15;   /* SFX_HISS's    (GARDEN) one-shot */
    if (id == SFX_CRWL_WHSP)   return  9;   /* SFX_NINURTA's (INTRO)  one-shot */
    /* ---- THE LUMBERER'S TWO, AND THE CHAPTER HAS NOW RUN OUT OF 13, 14, 15
       AND 9 AS WELL. The glug has 13, the door 14, the crawler's scream 15 and
       its whisper 9 — all four SND_BANK_CATACOMBS, so the eviction argument
       those borrowings rest on no longer covers a fifth catacombs clip. A
       lumberer moaning over a door closing, or yelling while a crawler screams,
       are both ordinary moments in this chapter.

       SO THEY GO FURTHER OUT, TO 16 AND 21, on exactly the same argument one
       more voice along:
         16  SFX_ZOMBIE  (HOUSE)
         21  SFX_EXPLODE (BOSS | ASAG)
       Neither is resident, and none of HOUSE, BOSS or ASAG can be loaded while
       SND_BANK_CATACOMBS is — the catacomb mouth is a one-way door — so neither
       can sound down here at all.

       AND THE POOL WAS NOT AN OPTION FOR EITHER. The moan is 2.96 s and is
       re-triggered for as long as the body walks, which is most of the fight;
       its raw slot would be FIRST_VOICE + (53 % 8) = 6, shared with SFX_AXEHIT
       — so every axe swing the player lands would chop the moan of the thing
       they are swinging at. The yell is 1.82 s on slot (54 % 8) = 7, shared
       with SFX_UNLOCK and SFX_DIE, and it is the sound of an attack the player
       is meant to be DODGING: STEP 6's classic bug, and the player's own
       footsteps are on voices 1 and 2 either way.

       NEITHER 16 NOR 21 IS POISONED, checked with STEP 6's script rather than
       assumed: zombie_2.vag carries its loop flag on block 1181 of 1182 and
       explode.vag on 2115 of 2116 — ordinary one-shots, so neither has ever
       moved those voices' repeat addresses. The two new clips are one-shots on
       the same test (1164/1165 and 716/717), so they do not poison 16 or 21 for
       anyone borrowing them later either.

       >>> AND THE MOAN MUST STAY A C-SIDE RETRIGGER. <<< It is voice 16's whole
       reason for being borrowable: SFX_ZOMBIE is "looped ambience" that is in
       fact re-keyed from zombie.c on an interval, which is why 16 escaped the
       poisoning that took 17, 18 and 19. Giving this clip a hardware loop
       instead would put 0x04 on its block 0 and poison 16 for good. */
    if (id == SFX_LMBR_MOAN)   return 16;   /* SFX_ZOMBIE's  (HOUSE) one-shot  */
    if (id == SFX_LMBR_YELL)   return 21;   /* SFX_EXPLODE's (BOSS)  one-shot  */
    /* ---- THE CRIB'S LOOP, THE CHAPTER'S SIXTH BORROWED VOICE. 13, 14, 15, 9,
       16 and 21 are all spoken for by SND_BANK_CATACOMBS clips of their own now
       (the glug, the door, the crawler's scream and whisper, the Lumberer's moan
       and yell), so the eviction argument each of those rests on covers none of
       them a second time: a cot pouring Creeps while a crawler screams is an
       ordinary moment down here.

       SO IT TAKES 20, one voice further out on the identical argument:
         20  SFX_DMNSPEAK (BOSS | ASAG) and SFX_HAD_DIE (GARDEN)
       Neither is resident, and none of BOSS, ASAG or GARDEN can be loaded while
       SND_BANK_CATACOMBS is - the catacomb mouth is a one-way door - so neither
       can sound in this chapter at all.

       THE POOL WAS NOT AN OPTION, on the rule and not on a judgement: the clip
       is re-keyed for the whole of a thirty-second-plus encounter, and STEP 6
       says a looped cue must have a voice to itself. Every id in the pool is a
       weapon or a footstep the player fires continuously while fighting ten
       Creeps, so the loop would be chopped several times a second.

       20 IS NOT POISONED, checked with STEP 6's script rather than assumed:
       dmnspeak.vag carries its loop flag on block 3375 of 3376 and hadad_die.vag
       on 1358 of 1359 - ordinary one-shots, so neither has ever moved that
       voice's repeat address.

       >>> AND THE LOOP MUST STAY A C-SIDE RETRIGGER, exactly as the Lumberer's
       moan must. <<< crib.c re-keys it every CRIB_LOOP_FRAMES, the way zombie.c
       re-keys SFX_ZOMBIE. A hardware loop would put 0x04 on creep.vag's block 0
       and poison voice 20 for good. It is a one-shot today: block 2301 of 2302. */
    if (id == SFX_CREEP)       return 20;   /* SFX_DMNSPEAK's (BOSS)  one-shot */
    /* THE MAGGOTS' BUZZ takes 22, the next voice out on the same argument: the
       chapter's 9, 13, 14, 15, 16, 20 and 21 are all CATACOMBS effects, and 22
       is SFX_BOOM's (BOSS) and SFX_WOOSH's (GARDEN), neither of which can be
       loaded down here. Not poisoned - boom, woosh and buzz all carry their
       loop flag on their LAST block only - and maggot.c re-keys it from C
       every MGT_BUZZ_FRAMES rather than looping it in hardware, so it stays
       that way. */
    if (id == SFX_BUZZ)        return 22;   /* SFX_BOOM's (BOSS)      one-shot */
    /* THE ARM SWITCHES' GRIND takes 23, the next voice out again (sound.h):
       SFX_RBS_SWING's, and the Rabisu never stands in Chapter 3. */
    if (id == SFX_STONE_SLIDE) return 23;   /* SFX_RBS_SWING's (alias) one-shot */
    /* ADAPA takes 21, SFX_EXPLODE's (BOSS|ASAG) and SFX_LMBR_YELL's
       (CATACOMBS): none of those three banks can be in while HOUSE is. 4.18 s
       is far too long for the pool, whose slot for id 58 (FIRST_VOICE + 2) is
       SFX_STEP2's — every second footstep would chop it. Not poisoned:
       explode.vag carries its loop flag on block 2115 of 2116 and adapa.vag on
       1644 of 1645. */
    if (id == SFX_ADAPA)       return 21;   /* SFX_EXPLODE's (BOSS)   one-shot */
    /* GULA'S HOWL takes 20 (sound.h): its three other claimants - DMNSPEAK,
       HAD_DIE, CREEP - are all one-shots and none is in the KENNELS bank, the
       only bank the howl is in. The howl is re-keyed from C, never a hardware
       loop, so it leaves the voice clean for them too. */
    if (id == SFX_HOWL)        return 20;   /* SFX_DMNSPEAK's (BOSS)  one-shot */
    /* LAMASHTU'S THREE take 13, 15 and 21 (sound.h): every other claimant of
       those voices is outside SND_BANK_LAMASHTU, the only bank they are in. */
    if (id == SFX_LMS_CHIME)   return 13;   /* SFX_GAS's     (GARDEN) one-shot */
    if (id == SFX_LMS_CRY)     return 15;   /* SFX_HISS's    (GARDEN) one-shot */
    if (id == SFX_LMS_SCREAM)  return 21;   /* SFX_EXPLODE's (BOSS)   one-shot */
    /* ---- THE AHRIMAN'S FLASH, BORROWED ON THE EVICTION ARGUMENT, and CHECKED
       against the whole Underworld bank, not assumed: the clips that can sound
       in Chapter 4 are the residents (pool 1..8, the menu's 10..12 and the
       RBS_SWING alias on 23) and the UNDERWORLD set - TNTCL_DIE, FIREBALL and
       NSS_DIE on the pool, GLUG on 13, PULL and CTCMBDR on 14. So 0, 9, 15,
       16, 20, 21 and 22 have no claimant down here (17..19 are poisoned).
         (16 is free for a future Ahriman wing loop: SFX_ZOMBIE's (HOUSE)
               and SFX_LMBR_MOAN's (CATACOMBS), neither loadable while UNDERWORLD
               is. A wingflap clip took it once and was dropped.)
         FLASH takes 20: its pool slot would be FIRST_VOICE + (64 % 8) = 1,
               SFX_SWING's, and a player who has just been frozen is exactly a
               player swinging the axe. 20's other claimants (DMNSPEAK, HAD_DIE,
               CREEP, HOWL) are all outside UNDERWORLD. flash.vag's loop flag is
               on its last block, 235 of 236. */
    if (id == SFX_AHR_FLASH)   return 20;   /* SFX_DMNSPEAK's (BOSS)  one-shot */
    /* The ceremony's descent, 4.40 s: off the pool. 21 is SFX_EXPLODE's, which
       is not in SND_BANK_PLINTH; the bank's other off-pool voices are 14
       (CTCMBDR) and 22 (WOOSH). spirit_decend.vag's loop flag is on its last
       block. */
    if (id == SFX_SPIRIT_DESC) return 21;   /* SFX_EXPLODE's (BOSS)  one-shot */
    /* Destiny's Door's last cue, 3.27 s: off the pool, because it starts on
       the door animation's final frame and rings on through STATE_LOADING into
       the arrival, where the player is free to walk (footsteps, voices 1/2)
       and swing. Its pool slot would be FIRST_VOICE + (71 % 8) = 8, UNLOCK's.
       20's claimants - DMNSPEAK (BOSS|ASAG), HAD_DIE (GARDEN), CREEP
       (CATACOMBS), HOWL (KENNELS), AHR_FLASH (UNDERWORLD) - are all outside
       SND_BANK_PLINTH, and all one-shots, so 20 is not poisoned. destiny3.vag's
       loop flag is on its last block, 1287 of 1288. DESTINY1/2 (1.50 s,
       1.80 s) stay in the pool, voices 6/7: the player is anchored for the
       whole animation and nothing else sounds over it. */
    if (id == SFX_DESTINY3)    return 20;   /* SFX_DMNSPEAK's (BOSS)  one-shot */
    /* THE LIGHTNING TABLET's two (sound.h), on two of the voices the Ahriman's
       note above found unclaimed in Chapter 4: 16's other claimants are
       ZOMBIE (HOUSE) and LMBR_MOAN (CATACOMBS), 21's EXPLODE, LMBR_YELL,
       ADAPA, LMS_SCREAM and SPIRIT_DESC - none of them in SND_BANK_UNDERWORLD,
       all one-shots, so neither voice is poisoned. The fuse is re-keyed from
       C on 16 and keyed off by its one caller; lightning rings on 21 past the
       return of control, clear of the footsteps' and the pickup's pool voices. */
    if (id == SFX_FUSE)        return 16;   /* SFX_ZOMBIE's   (HOUSE) one-shot */
    if (id == SFX_LIGHTNING)   return 21;   /* SFX_EXPLODE's  (BOSS)  one-shot */
    if (id == SFX_CLMN_RUMBLE) return 16;   /* SFX_ZOMBIE's   (HOUSE) one-shot */
    if (id == SFX_ROAR)        return 13;   /* SFX_GAS's     (GARDEN) one-shot */
    if (id == SFX_SNARE)       return 13;   /* SFX_ROAR's      (ANZU) one-shot */
    if (id == SFX_ENL_SPEECH)  return 20;   /* SFX_DMNSPEAK's  (ANZU) one-shot */
    if (id == SFX_LIGHT_BEAM)  return 15;   /* SFX_LASER's     (ANZU) one-shot */
    if (id == SFX_ATOMIC)      return 12;   /* SFX_BACK's: menus only          */
    if (id == SFX_CURSOR)      return 10;
    if (id == SFX_SELECT)      return 11;
    if (id == SFX_BACK)        return 12;
    /* SFX_MCHNE is long (2.8 s) but stays in the one-shot pool on purpose: it
       only ever plays during the piano puzzle, which owns the screen in a room
       with no enemies, and the two other ids that share its slot (AXEHIT,
       GR_RELOAD) are weapon sounds the puzzle locks out. */
    return FIRST_VOICE + (id % 8);
}

/* Read one VAG off the disc and DMA it into SPU RAM at `addr`. Returns the
   number of SPU bytes consumed (0 if it could not be loaded), so the caller
   can lay the next one down straight after it.

   `limit` is the first address this must not touch. For the residents that is
   the end of SPU RAM; for a bank load it is the end of the shared region, and
   overrunning it would scribble over whatever follows rather than failing. */
static int load_vag_at(SfxID id, int addr, int limit) {
    CdlFILE file;
    sfx_slots[id].loaded = 0;
    if (!sfx_files[id]) return 0;   /* an alias; sound_init wires it up */
    if (!CdSearchFile(&file, (char *)sfx_files[id])) return 0;

    int sectors = (file.size + 2047) / 2048;
    void *buf   = malloc(sectors * 2048);
    if (!buf) return 0;

    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)buf, CdlModeSpeed);
    CdReadSync(0, NULL);

    uint8_t *raw = (uint8_t *)buf;

    /* VAG header: size at offset 12 (big-endian), sample rate at offset 16 */
    uint32_t audio_size = ((uint32_t)raw[12] << 24) |
                          ((uint32_t)raw[13] << 16) |
                          ((uint32_t)raw[14] <<  8) |
                          ((uint32_t)raw[15]);
    uint32_t rate       = ((uint32_t)raw[16] << 24) |
                          ((uint32_t)raw[17] << 16) |
                          ((uint32_t)raw[18] <<  8) |
                          ((uint32_t)raw[19]);

    /* Audio data starts after 48-byte header */
    uint8_t *audio    = raw + 48;
    /* Round up to 64-byte blocks — SPU DMA transfers in 64-byte units */
    int      dma_size = (audio_size + 63) & ~63;

    /* Out of room. Bail rather than corrupt a neighbour: the slot stays
       unloaded, so this effect goes silent and nothing else is harmed. */
    if (addr + dma_size > limit) { free(buf); return 0; }

    /* Convert to KSEG1 (uncached) so SPU DMA reads physical RAM directly,
       avoiding cache coherency issues with the preceding CdRead DMA. */
    const uint32_t *audio_uncached =
        (const uint32_t *)((uint32_t)audio | 0xA0000000);

    SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
    SpuSetTransferStartAddr(addr);
    SpuWrite(audio_uncached, dma_size);
    SpuIsTransferCompleted(SPU_TRANSFER_WAIT);

    sfx_slots[id].spu_addr    = addr;
    sfx_slots[id].sample_rate = (int)rate;
    sfx_slots[id].loaded      = 1;

    free(buf);
    return dma_size;
}

/* Fill the shared region with `b`. Everything the region held is evicted
   first — voices keyed off AND slots marked unloaded — because the samples
   they point at are about to be overwritten. The scuttle loop is the one that
   makes this mandatory rather than tidy: it is hardware-looped and would go on
   reading the boss's speech out of the same addresses forever. */
static void load_bank(SoundBank b) {
    int i, addr = bank_base;
    int limit   = bank_base + bank_bytes;

    for (i = 0; i < SFX_COUNT; i++) {
        if (sfx_bank[i] == SND_RESIDENT) continue;
        SpuSetKey(0, 1 << sfx_channel((SfxID)i));
        sfx_slots[i].loaded = 0;
    }

    /* `& b`, not `== b`: sfx_bank is a mask, so an effect listed in several
       banks is loaded afresh into each one. Its address therefore DIFFERS
       between banks, which is exactly why the eviction pass above must mark
       every banked slot unloaded first — a stale spu_addr from the previous
       bank would point at whatever this one laid down in its place. */
    for (i = 0; i < SFX_COUNT; i++)
        if (sfx_bank[i] & b) addr += load_vag_at((SfxID)i, addr, limit);

    /* The quake's rumble aliases. They point at a BANKED sample, so unlike
       sound_init's RBS_SWING copy this has to be redone after every load: the
       address RUMBLE landed at differs bank to bank, and in a bank without it
       the source slot is `loaded = 0` and the copy correctly makes these mute
       too. Struct copy, so address, rate and loaded all move together. */
    sfx_slots[SFX_RUMBLE_2] = sfx_slots[SFX_RUMBLE];
    sfx_slots[SFX_RUMBLE_3] = sfx_slots[SFX_RUMBLE];
    sfx_slots[SFX_RUMBLE_4] = sfx_slots[SFX_RUMBLE];
    sfx_slots[SFX_RUMBLE_5] = sfx_slots[SFX_RUMBLE];

    bank_loaded = b;
}

/* ---- The boot splash's one sound -------------------------------------------
   sound_init() below runs at the END of main()'s startup block. The splash's
   yellow flash happens BEFORE that block starts (src/splash.h), so at the
   moment it needs a gunshot there is no SPU set up and no sample in SPU RAM —
   sound_play would take its `!loaded` exit and the flash would be silent.

   This brings up the SPU and uploads that ONE clip, and nothing else. It is
   called from main() alongside the splash's own texture read, on the same idle
   drive, and costs one 31 KB read.

   >>> IT DOES NOT ADVANCE next_spu_addr, AND GRSHOT IS READ TWICE. <<< That is
   deliberate. sound_init lays the residents down as one unbroken run from
   ALLOC_START and derives the shared region's base from where that run ends;
   letting this steal a slot out of the front of it would either leave a hole or
   shift every resident, for the sake of saving a fifth of a second on a boot
   that is already reading a hundred times this much. The second upload lands
   the sample at its proper address and rewrites the slot, so the only trace of
   this one is the sound the player already heard. */
void sound_splash_init(void) {
    SpuInit();
    load_vag_at(SFX_GR_SHOT, ALLOC_START, SPU_RAM_END);
}

void sound_init(void) {
    SpuInit();

    int i;
    /* The residents first, so they occupy one unbroken run from ALLOC_START
       and the region that follows them is likewise unbroken. */
    for (i = 0; i < SFX_COUNT; i++)
        if (sfx_bank[i] == SND_RESIDENT)
            next_spu_addr += load_vag_at((SfxID)i, next_spu_addr, SPU_RAM_END);

    /* The aliases: same sample, same rate, different voice. Copied AFTER the
       resident pass so the source slot is populated, and costing nothing in
       SPU RAM because both slots point at the one upload. */
    sfx_slots[SFX_RBS_SWING] = sfx_slots[SFX_SWING];

    /* Everything above this line is permanent; everything below is the shared
       region, and nothing follows the region — so it simply gets ALL the SPU
       RAM that is left. Sizing it to the house bank instead would be a second
       number to keep in step with the .vag files for no gain: there is nothing
       past it to protect, and the only thing worth catching is a bank that
       overruns SPU RAM itself, which load_vag_at's limit does.

       As of writing: residents end at 0x46150, so the region is 0x39EB0
       (231.7 KB). The house bank uses 158.8 KB of it, the boss bank 185.9 KB,
       the garden bank 173.1 KB, the intro bank 21.6 KB and the ASAG bank 0 —
       it is empty until the fight has clips. `spare` (the region less the
       LARGEST bank) is 45.8 KB, up from 12.2 KB: moving the Rabisu's
       FIREBALL/BOOM/EXPLODE off the residents and into the boss bank handed
       47 KB back to every bank at once. See sound.h.

       >>> RE-RUN THE ARITHMETIC, DO NOT QUOTE THESE. <<< STEP 3 of
       tools/ADDING_A_SOUND.txt is the script; a bank that overruns is SILENT,
       not broken — load_vag_at drops the clip and it is mute forever. */
    bank_base  = next_spu_addr;
    bank_bytes = SPU_RAM_END - bank_base;

    /* The INTRO bank, not the house one, because the title screen is where the
       game starts and the opening sequence's voice is the first thing that has
       to be ready. Every route out of the title asks for the bank it actually
       needs — main.c's title-exit hook does it for the delivery area, and
       STATE_LOADING does it for a Load Game or a debug level-select jump — so
       nothing reaches a room with this one still in. */
    load_bank(SND_BANK_INTRO);
}

void sound_play(SfxID id) {
    sound_play_vol(id, SOUND_VOL_MAX);
}

static int sound_clamp_vol(int vol) {
    if (vol < 0)             return 0;
    if (vol > SOUND_VOL_MAX) return SOUND_VOL_MAX;
    return vol;
}

/* Live re-level. Bit 15 clear on both registers is VOLUME mode (not sweep), the
   same mode sound_play_vol keys on in, so the value is a plain level. */
void sound_set_volume(SfxID id, int vol) {
    if (id < 0 || id >= SFX_COUNT) return;
    int ch = sfx_channel(id);
    vol = sound_clamp_vol(vol);
    SPU_CH_VOL_L(ch) = (uint16_t)vol;
    SPU_CH_VOL_R(ch) = (uint16_t)vol;
}

void sound_play_vol(SfxID id, int vol) {
    if (id < 0 || id >= SFX_COUNT) return;
    SfxSlot *s = &sfx_slots[id];
    /* Not loaded means banked out (or missing from the disc). Silence is the
       right answer: the caller is a monster that cannot be in this room. */
    if (!s->loaded) return;

    int ch = sfx_channel(id);

    /* Stop the channel before reconfiguring */
    SpuSetKey(0, 1 << ch);

    SPU_CH_FREQ(ch)  = getSPUSampleRate(s->sample_rate);
    SPU_CH_ADDR(ch)  = getSPUAddr(s->spu_addr);
    vol = sound_clamp_vol(vol);
    SPU_CH_VOL_L(ch) = (uint16_t)vol;
    SPU_CH_VOL_R(ch) = (uint16_t)vol;
    /* 0x00ff / 0x0000 disables ADSR envelope — sample plays at full volume */
    SPU_CH_ADSR1(ch) = 0x00ff;
    SPU_CH_ADSR2(ch) = 0x0000;

    SpuSetKey(1, 1 << ch);
}

void sound_stop(SfxID id) {
    if (id < 0 || id >= SFX_COUNT) return;
    /* Same channel mapping as sound_play(): key the voice off so the sample
       stops immediately instead of playing out to its end. */
    int ch = sfx_channel(id);
    SpuSetKey(0, 1 << ch);
}

void sound_bank_select(SoundBank bank) {
    if (!bank_base || bank == bank_loaded) return;

    /* The drive cannot do both at once: a CdRead issued while CD-DA is
       streaming hangs it (see cdaudio_suspend). Suspend/resume are no-ops if
       nothing is playing, which is the usual case here — every transition into
       or out of the Garden Courtyard stops the music anyway. */
    cdaudio_suspend();
    load_bank(bank);
    cdaudio_resume();
}
