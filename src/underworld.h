#ifndef UNDERWORLD_H
#define UNDERWORLD_H

/* =========================================================================
   CHAPTER 4 - THE UNDERWORLD: the rules every room in it shares
   =========================================================================
   The chapter is reached only through Descent to Hell, out of the Seal's
   white, and none of it can be walked back out of. Its rooms are open -
   platforms and ruins under a burning sky rather than corridors - so two
   things that are per-room everywhere else in the game are CHAPTER-WIDE
   here, and they live in this file so that no room can quietly differ:

   1. THE FOG. One distance for every room in the chapter: the Garden
      Courtyard's, the furthest of the game's ordinary rooms (Asag's arena
      and the Seal go further, and 2500/6000 here read as too far). Nothing
      changes it - no light, no lantern, no scripted ease, no room override.
      A room's draw sets g_fog_near/g_fog_far from these two and nothing else
      (DEBUG_CULL_DIST's isolation levels excepted, as in every room). The
      SKYBOX is not fogged at all; see src/underworld_sky.h.

      ONE SANCTIONED ADDITION, NOT A CHANGE: a room may fog out a SECTION -
      everything beyond a sealed pocket's walls, seen from inside it - on top
      of the chapter fog, never instead of it. Sharur's Trial's south-west
      pocket is the one (src/sharurs_trial.c, "THE SOUTH-WEST SECTION"), asked
      for in Nov 2026 to cure lag from the room drawn behind its rock band.

      The fog COLOUR is the sky's: the average of the skybox's burning horizon,
      darkened, so a floor tile fading out at the cull line goes the colour
      of what is behind it rather than to black. It is also each room's
      clear colour, which shows above and below the sky's open ring.

   2. THE SKY. Every room but the Descent draws src/underworld_sky.c's ring,
      centred on its own geometry.

      ONE ROOM IS DIFFERENT, BY THE USER'S BRIEF (Nov 2026): THE CHAMBER OF
      DESTINY, behind Destiny's Door, draws a night-sky DOME of its own
      (underworld_sky_load_destiny) and its clear colour - and so its fog
      COLOUR, the two being one - is BLACK, not the red below. Its fog FAR is
      also its own, 2400 (the user's, "just far enough to see the tablet
      from the top of the ramp"); its near is still UW_FOG_NEAR. See
      src/chamber_of_destiny.h.

      AND CAGED PILLARS (Dec 2026, also the user's brief), the Anzu's second
      arena: no sky, and its clear colour and fog are the garden's purple,
      SKY_FOG_*. It PLAYS at this file's two distances; only its opening
      scene, with the camera far out, pushes them back (src/anzu_boss2.h).

   3. THE MUSIC. Every room but the Descent plays CDAUDIO_UNDERWORLD_TRACK
      (src/cdaudio.h), from main.c's Chapter 4 music block - no music line
      of a room's own.

   4. THE LAVA BURNS: 5 HP a second and an orange pulse wherever the lava
      texture is underfoot (src/lava.h). No code in the room; a line in
      tools/gen_lava_floors.py's ROOMS, which every Underworld room needs.

   5. THE CHAPTER'S ITEMS' ART is re-stamped on entry to every room, by
      underworld_sky_upload_textures() (item_pickups_upload_underworld). Their
      pages are Chapter 1-3 room art's (tools/ADDING_AN_ITEM.txt STEP 2-0), so
      a new Underworld room that does not call the sky's uploader shows a
      wrong icon in its inventory. Today: Ninurta's Arm, x704 y256.

   Which rooms are in the chapter is area_is_underworld() in src/area_bank.h;
   their textures are TEXBANK_UNDERWORLD and their sounds SND_BANK_UNDERWORLD
   (src/sound.h), which is empty today: nothing in the chapter makes a sound
   the player does not bring with them. */

#define UW_FOG_NEAR    800   /* full colour inside this (Manhattan)            */
#define UW_FOG_FAR    3500   /* fully fogged, and the mesh's cull distance      */

#define UW_FOG_R       110
#define UW_FOG_G        24
#define UW_FOG_B         4

#endif
