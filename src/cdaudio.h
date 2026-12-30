#ifndef CDAUDIO_H
#define CDAUDIO_H

/* CD audio track — Track 1 is data, Track 2+ are audio */
#define CDAUDIO_MUSIC_TRACK     2   /* default music (kitchen / delivery) */
#define CDAUDIO_RECEPTION_TRACK 3   /* reception music */
#define CDAUDIO_PIANO_TRACK     4   /* piano room music */
#define CDAUDIO_ANZU_TRACK      5   /* piano room music once the Anzu Tablet is solved */
/* ...and the SAME track under the title screen, where it plays ONCE and is not
   heard again until the player reaches the piano room. One track, three uses
   (title, solved piano room, the end of the game), so it is spelled with its own
   name at the title's call site rather than the room's — nothing but the number
   is shared, and a future title track is then a one-line change here. */
#define CDAUDIO_TITLE_TRACK     CDAUDIO_ANZU_TRACK
#define CDAUDIO_COURTYARD_TRACK 6   /* garden courtyard music */
#define CDAUDIO_FOUNTAIN_TRACK  7   /* fountain square music */
/* Hadad's stalk. The only track in the game that does NOT loop back to its own
   start: the first 4.015 s are a one-off swell that must not be heard again, so
   every repeat begins at CDAUDIO_STALKER_LOOP_SEC instead. See the loop-offset
   note in cdaudio.c — the offset is a property of the TRACK, so it lives beside
   the track number here rather than at the call site in hadad.c. */
#define CDAUDIO_STALKER_TRACK   8   /* Hadad's stalker music (20.0 s) */
/* CHAPTER 3. leberch-creepy-511957, 120.0 s, and it is the CHAPTER's track
   rather than any one room's: every Catacombs room plays it, with the Catacombs
   ENTRY the one stated exception — that room is silent by design.

   >>> THE RULE IS WRITTEN ONCE, IN main.c's STATE_LOADING, KEYED ON
   area_is_catacombs(). <<< Not per room, because "every Catacombs room from here
   on" is what was asked for and a per-room line is a thing to forget. A new
   Chapter 3 room inherits the track by being added to area_is_catacombs() in
   src/area_bank.c — which it must be anyway, or its textures are in the wrong
   bank — and needs no music line of its own. A room that should be SILENT, or
   should have its own track, is the exception and states itself there beside the
   entry. See tools/ADDING_A_ROOM.txt STEP 6. */
#define CDAUDIO_CATACOMBS_TRACK 9   /* the Catacombs (120.0 s), all rooms but
                                       the Entry — see above               */
/* THE GAOL: leberch-horror-creepy-255685, 106.6 s. The Gaol side of the
   Catacombs - Gaol Entry through the Kennels, Dead Ends included - plays this
   INSTEAD of CDAUDIO_CATACOMBS_TRACK. Same one-place rule: main.c's Chapter 3
   music block, keyed on area_is_gaol() (src/area_bank.c). The Lamashtu arena
   and the Seal are NOT Gaol rooms for this purpose and stay silent. */
#define CDAUDIO_GAOL_TRACK     11   /* the Gaol (106.6 s)                     */
/* ASAG'S ARENA. >>> IT BORROWS THE COURTYARD'S TRACK, AND IT IS SUPPOSED TO
   GIVE IT BACK. <<< Asag's opening starts music on its first subtitle, the way
   the Rabisu's reveal does, and there is no sixty-megabyte stereo master for
   this fight yet — so the number below points at track 6, which is
   alex-morgan-dark-suspense-thriller and is already on the disc as the Garden
   Courtyard's music.

   THAT IS A PLACEHOLDER AND THE TWO FIGHTS CURRENTLY SOUND THE SAME. Giving
   Asag his own track is ONE line appended to the foot of disc.xml and CHANGING
   THE 6 BELOW TO 16. Nothing else: no call site mentions a number, they all go
   through this name, which is why the name exists.

   >>> THE RESERVED SLOT IS NOW 16. <<< The Catacombs took 9 in September 2026,
   Descent to Hell's wind took 10, the Gaol 11 and the Underworld 12 in
   October, the Chamber of Destiny 13 in November, the Anzu Enraged 14 and the Enlightened 15 in December, which cost this nothing: the
   reservation was never about a number, it was about the track being APPENDED. The track NUMBER is a line's position
   in disc.xml and nothing else, so Asag's must go after the Catacombs' at the
   foot of that file — inserted anywhere else it renumbers every track after it
   and every room in the game plays the wrong music.

   It must be 44100 Hz 16-bit STEREO (Redbook). mkpsxiso accepts anything and
   silently converts, and what comes out of a mono source is upsampled mono;
   music/mp3_to_wav.py is NOT the tool (it is the sound-effect path and always
   mixes to mono). Convert with ffmpeg or pydub straight to 44100 stereo.

   >>> AND IT IS THE BOSS'S TRACK, NOT THE ROOM'S. <<< main.c's STATE_LOADING
   branch calls cdaudio_stop() for this room rather than cdaudio_play(), so the
   arena is SILENT before the encounter and after it, and the encounter's phase
   machine starts this at the beat the brief names. Replacing the stop with
   nothing would be a bug, not a simplification: a title-screen load or a debug
   level-select jump into this room does not pass through the drop's own stop and
   would arrive with The Hatch's music still playing. */
#define CDAUDIO_ASAG_TRACK      6   /* BORROWED from the courtyard — see above.
                                       Append his track to disc.xml and change
                                       this 6 to a 16.                        */
/* CHAPTER 4: DESCENT TO HELL's wind, 16.8 s - longer than the scene, so it is
   played ONCE (no loop) from the first frame of the fade in, and the sign-off
   screen's own track replaces it (src/descent_to_hell.c). */
#define CDAUDIO_WIND_TRACK     10   /* Descent to Hell (16.8 s), one shot    */
/* CHAPTER 4: kulakovka-dark-synthwave-624644, 139.2 s, the CHAPTER's track -
   the Catacombs' rule: written once, in main.c's STATE_LOADING, keyed on
   area_is_underworld(). Every Underworld room plays it but Descent to Hell,
   which is a cutscene with its own wind. A new Chapter 4 room inherits it by
   being added to area_is_underworld(); one that should differ says so there. */
#define CDAUDIO_UNDERWORLD_TRACK 12 /* the Underworld (139.2 s)               */
/* CHAPTER 4: megis-music-cinematic-heaven-430573, 174.1 s. The CHAMBER OF
   DESTINY plays this INSTEAD of CDAUDIO_UNDERWORLD_TRACK - for now the only
   room that does. Same one-place rule: main.c's Chapter 4 music block. Its
   drive-mixer level is matched to the Underworld track's (CD_MIX_DESTINY in
   cdaudio.c), so the two sit at the same loudness. */
#define CDAUDIO_DESTINY_TRACK   13  /* the Chamber of Destiny (174.1 s)       */
/* THE ANZU ENRAGED: johnnybacon156-the-final-hour-467327, 250.0 s. Its fight in
   Caged Pillars only, started by the scene's director (src/anzu_boss2.c) in place
   of the track the other bosses share. The Emergent keeps that one. */
#define CDAUDIO_ENRAGED_TRACK   14
/* THE ANZU ENLIGHTENED: u_wb2932wt65-the-unmade-476073, 208.0 s. The Sky only,
   from the moment it has loaded (main.c's Chapter 4 music block). */
#define CDAUDIO_ENLIGHTENED_TRACK 15

void cdaudio_init(void);
/* loop = 1 repeats the track for as long as the room lasts; loop = 0 plays it
   ONCE and stops the drive at the end of it. A one-shot is still driven by
   cdaudio_update(), which must therefore keep being called after it starts —
   without CdlModeAP the drive would otherwise run on into the next track. */
void cdaudio_play(int track, int loop);
void cdaudio_update(void);
void cdaudio_suspend(void);   /* halt CD-DA so the drive is free for data reads */
void cdaudio_resume(void);    /* restart CD-DA after a suspend */
void cdaudio_stop(void);
void cdaudio_set_volume(int left, int right);
void cdaudio_set_mix(int level);   /* drive mixer 0-255; the stage that is audible */
int  cdaudio_mix_full(void);       /* the 100% level for cdaudio_set_mix           */

#endif
