#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxcd.h>   /* CdInit: the drive comes up in main now, see the startup block */
#include <psxpad.h>
#include <inline_c.h>
#include "spi.h"
#include "camera.h"
#include "render.h"
#include "texmgr.h"     /* texmgr_refused(): the boot-time cap check */
#include "delivery_area.h"
#include "player.h"
#include "vampire.h"
#include "crucifaxe.h"
#include "weapon.h"
#include "graveolver.h"
#include "sound.h"
#include "cdaudio.h"
#include "sml_med.h"
#include "particles.h"
#include "title.h"
#include "splash.h"
#include "collision.h"
#include "crate.h"
#include "dining_table.h"
#include "save_point.h"
#include "sconce.h"
#include "oil_dispenser.h"
#include "dresser.h"
#include "grinder.h"
#include "grinder_puzzle.h"
#include "key.h"
#include "item_pickup.h"
#include "bullet_hit.h"
#include "door.h"
#include "demondog.h"
#include "zombie.h"
#include "spider.h"
#include "crawler.h"
#include "lumberer.h"
#include "nessie.h"
#include "ahriman.h"
#include "golem.h"
#include "column.h"
#include "web.h"
#include "menu.h"
#include "hud.h"
#include "save_menu.h"
#include "savegame.h"
#include "debug_opts.h"
#include "kitchen_dining.h"
#include "reception.h"
#include "piano_room.h"
#include "piano_props.h"
#include "piano_puzzle.h"
#include "anzu_puzzle.h"
#include "anzu_tex.h"
#include "conservatory.h"
#include "hall_2f.h"
#include "master_bedroom.h"
#include "east_hall.h"
#include "east_hall_quake.h"
#include "reception_hadad.h"
#include "library.h"
#include "library_destroyed.h"
#include "hadad_library.h"
#include "hadad_grinder.h"
#include "east_stairwell.h"
#include "attic_stairwell.h"
#include "attic_exit.h"
#include "garden_stairs.h"
#include "garden_courtyard.h"
#include "fountain_square.h"
#include "outside_catacombs.h"
#include "maze_one.h"
#include "birdcage.h"
#include "maze_two.h"
#include "keystone_maze.h"
#include "chain_room.h"
#include "the_hatch.h"
#include "asag_arena.h"
#include "asag.h"           /* the boss body; room-scoped, like the Rabisu */
#include "asag_boss.h"      /* the director: opening scene and death sequence */
#include "asag_fight.h"     /* ...and the combat AI it hands the player to    */
#include "hatch_doors.h"
#include "catacomb_doors.h"
#include "catacomb_open.h"
#include "area_bank.h"          /* the six texture banks; see that header */
#include "catacombs_entry.h"
#include "up_down_maze.h"
#include "incinerator_room.h"
#include "tomb.h"
#include "room_of_arms.h"
#include "the_pit.h"
#include "north_chamber.h"
#include "room_of_heads.h"
#include "cleaver_corridor.h"
#include "crucifix_corridor.h"
#include "sliding_bars_room.h"
#include "room_of_legs.h"
#include "meat_plant.h"
#include "room_of_bones.h"
#include "cleaver_l.h"
#include "zig_zag_tomb.h"
#include "h_corridor.h"
#include "room_of_torsos.h"
#include "the_shelf.h"
#include "gaol_entry.h"
#include "gaol_cells.h"
#include "nursery.h"
#include "room_of_baby_names.h"
#include "dead_end.h"
#include "throat.h"
#include "room_of_guts.h"
#include "neck.h"
#include "the_head.h"
#include "kennels.h"
#include "lamashtu_arena.h"
#include "lamashtu.h"         /* the Lamashtu Arena's boss: the body */
#include "lamashtu_boss.h"    /* ...and her encounter: the director */
#include "seal.h"             /* THE SEAL, where her arena fades to on her death */
#include "descent_to_hell.h"  /* CHAPTER 4: the fall the Seal's white lands in  */
#include "hell_hath_no_fury.h"/* ...and the platform the Descent's white lands on */
#include "sharurs_trial.h"    /* ...and the lava sea behind its south-west door  */
#include "sharur_tablet.h"    /* ...and the tablet standing in it                */
#include "lava_u.h"           /* ...and the lava U behind its two southern doors */
#include "wingscape.h"        /* ...and the terraced room behind HHNF's NW door  */
#include "wings_tablet.h"     /* ...and the tablet standing on its terrace       */
#include "heros_plinth.h"     /* ...and Destiny's Door's room between the two    */
#include "chamber_of_destiny.h" /* ...and the room behind Destiny's Door       */
#include "a_woman_scorned.h"  /* ...and the room behind HHNF's north-east door   */
#include "ribcage.h"          /* ...and the room behind HHNF's south-east door   */
#include "lava_maze.h"        /* ...and the room behind Ribcage's north door     */
#include "lightnings_edge.h"  /* ...and the room behind Ribcage's east door      */
#include "heavens_gate.h"     /* ...and the one behind the Lava Maze's SE door   */
#include "the_tube.h"         /* ...and the spinning one behind its east door    */
#include "destinys_cabin.h"   /* ...and the cabin behind the Tube's north door   */
#include "stairway_to_heaven.h" /* ...and the stairs behind Heavens Gate's gate */
#include "bird_cage.h"         /* ...and the Anzu's arena behind its anzu gate */
#include "anzu_skins.h"        /* ...and the Anzu's skins */
#include "anzu.h"              /* ...and the Anzu Emergent in it */
#include "anzu_boss.h"         /* ...and its opening scene and its death */
#include "caged_pillars.h"     /* ...and the arena its second stage is in */
#include "anzu_enraged.h"      /* ...the Anzu Enraged */
#include "anzu_pillars.h"      /* ...the four it rises between */
#include "anzu_boss2.h"        /* ...and that one's opening scene */
#include "anzu_sky.h"          /* ...the third stage's arena */
#include "anzu_enlightened.h"  /* ...the Anzu Enlightened */
#include "anzu_boss3.h"        /* ...and its opening */
#include "anzu_gate_menu.h"    /* ...and that gate's "no turning back" prompt */
#include "lightning_tablet.h" /* ...and the tablet standing against its north wall */
#include "destiny_tablet.h"   /* ...and the tablet inside Destinys Cabin */
#include "ninurta_statue.h"   /* ...and Heavens Gate's statue puzzle */
#include "destiny_plinths.h"  /* ...and the two west plinths: Sharur, the Tablet */
#include "sharur.h"           /* Sharur's reset                                  */
#include "lava.h"             /* ...whose lava burns, as every Chapter 4 floor's */
#include "underworld_sky.h"   /* ...and the sky over every room after it         */
#include "kennels_puzzle.h"
#include "arm_switch.h"     /* The Head's eight arm switches */
#include "gula_tablet.h"
#include "ladder_anim.h"    /* North Chamber <-> Cleaver Corridor ladder climb */
#include "cleaver.h"        /* the Cleaver Corridor's slamming blades */
#include "catacomb_walk.h"  /* the doors coming apart: Asag's ending, beat 2  */
#include "hatch_puzzle.h"
#include "hatch_arrival.h"  /* the drop off the well: Asag's ending, beat 3   */
#include "keystone_plinths.h"
#include "rear_gate.h"
#include "west_corridor.h"
#include "stables.h"
#include "greenhouse.h"
#include "greenhouse_puzzle.h"
#include "greenhouse_flood.h"
#include "lightswitch_puzzle.h"
#include "exit_door_puzzle.h"
#include "chainlink_door.h"
#include "lever.h"
#include "trick_drawers.h"
#include "stove_puzzle.h"
#include "incinerator.h"
#include "incinerator_panel.h"
#include "arm_puzzle.h"
#include "crib.h"
#include "bars.h"
#include "creep.h"
#include "lms_creep.h"   /* ...and Lamashtu's own, in her arena */
#include "maggot.h"
#include "adapa.h"
#include "adapa_death.h"
#include "gula.h"
#include "gula_death.h"
#include "concrete_props.h"
#include "copper_pot.h"
#include "tentacle.h"
#include "rafflesia.h"
#include "mushroom.h"
#include "living_statue.h"
#include "hadad.h"
#include "rabisu.h"
#include "rabisu_boss.h"
#include "credits.h"
#include "overlay.h"
#include "delivery_intro.h"
#include "world.h"
#include "fatdoor.h"
#include "vines.h"
#include "valve_handle.h"
#include "valve_puzzle.h"
#include "door_anim.h"
#include "stair_anim.h"
#include "intro.h"
#include "fmv.h"

/* Title-screen background (TITLE_BG_* live in title.h). It is the framebuffer
   CLEAR colour, not a drawn tile: draw_title paints only the logo over it.
   Gameplay and the game-over screen both overwrite the clear colour (black /
   red), so anything that returns to the title has to put this back — see the
   STATE_TITLE entry hook at the bottom of the main loop. */

/* The front end: the title screen and the opening sequence that follows New
   Game. Both are "not in the world yet" — the hooks at the bottom of the main
   loop start the music and build the first room on the way OUT of this pair,
   not on the title -> intro step in the middle of it. */
#define IS_FRONTEND(s) ((s) == STATE_TITLE || (s) == STATE_INTRO)

GameState game_state   = STATE_TITLE;
GameState current_area = STATE_DELIVERY_AREA;  /* last playable area; menu returns here */
GameState pending_area = STATE_KITCHEN_DINING; /* area STATE_LOADING will switch to */
int       debug_mode   = 0;

/* Which of the two Hall 2F <-> Master Bedroom doors the player is currently
   walking through (1 = the west pair, 0 = the east pair). Set at the trigger,
   read by the STATE_LOADING branch to place the arrival spawn on the matching
   side. The rooms are linked in pairs, so one flag serves both directions. */
static int bedroom_door_west = 0;

/* Set by Sharur's Trial's north-east door at the trigger, read and cleared by
   Hell Hath No Fury's STATE_LOADING branch: that room has two arrivals (the
   Descent's white and this door) and current_area cannot tell them apart on
   every route in (a debug jump or a title load leaves it stale). */
static int hhnf_from_sharur = 0;
/* ...and the same for its NORTH-WEST door, set by Wingscape's south-east door
   (the only way into Wingscape and so its only way back). */
static int hhnf_from_wingscape = 0;
/* ...and its NORTH-EAST door, set by A Woman Scorned's south-west door (that
   room's only way back). */
static int hhnf_from_aws = 0;
/* ...and its SOUTH-EAST door, set by Ribcage's west door (that room's only way
   back). */
static int hhnf_from_ribcage = 0;
/* The three rooms round the Lava Maze, each with two doors in: set at the
   trigger on the far side, read and cleared by the arriving room's
   STATE_LOADING branch - never recovered from current_area.
     ribcage_from_lm: Ribcage's NORTH door (from the Lava Maze's west door);
                      0 is its west door, from Hell Hath No Fury.
     aws_from_lm:     A Woman Scorned's SOUTH-EAST door (from the Lava Maze's
                      north door); 0 is its south-west door, from HHNF.
     lm_from_aws:     the Lava Maze's NORTH door (from A Woman Scorned's
                      south-east door); 0 is its west door, from Ribcage. */
static int ribcage_from_lm = 0;
/* ...and Ribcage's EAST door (from Lightnings Edge's south gate), on the
   same terms. Lightnings Edge has one door, so it needs no latch. */
static int ribcage_from_le = 0;
static int aws_from_lm     = 0;
static int lm_from_aws     = 0;
/* ...and the Lava Maze's SOUTH-EAST door (from Heavens Gate's north-west
   door), on the same terms. */
static int lm_from_hg      = 0;
/* ...and Heavens Gate's EAST door (from The Tube's south door), likewise. */
static int hg_from_tube    = 0;
/* ...and Heavens Gate's GOLD GATE (from Stairway to Heaven's head of the
   stairs), likewise. Stairway has one way in, so it needs no latch of its
   own. */
static int hg_from_stairway = 0;
/* THE GOLD GATE'S TWO STAGES (the user's, Nov 2026), in opposite orders:
     UP   (Heavens Gate -> Stairway): the gate, its leaves opening TOWARDS
          the camera (DOOR_PANEL_HEAVEN_TOWARD), then the heaven stairs'
          climb to white. heaven_stairs_dir = STAIR_UP, read once when the
          door transition finishes, which then hands over to the stairs
          (src/stair_anim.h) instead of STATE_LOADING. -1: none.
     DOWN (Stairway -> Heavens Gate): the heaven stairs' descent to red,
          then the gate, its leaves opening AWAY (DOOR_PANEL_HEAVEN).
          heaven_gate_next = 1, read once when the stairs finish, which then
          hand over to the gate instead of STATE_LOADING. */
static int heaven_stairs_dir = -1;
static int heaven_gate_next  = 0;
/* ...and The Tube's NORTH door (from Destinys Cabin's west gate), likewise.
   The Cabin has one gate, so it needs no latch of its own. */
static int tube_from_dc    = 0;

/* Which of Sharur's Trial's doors the player is arriving through, and which of
   Lava U's. Set at the trigger on the far side, read and cleared by the
   arriving room's STATE_LOADING branch - never recovered from current_area.
     sharur_arrival: 0 the north-east door (from Hell Hath No Fury, and the
                     default), 1 the south door, 2 the south-west door (both
                     from Lava U), 3 the north-west door (from Hero's
                     Plinth).
     lava_u_from_sw: 0 the north-east door (from Sharur's south door, and the
                     default), 1 the north-west door (from its south-west). */
static int sharur_arrival = 0;
static int lava_u_from_sw = 0;
/* ...and Hero's Plinth's (0 the south-east door from Sharur's Trial, and the
   default; 1 the north-east door from Wingscape), and Wingscape's (0 the
   south-east door from Hell Hath No Fury, and the default; 1 the west door
   from Hero's Plinth). Wingscape's is read twice - by the spawn, and after
   world_enter by the Golem's re-plant (world_place_wingscape_golem) - and
   cleared after the second. */
static int plinth_from_wingscape = 0;
static int wingscape_from_plinth = 0;
/* ...and Hero's Plinth's THIRD arrival: 1 back out of Destiny's Door from the
   Chamber of Destiny (set by that room's one door). */
static int plinth_from_chamber = 0;

/* Debug/game-over font stream (opened in main() after FntLoad). The HUD's log
   box renders with FntSort straight into the OT, so it needs no stream. */
static int gameover_fnt;

volatile uint8_t pad_buff[2][34];
volatile size_t  pad_buff_len[2];

void poll_cb(uint32_t port, const volatile uint8_t *buff, size_t rx_len) {
    pad_buff_len[port] = rx_len;
    if (rx_len)
        memcpy((void *)pad_buff[port], (void *)buff, rx_len);
}

void reset_game(RenderContext *ctx) {
    cam_x   = 1600;     /* back against the east wall (x=1800, radius 175) */
    cam_y   = 0;
    cam_vy  = 0;
    cam_z   = 0;        /* centred north-south in the first room */
    cam_rot = 3072;     /* facing west (-X), across the room */
    vampire_x  = 1200;
    vampire_y  = 0;
    vampire_vy = 0;
    vampire_z  = 1200;
    game_over     = 0;
    flash_timer   = 0;
    damage_timer  = 0;
    player_health = MAX_HEALTH;
    player_save_count = 0;   /* fresh playthrough: no saves recorded yet */
    game_flags        = 0;   /* ...and no puzzle has happened yet */
    /* ...in either word (player.h, "BIT 32 ON"). Except HARD MODE, if that is what
       is about to start: the enemies reset below take their health from it. A New
       Game has neither, so it is always easy. */
    game_flags2       = savegame_pending_hard() | debug_opts_start_flags2();
    swing_timer    = 0;
    sharur_reset();         /* ...and no charge or blade of light carried over */
    vampire_kb_vx    = 0;
    vampire_kb_vz    = 0;
    vampire_health   = VAMPIRE_MAX_HEALTH;
    vampire_hit_timer = 0;
    reset_particles();
    reset_spray();          /* ...and any Greenhouse water still in the air */
    bullet_hits_reset();
    webs_reset();
    player_poison_timer = 0;   /* status effects never survive a reset */
    kitchen_stove_reset();
    stove_puzzle_arm();      /* drop any in-progress cook, clear the board */
    incinerator_panel_arm(); /* ...and drop the conveyor board and its shot   */
    arm_puzzle_arm();        /* ...and The Head's arm board and its shot     */
    piano_puzzle_arm();      /* ...and any in-progress piano key placement  */
    exit_door_puzzle_arm();  /* ...and any keystones left in the exit door  */
    cam_pitch = 0;           /* a puzzle camera never survives a reset */
    camera_release_player(); /* ...nor does the anchor it held the player by */
    {
        int k;
        for (k = 0; k < PICKUP_MSG_COUNT; k++) pickup_log[k].live = 0;
    }
    sprint_stamina  = SPRINT_STAMINA_MAX;
    sprint_cooldown = 0;
    door_init();
    /* The two one-sided door locks (Hall 2F <-> Reception and West Corridor <->
       Reception) used to be cleared here. They are GameFlags now — see
       FLAG_HALL_2F_DOOR in src/player.h — so `game_flags = 0` above already
       starts a new game with both locked, and a LOADED game gets them back from
       SaveData.flags instead of being wrongly re-locked by this function. */
    menu_inventory_reset();      /* an empty inventory grid, in no arrangement */
    crates_reset();
    demon_dogs_reset();
    zombies_reset();
    spiders_reset();
    crawlers_reset();
    lumberers_reset();
    nessies_reset();       /* ...and Chapter 4's lava monster, with its fireballs */
    ahrimans_reset();      /* ...and its floating eyes, with their flash */
    golems_reset();        /* ...and its rock giants, with their shards */
    columns_reset();       /* ...and its columns, with their orbs and shards */
    lava_reset();          /* ...and the burn of the lava it swims in */
    lms_creeps_reset();    /* ...and every one Lamashtu poured, on the same terms */
    creeps_reset();        /* ...and every Creep a crib had poured out. There is
                              no creeps_rest() and nothing comes back: they are
                              transient, exactly like the webs below
                              (src/creep.h). world_leave() makes the same call
                              on every room change. */
    maggots_reset();       /* ...and every Maggot, on the creeps' terms
                              (src/maggot.h); this also silences the buzz. */
    rafflesias_reset();
    mushrooms_reset();
    living_statues_reset();
    hadads_reset();
    hadad_library_reset(); /* ...and any half-played crawl under the shelving */
    hadad_grinder_reset(); /* ...and any half-played death in the grinders     */
    adapa_reset();         /* ...and Adapa, and the watch that arms him        */
    adapa_death_reset();   /* ...and any half-played death of his             */
    gula_reset();          /* ...and Gula, the Kennels' one-off, and her howl  */
    lamashtu_reset();      /* ...and Lamashtu's health and clip                */
    anzu_boss_reset();     /* ...and the Anzu Emergent, and its opening        */
    anzu_boss2_reset();    /* ...and its second stage's */
    anzu_boss3_reset();    /* ...and its third's */
    lamashtu_boss_reset(); /* ...and any half-played encounter of hers         */
    seal_reset();          /* ...and the Seal she leaves behind, and its scene */
    descent_to_hell_reset();/* ...and the fall it ends in, and the tube's RAM */
    hell_hath_no_fury_reset();/* ...and the white the platform fades up out of */
    hhnf_from_sharur = 0;     /* ...and which door it was last entered by    */
    hhnf_from_wingscape = 0;
    hhnf_from_aws    = 0;
    hhnf_from_ribcage = 0;
    ribcage_from_lm  = 0;     /* ...and the three round the Lava Maze        */
    ribcage_from_le  = 0;     /* ...and Ribcage's east door                  */
    aws_from_lm      = 0;
    lm_from_aws      = 0;
    lm_from_hg       = 0;     /* ...and the Lava Maze's south-east door      */
    hg_from_tube     = 0;     /* ...and Heavens Gate's east door             */
    hg_from_stairway = 0;     /* ...and its gold gate                        */
    heaven_stairs_dir = -1;   /* ...and the gold gate's second stages        */
    heaven_gate_next  = 0;
    tube_from_dc     = 0;     /* ...and The Tube's north door                */
    sharur_arrival   = 0;     /* ...and Sharur's Trial's, and Lava U's       */
    lava_u_from_sw   = 0;
    plinth_from_wingscape = 0;/* ...and Hero's Plinth's, and Wingscape's     */
    plinth_from_chamber   = 0;
    wingscape_from_plinth = 0;
    heros_plinth_scene_reset();/* ...and any half-played jewel ceremony   */
    gula_death_reset();   /* ...and any half-played death of hers            */
    east_hall_quake_reset();/* ...and any half-played collapse in the East Hall */
    reception_hadad_reset();/* ...and any half-played one in the Reception   */
    rabisus_reset();
    rabisu_boss_reset();   /* forget any half-played boss encounter */
    asag_boss_reset();     /* ...and any half-played opening in Asag's arena.
                              asag_arena_init() also calls it on every arrival,
                              which covers walking in; this covers quitting to
                              the title mid-scene, which would otherwise carry a
                              pitched camera and a running speech clip out of the
                              room with it. */
    credits_reset();       /* ...and the end credits */
    delivery_intro_reset();/* ...and any half-played arrival sequence. This runs
                              BEFORE the arrival is armed on the New Game path
                              (see the frontend hook), so it never cancels the
                              one it is about to start. */
    fatdoors_reset();
    vines_reset();          /* ...and every vine curtain back to intact   */
    valve_handles_reset();  /* ...and the valve handle back on its pipe   */
    valve_puzzle_reset();   /* ...its three pipes unturned, and the drain
                               that one of them opens silenced. The water is
                               HARDWARE-looped, so a new game started while it
                               was running would otherwise carry the sound
                               into the mansion — see src/sound.h.        */
    greenhouse_flood_reset();/* ...and back OUT of the inventory, or a new
                               playthrough starts holding one              */
    oil_dispensers_reset(); /* ...and every oil tank back to its start. NOT
                               where player_oil is cleared (that is
                               item_pickups_reset, via crates_reset above, with
                               the rest of the inventory) — the tank is a fixture
                               of a room, not something the player carries, so it
                               resets with the world.                       */
    incinerator_reset();    /* ...and the Incinerator's conveyor emptied. With
                               the world rather than with the inventory, for the
                               tank's reason above: what is on the conveyor is
                               in a machine, not in the player's pockets. The
                               item is NOT handed back first — a new
                               playthrough is not a continuation of the one
                               that left it there.                          */
    sliding_bars_room_reset_gates(); /* ...and the Sliding Bars Room's four
                               gates back to their start spots            */
    kennels_puzzle_reset(); /* ...and the Kennels' four levers all up        */
    arm_puzzle_reset();     /* ...and every hand in The Head's relief empty.
                               The solved bit is a GameFlag and goes with
                               game_flags2 above; the board itself is dropped
                               by the_head_init on the next entry.         */
    hatch_puzzle_reset();   /* ...and The Hatch's board, its shot and any
                               half-played descent dropped. The two keyholes
                               themselves are GameFlags and are cleared with
                               the rest of game_flags.                      */
    setRGB0(&ctx->buffers[0].draw_env, 0, 0, 0);
    setRGB0(&ctx->buffers[1].draw_env, 0, 0, 0);
}

/* The BAD ENDING: the Anzu Enraged is dead and the player has not got what it takes to
   go on. Its death has left the screen white, and the video (tools/FMV_NOTES.txt) opens
   on white; the credits come straight after it, with no fade of their own. */
static int bad_ending = 0;

/* From an ending's room, faded to the title's purple, into STATE_CREDITS.

   >>> THE SESSION IS OVER HERE, not when the credits are. <<< The game is reset and
   the world rebuilt as New Game does it, so what the save menu at the end of the
   credits writes is a brand new game in the Delivery Area. That also leaves the
   return-to-title hook nothing of it to give back. */
static void begin_credits(RenderContext *ctx) {
    int with_tablet = (player_items & (1 << ITEM_TABLET_OF_DESTINIES)) != 0;
    int weapons     = player_weapons;
    world_silence_monsters();
    cdaudio_stop();
    DrawSync(0);                      /* the last frame may still be drawing */
    /* The boss's model first, as ever: everything below reads the disc. */
    rabisus_free_model();
    asags_free_model();
    lamashtus_free_model();
    anzus_free_model();
    anzu_enraged_free_model();
    anzu_enlightened_free_model();
    reset_game(ctx);                  /* ...which stops the credits too, so: */
    /* The boss is freed, and the credits' code is not in yet: the video has the heap. */
    if (bad_ending) fmv_play(ctx, "\\FMV\\BADEND.STR;1", 1);
    bad_ending = 0;
    credits_start(with_tablet);
    render_set_clear_colour(ctx, TITLE_BG_R, TITLE_BG_G, TITLE_BG_B);
    current_area = STATE_DELIVERY_AREA;
    world_new_game();
    /* WHAT NEW GAME PLUS CARRIES OVER: the weapons, and nothing else. The gun has
       the six Standard Rounds reset_game() leaves in the cylinder; the lantern is
       full; Sharur's plinth is bare. One not owned here is still to be found. */
    player_weapons |= weapons;
    if (weapons & (1 << WEAPON_HELLUMINATOR)) player_oil_refill();
    if (weapons & (1 << WEAPON_SHARUR))       game_flag_set(FLAG_SHARUR_TAKEN);
    area_bank_sync(STATE_CREDITS);
    credits_upload_textures();
    texmgr_loading_done();
    game_state = STATE_CREDITS;
}

/* Read one area's mesh into the shared room arena, evicting whatever room was
   in it. Called from STATE_LOADING for every area, and additionally from the
   title-exit path for the delivery area, which is the one room entered without
   a STATE_LOADING pass.

   Blocking CD access: legal here and nowhere else in the frame. See
   src/room_arena.h for why one arena is enough and why the outgoing room's mesh
   is safe to discard. A room missing from this switch loads no geometry and
   draws empty — add new rooms here as well as to draw_current_area(). */
static void load_area_geometry(GameState area) {
    /* THE HATCH'S DOORS ARE NOT PART OF THE ROOM ARENA, so nothing evicts them
       the way the incoming mesh evicts the outgoing one. They are 12 KB of
       malloc'd .smd and .pva held only while the player is in that room (see the
       memory note in hatch_doors.h), and this is the one call that runs on every
       transition — so it is where they are given back. the_hatch_load_geometry()
       reads them again below when the room being entered is that one, and
       hatch_doors_unload() is a no-op when they are not loaded. */
    hatch_doors_unload();
    /* And the Outside Catacombs' pair, for exactly the same reason: 4 KB of
       .smd standing in the catacomb mouth, held only while the player is in
       that room. outside_catacombs_load_geometry() reads them again below when
       that is the room being entered, and this is a no-op when they are not
       loaded. See src/catacomb_doors.h. */
    catacomb_doors_unload();
    /* ...and Descent to Hell's tube, the same again: 20 KB of .smd held only
       while that room is the one on screen (src/descent_to_hell.h). */
    descent_to_hell_unload_tube();
    /* ...and the Underworld's sky, 2 KB held across Chapter 4's rooms: kept on
       a move between two of them (underworld_sky_load is then a no-op), handed
       back on the way into anything else - which today means the title's next
       load, the only way out of the chapter (src/underworld_sky.h). */
    if (!area_is_underworld(area) || area == STATE_DESCENT_TO_HELL)
        underworld_sky_unload();

    switch (area) {
        case STATE_DELIVERY_AREA:    delivery_load_geometry();         break;
        case STATE_KITCHEN_DINING:   kitchen_load_geometry();          break;
        case STATE_RECEPTION:        reception_load_geometry();        break;
        case STATE_PIANO_ROOM:       piano_room_load_geometry();       break;
        case STATE_CONSERVATORY:     conservatory_load_geometry();     break;
        case STATE_2F_HALL:          hall_2f_load_geometry();          break;
        case STATE_MASTER_BEDROOM:   master_bedroom_load_geometry();   break;
        case STATE_EAST_HALL:        east_hall_load_geometry();        break;
        case STATE_LIBRARY:          library_load_geometry();          break;
        case STATE_LIBRARY_DESTROYED:library_destroyed_load_geometry();break;
        case STATE_EAST_STAIRWELL:   east_stairwell_load_geometry();   break;
        case STATE_ATTIC_STAIRWELL:  attic_stairwell_load_geometry();  break;
        case STATE_ATTIC_EXIT:       attic_exit_load_geometry();       break;
        case STATE_GARDEN_STAIRS:    garden_stairs_load_geometry();    break;
        case STATE_GARDEN_COURTYARD: garden_courtyard_load_geometry(); break;
        case STATE_FOUNTAIN_SQUARE:  fountain_square_load_geometry();  break;
        case STATE_OUTSIDE_CATACOMBS:outside_catacombs_load_geometry();break;
        case STATE_MAZE_ONE:         maze_one_load_geometry();         break;
        case STATE_MAZE_TWO:         maze_two_load_geometry();         break;
        case STATE_KEYSTONE_MAZE:    keystone_maze_load_geometry();    break;
        case STATE_CHAIN_ROOM:       chain_room_load_geometry();       break;
        case STATE_THE_HATCH:        the_hatch_load_geometry();        break;
        case STATE_REAR_GATE:        rear_gate_load_geometry();        break;
        case STATE_WEST_CORRIDOR:    west_corridor_load_geometry();    break;
        case STATE_STABLES:          stables_load_geometry();          break;
        case STATE_GREENHOUSE:       greenhouse_load_geometry();       break;
        case STATE_ASAG_ARENA:       asag_arena_load_geometry();       break;
        case STATE_CATACOMBS_ENTRY:  catacombs_entry_load_geometry();  break;
        case STATE_UP_DOWN_MAZE:     up_down_maze_load_geometry();     break;
        case STATE_INCINERATOR_ROOM: incinerator_room_load_geometry(); break;
        case STATE_TOMB:             tomb_load_geometry(); break;
        case STATE_ROOM_OF_ARMS:     room_of_arms_load_geometry(); break;
        case STATE_THE_PIT:          the_pit_load_geometry(); break;
        case STATE_NORTH_CHAMBER:    north_chamber_load_geometry(); break;
        case STATE_ROOM_OF_HEADS:    room_of_heads_load_geometry(); break;
        case STATE_CLEAVER_CORRIDOR: cleaver_corridor_load_geometry(); break;
        case STATE_CRUCIFIX_CORRIDOR: crucifix_corridor_load_geometry(); break;
        case STATE_SLIDING_BARS_ROOM: sliding_bars_room_load_geometry(); break;
        case STATE_ROOM_OF_LEGS:     room_of_legs_load_geometry(); break;
        case STATE_MEAT_PLANT:       meat_plant_load_geometry(); break;
        case STATE_ROOM_OF_BONES:    room_of_bones_load_geometry(); break;
        case STATE_CLEAVER_L:        cleaver_l_load_geometry(); break;
        case STATE_ZIG_ZAG_TOMB:     zig_zag_tomb_load_geometry(); break;
        case STATE_H_CORRIDOR:       h_corridor_load_geometry(); break;
        case STATE_ROOM_OF_TORSOS:   room_of_torsos_load_geometry(); break;
        case STATE_THE_SHELF:        the_shelf_load_geometry(); break;
        case STATE_GAOL_ENTRY:       gaol_entry_load_geometry(); break;
        case STATE_GAOL_CELLS:       gaol_cells_load_geometry(); break;
        case STATE_NURSERY:          nursery_load_geometry(); break;
        case STATE_ROOM_OF_BABY_NAMES: room_of_baby_names_load_geometry(); break;
        /* ONE MESH FOR ALL FIVE DEAD ENDS. */
        case STATE_DEAD_END_BENJ:
        case STATE_DEAD_END_MATTHEW:
        case STATE_DEAD_END_CHRISTOF:
        case STATE_DEAD_END_LUKE:
        case STATE_DEAD_END_MARK:    dead_end_load_geometry(); break;
        case STATE_THROAT:           throat_load_geometry(); break;
        case STATE_ROOM_OF_GUTS:     room_of_guts_load_geometry(); break;
        case STATE_NECK:             neck_load_geometry(); break;
        case STATE_THE_HEAD:         the_head_load_geometry(); break;
        case STATE_KENNELS:          kennels_load_geometry(); break;
        case STATE_LAMASHTU_ARENA:   lamashtu_arena_load_geometry(); break;
        case STATE_SEAL:             seal_load_geometry(); break;
        case STATE_DESCENT_TO_HELL:  descent_to_hell_load_geometry(); break;
        case STATE_HELL_HATH_NO_FURY:hell_hath_no_fury_load_geometry(); break;
        case STATE_SHARURS_TRIAL:    sharurs_trial_load_geometry(); break;
        case STATE_LAVA_U:           lava_u_load_geometry(); break;
        case STATE_WINGSCAPE:        wingscape_load_geometry(); break;
        case STATE_HEROS_PLINTH:     heros_plinth_load_geometry(); break;
        case STATE_CHAMBER_OF_DESTINY: chamber_of_destiny_load_geometry(); break;
        case STATE_A_WOMAN_SCORNED:  a_woman_scorned_load_geometry(); break;
        case STATE_RIBCAGE:          ribcage_load_geometry(); break;
        case STATE_LAVA_MAZE:        lava_maze_load_geometry(); break;
        case STATE_LIGHTNINGS_EDGE:  lightnings_edge_load_geometry(); break;
        case STATE_HEAVENS_GATE:     heavens_gate_load_geometry(); break;
        case STATE_THE_TUBE:         the_tube_load_geometry(); break;
        case STATE_DESTINYS_CABIN:   destinys_cabin_load_geometry(); break;
        case STATE_STAIRWAY_TO_HEAVEN: stairway_to_heaven_load_geometry(); break;
        case STATE_BIRD_CAGE:        bird_cage_load_geometry(); break;
        case STATE_CAGED_PILLARS:    caged_pillars_load_geometry(); break;
        case STATE_ANZU_SKY:         anzu_sky_load_geometry(); break;
        default: break;   /* title, menu, transitions: no room to build */
    }
}

/* ---- Shared per-frame helpers, used by every playable area ---- */

/* Start's edge state for the inventory menu. Initialised "held" so a press left
   over from the front end is swallowed rather than opening the menu on the
   first frame of play. handle_menu_open_arm() re-asserts that: the opening
   sequence is skipped WITH Start, so the button is still down when the Delivery
   Area comes up. */
static int menu_start_prev = 1;
static void handle_menu_open_arm(void) { menu_start_prev = 1; }

/* Open the inventory menu on a fresh Start press, remembering the area. */
static void handle_menu_open(void) {
    if (!pad_buff_len[0]) return;
    PadResponse *pad = (PadResponse *)pad_buff[0];
    int start_held = (~pad->btn & PAD_START) ? 1 : 0;
    if (start_held && !menu_start_prev) {
        current_area = game_state;
        menu_open();
        game_state = STATE_MENU;
    }
    menu_start_prev = start_held;
}

/* ---- SOFT RESET: QUIT A SESSION AND GO BACK TO THE TITLE -------------------
   There is no reset button on a controller, and the console's is the only other
   way out of a run. This is that way out: the same deliberate handful that opens
   the debug menu on the title screen (src/title.c's DEBUG_COMBO) ends the
   session instead when it is held during one. The two combos are the same six
   buttons ON PURPOSE — the screens they work on are disjoint, so neither can
   ever fire on the other's — and they are kept in step by name below.

   IT TAKES THE GAME-OVER SCREEN'S EXIT, VERBATIM: reset_game() then
   STATE_TITLE, and nothing else. Everything a session has to give back on the
   way out — the boss models, the sound bank, the delivery area's collision, the
   music, the armed ending beats — is done by the return-to-title hook at the
   foot of the main loop, which is keyed on the state CHANGE and so covers this
   route for free. That is the whole reason to go out through the same two lines
   rather than invent a quit path: there is exactly one teardown and this cannot
   drift out of step with it. */
#define SOFT_RESET_COMBO (PAD_L1 | PAD_L2 | PAD_R1 | PAD_R2 | PAD_SELECT | PAD_START)

/* Fires on the frame the LAST of the six goes down, so the order they are
   pressed in does not matter and holding them cannot re-fire. Start is one of
   the six and opens the inventory menu on its own, so a player reaching for
   this WILL usually open the menu first — which is why STATE_MENU is one of the
   states the combo is honoured in (see soft_reset_allowed). */
static int soft_reset_pressed(void) {
    static uint16_t prev_held = 0;
    if (!pad_buff_len[0]) { prev_held = 0; return 0; }
    uint16_t held    = ~((PadResponse *)pad_buff[0])->btn;
    uint16_t pressed = held & ~prev_held;
    prev_held = held;
    return (pressed & SOFT_RESET_COMBO) &&
           (held & SOFT_RESET_COMBO) == SOFT_RESET_COMBO;
}

/* Where quitting is allowed. DEFAULT-ALLOW, deliberately: every room is a
   game_state, and a default-deny switch here would be one more list that a new
   room has to be added to and silently breaks when it is not. So this names the
   handful of states where a quit would be WRONG instead:

     TITLE / INTRO   - not in a session. (The title's own copy of these buttons
                       opens the debug menu, and the intro is skipped with Start
                       and reads from the disc.)
     LOADING         - a single blocking frame of CD reads and mallocs that
                       BUILDS the room. Leaving in the middle of it is the one
                       thing that could hand the title a half-made area.
     DOOR / STAIR    - the transitions that run just before it, with a
                       destination already staged in pending_area.
     SAVE_MENU       - a memory-card write may be one frame away; the card is
                       not something to yank a frame out from under.

   Everything else — free roam, the inventory menu, cutscenes, the camera-locked
   puzzles, a boss fight, even the game-over screen itself — is fair game. */
static int soft_reset_allowed(GameState s) {
    switch (s) {
        case STATE_TITLE:
        case STATE_INTRO:
        case STATE_LOADING:
        case STATE_DOOR_ANIM:
        case STATE_STAIR_ANIM:
        case STATE_CATACOMB_WALK:
        case STATE_LADDER_ANIM:
        case STATE_SAVE_MENU:
            return 0;
        case STATE_CREDITS:
            return !credits_card_open();   /* its save menu, the same */
        default:
            return 1;
    }
}

/* ---- A ROOM TRANSITION THAT SHOWS THE RED LOADING SCREEN -------------------
   Every ordinary way out of a room in this game is a DOOR: the trigger sets
   pending_area, starts a door or stair animation, and STATE_LOADING runs behind
   the black screen that animation has already faded to. Asag's ending has two
   transitions that are not doors — the cut out of the arena at the end of his
   death, and the cut out of the Outside Catacombs when the facade has finished
   opening — and neither has a door to animate or a reason to invent one.

   So they go the way a title-screen Load Game and a debug level-select jump go:
   straight to STATE_LOADING with the red LOADING screen over it. That is why
   this sets nothing but the destination and the state — the SCREEN is put up by
   the room branch at the bottom of the loop, which notices that this frame's
   update took a transition and shows the loading screen INSTEAD of drawing the
   room. It has to be there and not here: show_loading_screen_now() lays down a
   full-screen opaque tile at the back of the OT, and this function runs in the
   middle of an update, before the room has drawn anything at all.

   THE MUSIC IS STOPPED HERE, as every door trigger stops it, and for the harder
   reason: STATE_LOADING reads the incoming room's mesh off the disc, and a data
   read issued while CD-DA is streaming hangs the drive
   (tools/TEXTURE_STREAMING_DEBUG.txt). Both of Asag's cuts happen in silence
   anyway — the boss's track was cut on the killing blow — so this is the belt
   to those braces, and it costs nothing when nothing is playing. */
/* 1 from the Lamashtu Arena's hand-off into the Seal to the end of that load:
   a doorless transition WITHOUT the red loading screen (see the arena's branch
   in update_current_area). Cleared by STATE_LOADING when the room is built. */
static int silent_transition = 0;
/* ...and of those, the ones handed off in WHITE rather than black: the
   loading frame is painted white and the room on the far side fades up out of
   it. Set alongside silent_transition by the hand-off that wants it; cleared
   with it at the foot of STATE_LOADING. Today: Descent to Hell -> Hell Hath No
   Fury. (The Seal -> Descent hand-off is white too, keyed on its destination,
   which fades up out of white on its own clock.) */
static int white_transition = 0;

static void begin_loading_transition(GameState to) {
    pending_area = to;
    cdaudio_stop();
    game_state   = STATE_LOADING;
}

/* ---- WHICH BEAT OF ASAG'S ENDING THE ROOM BEING ENTERED SHOULD RUN ---------
   The ending is three scenes in three rooms (tools/ADDING_THE_ASAG_FIGHT.txt
   PART 10), and the two that are NOT in the arena have to be armed by the
   transition that carries the player to them. This latch is how they are told.

   >>> IT USED TO BE INFERRED FROM current_area AND THAT WAS WRONG. <<< The
   first version captured `leaving_area = current_area` at the top of the
   STATE_LOADING branch and armed on "came from the arena" / "came from the
   Outside Catacombs". It reads correctly and it is not safe, because
   current_area DOES NOT SURVIVE EVERY ROUTE INTO A ROOM: the frontend hook at
   the foot of the main loop sets it to STATE_DELIVERY_AREA on ANY exit from the
   title into gameplay — the assignment is in the hook's own body, not inside
   its `game_state == STATE_DELIVERY_AREA` branch — so it lands on a New Game, a
   title-screen Load Game and a DEBUG LEVEL-SELECT JUMP alike, clobbering the
   value the loading branch has just set. Measured: booting straight into the
   arena leaves current_area reading 1 (STATE_DELIVERY_AREA) for the whole
   visit, so the door scene never armed and the player arrived in the Outside
   Catacombs to a shut facade and no scene.

   THE LATCH IS SET BY THE THING THAT KNOWS, AT THE MOMENT IT KNOWS. Both
   scenes are consequences of a transition this file itself takes, one line
   after asag_boss_leaving() / catacomb_open_finished() report — so there is
   nothing to infer and nothing downstream can overwrite it. It also makes the
   debug route work: jump into the arena, win, and the ending runs.

   Cleared when it is consumed, and on any return to the title so a session
   abandoned mid-ending cannot arm a scene in the next one. */
typedef enum {
    ENDING_NONE = 0,
    ENDING_DOORS,     /* Outside Catacombs: the catacomb doors come apart */
    ENDING_LANDING,   /* The Hatch: the drop off the well                 */
} EndingBeat;
static EndingBeat ending_beat = ENDING_NONE;

/* Advance one area: player movement + the area's own geometry/entities,
   then the shared weapon and particle systems. */
static void update_current_area(GameState area) {
    /* Drawer puzzle owns the camera + input while active: no free movement,
       collision, doors or weapons — just the puzzle's own update. */
    if (area == STATE_2F_HALL && trick_drawers_puzzle_active()) {
        update_zombies();       /* enemies keep chasing/attacking during the puzzle */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        update_rabisus();
        update_rafflesias();    /* ...and the garden flowers keep gripping */
        update_mushrooms();     /* ...and the Mushroom Head keeps hunting  */
        update_living_statues();/* ...and the statue keeps closing in       */
        update_hadads();        /* ...and Hadad keeps walking his corridor  */
        webs_update();          /* ...and their webs keep flying */
        player_status_update();
        trick_drawers_update();
        return;
    }
    /* Same deal for the kitchen's stove puzzle — plus the flame update, since
       the cook step burns the stove for three seconds while it owns the view. */
    if (area == STATE_KITCHEN_DINING && stove_puzzle_active()) {
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        update_rabisus();
        update_rafflesias();
        update_mushrooms();
        update_living_statues();
        update_hadads();
        webs_update();
        player_status_update();
        kitchen_stove_update();
        stove_puzzle_update();
        update_particles();
        return;
    }
    /* Same deal for the Incinerator's conveyor board. The crawlers keep moving
       — this chapter's monster, and the room can hold them — and the MACHINE
       keeps grinding, because the player can start it at the button and reach
       the conveyor well inside its eight and a half seconds. Locked hard (1) so
       the Circle working this board can never also read as a press on the
       button 1850 units away. */
    if (area == STATE_INCINERATOR_ROOM && incinerator_panel_active()) {
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        player_status_update();
        incinerator_room_machine_update(1);
        incinerator_panel_update();
        update_particles();
        return;
    }
    /* ...and The Head's arm switches: the shot over one arm and its box. The
       two Chapter 3 enemy ticks keep running on the Tomb's argument (none is
       seeded here today). */
    if (area == STATE_THE_HEAD && arm_puzzle_active()) {
        update_crawlers();
        update_lumberers();
        player_status_update();
        arm_puzzle_update();
        update_particles();
        return;
    }
    /* ...and the piano room's key puzzle. The only thing that can be in that
       room with it is Adapa, and he only comes once BOTH its puzzles are
       solved — but if a board can still be opened then, he keeps coming
       (enemies act during a puzzle; tools/ADDING_AN_ENEMY.txt STEP 7). */
    if (area == STATE_PIANO_ROOM && piano_puzzle_active()) {
        update_adapa();
        adapa_death_update();
        piano_puzzle_update();
        return;
    }
    /* ...and the same room's Anzu Tablet puzzle. */
    if (area == STATE_PIANO_ROOM && anzu_puzzle_active()) {
        update_adapa();
        adapa_death_update();
        anzu_puzzle_update();
        return;
    }
    /* ...and ADAPA'S DEATH (src/adapa_death.h), in either of his rooms: the
       camera turns onto him, he fades, and his spirit climbs out of sight.
       update_adapa stays — it is what keeps the arming watch and the body's
       state honest — but nothing else runs: no update_camera, no collision, no
       doors, the player anchored where they stood. The Library's other enemies
       are all dead by construction (that is what armed him there). */
    if ((area == STATE_PIANO_ROOM || area == STATE_LIBRARY) &&
        adapa_death_cutscene()) {
        update_adapa();
        player_status_update();
        adapa_death_update();
        update_particles();
        return;
    }
    /* ...and GULA'S DEATH (src/gula_death.h), in the Kennels: Adapa's scene
       exactly. update_gula stays (her state, and any flash, keep ticking);
       nothing else runs. Her eight dogs are all dead by construction - that is
       what called her. */
    /* ...and LAMASHTU's opening and death (src/lamashtu_boss.h): the camera is
       the director's, the player anchored. Her body and her gates keep
       moving; nothing else runs. The fight between is free play and does not
       come through here. */
    if (area == STATE_LAMASHTU_ARENA && lamashtu_boss_cutscene()) {
        lamashtu_boss_update();
        lamashtu_update();
        bars_update();
        player_status_update();
        update_particles();
        return;
    }
    /* ...and THE ANZU's opening (src/anzu_boss.h), on Lamashtu's terms: its
       fight is free play and does not come through here. */
    if (area == STATE_BIRD_CAGE && anzu_boss_cutscene()) {
        anzu_boss_update();
        anzu_update();
        player_status_update();
        update_particles();
        /* THE HAND-OFF INTO CAGED PILLARS, its second stage. The death has
           faded the arena and the body to black and held it; the next room is
           loaded behind that black (the arena -> Seal hand-off's silent
           transition), which is also what frees everything this stage held. */
        if (anzu_boss_leaving()) {
            pending_area      = STATE_CAGED_PILLARS;
            cdaudio_stop();
            silent_transition = 1;
            game_state        = STATE_LOADING;
        }
        return;
    }
    /* ...and CAGED PILLARS' opening and its boss's death (src/anzu_boss2.h).
       Nothing in the room can touch the player in either. */
    if (area == STATE_CAGED_PILLARS && anzu_boss2_cutscene()) {
        anzu_boss2_update();
        player_status_update();
        update_particles();
        /* Its death has gone to white and held it.
           WITH BOTH OF THE CHAMBER OF DESTINY'S PRIZES, Sharur and the REAL
           Tablet (the fake one is another item), there is a third stage: the
           sky is loaded under that white, which is also what frees this stage.
           WITHOUT BOTH, THE END OF THE GAME: the bad ending's video, out of that
           white, and the end credits (src/credits.h). Their branch at the foot of
           main() owns the frame from the next one on. */
        if (anzu_boss2_finished() && !credits_fading()) {
            if ((player_weapons & (1 << WEAPON_SHARUR)) &&
                (player_items & (1 << ITEM_TABLET_OF_DESTINIES))) {
                pending_area      = STATE_ANZU_SKY;
                cdaudio_stop();
                silent_transition = 1;
                white_transition  = 1;
                game_state        = STATE_LOADING;
            } else {
                bad_ending = 1;
                credits_fade_start();
            }
        }
        return;
    }
    /* ...and THE SKY's opening and its boss's death (src/anzu_boss3.h). */
    if (area == STATE_ANZU_SKY && anzu_boss3_cutscene()) {
        anzu_boss3_update();
        player_status_update();
        update_particles();
        /* Its death is THE END OF THE GAME: the Tablet, held in front of the
           camera, fades to the end credits (src/credits.h). */
        if (anzu_boss3_finished() && !credits_fading()) credits_fade_start();
        return;
    }
    /* ...and THE SEAL's scene (src/seal.h): the camera rising off the player
       and circling the seal while its lines light and it blows. Nothing else
       is in the room. */
    if (area == STATE_SEAL && seal_cutscene()) {
        seal_cutscene_update();
        player_status_update();
        update_particles();
        /* THE HAND-OFF INTO DESCENT TO HELL (src/descent_to_hell.h). The scene
           has faded to white and held it; the next room is loaded under that
           white - the arena -> Seal hand-off's silent transition, with the
           loading frame painted white instead of black (STATE_LOADING). */
        if (seal_leaving()) {
            pending_area      = STATE_DESCENT_TO_HELL;
            cdaudio_stop();
            silent_transition = 1;
            game_state        = STATE_LOADING;
        }
        return;
    }
    /* ...and DESCENT TO HELL, which is a cutscene from its first frame to its
       last: the camera falling down the spinning tube, the lines, the white.
       Nothing else is in the room and nothing else ticks.

       THE HAND-OFF INTO HELL HATH NO FURY (src/hell_hath_no_fury.h). The fall
       ends in full white with its last line held in it; then the next room is
       loaded under that white - the Seal's own hand-off into this room, again
       a silent transition with the loading frame painted white - and the
       platform fades up out of it. white_transition is what tells the far
       side to fade; a debug jump into the platform does not set it. */
    if (area == STATE_DESCENT_TO_HELL) {
        descent_to_hell_update();
        if (descent_to_hell_leaving()) {
            pending_area      = STATE_HELL_HATH_NO_FURY;
            cdaudio_stop();
            silent_transition = 1;
            white_transition  = 1;
            game_state        = STATE_LOADING;
        }
        return;
    }
    /* ...and HELL HATH NO FURY's opening drop (src/hell_hath_no_fury.h): the
       camera comes down out of the fog onto the seal. No update_camera,
       collision or apply_height - they would drop the eye to the floor from
       the first frame. Nothing else is in the room. */
    if (area == STATE_HELL_HATH_NO_FURY && hell_hath_no_fury_intro()) {
        hell_hath_no_fury_update(1);
        player_status_update();
        update_particles();
        return;
    }
    /* ...and SHARUR'S TABLET's examine (src/sharur_tablet.h): the camera on
       the face of the slab and the inscription fading in under it. Cross is
       the only input. The room's Nessies keep moving and spitting - enemies
       act during a board (tools/ADDING_AN_ENEMY.txt STEP 7) - and hit the
       ANCHORED player, not the camera. No collision or apply_height: the
       shot is 1050 out in the air. */
    if (area == STATE_SHARURS_TRIAL && sharur_tablet_examining()) {
        update_nessies();
        player_status_update();
        sharur_tablet_update(1);
        update_particles();
        return;
    }
    /* ...and the WINGS TABLET's puzzle (src/wings_tablet.h), on the same
       terms: the camera on the face, the cuneiform question and answers,
       Left/Right/Circle to answer and Cross to leave. The west door's Golem
       keeps going if it is awake (the guard cannot be: the tablet is silent
       while it stands). */
    if (area == STATE_WINGSCAPE && wings_tablet_examining()) {
        update_golems();
        player_status_update();
        wings_tablet_update(1);
        update_particles();
        return;
    }
    /* ...and the LIGHTNING TABLET's puzzle (src/lightning_tablet.h): the
       camera on the face, the cursor over its twelve squares, and once they
       are true the scene - the lines lighting, Ninurta's glow, the shatter.
       Nothing else lives in Lightnings Edge. */
    if (area == STATE_LIGHTNINGS_EDGE && lightning_tablet_examining()) {
        player_status_update();
        lightning_tablet_update(1);
        update_particles();
        return;
    }
    /* ...and the DESTINY TABLET's (src/destiny_tablet.h): the camera on the
       face, the word board over it, and once the four words are right the
       scene - the words glowing in turn, the shatter. The room's Nessies and
       Ahriman keep going, as the Wings Tablet's Golem does: the board is not
       a safe room. */
    if (area == STATE_DESTINYS_CABIN && destiny_tablet_examining()) {
        update_nessies();
        update_ahrimans();
        player_status_update();
        destiny_tablet_update(1);
        update_particles();
        return;
    }
    /* ...and the NINURTA STATUE's (src/ninurta_statue.h): the camera over
       the statue, the four squares and the inventory picker, and the
       finished statue held in shot. Nothing else lives in Heavens Gate. */
    if (area == STATE_HEAVENS_GATE && ninurta_statue_examining()) {
        player_status_update();
        ninurta_statue_update(1);
        update_particles();
        return;
    }
    if (area == STATE_KENNELS && gula_death_cutscene()) {
        update_gula();
        player_status_update();
        gula_death_update();
        update_particles();
        return;
    }
    /* ...and DESTINY'S DOOR's jewel ceremony (src/heros_plinth.h): the camera
       glides to the room's centre and follows the mini-bosses' spirits into
       the frame's jewels. Nothing else is in the room; the player is anchored
       where they pressed Circle, so the glide cannot drag the lava's test
       (which runs at the foot of this function, never reached) across a
       pool. */
    if (area == STATE_HEROS_PLINTH && heros_plinth_scene_active()) {
        player_status_update();
        heros_plinth_scene_update();
        update_particles();
        return;
    }
    /* ...and the CHAMBER OF DESTINY's plinth ceremony (src/destiny_plinths.h):
       the camera fixed on a west plinth while Sharur or the Tablet rises,
       glows and flies to it. No enemies in the room; the player is
       anchored where Circle was pressed. */
    if (area == STATE_CHAMBER_OF_DESTINY && destiny_plinths_active()) {
        player_status_update();
        destiny_plinths_update(1);
        sconces_update();       /* the corner flames keep burning in the shot */
        update_particles();
        return;
    }
    /* ...and the Room of Arms' gap examine: the camera goes 1500 straight up
       over the sealed pocket and looks down on the field of arms until Cross
       brings it back. Collision and apply_height are skipped for the usual
       reason — the player is ANCHORED at the gap and the camera is outside the
       room, 700 above the tops of its walls, so running either would resolve
       the shot against the geometry and drag it back to the floor.

       THE TWO ENEMY TICKS STAY. world.c seeds this room with neither today, and
       both loops skip every instance whose area is not current_area, so an
       empty room pays nothing — but a crawler or a lumberer placed here later
       must keep moving while the player stands there with the camera in the
       roof, exactly as they do behind the stove and plinth boards. */
    if (area == STATE_ROOM_OF_ARMS && room_of_arms_examine_active()) {
        room_of_arms_examine_update(0);
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        player_status_update();
        update_particles();
        return;
    }
    /* ...and The Pit's descent: the camera tilts down the slope, hops onto it
       and slides to the pit floor (src/the_pit.c, THE DESCENT). The Room of Arms'
       shape exactly. No update_camera, collision or apply_height, because the
       shot runs down a slope the proxy does not have and apply_height would
       drag the eye to whichever floor zone it is over. The player is anchored at
       the landing, and both enemy ticks stay for the reason given above. */
    if (area == STATE_THE_PIT && the_pit_descent_active()) {
        the_pit_descent_update(0);
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        player_status_update();
        update_particles();
        return;
    }
    /* The Keystone Maze's plinth puzzle: the item picker and the payoff cut BOTH
       own the camera and input. Enemies keep running for the same reason the
       stove's board does — the player is stood at the plinth the whole time —
       even though this room is seeded empty today. */
    if (area == STATE_KEYSTONE_MAZE && keystone_plinths_active()) {
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        keystone_plinths_update();
        return;
    }
    /* The Valve Puzzle's board, its fit animation and its two log beats, in
       whichever of the three pipe rooms the player is standing in. Enemies keep
       running for the reason the stove's board and the Keystone Maze's picker
       keep theirs running: the player is stood at the pipe the whole time and
       nothing has taken them out of the room.

       >>> IT HAS TO TICK valve_handles_update() ITSELF. <<< That call lives
       BELOW the area dispatch, past this early return, and it is what advances
       the fit — the wheel sliding in and taking its three turns. Without it the
       animation would freeze on its first frame for exactly as long as the
       puzzle owns the screen, which is the whole of it. update_particles() is
       here for the same reason the stove's copy is. */
    if (valve_puzzle_active()) {
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        update_rabisus();
        update_rafflesias();
        update_mushrooms();
        update_living_statues();
        update_hadads();
        webs_update();
        item_pickups_update();
        sml_meds_update();
        player_status_update();
        valve_puzzle_update();
        valve_handles_update();
        update_particles();
        return;
    }
    /* ASAG'S OPENING SCENE. The camera is the script's from the moment the
       player lands at the bottom of the shaft until it hands it back: the faint
       resolving, the pan after him, the boils, and the two lines of speech. See
       src/asag_boss.h.

       >>> WHAT THIS BRANCH IS FOR IS EVERYTHING IT DOES *NOT* CALL. <<< No
       update_camera — which is also what holds the scene's pitch, since
       apply_height() would drag cam_y to the floor and nothing would put the
       tilt back. No apply_collision_reception, because the player is anchored
       and is not walking into anything. No door trigger, because this room has
       no door. tools/ADDING_A_BOSS_ENCOUNTER.txt STEP 9 is the shape and this
       is it exactly.

       THE DIRECTOR BEFORE THE CLOCK, as in the free-play branch further down
       and for the identical one-frame reason spelled out there.

       The fight in the middle is FREE PLAY and must not come through here,
       which is why the gate is asag_boss_cutscene() and not "is the encounter\nrunning" — the predicate is false in ABE_FIGHT on purpose. */
    if (area == STATE_ASAG_ARENA && asag_boss_cutscene()) {
        asag_boss_update();
        asag_update();
        /* >>> AND THE FIGHT TICKS IN HERE TOO, WHICH IS NOT OBVIOUS. <<< The
           only cutscene that runs with the fight in any state but OFF is the
           DEATH, and asag_boss_update() has already called asag_fight_stop() by
           then — so on the face of it this call has nothing to do. It is here
           for the frame the death is armed ON: begin_death() runs inside
           asag_boss_update() above, and without this the trail, the boulders
           and the puss balls would miss their one tick of clean-up and the last
           frame before the camera cut would keep whatever was in the air. It
           costs an early return the rest of the time. */
        asag_fight_update();
        player_status_update();
        update_particles();
        /* >>> AND THIS IS WHERE THE ENCOUNTER ENDS AND THE ROOM IS LEFT. <<<
           asag_boss_leaving() is 1 for exactly one frame, at the end of the
           death's fade. The arena has no door and no exit of its own — see
           src/asag_boss.h, which used to call that the one thing still missing —
           so the way out is a hard cut to the Outside Catacombs under the red
           LOADING screen, where the two leaves in the facade come apart
           (src/catacomb_open.h).

           TAKEN HERE AND NOT IN THE ROOM'S FREE-PLAY BRANCH BELOW, for the
           reason The Hatch's drop is taken in its puzzle branch: the death is a
           cutscene for its whole length, so the free-play branch never sees the
           frame this happens on. */
        if (asag_boss_leaving()) {
            begin_loading_transition(STATE_OUTSIDE_CATACOMBS);
            ending_beat = ENDING_DOORS;
        }
        return;
    }
    /* ASAG'S ENDING, BEAT 2: THE CATACOMB DOORS. A fixed shot of the facade at
       the north end of the Outside Catacombs while the two leaves slide apart
       and the doorway behind them lights up. See src/catacomb_open.h.

       The same shape as the arena's branch above and for the same reasons: no
       update_camera (which is what holds the scene's pitch — apply_height()
       would drag cam_y to the floor and nothing would put the tilt back), no
       collision because the player is anchored, and no gate trigger. The room's
       entities are seeded empty here (world.c, for the sound-bank reason
       Fountain Square's header gives), so unlike The Hatch's branch below there
       is nothing in this room that has to keep running.

       AND THE CUT OUT OF IT, on the one frame catacomb_open_finished() reports:
       The Hatch, under the red LOADING screen again, where the player is
       dropped off the well. */
    if (area == STATE_OUTSIDE_CATACOMBS && catacomb_open_active()) {
        catacomb_open_update();
        player_status_update();
        update_particles();
        if (catacomb_open_finished()) {
            begin_loading_transition(STATE_THE_HATCH);
            ending_beat = ENDING_LANDING;
        }
        return;
    }
    /* ASAG'S ENDING, BEAT 3: THE DROP OFF THE WELL, in The Hatch's north
       chamber. A second of camera and then the player has their legs back — see
       src/hatch_arrival.h. It ends in free play rather than in a transition, so
       there is nothing to poll here: hatch_arrival_active() simply goes false
       and the room's own branch picks up on the next frame.

       >>> THE FOUR CORNER STATUES KEEP RUNNING. <<< Same call and same reason as
       the keyhole branch below: this enemy acts on the CAMERA's facing, so a
       camera-locked scene is exactly where it must not be skipped. They cannot
       reach the player — the nearest plinth is some 1500 from the landing
       against a 600 arming radius — but the rule is about the shape, not about
       this room's measurements. */
    if (area == STATE_THE_HATCH && hatch_arrival_active()) {
        hatch_arrival_update();
        update_living_statues();
        player_status_update();
        update_particles();
        return;
    }
    /* THE HATCH'S TWO KEYHOLES, the swing that follows the second key, and the
       descent into the pit. Same shape as the valve's branch above and for the
       same reasons: the player is stood at the lip the whole time, nothing has
       taken them out of the room, so the enemies keep running.

       >>> IT HAS TO TICK hatch_doors_update() ITSELF. <<< That is what advances
       the swing, and the swing plays out entirely inside this branch — the
       leaves are thrown while the puzzle still owns the camera. Without it they
       would freeze on their first frame.

       THE DROP'S TRANSITION IS TAKEN HERE and not in the room's block below,
       because the descent never reaches it: hatch_puzzle_active() is true for
       the whole of the fall. It lands in STATE_ASAG_ARENA (src/asag_arena.h). */
    if (area == STATE_THE_HATCH && hatch_puzzle_active()) {
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        /* THE FOUR CORNER STATUES KEEP RUNNING, and this call is why the
           branch needs one at all: the board and the drop point the camera at
           a fixed shot, and a statue behind the player would otherwise be
           frozen for the whole scene — this enemy acts on the CAMERA's facing,
           so a camera-locked puzzle is exactly where it must not be skipped
           (see the same call in the shared tail, and in the Attic Exit's
           exit-door branch). It cannot reach the player down the shaft: the
           strike tests horizontal and vertical separately and the drop rides
           the camera 1200 below the lip, well past LST_CATCH_DIST. */
        update_living_statues();
        player_status_update();
        hatch_puzzle_update(0);   /* the scene owns the screen: never locked */
        hatch_doors_update();
        update_particles();
        if (hatch_puzzle_drop_done()) {
            /* The shaft lands in ASAG'S ARENA (src/asag_arena.h). >>> AND THERE
               IS NO WAY BACK. <<< The arena has no exit at all in this build:
               the shaft cannot be climbed and where the room actually leads has
               not been decided, so the only ways out of it are the debug level
               select and dying. That is deliberate and it is written down in
               the arena's header — it means a save made BEFORE this drop is the
               only route back into the rest of the game. */
            pending_area = STATE_ASAG_ARENA;
            /* >>> THE MUSIC STOPS BEFORE THE TRANSITION STARTS, NOT AFTER. <<<
               It used to be the other way round and could not stay that way:
               DOOR_PANEL_FALL reads the arena's mud TIM off the disc from inside
               door_anim_start(), and a data read issued while CD-DA is streaming
               hangs the drive. The read has its own cdaudio_suspend/resume
               bracket, which would be enough — but resume would then restart The
               Hatch's track for the length of the fall, which is not what the
               player should hear on the way down. Stopping first makes the
               bracket a no-op and the fall silent. */
            cdaudio_stop();
            /* NOT a door. Four mud quads rushing the camera — the ground coming
               up at a falling player, carrying straight on from the drop
               hatch_puzzle.c has just played. This borrowed DOOR_PANEL_GATE
               until now, so a 1200-unit fall down a shaft used to be announced
               by a garden gate creaking open. See door_anim.h. */
            door_anim_start(DOOR_PANEL_FALL);
            game_state   = STATE_DOOR_ANIM;
        }
        return;
    }
    /* The Attic Exit's lightswitch puzzle only takes the camera for its PAYOFF —
       the levers themselves are thrown in free play below. While the gate is
       winching up, nothing else in the room runs. */
    if (area == STATE_ATTIC_EXIT && lightswitch_puzzle_active()) {
        lightswitch_update();
        return;
    }
    /* The Greenhouse's pipe buttons, same shape and for the same reason: the
       buttons are pressed in free play (below), and only the shot of the vine
       curtain winding out of the annexe doorway takes the camera. */
    if (area == STATE_GREENHOUSE && greenhouse_puzzle_active()) {
        greenhouse_puzzle_update();
        return;
    }
    /* The same room's FLOOD — the shot over the nave while the roof sprinklers
       run and the room fills up behind them. Same shape again, and it goes
       BEFORE the buttons' branch would matter because the two can never be
       active at once: the buttons go inert the moment their board is answered,
       and this one runs from a wheel at the other end of the room. */
    if (area == STATE_GREENHOUSE && greenhouse_flood_active()) {
        greenhouse_flood_update();
        /* >>> AND THE TWO ENEMIES IT SUMMONS KEEP RUNNING. <<< Unlike the pipe
           buttons' payoff, which suspends a room with nothing in it, the whole
           point of this shot is what arrives during it: the mushrooms are in
           MSH_FALL for the first 23 frames of the hold and would hang in the
           roof until control came back without this call, and the flowers'
           idle animation would start a beat late. Both are area-tagged, so
           these are the same two calls the shared tail makes. */
        update_rafflesias();
        update_mushrooms();
        return;
    }
    /* The same room's exit-door puzzle DOES take the camera and input for its
       whole duration, like the stove board. Enemies keep running: the player is
       stood at the door the whole time.

       This also covers the QUAKE that follows pulling the four key stones back
       out of that door — it is a state of the same module precisely so that it
       inherits this branch and the overlay suppression further down, rather than
       needing a cutscene branch of its own like the boss and the delivery
       intro. See exit_door_puzzle.h. */
    if (area == STATE_ATTIC_EXIT && exit_door_puzzle_active()) {
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        update_rabisus();
        update_tentacles();    /* the four guarding the north levers */
        update_rafflesias();
        update_mushrooms();
        update_living_statues();
        update_hadads();
        webs_update();
        player_status_update();
        exit_door_puzzle_update();
        return;
    }
    /* ...and the same quake again, this time in the East Hall, on the first
       arrival back out of the wrecked Library (east_hall_quake.h). Same shape as
       the branch above and for the same reason — update_camera, apply_collision
       and apply_height must NOT run, or the walls would push the shake around —
       but it needs a branch of its own because it is not a state of any puzzle
       this room hosts. The room's enemies keep running: the player is stood just
       inside the door the whole time, exactly as in the Attic Exit. */
    if (area == STATE_EAST_HALL && east_hall_quake_active()) {
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_maggots();       /* ...and the maggots keep biting */
        update_rabisus();
        player_status_update();
        east_hall_quake_update();
        return;
    }
    /* ...and the SAME quake a third time, in the Reception, on the entry that
       arms its Hadad encounter (reception_hadad.h). Same shape and same reason
       as the branch above — update_camera, apply_collision and apply_height
       must NOT run, or the walls would push the shake around. update_hadads is
       called for uniformity with the other quake branches and because he is the
       one thing this room can contain: he is HAD_ABSENT for the whole five
       seconds today (his director does not begin him until well after control
       returns), so it costs nothing and cannot be forgotten if that ever
       changes. */
    if (area == STATE_RECEPTION && reception_hadad_active()) {
        update_hadads();
        player_status_update();
        reception_hadad_update();
        return;
    }
    /* The Garden Courtyard's boss encounter takes the camera and all input for
       its reveal and for its death sequence — but NOT for the fight in between,
       which is ordinary free play and falls through to the branch below.
       update_rabisus still runs: the boss keeps facing the player throughout
       both cutscenes, and the director poses the body through it. */
    if (area == STATE_GARDEN_COURTYARD && rabisu_boss_cutscene()) {
        update_rabisus();
        player_status_update();
        rabisu_boss_update();
        update_particles();
        return;
    }
    /* ...and the Delivery Area's arrival sequence, on a New Game only. It drives
       the camera over the fence by hand, so update_camera and apply_height must
       not run: gravity would haul the jump straight back down onto the ground,
       and apply_collision would push the camera off the grass outside the yard
       the moment the sequence put it there. Nothing else in the room needs
       ticking — the yard starts with no enemies in it (world.c). */
    if (area == STATE_DELIVERY_AREA && delivery_intro_active()) {
        delivery_intro_update();
        return;
    }
    /* ...and the Library Destroyed's crawl under the collapsed shelving, which
       takes the camera and all input for its six seconds. Only the crawl — the
       rest of that encounter is free play with something walking at you and
       falls through to the branch below.

       >>> update_hadads IS DELIBERATELY NOT CALLED HERE. <<< Unlike the boss
       reveal, this cutscene is not something the player watches from safety:
       Hadad is mid-walk down the west aisle and the anchored player is standing
       right where he is heading, so ticking him would let a contact blow land on
       somebody who is supposedly under the floor and cannot be touched. Freezing
       him costs nothing, because the director TELEPORTS him to the single door
       the frame control comes back regardless of where the walk had got to
       (hadad_library.h). His music is a latch and simply keeps playing. */
    if (area == STATE_LIBRARY_DESTROYED && hadad_library_cutscene()) {
        player_status_update();
        hadad_library_update();
        update_particles();
        return;
    }
    /* ...and the Rear Gate's grinder death, which takes the camera from the
       frame the plates have him until his spirit is out of sight.

       THE GRINDERS KEEP CLOSING UNDER IT, which is the one call in here that is
       not obvious: the whole scene is played to their travel (the squash, the
       roar and the kill are all timed off it) and grinder_puzzle_update is what
       drives them. It takes lock == 1 throughout, so the lever cannot be thrown
       from inside the cutscene it started.

       >>> update_hadads IS DELIBERATELY NOT CALLED. <<< The director poses the
       body by hand for six seconds — sliding him onto the centre line and
       scaling him to the gap — and a tick of the AI would walk him straight back
       out from between the plates. Nothing else in this room needs ticking: it
       is seeded with no other enemies, and the player is anchored. */
    if (area == STATE_REAR_GATE && hadad_grinder_cutscene()) {
        grinder_puzzle_update(1);
        player_status_update();
        hadad_grinder_update();
        update_particles();
        return;
    }
    /* ROOTED (camera.h): turn and attack but no walking - the Lamashtu Arena's
       fade into the dark and the Seal's black second. Set on every frame, here,
       from the room the player is actually in. */
    /* ...and an AHRIMAN's gaze (src/ahriman.h): from the flash until the one
       that froze the player is dead. Area-gated inside, like everything else
       here, so it cannot follow the player through a door. */
    player_rooted = (area == STATE_LAMASHTU_ARENA && lamashtu_boss_roots_player()) ||
                    (area == STATE_SEAL && seal_roots_player()) ||
                    (area == STATE_HELL_HATH_NO_FURY && hell_hath_no_fury_fading()) ||
                    ahrimans_hold_player(area);
    update_camera();
    /* Menu open: the area still ticks (enemies move, gravity applies) but every
       player-driven level interaction — doors, stairs, the drawer puzzle, save
       point, prop examines — is locked out until the menu closes. */
    int lock = (game_state == STATE_MENU);
    if (area == STATE_KITCHEN_DINING) {
        apply_collision_kitchen_dining();
        apply_height();
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        sml_meds_update();
        kitchen_stove_update();
        if (!lock) stove_puzzle_update();   /* stove prompt + puzzle trigger */
        if (!lock && kitchen_door_triggered()) {
            pending_area = STATE_DELIVERY_AREA;
            door_anim_start(DOOR_PANEL_OUTER);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();   /* silence during the transition; delivery music
                                 starts when the delivery area finishes loading */
        } else if (!lock && to_reception_door_triggered()) {
            pending_area = STATE_RECEPTION;
            door_anim_start(DOOR_PANEL_INNER);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();   /* silence during the transition; reception music
                                 starts when reception finishes loading */
        }
    } else if (area == STATE_RECEPTION) {
        /* Placeholder room: walkable, flat-shaded. Walls-only collision (no
           kitchen props, which are global and would collide invisibly here). */
        save_points_update();
        apply_collision_reception();
        apply_height();
        item_pickups_update();
        /* The Hadad encounter's director: after the entry quake this is the
           frame-by-frame watch on the floor in front of the stair head, and it
           is a no-op in every state but that one (reception_hadad.h). NOT
           gated on `lock` — the crossing is a place the player walks onto, not
           an interaction they press, and the Start menu is no more a pause for
           this than it is for the enemy it starts. */
        reception_hadad_update();
        if (!lock && save_point_triggered()) {
            /* Stand at the save point and press Circle to open the save flow.
               current_area is already STATE_RECEPTION, so the menu returns here. */
            save_menu_open();
            game_state = STATE_SAVE_MENU;
        } else if (!lock && reception_door_triggered()) {
            /* FOUR OF THIS ROOM'S SIX DOORS ARE RUBBLE once FLAG_HADAD_TWO is
               set — this one, CDOOR, HDOOR and EDOOR (reception.h). Each keeps
               its green sign, so the player walks up and presses O as normal;
               all that changes is that the press posts a line instead of
               starting a transition. Tested HERE rather than inside the
               *_triggered() helpers, the same arrangement the East Hall's
               rubble has (east_hall_quake.h): the trigger keeps meaning "the\nplayer pressed O at this door", and which room is behind a door
               stays the one decision made in this file. */
            if (reception_sealed()) {
                show_pickup_msg_raw("There is rubble behind the door!");
            } else {
                pending_area = STATE_KITCHEN_DINING;
                door_anim_start(DOOR_PANEL_INNER);   /* same interior double door */
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();   /* silence during the transition; kitchen music
                                     resumes when the kitchen finishes loading */
            }
        } else if (!lock && wdoor_triggered()) {
            /* The piano room. NOT sealed — this door and NDOOR are the way in
               and the way on, so the encounter has somewhere to come from. */
            pending_area = STATE_PIANO_ROOM;
            door_anim_start(DOOR_PANEL_WOOD);    /* single wooden door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && cdoor_triggered()) {
            if (reception_sealed()) {
                show_pickup_msg_raw("There is rubble behind the door!");
            } else {
                pending_area = STATE_CONSERVATORY;
                door_anim_start(DOOR_PANEL_WOOD);    /* single wooden door */
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
        } else if (!lock && hdoor_triggered()) {
            if (reception_sealed()) {
                show_pickup_msg_raw("There is rubble behind the door!");
            } else {
                pending_area = STATE_2F_HALL;
                door_anim_start(DOOR_PANEL_WOOD);    /* single wooden door */
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
        } else if (!lock && edoor_triggered()) {
            /* Double door on the upper floor's east wall, into the East Hall. */
            if (reception_sealed()) {
                show_pickup_msg_raw("There is rubble behind the door!");
            } else {
                pending_area = STATE_EAST_HALL;
                door_anim_start(DOOR_PANEL_INNER);   /* interior double door */
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
        } else if (!lock && ndoor_triggered()) {
            /* North-west door on the upper floor, into the West Corridor. A
               single wooden leaf, so the same transition as the ground-floor
               piano/conservatory doors. */
            pending_area = STATE_WEST_CORRIDOR;
            door_anim_start(DOOR_PANEL_WOOD);    /* single wooden door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_EAST_HALL) {
        /* Flat single-floor room; the shared wall collision routine is generic
           over current_collision_room (other rooms' props gate themselves out,
           and east_hall_init clears the two that don't). */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed yet, but keeps the room uniform */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        if (!lock && east_hall_wdoor_triggered()) {
            pending_area = STATE_RECEPTION;
            door_anim_start(DOOR_PANEL_INNER);   /* same interior double door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && east_hall_edoor_triggered()) {
            /* Double door at the hall's east end, into the library — or into
               the Library Destroyed once the keystones have come back out of the
               Attic Exit's door. One doorway, two rooms behind it; the rule is
               library_destroyed_active() and lives in one place.

               ...unless the ceiling came down on the far side of it on the way
               out of the wrecked Library (east_hall_quake.h). The door then
               keeps its sign — the player is meant to try it — and Circle only
               says why nothing happens. Handled HERE rather than inside
               east_hall_edoor_triggered() so the trigger keeps meaning "the\nplayer pressed O at this door" and the room this door leads to
               stays the one decision made in this file. */
            if (game_flag(FLAG_EAST_HALL_RUBBLE)) {
                show_pickup_msg_raw("There is rubble behind the door!");
            } else {
                pending_area = library_destroyed_active() ? STATE_LIBRARY_DESTROYED
                                                          : STATE_LIBRARY;
                door_anim_start(DOOR_PANEL_INNER);   /* interior double door */
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
        } else if (!lock && east_hall_sdoor_triggered()) {
            /* Single wooden door in the south wall, onto the East Stairwell's
               west landing. */
            pending_area = STATE_EAST_STAIRWELL;
            door_anim_start(DOOR_PANEL_WOOD);    /* single wooden door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_LIBRARY) {
        /* Flat single-floor room; the shared wall collision routine is generic
           over current_collision_room (other rooms' props gate themselves out,
           and library_init clears the two that don't). */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* one in the northern strip */
        update_spiders();      /* three on the reading room's ceiling */
        update_crawlers();
        update_lumberers();
        update_rabisus();
        update_adapa();        /* ...and once all four are dead, Adapa */
        adapa_death_update();
        item_pickups_update();
        if (!lock && library_wdoor_triggered()) {
            pending_area = STATE_EAST_HALL;
            door_anim_start(DOOR_PANEL_INNER);   /* same interior double door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && library_sdoor_triggered()) {
            /* Single wooden door in the reading room's south wall, onto the
               East Stairwell's east landing. */
            pending_area = STATE_EAST_STAIRWELL;
            door_anim_start(DOOR_PANEL_WOOD);    /* single wooden door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_LIBRARY_DESTROYED) {
        /* The Library's replacement once FLAG_HADAD_TWO is set. Identical
           handling to the branch above — same flat single floor, same two doors
           to the same two rooms — plus the Hadad encounter this room now hosts.
           item_pickups_update stays: it is a no-op with none placed, and it is
           what a later addition needs. */
        apply_collision_reception();
        apply_height();
        update_hadads();          /* the U-shaped chase */
        hadad_library_update();   /* ...and the crawl gap's prompt watching for O */
        item_pickups_update();
        if (!lock && library_destroyed_wdoor_triggered()) {
            pending_area = STATE_EAST_HALL;
            door_anim_start(DOOR_PANEL_INNER);   /* same interior double door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && !hadad_library_seals_sdoor() &&
                   library_destroyed_sdoor_triggered()) {
            pending_area = STATE_EAST_STAIRWELL;
            door_anim_start(DOOR_PANEL_WOOD);    /* single wooden door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_EAST_STAIRWELL) {
        /* Two disconnected landings, both flat at y=0; the shared wall collision
           routine is generic over current_collision_room (other rooms' props
           gate themselves out, and east_stairwell_init clears the two that
           don't). Only one of the two doors is reachable from a given arrival —
           the chain-link fences do not open. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed yet, but keeps the room uniform */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();     /* the east landing's medipac */
        if (!lock && east_stairwell_wdoor_triggered()) {
            pending_area = STATE_EAST_HALL;
            door_anim_start(DOOR_PANEL_WOOD);    /* same single wooden door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && east_stairwell_edoor_triggered()) {
            /* The east landing's door into the library — same swap as the East
               Hall's: FLAG_HADAD_TWO decides which of the two rooms is there. */
            pending_area = library_destroyed_active() ? STATE_LIBRARY_DESTROYED
                                                      : STATE_LIBRARY;
            door_anim_start(DOOR_PANEL_WOOD);    /* same single wooden door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && east_stairwell_stairs_triggered()) {
            /* Climb the east landing's stairs to the attic (stair-climb
               transition, the same one the conservatory <-> 2F hall pair use). */
            pending_area = STATE_ATTIC_STAIRWELL;
            stair_anim_start(STAIR_UP);
            game_state   = STATE_STAIR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_ATTIC_STAIRWELL) {
        /* Flat single-floor attic; the shared wall collision routine is generic
           over current_collision_room (other rooms' props gate themselves out,
           and attic_stairwell_init clears the two that don't). */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed yet, but keeps the room uniform */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        if (!lock && attic_stairwell_stairs_triggered()) {
            /* Back down to the East Stairwell's east landing. */
            pending_area = STATE_EAST_STAIRWELL;
            stair_anim_start(STAIR_DOWN);
            game_state   = STATE_STAIR_ANIM;
            cdaudio_stop();
        } else if (!lock && attic_stairwell_exit_door_triggered()) {
            /* North through the west room's door into the Attic Exit. */
            pending_area = STATE_ATTIC_EXIT;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_ATTIC_EXIT) {
        /* Flat single-floor room; the shared wall collision routine is generic
           over current_collision_room (other rooms' props gate themselves out,
           and attic_exit_init clears the two that don't). */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed yet, but keeps the room uniform */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        update_tentacles();    /* two in front of each of the north-wall levers */
        item_pickups_update();
        if (!lock) lightswitch_update();   /* the four levers + their light cones */
        /* The north-wall exit door: its keystone board, or — once unlocked —
           the press that walks through it. */
        if (!lock && !lightswitch_puzzle_active()) exit_door_puzzle_update();
        /* A Circle that just tripped the payoff must not also be read as the
           exit door: the cutscene has already flung the camera across the room
           by the time this runs. Nor may one press work both doors at once —
           they are at opposite ends of the room, so only the range check keeps
           them apart, but the puzzle's own Circle edge state is separate. */
        if (!lock && exit_door_exit_triggered()) {
            /* North through the unlocked exit door, onto the Garden Stairs. Its
               own transition: both leaves of the exit door swing away from the
               camera before the player walks through. */
            pending_area = STATE_GARDEN_STAIRS;
            door_anim_start(DOOR_PANEL_EXIT);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && !lightswitch_puzzle_active() &&
                   !exit_door_puzzle_active() && attic_exit_door_triggered()) {
            /* South through the door, back into the Attic Stairwell. */
            pending_area = STATE_ATTIC_STAIRWELL;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_GARDEN_STAIRS) {
        /* A five-flight switchback shaft. The shared wall collision routine is
           generic over current_collision_room, and apply_height picks the right
           landing/flight out of the stacked floor zones (see the ordering note
           in garden_stairs_floor_zones_init). */
        save_points_update();
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed yet, but keeps the room uniform */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();     /* the bottom landing's medipac */
        if (!lock && save_point_triggered()) {
            /* Save point on the top east landing; current_area is already
               STATE_GARDEN_STAIRS, so the menu returns here. */
            save_menu_open();
            game_state = STATE_SAVE_MENU;
        } else if (!lock && garden_stairs_door_triggered()) {
            /* South through the exit door, back into the Attic Exit. */
            pending_area = STATE_ATTIC_EXIT;
            door_anim_start(DOOR_PANEL_EXIT);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && garden_stairs_cg_door_triggered()) {
            /* West through the cage door at the bottom, out into the Garden
               Courtyard. Same two-leaf transition as the exit door above —
               it is the same kind of caged double gate. */
            pending_area = STATE_GARDEN_COURTYARD;
            door_anim_start(DOOR_PANEL_EXIT);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_GARDEN_COURTYARD) {
        /* Flat-ish walled garden: three terraces a step apart, so the shared
           wall collision routine (generic over current_collision_room) and
           apply_height's non-overlapping floor zones handle it between them. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed yet, but keeps the room uniform */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        rabisu_boss_update();  /* arms the reveal, then watches for the kill */
        item_pickups_update();
        sml_meds_update();
        /* The gate is sealed for the whole encounter — reveal, fight and death.
           The seal is tested FIRST so the trigger is never even polled while it
           holds; garden_courtyard_door_arm() is called when the seal lifts (see
           rabisu_boss.c) so the Circle edge state is not left stale. */
        if (!lock && !rabisu_boss_seals_door() && garden_courtyard_door_triggered()) {
            /* East through the cage door, back onto the Garden Stairs. */
            pending_area = STATE_GARDEN_STAIRS;
            door_anim_start(DOOR_PANEL_EXIT);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && !rabisu_boss_seals_door() &&
                   garden_courtyard_ngate_triggered()) {
            /* North through the gate in the hedge, into Fountain Square. The one
               transition in the game that is not a door: DOOR_PANEL_GATE, a
               single iron leaf swinging over the length of SFX_GATE. */
            pending_area = STATE_FOUNTAIN_SQUARE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_FOUNTAIN_SQUARE) {
        /* Flat parterre: one paved plane, so the shared wall collision routine
           (generic over current_collision_room) and a single floor zone are the
           whole of it. */
        save_points_update();   /* spin this room's parterre save point */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed — see world_seed_room's note on */
        update_spiders();      /* why this room has to stay empty            */
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        if (!lock && save_point_triggered()) {
            /* Stand in the parterre pocket and press Circle to save.
               current_area is already STATE_FOUNTAIN_SQUARE, so the menu
               returns here. */
            save_menu_open();
            game_state = STATE_SAVE_MENU;
        } else if (!lock && fountain_square_gate_triggered()) {
            /* South back through the same gate, into the Garden Courtyard. */
            pending_area = STATE_GARDEN_COURTYARD;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && fountain_square_ngate_triggered()) {
            /* North through the gate in the far hedge, on to the Outside
               Catacombs. Same DOOR_PANEL_GATE transition as the south one —
               it is the same iron leaf. */
            pending_area = STATE_OUTSIDE_CATACOMBS;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && fountain_square_egate_triggered()) {
            /* East through the gate in the side hedge, into Maze One. The same
               iron leaf again, so the same DOOR_PANEL_GATE transition. */
            pending_area = STATE_MAZE_ONE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && fountain_square_wgate_triggered()) {
            /* West through the gate in the opposite side hedge, into the Rear
               Gate — the last of this room's four leaves to lead anywhere. The
               same iron leaf once more, so the same DOOR_PANEL_GATE. */
            pending_area = STATE_REAR_GATE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_REAR_GATE) {
        /* NOT a flat room, unlike every other one in the garden chain: the
           gravel path at the south end climbs 500 units to the double door in
           the brick wall. That costs nothing here, though — apply_height walks
           the room's floor-zone list and rear_gate_floor_zones_init puts a
           FLOOR_RAMP at the head of it, and apply_collision_reception is generic
           over current_collision_room and Y-aware regardless of the room's
           multi_level flag. So the two calls are the same two as everywhere. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed — the room is seeded empty, but */
        update_spiders();      /* the updaters cost nothing on empty arrays   */
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        /* The corridor lever and the two grinders it drives. Takes `lock`
           itself rather than being wrapped in it: an open menu suppresses the
           PRESS, but grinders already on the move keep moving. */
        grinder_puzzle_update(lock);
        /* The plinth's inscription on the lawn. Takes `lock` itself, as the
           grinders do; it is a read with no state behind it, so there is
           nothing for an open menu to interrupt beyond the press. */
        rear_gate_plinth_update(lock);
        if (!lock && rear_gate_gate_triggered()) {
            /* East back through the same gate, into Fountain Square. The room's
               other two modelled gates (west and north) are drawn shut and lead
               nowhere, so this is the only way out.

               >>> AND IT BREAKS THE MECHANISM. <<< See the block below: this is
               the "any route other than the West Corridor" half of it. */
            if (game_flag(FLAG_HADAD_THREE)) game_flag_set(FLAG_GRINDER_BROKEN);
            pending_area = STATE_FOUNTAIN_SQUARE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && rear_gate_wgate_triggered()) {
            /* West through the gate in the west hedge, into the Stables. A gate,
               not a door: DOOR_PANEL_GATE, as on the east side.

               >>> AND IT BREAKS THE MECHANISM TOO. <<< The rule the east branch
               above states is "any route other than the West Corridor", and this
               is one: leaving by it walks off from a third encounter with Hadad
               still standing, which is what spends it. The Stables is a dead end
               off this room and the player will come back through this same
               gate, but they will come back to a lever that can no longer
               matter — exactly the case FLAG_GRINDER_BROKEN exists to tidy
               away. Idempotent for the same reason the other two are: a Hadad
               who is already dead has set the flag himself. */
            if (game_flag(FLAG_HADAD_THREE)) game_flag_set(FLAG_GRINDER_BROKEN);
            pending_area = STATE_STABLES;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && rear_gate_sdoor_triggered()) {
            /* South through the double door at the top of the ramp, into the
               West Corridor and back inside the house. Not a gate: this is a
               real door, and the user asked for the Delivery/Kitchen
               transition, which is DOOR_PANEL_OUTER.

               >>> THE THIRD ENCOUNTER IS RESOLVED BY LEAVING, WHICHEVER DOOR IS
               USED, AND THE TWO DOORS RESOLVE IT DIFFERENTLY. <<< Once
               FLAG_HADAD_THREE is set the grinders are the only way to kill him
               and the encounter burns out the moment the player walks off with
               him still standing (hadads_rest sets `spent`). What is left is a
               lever that can never matter again, so it is taken away — and
               where the player went decides how:

                 EAST, out to Fountain Square (above): the machinery is spent
                     and FLAG_GRINDER_BROKEN seals the corridor. The house is
                     closed off from the garden for good, exactly as it is when
                     he DOES die in the plates (src/hadad_grinder.c sets the same
                     flag on the kill).

                 SOUTH, in here: NOT sealed — they are on the wrong side of it,
                     and shutting the corridor behind them would be shutting them
                     IN. Instead the West Corridor's return encounter is put back
                     on the table, dead or alive, so the house pushes them along
                     to the Reception rather than letting them wander back the
                     way they came. They can still come back out to the Rear Gate
                     afterwards, and leaving it east is what finally breaks the
                     mechanism.

               Both are gated on the flag alone rather than on his state: by the
               time either door is reached the encounter is over one way or the
               other, and a Hadad who is already dead has set the flag himself,
               so both branches are idempotent. */
            if (game_flag(FLAG_HADAD_THREE)) hadad_wc_return_rearm();
            pending_area = STATE_WEST_CORRIDOR;
            door_anim_start(DOOR_PANEL_OUTER);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_STABLES) {
        /* Flat single-floor room — both of the collision generator's planes are
           at y=0 — so the shared wall collision routine (generic over
           current_collision_room) and a single floor zone are the whole of it.
           The updaters below all run over EMPTY arrays: the room is seeded with
           nothing, and they cost nothing that way. */
        apply_collision_reception();
        apply_height();
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        if (!lock && stables_gate_triggered()) {
            /* East back through the same gate, into the Rear Gate. */
            pending_area = STATE_REAR_GATE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && stables_gdoor_triggered()) {
            /* West through the greenhouse door in the brick wall, into the
               Greenhouse. A door, not a gate, and it gets its OWN panel:
               DOOR_PANEL_GREENHOUSE, the single-leaf wooden transition widened
               by a fifth and drawn with the door's own texture. Both ends of
               this transition are in the garden-west VRAM bank and both upload
               that texture on entry, which is what makes drawing the panel from
               room art safe — see src/door_anim.h. */
            pending_area = STATE_GREENHOUSE;
            door_anim_start(DOOR_PANEL_GREENHOUSE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_GREENHOUSE) {
        /* Flat single-floor room — all five of the collision generator's planes
           are at y=0 — so the shared wall collision routine (generic over
           current_collision_room) and a single floor zone are the whole of it.
           The updaters below all run over EMPTY arrays: the room is seeded with
           nothing, and they cost nothing that way. */
        apply_collision_reception();
        apply_height();
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        /* THE ORDER AND THE TWO RESULTS BOTH MATTER. Buttons 6 and 7 stand on
           the east wall at z=813 and z=308, and the greenhouse door's own
           trigger is a 500-unit Manhattan radius about (100,-100) — so a spot
           exists (around x=-95, z=104) that is inside the door's reach AND
           inside button 7's. One Circle tap there would otherwise press the
           button and walk the player out of the room.

           greenhouse_puzzle_update() reports whether it CONSUMED the tap, and
           that veto is what resolves it. greenhouse_door_triggered() is still
           called on every frame regardless: it keeps its own Circle edge state
           and skipping a call would leave `just` armed for the following
           frame, firing the door one frame late instead of not at all. */
        /* The vine curtains the flood dropped, if any are still travelling.
           Cheap and unconditional — see vines_drop_update. */
        vines_drop_update();
        /* THE VALVE WHEEL GETS THE FIRST REFUSAL on this frame's Circle tap,
           for the reason the buttons get it before the door: it reports whether
           it CONSUMED the press. Nothing else is within its 450 of the pipe
           today, so the overlap it guards against is not live; it is here so
           that moving either one can never quietly make one press do two
           things. Both of the others are still called every frame regardless —
           each keeps its own Circle edge state, and skipping a call would leave
           `just` armed for the following frame. */
        int gh_valve  = greenhouse_flood_update();
        int gh_button = greenhouse_puzzle_update();
        int gh_door   = greenhouse_door_triggered();
        if (!lock && !gh_valve && !gh_button &&
            !greenhouse_puzzle_active() && !greenhouse_flood_active() && gh_door) {
            /* East back through the same door, into the Stables. The only way
               out: this room is the end of the line. */
            pending_area = STATE_STABLES;
            door_anim_start(DOOR_PANEL_GREENHOUSE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_WEST_CORRIDOR) {
        /* Flat single-floor room (all four collision floor planes are y=0), so
           the shared wall collision routine — generic over
           current_collision_room — and a single floor zone are the whole of
           it. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed yet, but keeps the room uniform */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        if (!lock && west_corridor_ndoor_triggered()) {
            /* North through the double door, out to the top of the Rear Gate's
               ramp. The Delivery/Kitchen transition, as on the other side. */

            /* >>> AND THIS IS WHAT ARMS HADAD'S THIRD ENCOUNTER. <<< Flag three
               had no trigger until now; this doorway is it. The gate is flags
               ONE AND TWO both already set — i.e. the player has had him off the
               plinth once AND pulled the four key stones back out of the Attic
               Exit's door — and the moment is LEAVING the West Corridor by this
               door, walking back out towards the Rear Gate where the third
               encounter waits (hadad.h, THE THREE ROOMS BY FLAG).

               Set here, before door_anim_start, rather than on arrival in the
               Rear Gate: the flag is a property of having made this crossing,
               and setting it on the near side means one place does it whatever
               happens to the transition afterwards.

               Flag three REPLACES flag one everywhere in this enemy, so this
               also closes the West Corridor AMBUSH for good — which is correct
               and costs nothing, because flag two closed that one already (it is
               the West Corridor RETURN, gated on flag two alone, that is live in
               this room by now, and flag three does not touch it). */
            if (game_flag(FLAG_HADAD_ONE) && game_flag(FLAG_HADAD_TWO))
                game_flag_set(FLAG_HADAD_THREE);

            pending_area = STATE_REAR_GATE;
            door_anim_start(DOOR_PANEL_OUTER);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && west_corridor_edoor_triggered()) {
            /* East through the single wooden door, back onto reception's upper
               floor. */
            pending_area = STATE_RECEPTION;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_MAZE_ONE) {
        /* Flat maze: all twenty-seven collision floor planes are at y=0, so the
           shared wall collision routine (generic over current_collision_room)
           and a single floor zone are the whole of it. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed — the room is seeded empty, but */
        update_spiders();      /* the updaters cost nothing on empty arrays   */
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        /* The bird cage's examine prompt reports whether it CONSUMED this
           frame's Circle tap, and that veto goes in front of the three gates —
           the shape greenhouse_puzzle_update() established next door. No gate is
           within reach of the cage today, so the overlap it guards against is
           not live; it is here so that moving either one can never quietly make
           a single press do two things. The gate triggers are still called on
           every frame regardless: each keeps its own Circle edge state, and
           skipping a call would leave `just` armed for the following frame,
           firing the gate one frame late instead of not at all. */
        /* THE STANDPIPE GETS THE FIRST REFUSAL, ahead of the cage and the three
           gates, the way the Greenhouse's valve wheel does over that room's
           buttons and door. It reports whether it CONSUMED this frame's tap.
           Nothing is within reach of anything else today — the pipe is at
           (5358, 953), the cage at (3730, 780) and the nearest gate thousands
           away — so none of these vetoes is live; they are here so that moving
           any one of them can never quietly make a single press do two things.
           Every trigger below is still CALLED on every frame regardless: each
           keeps its own Circle edge state, and skipping a call would leave
           `just` armed for the following frame. */
        int valve = valve_puzzle_update();
        int cage  = birdcage_update();
        int wgate = !lock && maze_one_gate_triggered();
        int ngate = !lock && maze_one_ngate_triggered();
        int egate = !lock && maze_one_egate_triggered();
        if (!valve && !cage && wgate) {
            /* West back through the same gate, into Fountain Square. */
            pending_area = STATE_FOUNTAIN_SQUARE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!valve && !cage && ngate) {
            /* North through the gate in the far hedge, on into Maze Two. The
               same iron leaf, so the same DOOR_PANEL_GATE transition. */
            pending_area = STATE_MAZE_TWO;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!valve && !cage && egate) {
            /* East through the gate in the far corner, on into the Keystone
               Maze. The same iron leaf again. */
            pending_area = STATE_KEYSTONE_MAZE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_MAZE_TWO) {
        /* Flat maze, exactly as Maze One: all seventeen collision floor planes
           are at y=0, so the shared wall collision routine (generic over
           current_collision_room) and a single floor zone are the whole of it. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed — the room is seeded empty, but */
        update_spiders();      /* the updaters cost nothing on empty arrays   */
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        /* The standpipe first, as in Maze One: it reports whether it consumed
           this frame's Circle tap and both gates stand down if it did. */
        int mt_valve = valve_puzzle_update();
        if (!lock && !mt_valve && maze_two_gate_triggered()) {
            /* South back through the same gate, into Maze One. */
            pending_area = STATE_MAZE_ONE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        if (!lock && !mt_valve && maze_two_egate_triggered()) {
            /* East through the gate in the far wall, into the Chain Room. */
            pending_area = STATE_CHAIN_ROOM;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_KEYSTONE_MAZE) {
        /* Flat maze, exactly as the other two: all thirteen collision floor
           planes are at y=0, so the shared wall collision routine (generic over
           current_collision_room) and a single floor zone are the whole of it. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed — the room is seeded empty, but */
        update_spiders();      /* the updaters cost nothing on empty arrays   */
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        /* The plinth prompts, and the light cross-fades that run in free play
           after a stone goes in. The branch above catches the frames where this
           owns the camera instead. */
        if (!lock) keystone_plinths_update();
        if (!lock && !keystone_plinths_active() && keystone_maze_gate_triggered()) {
            /* West back through the same gate, into Maze One. */
            pending_area = STATE_MAZE_ONE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        if (!lock && !keystone_plinths_active() && keystone_maze_ngate_triggered()) {
            /* North through the gate in the top hedge, into the Chain Room. The
               same keystone_plinths_active() guard as the west gate: while a
               plinth owns the camera no gate in this room accepts a press. */
            pending_area = STATE_CHAIN_ROOM;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        if (!lock && !keystone_plinths_active() && keystone_maze_egate_triggered()) {
            /* East through the gate in the far hedge, into The Hatch. That leaf
               was drawn shut and backed onto solid collision until that room was
               built; the collision wall stays, and it is this trigger and not a
               hole that lets the player through. Same plinth guard as the other
               two gates. */
            pending_area = STATE_THE_HATCH;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_THE_HATCH) {
        /* Flat lawn, exactly as the three mazes and the Chain Room: all eight
           collision floor planes are at y=0, so the shared wall collision
           routine (generic over current_collision_room) and a single floor zone
           are the whole of it. The pit in the middle of the yard is a hole with
           no floor under it, and it needs nothing here either — walls 20..23
           fence it on all four sides (see the_hatch.h). */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed - the room is seeded empty, but */
        update_spiders();      /* the updaters cost nothing on empty arrays   */
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        /* The pit's leaves, if they happen to be mid-swing. They cannot be from
           here — the swing runs entirely inside the puzzle's own branch above —
           but it reads no input and costs nothing on a pair standing still, and
           having it unconditional means a swing can never be left frozen by a
           state that forgot to tick it. */
        hatch_doors_update();
        /* The pit's KEYHOLES, before the gate: both are on Circle, and a press
           made at the lip is meant for whichever of the two is in reach. They
           cannot both be — the gate is at x=-200 and the pit's lip at x=3600,
           3800 apart against a 500/600 reach — but the pit is tested first
           anyway so the room has one unambiguous order, and its return value is
           the veto the gate takes. */
        int th_hatch = hatch_puzzle_update(lock);
        if (!lock && !th_hatch && the_hatch_gate_triggered()) {
            /* West back through the same gate, into the Keystone Maze. The only
               way out: this room is the end of the garden's eastern line. */
            pending_area = STATE_KEYSTONE_MAZE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_CATACOMBS_ENTRY) {
        /* CATACOMBS ENTRY — Chapter 3's first room, and the first room in the
           game with no way out. Two ramps and five flat levels, so the shared
           wall routine (generic over current_collision_room) plus seven floor
           zones — and multi_level stays 0 even so, which the note at the head
           of src/catacombs_entry_mesh_collision.c argues out: the player's wall
           collision Y-gates whatever that flag says, and this room's five
           walkable footprints do not overlap in plan, so nothing here earns it.

           ONE DOOR TRIGGER NOW, and it is the INNER one at the east end of the
           burial hall. The tablet still answers Circle and still goes nowhere —
           it says so in as many words, and the way back out of this chapter is
           a save and a title load — but the inner door leads to the UP DOWN
           MAZE, and as of that room being built it is a real transition rather
           than the "COMING SOON" placeholder it carried.

           ONE enemy update, and the enemy it drives is the CRAWLER. Nothing
           from Chapters 1 or 2 can be placed down here (src/area_bank.h has
           freed their art), so update_zombies/update_spiders are deliberately
           absent — but Chapter 3 has a monster of its own now and its updater
           belongs in every room of the chapter, not only the one holding a
           placement. It costs a room with no crawlers in it nothing: the loop
           skips every instance whose area is not current_area.

           >>> AND THIS IS THE LINE THE ENEMY DID NOT WORK WITHOUT. <<< The
           crawlers went in with their draw, their damage entry point and their
           weapon hooks all wired, and stood completely still: damage and death
           came off the weapons directly and the draw came off the room, so the
           only broken thing was the one call neither of those needs. STEP 7 of
           tools/ADDING_AN_ENEMY.txt says to add the updater at EVERY
           update_zombies() call site — which silently does not cover a room
           that has no enemy updates yet, and both Catacombs rooms were exactly
           that. Check the ROOM, not the pattern.

           What the room also has is the burial hall's save point and its one
           small medipac. */
        update_crawlers();
        update_lumberers();
        save_points_update();   /* spin the hall's save point */
        sconces_update();       /* flicker the entry chamber's two flames */
        apply_collision_reception();
        apply_height();
        sml_meds_update();

        /* THREE CIRCLE INTERACTIONS SHARE ONE BUTTON, so the room needs an
           order and a veto, the same arrangement The Hatch's pit and gate use.
           The save point is asked first and its answer is the veto: the inner
           door's trigger circle (radius 500 about x=4800 z=1402) and the save
           point's (500 about x=4606 z=2106) do overlap in a strip of the hall's
           north-east corner, and facing would usually separate them, but
           "usually" is not an order.

           The veto is passed as catacombs_entry_interact_update()'s `lock`
           rather than by skipping the call, because that function keeps its
           edge state current while locked — skipping it would leave both
           `prev` flags stale and swallow the next genuine press. */
        int ce_saving = (!lock && save_point_triggered());
        if (ce_saving) {
            /* Stand at the save point and press Circle. current_area is already
               STATE_CATACOMBS_ENTRY, so the menu returns here. */
            save_menu_open();
            game_state = STATE_SAVE_MENU;
        }
        catacombs_entry_interact_update(ce_saving ? 1 : lock);
        /* AND THE INNER DOOR, IMMEDIATELY AFTER, because the flag it reads is
           set by the call above and cleared by this one. The door lives in that
           room's Circle chain so it shares the room's veto order and its edge
           state (see catacombs_entry_inner_door_triggered); only the three
           things a door DOES — a pending_area, the transition, the music —
           belong out here, and they are the same three every other door in this
           function sets.

           DOOR_PANEL_CATACOMB, not DOOR_PANEL_WOOD: the panel is drawn with the
           catacomb inner door's own texture, it opens over three seconds rather
           than two, and it plays SFX_CTCMBDR. See src/door_anim.h. */
        if (!lock && catacombs_entry_inner_door_triggered()) {
            pending_area = STATE_UP_DOWN_MAZE;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_UP_DOWN_MAZE) {
        /* THE UP DOWN MAZE — Chapter 3's second room, and the first room in the
           game that is two mazes stacked over one footprint. The shared wall
           routine and eleven floor zones are the whole of it: ten FLOOR_UPPER
           block tops at y=-1000 and the lower floor at y=0 underneath all of
           them, in that order, because apply_height() walks the list and takes
           the first zone that is not above the player (src/up_down_maze.c spells
           the ordering out).

           >>> multi_level IS 1 HERE, unlike every other Catacombs room, and it
           is the hitscan Y-gate that earns it: the lower maze's walls stand
           directly under the upper maze's walkways, so without it a shot fired
           along a walkway is stopped by a wall a whole storey below. See the
           note at the head of src/up_down_maze_mesh_collision.c.

           NO PROPS, BUT FIVE ENEMIES: world.c seeds five crawlers along the
           lower maze's corridors (src/crawler.h). Nothing from Chapters 1 or 2
           can be placed down here — area_bank.h has freed their art — so
           update_zombies/update_spiders stay absent and update_crawlers is the
           whole of this room's enemy work. See the longer note in the Catacombs
           Entry branch above: that missing call is what made the crawlers stand
           still while still taking damage and screaming when killed.

           ONE INTERACTION, the west door back to the Catacombs Entry, so no veto
           chain and no order to get right — the room has nothing else that
           answers a button.

           ONE PROP NOW: a cold sconce on the south block's walkway across from
           the door to The Shelf, with a Blood Pearl on it. Its box collides
           through apply_collision_reception (sconces_collide, area-tagged);
           the pickup update collects the pearl, and the sconce update after
           it lights the sconce once the pearl is gone. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        item_pickups_update();
        sconces_update();
        sml_meds_update();     /* the medipac on the north-west stub */

        /* Called UNCONDITIONALLY, `lock` passed in rather than tested out here:
           the function keeps its Circle edge state current while locked and
           returns 0, so a press held across a menu closing cannot read as a
           fresh one on the frame the lock lifts. Testing !lock here instead
           would leave that state stale. */
        if (up_down_maze_west_door_triggered(lock)) {
            pending_area = STATE_CATACOMBS_ENTRY;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* AND THE SOUTH DOOR, on the LOWER floor, down into the Incinerator
           Room. Called on its own line and unconditionally for the reason the
           west door's note gives: each door keeps its own Circle edge state and
           skipping one would stale it.

           THEY CANNOT BOTH FIRE ON ONE FRAME. The two are 1000 apart in Y and
           each takes the storey test (UDM_STOREY_REACH), so no camera position
           is in reach of both - which is what lets these be two flat ifs rather
           than the veto chain the Catacombs Entry's three interactions need. If
           a third door is ever wired on the same storey as one of these, read
           that chain before adding it. */
        if (up_down_maze_south_door_triggered(lock)) {
            pending_area = STATE_INCINERATOR_ROOM;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* AND THE NORTH DOOR, on the UPPER storey at the end of the north stub,
           out to the Cleaver Corridor. The third door, and the note above holds:
           it shares the west door's storey but is 5400 from it in plan, and the
           south door's storey test keeps that one out of reach, so still no veto
           chain is needed. */
        if (up_down_maze_north_door_triggered(lock)) {
            pending_area = STATE_CLEAVER_CORRIDOR;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* AND THE EAST DOOR, on the LOWER storey in the north-east corner, out
           to the Crucifix Corridor. The fourth door: it shares the south door's
           storey but is 9000 from it in plan, and the storey test keeps the two
           upper doors out of reach, so still no veto chain. */
        if (up_down_maze_east_door_triggered(lock)) {
            pending_area = STATE_CRUCIFIX_CORRIDOR;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* AND THE SOUTH-UPPER DOOR, at the south end of the south block's
           walkway, out to The Shelf. The fifth: 1200 east of the south-lower
           door in plan and a storey above it, so the storey test keeps the two
           apart, and vetoed anyway since it can share a storey with the west
           door. */
        if (up_down_maze_south_upper_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_THE_SHELF;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* AND THE EAST-UPPER DOOR, at the end of the east spur's walkway, out
           to the Gaol Entry. The sixth and last: the east-lower door is a
           storey below and 3600 north, and the storey test keeps it apart from
           everything on this floor; vetoed anyway, as the south-upper one is. */
        if (up_down_maze_east_upper_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_GAOL_ENTRY;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_INCINERATOR_ROOM) {
        /* THE INCINERATOR ROOM - Chapter 3's third room, and after the maze
           upstairs a deliberately ordinary one: the shared wall routine and two
           flat floor zones are the whole of it, both at y=0, disjoint in plan,
           so their order decides nothing (src/incinerator_room.c says why that
           is worth stating here of all places).

           multi_level IS 0, unlike the room it is reached from. Nothing in this
           proxy stands under anything else, so there is no hitscan Y-gate to
           lift - see the note at the head of
           src/incinerator_room_mesh_collision.c.

           NO PROPS AND NO ENEMIES YET. update_crawlers() is called anyway, and
           it is not a no-op waiting to happen: it is the line the crawlers did
           not work without next door, it costs a room with none of them nothing
           (the loop skips every instance whose area is not current_area), and it
           means a placement in world_seed_room() starts moving without anyone
           having to remember this call. See the longer note in the Catacombs
           Entry branch above.

           ONE INTERACTION, the north door back up into the maze, so no veto
           chain and no order to get right. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        /* The Blood Pearl the machine spits onto its east tray. Pickups are
           per-room: a room that does not call this can never have one
           collected. */
        item_pickups_update();

        /* Called UNCONDITIONALLY, `lock` passed in rather than tested out here:
           the function keeps its Circle edge state current while locked and
           returns 0, so a press held across a menu closing cannot read as a
           fresh one on the frame the lock lifts. */
        {
            int took = incinerator_room_north_door_triggered(lock);
            if (took) {
                pending_area = STATE_UP_DOWN_MAZE;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            /* THE MACHINE, with the door's result carried in as a veto — the
               Catacombs Entry's chain, and run every frame whatever the door
               returned so its edge state cannot go stale while the door is
               firing. It also ticks the three-grind cycle, which is why it is
               unconditional and not inside an `if (!lock)`. */
            /* THE WEST DOOR, into the Tomb, and the first frame it can
               fire on is the first frame it is not vetoed: the north door's
               result is folded in so one Circle cannot open both. They are 4500
               apart in x against a 500 reach and can never both be in range, so
               like the machine's veto below this costs a branch and buys the
               guarantee rather than fixing a live bug. */
            if (incinerator_room_west_door_triggered(took ? 1 : lock)) {
                took         = 1;
                pending_area = STATE_TOMB;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            incinerator_room_machine_update(took ? 1 : lock);
            /* ...and the conveyor board's own proximity trigger. Separate
               because it OWNS THE CAMERA once it opens: from the next frame the
               branch at the top of this function takes over (see the stove). */
            if (!lock) incinerator_panel_update();
        }
    } else if (area == STATE_TOMB) {
        /* THE TOMB - Chapter 3's fourth room, and the plainest branch in this
           function: the shared wall routine, ONE flat floor zone and one door.

           multi_level IS 0. Nothing in this proxy stands under anything else -
           the nine loculus blocks are solid floor-to-vault, not walkways - so
           there is no hitscan Y-gate to lift. See the note at the head of
           src/tomb_mesh_collision.c.

           NO PROPS, AND ONE ENEMY: the LUMBERER world_seed_room() places in the
           aisle here. update_crawlers() is called beside it, and a crawler
           placed in this room WOULD work — the two enemies have a VRAM block
           each (src/lumberer.h) and neither excludes the other. It costs a room
           with none of them nothing, because the loop skips every instance whose
           area is not current_area, and it means a placement starts moving
           without anyone having to remember this call. The longer note is in the
           Catacombs Entry branch above, and it is the line the crawlers did not
           work without in the maze.

           ONE INTERACTION, the east door back into the Incinerator Room, so no
           veto chain and no order to get right. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        /* Called UNCONDITIONALLY, `lock` passed in rather than tested out here:
           the function keeps its Circle edge state current while locked and
           returns 0, so a press held across a menu closing cannot read as a
           fresh one on the frame the lock lifts. */
        if (tomb_east_door_triggered(lock)) {
            pending_area = STATE_INCINERATOR_ROOM;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* The WEST door, into the Room of Arms. Called unconditionally for the
           same reason as the east one, and the two CANNOT both fire on one
           frame: they are 4199 apart in x and the trigger radius is 500. */
        if (tomb_west_door_triggered(lock)) {
            pending_area = STATE_ROOM_OF_ARMS;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* The NORTH door, into THE PIT - the last of this room's three drawn
           doors to be wired. Called unconditionally for the same reason as the
           other two, and no two of the three can fire on one frame: east is at
           (0,1500), west at (-4199,2700) and north at (-2100,4199), and the
           closest pair of those is 3599 apart in Manhattan XZ against a 500
           radius. So this is three independent tests and not a veto chain, which
           is why they are three plain `if`s rather than the Incinerator Room's
           `took` cascade. */
        if (tomb_north_door_triggered(lock)) {
            pending_area = STATE_THE_PIT;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_ROOM_OF_ARMS) {
        /* THE ROOM OF ARMS - Chapter 3's fifth room, and now the plainest branch
           in this function: the shared wall routine, ONE flat floor zone and one
           door.

           multi_level IS 0. The proxy's three floor faces are three slabs of one
           plane at y=0 and nothing in it stands under anything else, so there is
           no hitscan Y-gate to lift. See the note at the head of
           src/room_of_arms_mesh_collision.c.

           NO PROPS AND NO ENEMIES - world_seed_room() places nothing here. Both
           Chapter 3 enemy updates are called anyway, on the Tomb's argument
           above: a room with none of them pays nothing (the loops skip every
           instance whose area is not current_area) and a later placement starts
           moving without anyone having to remember this call.

           >>> THE SCREEN WALL IS COLLISION, NOT SCENERY, AND ONE OF ITS FOUR
           SEGMENTS IS NOT DRAWN. <<< The player can see through that gap into
           the pocket and must not be able to walk into it; proxy wall 12 is what
           stops them, and it is the only wall in the game with no mesh behind
           it. If it ever reads as an invisible wall in play, it is doing its job
           and the fix is art, not collision (src/room_of_arms.h).

           ONE INTERACTION, the east door back into the Tomb, so no veto chain
           and no order to get right. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        /* Called UNCONDITIONALLY, `lock` passed in rather than tested out here:
           the function keeps its Circle edge state current while locked and
           returns 0, so a press held across a menu closing cannot read as a
           fresh one on the frame the lock lifts. */
        /* >>> TWO INTERACTIONS NOW, AND THEREFORE A VETO CHAIN. <<< The gap
           examine goes FIRST and the door only gets the frame if the examine
           did not take the press. They are 1567 apart with 500 radii and so
           cannot both be in range, but the order is the one every other room
           uses and it makes adding a third interaction here a one-line change
           rather than a re-reading of this block. Both are called
           unconditionally with `lock` for the reason above. */
        int roa_examined = room_of_arms_examine_update(lock);
        if (!roa_examined && room_of_arms_east_door_triggered(lock)) {
            pending_area = STATE_TOMB;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_THE_PIT) {
        /* THE PIT - Chapter 3's sixth room, and the first branch in this chapter
           that is NOT the plainest one in the function: it is the shared wall
           routine and one door, like the Tomb's and the Room of Arms', over FOUR
           floor zones in TWO levels.

           >>> multi_level IS 1, AND IT IS THE FIRST CATACOMBS ROOM SINCE THE UP
           DOWN MAZE TO EARN IT. <<< Not for the shape that room has - nothing in
           this proxy stands under a walkway, because the gallery at y=-1000 and
           the pit floor at y=0 have disjoint XZ footprints - but for the HITSCAN
           Y-gate, which is the only thing the flag switches for the player. The
           player stands on the rim at y=-1000 and looks down into a pit whose own
           walls run y[-999,0]; with the flag at 0 a shot aimed into the pit is
           stopped by the rim (wall 0) and by the pit's south face (wall 17), both
           of which it crosses in plan, so nothing down there could ever be hit
           from up here. The per-wall Y in this table is REAL two-storey data and
           not the debug values a flat room carries, which is precisely the
           distinction collision.c's walls_crossed() draws. The long version is at
           the head of src/the_pit_mesh_collision.c.

           apply_collision_reception() and apply_height() need nothing special for
           any of that: the first is generic over current_collision_room and Y-gates
           every wall whatever the flag says, and the second walks the four zones
           and takes the first one that is not above the player. The zones' ORDER is
           a nicety here rather than the mechanism it is in the Up Down Maze, and
           src/the_pit.c says why.

           >>> THE WAY DOWN IS A SCENE, NOT A WALK. <<< The proxy still does not
           connect the gallery and the pit floor. A Circle at the rim runs THE
           DESCENT (src/the_pit.c), which slides the player down the drawn slope
           and hands control back on the pit floor; while it runs, the frame goes
           to the cutscene early-return at the top of this function and never
           reaches this branch. The door trigger's lack of a Y test still holds,
           and src/the_pit.h says why.

           ONE PROP AND AN AMBUSH. The bars over the north alcove (src/bars.h)
           collide through apply_collision_reception's shared prop list and are
           dropped by the descent, which also brings in the two Lumberers
           world_seed_room() places here; they are stowed (inactive) until then,
           so both enemy updates below skip them while the player is on the
           gallery. Both are called unconditionally anyway, on the Tomb's and the
           Room of Arms' argument: a later placement starts moving without anyone
           having to remember this call.

           TWO INTERACTIONS, the descent and the south door back into the Tomb,
           with the descent first and vetoing the door. They cannot in fact
           collide (one wants the player facing north, the other south, and the
           facing cones are 60 degrees either side), but the veto is what every
           other room's interaction chain does and it costs a branch. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        item_pickups_update();
        sml_meds_update();

        /* Both called UNCONDITIONALLY, `lock` passed in rather than tested out
           here: each keeps its Circle edge state current while locked and
           returns 0, so a press held across a menu closing cannot read as a fresh
           one on the frame the lock lifts. */
        int pit_descending = the_pit_descent_update(lock);
        if (!pit_descending && the_pit_south_door_triggered(lock)) {
            pending_area = STATE_TOMB;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the NORTH door, on the pit floor behind the bars, into the
           North Chamber. Called unconditionally for its edge state, like the
           two above; the bars are what keep the player out of its radius until
           the ambush is won (src/the_pit.c). */
        if (the_pit_north_door_triggered(lock) && !pit_descending &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_NORTH_CHAMBER;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_NORTH_CHAMBER) {
        /* THE NORTH CHAMBER - Chapter 3's seventh room: the shared wall routine
           and one door over EIGHT floor zones in two storeys that share a
           footprint, the Up Down Maze's shape. apply_height() walks the zones
           gallery-first, ramp, ground last, and that ORDER is what puts the
           player on the right storey (src/north_chamber.c). multi_level is 1 for
           the hitscan Y-gate; see src/north_chamber_mesh_collision.c.

           No props, and three enemies world.c seeds here: a Crawler in each
           ground-floor alcove and a Lumberer patrolling the west gallery arm.

           The door is the one trigger in the chapter besides the Up Down Maze's
           that tests the STOREY: the south gallery is directly over it. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        item_pickups_update();
        sml_meds_update();

        if (north_chamber_south_door_triggered(lock)) {
            pending_area = STATE_THE_PIT;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the WEST door, on the gallery, into the Room of Heads. Called
           unconditionally for its edge state; it tests the storey itself (the
           ground floor runs under it), so the two doors can never both be in
           reach on one frame. */
        if (north_chamber_west_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_ROOM_OF_HEADS;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the LADDER, at the back of the east alcove on the gallery, up
           to the Cleaver Corridor. Not a door: the ladder climb
           (src/ladder_anim.h) replaces the door swing. Called unconditionally
           for its edge state like the two above, and vetoed if either of them
           took this frame. */
        if (north_chamber_ladder_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_CLEAVER_CORRIDOR;
            ladder_anim_start(LADDER_UP);
            game_state   = STATE_LADDER_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_CLEAVER_CORRIDOR) {
        /* THE CLEAVER CORRIDOR - Chapter 3's ninth room: the shared wall
           routine and ONE flat floor zone over a plain box proxy. multi_level is
           0. The shaft at the west end is outside the proxy; its ladder is the
           only way out that works, and it is climbed by the ladder transition
           rather than walked. The south door at the east end goes to the Up
           Down Maze's upper storey. Nothing seeded; both Chapter 3 enemy
           updates are called anyway, on the Tomb's argument.

           THE CLEAVERS (src/cleaver.h): three blades across the corridor that
           slam on a player walking under them and then keep cycling. Their push
           runs inside apply_collision_reception (cleavers_collide); their
           update runs AFTER it, so the hit test sees the player where this
           frame's collision left them. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        cleavers_update();
        /* The Blood Pearl on the cold sconce. Pickups are per-room here: a room
           that does not call this can never have one collected. */
        item_pickups_update();
        /* ...and the sconce it sits on, AFTER it: taking the pearl lights the
           sconce on the same frame (src/sconce.c, THE PEARL). */
        sconces_update();

        if (cleaver_corridor_ladder_triggered(lock)) {
            pending_area = STATE_NORTH_CHAMBER;
            ladder_anim_start(LADDER_DOWN);
            game_state   = STATE_LADDER_ANIM;
            cdaudio_stop();
        }
        /* ...and the SOUTH door, into the Up Down Maze's upper storey. Called
           unconditionally for its edge state; 3900 from the ladder, so the two
           cannot both be in reach, and vetoed like the North Chamber's second
           door anyway. */
        if (cleaver_corridor_south_door_triggered(lock) &&
            game_state != STATE_LADDER_ANIM) {
            pending_area = STATE_UP_DOWN_MAZE;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_CRUCIFIX_CORRIDOR) {
        /* THE CRUCIFIX CORRIDOR - Chapter 3's tenth room: the shared wall
           routine and three flat floor zones of one plane over a cross-shaped
           proxy. multi_level is 0. Three doors wired: the west one back to the
           Up Down Maze's lower storey, the arm's north one out to the Sliding
           Bars Room and the arm's south one out to the Zig Zag Tomb. Nothing
           seeded; both Chapter 3 enemy updates are called anyway, on the
           Tomb's argument.

           TWO PROPS: a LIT sconce in the east alcove and a SAVE POINT just in
           front of it. Both boxes collide through apply_collision_reception
           (sconces_collide, area-tagged, and save_points_collide); this flips
           the flame and spins the save.

           THE SAVE POINT is asked FIRST and its answer vetoes all three doors -
           the Neck's order. It is 1920 from the nearest door, so the circles do
           not meet today; the order is what guarantees one press never does two
           things. The veto goes in as each door's `lock` so their edge state
           stays current. */
        save_points_update();
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        sconces_update();

        {
            int xc_saving = (!lock && save_point_triggered());
            if (xc_saving) {
                /* current_area is already STATE_CRUCIFIX_CORRIDOR, so the menu
                   returns here. */
                save_menu_open();
                game_state = STATE_SAVE_MENU;
            }
            if (crucifix_corridor_west_door_triggered(xc_saving ? 1 : lock)) {
                pending_area = STATE_UP_DOWN_MAZE;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            if (crucifix_corridor_north_door_triggered(xc_saving ? 1 : lock)) {
                pending_area = STATE_SLIDING_BARS_ROOM;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            /* ...and the SOUTH door, into the Zig Zag Tomb. Called
               unconditionally for its edge state, and vetoed like the Sliding
               Bars Room's extra doors; it is 3000 from the north door and
               further from the west, so none can share a frame anyway. */
            if (crucifix_corridor_south_door_triggered(xc_saving ? 1 : lock) &&
                game_state != STATE_DOOR_ANIM) {
                pending_area = STATE_ZIG_ZAG_TOMB;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
        }
    } else if (area == STATE_SLIDING_BARS_ROOM) {
        /* THE SLIDING BARS ROOM - Chapter 3's eleventh room: the shared wall
           routine and ONE flat floor zone over a grid of stone blocks, the
           barred gaps between them thin walls in the proxy. multi_level is 0.
           Three doors wired: the south-west one back to the Crucifix Corridor,
           the north-east one on to the Room of Legs and the south-east one on
           to the Meat Plant. Both Chapter 3 enemy updates run for what world.c
           seeds here.

           THE FOUR GATES: Bars props slid by the four wall panels. Their
           push-out is bars_collide, inside apply_collision_reception
           (area-tagged); this runs their slides and the panels' presses. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        item_pickups_update();
        sml_meds_update();
        sliding_bars_room_update(lock);

        if (sliding_bars_room_south_door_triggered(lock)) {
            pending_area = STATE_CRUCIFIX_CORRIDOR;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the NORTH-EAST door, into the Room of Legs. Called
           unconditionally for its edge state; the two doors are at opposite
           corners, so they can never both be in reach on one frame. */
        if (sliding_bars_room_ne_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_ROOM_OF_LEGS;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the SOUTH-EAST door, into the Meat Plant. Same reasoning: it
           is 3600 down the east wall from the north-east door and 3900 across
           the room from the south-west one. */
        if (sliding_bars_room_se_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_MEAT_PLANT;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_MEAT_PLANT) {
        /* THE MEAT PLANT - Chapter 3's thirteenth room: the shared wall routine
           and ONE flat floor zone over a hall with four alcoves, a C-shaped mass
           of legs standing in the middle of it. multi_level is 0 and nothing is
           shoot-over: the drawn mass is taller than its 600 proxy walls. Two
           doors wired, the west one back to the Sliding Bars Room and the one
           at the back of the west alcove on to the Room of Bones; the south
           alcove's is drawn and sealed. No enemies seeded; both Chapter 3 enemy
           updates are called anyway, on the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        /* The Meat Sack in the courtyard. Pickups are per-room here: a room
           that does not call this can never have one collected. */
        item_pickups_update();

        if (meat_plant_west_door_triggered(lock)) {
            pending_area = STATE_SLIDING_BARS_ROOM;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the WEST-ALCOVE door, into the Room of Bones. Called
           unconditionally for its edge state; the two doors are 2800 apart, so
           they can never both be in reach on one frame. */
        if (meat_plant_west_alcove_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_ROOM_OF_BONES;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the SOUTH-ALCOVE door, into Cleaver L. Called unconditionally
           for its edge state, and vetoed like the one above; it is 3300 from
           either of the others, so none can share a frame anyway. */
        if (meat_plant_south_alcove_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_CLEAVER_L;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_CLEAVER_L) {
        /* CLEAVER L - Chapter 3's fifteenth room: the shared wall routine and
           TWO flat floor zones of one plane, the two shafts of an L. multi_level
           is 0. Two doors wired: the north one back to the Meat Plant, and the
           west one out to the Zig Zag Tomb, LOCKED FROM THIS SIDE (the first
           Circle sets FLAG_ZIG_ZAG_DOOR and stays). Nothing seeded; both
           Chapter 3 enemy updates are called anyway, on the Tomb's argument.

           THE CLEAVERS (src/cleaver.h): four blades, two across each arm, the
           Cleaver Corridor's terms. Their push runs inside
           apply_collision_reception (cleavers_collide); their update runs AFTER
           it, so the hit test sees the player where this frame's collision left
           them. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        cleavers_update();

        if (cleaver_l_north_door_triggered(lock)) {
            pending_area = STATE_MEAT_PLANT;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the WEST door, into the Zig Zag Tomb. Called unconditionally
           for its edge state (and so the unlocking press registers), and
           vetoed; the two doors are 3600 apart, so they cannot share a frame. */
        if (cleaver_l_west_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_ZIG_ZAG_TOMB;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_ZIG_ZAG_TOMB) {
        /* THE ZIG ZAG TOMB - Chapter 3's sixteenth room: the shared wall
           routine and ONE flat floor zone over a 4200 square of nine blocks,
           the barred partitions between them thin walls in the proxy.
           multi_level is 0. Two doors wired: the north one back to the
           Crucifix Corridor, and the east one out to Cleaver L, which reads
           "Locked from the other side" until Cleaver L's west door has been
           unlocked (FLAG_ZIG_ZAG_DOOR). The south door is drawn and sealed.
           Nothing seeded; both Chapter 3 enemy updates are called anyway, on
           the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        if (zig_zag_tomb_north_door_triggered(lock)) {
            pending_area = STATE_CRUCIFIX_CORRIDOR;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the EAST door, into Cleaver L. Called unconditionally for its
           edge state; the two doors are 6600 apart, so they cannot share a
           frame, and it is vetoed anyway. */
        if (zig_zag_tomb_east_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_CLEAVER_L;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the SOUTH door, into the H Corridor. Called unconditionally
           for its edge state; it is 4200 from the north door and 5500 from the
           east one in Manhattan terms, so none can share a frame, and it is
           vetoed anyway. */
        if (zig_zag_tomb_south_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_H_CORRIDOR;
            /* The corridor's maggot drop is sprung only by THIS route in, and
               current_area cannot say so (it is not a route) — so the door
               tells the room, and h_corridor_init() consumes it. */
            h_corridor_note_tomb_arrival();
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_H_CORRIDOR) {
        /* THE H CORRIDOR - Chapter 3's seventeenth room: the shared wall
           routine and ONE flat floor zone over three 600-wide corridors in an
           "h". multi_level is 0. One door wired, the north one back to the Zig
           Zag Tomb, and the south one on to the Room of Torsos; the ladder
           climbs to The Shelf, by the ladder transition.
           Nothing seeded; both Chapter 3 enemy updates are called anyway, on
           the Tomb's argument. The maggot drop out of the ladder shaft is
           timed here (src/h_corridor.h); the maggots themselves are updated by
           the area-tagged update_maggots() with every other room's. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        h_corridor_update();

        if (h_corridor_north_door_triggered(lock)) {
            pending_area = STATE_ZIG_ZAG_TOMB;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the SOUTH door, into the Room of Torsos. Called
           unconditionally for its edge state; the two doors are 7200 apart in
           Manhattan terms, so they cannot share a frame, and it is vetoed
           anyway. */
        if (h_corridor_south_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_ROOM_OF_TORSOS;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the LADDER at the west leg's foot, up to The Shelf. Not a
           door: the ladder climb (src/ladder_anim.h) replaces the swing, the
           North Chamber's arrangement. Called unconditionally for its edge
           state and vetoed if either door took this frame. */
        if (h_corridor_ladder_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_THE_SHELF;
            ladder_anim_start(LADDER_UP);
            game_state   = STATE_LADDER_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_THE_SHELF) {
        /* THE SHELF - Chapter 3's nineteenth room: the shared wall routine and
           ONE flat floor zone over a hall split into three lanes by two rows of
           bars. multi_level is 0. Two ways out: the north door back to the Up
           Down Maze's upper storey, and the ladder down to the H Corridor by
           the ladder transition. Two Lumberers patrol the barred corridors and
           two Crawlers wait at the west end (src/world.c); the Lumberers route
           round the bars on this room's own nav table (src/lumberer.c). */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        item_pickups_update();
        sml_meds_update();
        the_shelf_update(lock);   /* the Sliding Bars Room's reset button */

        if (the_shelf_north_door_triggered(lock)) {
            pending_area = STATE_UP_DOWN_MAZE;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the LADDER, down to the H Corridor. 3000 from the door in
           Manhattan terms, so the two cannot share a frame; vetoed anyway. */
        if (the_shelf_ladder_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_H_CORRIDOR;
            ladder_anim_start(LADDER_DOWN);
            game_state   = STATE_LADDER_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_GAOL_ENTRY) {
        /* THE GAOL ENTRY - Chapter 3's twentieth room: the shared wall routine,
           ONE flat floor zone and two wired doors, the plainest room in the
           chapter. multi_level is 0. The gaol door in the east wall is LOCKED
           until the Gaol Key is used on it (FLAG_GAOL_DOOR, either side). No
           enemies seeded; both Chapter 3 enemy updates are called anyway, on
           the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        sml_meds_update();     /* the medipac by the gaol door */

        if (gaol_entry_west_door_triggered(lock)) {
            pending_area = STATE_UP_DOWN_MAZE;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the GAOL DOOR, into the Gaol Cells. Called unconditionally
           for its edge state (and so the unlocking press registers), and
           vetoed; the two doors are 1900 apart, so they cannot share a frame. */
        if (gaol_entry_gaol_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_GAOL_CELLS;
            door_anim_start(DOOR_PANEL_GAOL);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_GAOL_CELLS) {
        /* THE GAOL CELLS - Chapter 3's twenty-first room: the shared wall
           routine and TWO flat floor zones of one plane. multi_level is 0. One
           wired door, the west gaol door back to the Gaol Entry, LOCKED until
           the Gaol Key is used on it (the Entry's lock, FLAG_GAOL_DOOR). The
           south and east doors and the cell doors are drawn and sealed. Two
           Lumberers seeded (src/world.c), routing on the room's own nav table.

           ONE PROP: a cold sconce in the north-east cell with a Blood Pearl
           on it. The pickup update collects the pearl, and the sconce update
           after it lights the sconce on the same frame. The MAGGOT DROP over
           the east door is tripped and timed by gaol_cells_update(); the
           maggots themselves are updated by the area-tagged update_maggots()
           with every other room's. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        gaol_cells_update();
        item_pickups_update();
        sconces_update();

        if (gaol_cells_west_door_triggered(lock)) {
            pending_area = STATE_GAOL_ENTRY;
            door_anim_start(DOOR_PANEL_GAOL);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the SOUTH door, in the south-east corner, into the Nursery.
           Called unconditionally for its edge state; the two doors are ~5000
           apart, so they cannot share a frame, and it is vetoed anyway. */
        if (gaol_cells_south_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_NURSERY;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* ...and the EAST door, at the end of the centre corridor, into the
           Room of Baby Names. Same terms: called unconditionally for its edge
           state, and the doors are far enough apart not to share a frame. */
        if (gaol_cells_east_door_triggered(lock) &&
            game_state != STATE_DOOR_ANIM) {
            pending_area = STATE_ROOM_OF_BABY_NAMES;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_NURSERY) {
        /* THE NURSERY - Chapter 3's twenty-second room: the shared wall routine
           and ONE flat floor zone over the Room of Arms' octagon. multi_level
           is 0. Two doors: east, back to the Gaol Cells, and west, to the
           Kennels - sealed behind the Gula Tablet, and offered (sign and
           trigger) only once all six cots are lit and the tablet stands lifted.

           TWO PROPS: the six mirror cots, which run from the area-tagged
           cribs_update() in the shared block (their one rock when struck) and
           light off the five crib rooms' solved bits, and the Gula Tablet. Both
           collide through apply_collision_reception, so nothing prop-specific
           is needed here. No enemies seeded; both Chapter 3 enemy updates are
           called anyway, on the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        {
            /* The tablet's read prompt first; the door only gets the frame
               if the tablet did not take it. */
            int read = nursery_update(lock);
            if (nursery_east_door_triggered(lock) && !read) {
                pending_area = STATE_GAOL_CELLS;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            /* The west door says no for itself until the tablet is up. The
               two doors are the octagon's width apart, so no press can reach
               both; `read` is passed anyway, the tablet's prompt being
               withdrawn exactly when this door is offered. */
            if (nursery_west_door_triggered(lock || read)) {
                pending_area = STATE_KENNELS;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
        }
    } else if (area == STATE_ROOM_OF_BABY_NAMES) {
        /* THE ROOM OF BABY NAMES - Chapter 3's twenty-third room: the shared
           wall routine and ONE flat floor zone over the Nursery's octagon.
           multi_level is 0. The west door (the one with JOHN over it) goes
           back to the Gaol Cells.

           THE PLINTH in the middle is four proxy walls, so it collides through
           apply_collision_reception like the octagon. Its Circle prompt goes
           FIRST and the door only gets the frame if the plinth did not take
           it - the Room of Arms' examine order. No enemies seeded; both
           Chapter 3 enemy updates are called anyway, on the Tomb's argument.

           SEVEN MORE DOORS lead to the Dead Ends, (ANTONI) the Throat and
           (the blank plate) the Neck;
           their test returns WHICH one, and that GameState is the pending
           area. Both door tests are
           called every frame for their edge state, and the plinth vetoes
           both. Doors are 1293 apart, so two cannot share a press. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        {
            int read = room_of_baby_names_update(lock);
            int west = room_of_baby_names_west_door_triggered(lock);
            int dead = room_of_baby_names_named_door_triggered(lock);
            if (west && !read) {
                pending_area = STATE_GAOL_CELLS;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            } else if (dead && !read) {
                pending_area = (GameState)dead;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
        }
    } else if (area_is_dead_end(area)) {
        /* THE DEAD ENDS - five rooms on one module (src/dead_end.c): the
           shared wall routine and ONE flat floor zone. multi_level is 0. One
           door, south, back to the Room of Baby Names, which puts the player
           back at the named door this Dead End is behind.

           What stands at the far end is world.c's: a lumberer, a crawler, the
           Flame Rounds or a medipac. All four updates run in all five rooms;
           the area tag / room swap makes the absent ones free. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        item_pickups_update();
        sml_meds_update();

        if (dead_end_door_triggered(lock)) {
            pending_area = STATE_ROOM_OF_BABY_NAMES;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_THROAT) {
        /* THE THROAT - Chapter 3's twenty-ninth room (src/throat.c): the
           Dead End's corridor, so the shared wall routine and ONE flat floor
           zone, multi_level 0. Two wired doors: north, back to the Room of
           Baby Names at ANTONI, and south, into the Room of Guts. They are
           1199 apart, so one press cannot reach both. Nothing is seeded; both
           Chapter 3 enemy updates run anyway, on the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        if (throat_north_door_triggered(lock)) {
            pending_area = STATE_ROOM_OF_BABY_NAMES;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        if (throat_south_door_triggered(lock)) {
            pending_area = STATE_ROOM_OF_GUTS;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_ROOM_OF_GUTS) {
        /* THE ROOM OF GUTS - Chapter 3's thirtieth room: the shared wall
           routine, ONE flat floor zone and one door, the Room of Torsos'
           octagon with nothing standing on its floor. multi_level is 0.

           ONE PROP: the chapter's sixth and last CRIB, in the north-west
           corner. Its state machine and the Creeps it pours run from the
           area-tagged cribs_update() / update_creeps() in the shared block,
           and its box collides through apply_collision_reception, so nothing
           crib-specific is needed here. No enemies seeded; both Chapter 3
           enemy updates are called anyway, on the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        if (room_of_guts_east_door_triggered(lock)) {
            pending_area = STATE_THROAT;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_NECK) {
        /* THE NECK - Chapter 3's thirty-first room (src/neck.c): a long hall
           with two full-height pillars, so the shared wall routine and ONE
           flat floor zone, multi_level 0. Two wired doors: west, back to the
           Room of Baby Names at the blank plate, and east, on to the Head.
           world.c seeds one medipac; both Chapter 3 enemy updates run anyway,
           on the Tomb's argument.

           THE SAVE POINT in the north-east corner is asked FIRST and its
           answer vetoes BOTH doors - the Catacombs Entry's order. It stands
           700 north of the east door, so the circles do not meet today; the
           order is what guarantees one press never does two things. The veto
           goes in as each door's `lock` rather than skipping the call, so
           their edge state stays current. THE OIL TANK in the south-east
           corner goes last, vetoed by all three: its circle and the east
           door's share a sliver (src/neck.c, THE OIL DISPENSER). */
        save_points_update();   /* spin the corner's save point */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        item_pickups_update();
        sml_meds_update();

        {
            int nk_saving = (!lock && save_point_triggered());
            int nk_door   = 0;
            if (nk_saving) {
                /* current_area is already STATE_NECK, so the menu returns
                   here. */
                save_menu_open();
                game_state = STATE_SAVE_MENU;
            }
            if (neck_west_door_triggered(nk_saving ? 1 : lock)) {
                pending_area = STATE_ROOM_OF_BABY_NAMES;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
                nk_door = 1;
            }
            if (neck_east_door_triggered(nk_saving ? 1 : lock)) {
                pending_area = STATE_THE_HEAD;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
                nk_door = 1;
            }
            neck_oil_update((nk_saving || nk_door) ? 1 : lock);
        }
    } else if (area == STATE_THE_HEAD) {
        /* THE HEAD - Chapter 3's thirty-second room (src/the_head.c): a wide
           box, so the shared wall routine and ONE flat floor zone,
           multi_level 0. Two doors: west, back to the Neck, and east, in
           the Lamashtu relief, locked by the eight ARM SWITCHES
           (src/arm_puzzle.h) - once they are solved it leads to the
           Lamashtu Arena (src/lamashtu_arena.c). Nothing is seeded; both
           Chapter 3 enemy updates run anyway, on the Tomb's argument.

           THE ARM IN REACH VETOES THE EAST DOOR: arms 4 and 5 stand 264 and
           281 either side of it, so near the door's edge both can be in
           reach, and one Circle must never do two things. The veto goes in
           as `lock` so the door's edge state stays current. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        {
            int took = 0;
            if (the_head_west_door_triggered(lock)) {
                took         = 1;
                pending_area = STATE_NECK;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            if (the_head_east_door_triggered(took || lock ||
                                             arm_puzzle_targeted())) {
                took         = 1;
                pending_area = STATE_LAMASHTU_ARENA;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            /* The arms' own trigger, and the turn of any arm that has just
               been given or relieved of a pearl. From the next frame the
               board owns the camera through the branch at the top of this
               function. */
            if (!lock && !took) arm_puzzle_update();
        }
    } else if (area == STATE_KENNELS) {
        /* THE KENNELS - Chapter 3's thirty-third room (src/kennels.c): a long
           hall with four posts and two barred kennels at its north end, so the
           shared wall routine and ONE flat floor zone, multi_level 0. One door,
           south, back to the Nursery's west door. Nothing is seeded; both
           Chapter 3 enemy updates run anyway, on the Tomb's argument.

           THE LEVER PUZZLE (src/kennels_puzzle.h) runs every frame: the
           levers and gates keep moving under a lock, only the Circle is held
           off. Its gates collide through apply_collision_reception. The
           levers are on the east wall, nowhere near the south door, so the
           two never share a press.

           AND EIGHT DEMON DOGS, two caged in each cell, seeded by the puzzle
           (not by world.c - this is not a hostile room) and woken by it when
           their gate lifts; update_demon_dogs never wakes one here by
           distance. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        item_pickups_update();
        sml_meds_update();
        update_demon_dogs();
        /* GULA (src/gula.h): watches for the eighth dog to fall, then fades in
           on the inlay and fights from there. Her death director arms off the
           killing blow and owns the room through the branch further up. */
        update_gula();
        gula_death_update();

        /* THE SEAL, tested BEFORE the trigger so the trigger is not polled
           while she lives (ADDING_A_BOSS_ENCOUNTER.txt STEP 9); her death
           re-arms it as the seal lifts. */
        if (!gula_seals_door() && kennels_south_door_triggered(lock)) {
            pending_area = STATE_NURSERY;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        kennels_puzzle_update(lock);
    } else if (area == STATE_LAMASHTU_ARENA) {
        /* THE LAMASHTU ARENA - Chapter 3's thirty-fourth room
           (src/lamashtu_arena.c): one great hall of twenty-four pillars, so
           the shared wall routine and ONE flat floor zone, multi_level 0.
           One door, west, back to The Head's east door. Nothing is seeded;
           both Chapter 3 enemy updates run anyway, on the Tomb's argument.

           LAMASHTU stands in it (src/lamashtu.h): for now she only plays her
           two clips back to back, and can be hurt through the one glowing
           spot on her back. Her body collides through
           apply_collision_reception. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();
        /* THE DIRECTOR BEFORE THE BODY: a hit the body latched last frame is
           read here and the fade starts this frame. The body after collision,
           because her shove is resolved against the walls between steps (Gula's
           shove, src/gula.c). */
        lamashtu_boss_update();
        lamashtu_update();
        bars_update();

        /* THE SEAL, tested BEFORE the trigger so the trigger is not polled
           while she lives (ADDING_A_BOSS_ENCOUNTER.txt STEP 9); her death
           re-arms it as the seal lifts. */
        if (!lamashtu_boss_seals_door() &&
            lamashtu_arena_west_door_triggered(lock)) {
            pending_area = STATE_THE_HEAD;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }

        /* THE HAND-OFF INTO THE SEAL (src/seal.h). Her death has faded the room
           to black around a rooted player; now the Seal is loaded under that
           black. No door and NO RED LOADING SCREEN: silent_transition tells the
           foot of main() to leave the black frame up. Not while the menu is
           open - the director holds the request until it closes. */
        if (!lock && lamashtu_boss_leaving()) {
            pending_area      = STATE_SEAL;
            cdaudio_stop();
            silent_transition = 1;
            game_state        = STATE_LOADING;
        }
    } else if (area == STATE_SEAL) {
        /* THE SEAL - Chapter 3's thirty-fifth room (src/seal.c): a flat floor
           in a void, the shared wall routine and ONE flat floor zone. No door,
           no enemies. Its black opening roots the player (above); its fade-in
           and the centre's prompt are seal_update's. The scene the prompt
           starts runs through its own branch further up. */
        apply_collision_reception();
        apply_height();
        seal_update(lock);
    } else if (area == STATE_HELL_HATH_NO_FURY) {
        /* HELL HATH NO FURY - Chapter 4's first playable room
           (src/hell_hath_no_fury.c): an open platform, the shared wall routine
           (its eight rim edges and the ruin) and ONE flat floor zone. No
           enemies, and its four doors lead nowhere yet. The fade up out of
           the Descent's white roots the player (above).

           TWO PROPS: the save point at the northern tip, asked FIRST, and the
           oil tank in the ruin's inside corner, vetoed by it - the Neck's
           order, so one press never does two things. */
        save_points_update();   /* spin the north rim's save point */
        apply_collision_reception();
        apply_height();
        hell_hath_no_fury_update(lock);
        {
            int hf_saving = (!lock && save_point_triggered());
            if (hf_saving) {
                /* current_area is already STATE_HELL_HATH_NO_FURY, so the
                   menu returns here. */
                save_menu_open();
                game_state = STATE_SAVE_MENU;
            }
            int hf_oil = hell_hath_no_fury_oil_update(hf_saving ? 1 : lock);
            /* THE SOUTH-WEST DOOR, to Sharur's Trial, vetoed by both. A
               CATACOMB door on this side, so the catacomb transition - the
               far side is a wooden door, and going back plays that one (the
               Underworld's doors need not match across; see
               src/sharurs_trial.h). Its sound is banked in the chapter's
               bank for it (src/sound.c). */
            if (hell_hath_no_fury_sw_door_triggered(
                    (hf_saving || hf_oil || hell_hath_no_fury_intro() ||
                     hell_hath_no_fury_fading()) ? 1 : lock)) {
                pending_area = STATE_SHARURS_TRIAL;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            /* THE NORTH-WEST DOOR, to Wingscape, on the same vetoes. A
               WOODEN door on this side, so the wooden transition (wd_dr is
               resident); the far side is a catacomb door and going back
               plays that one. */
            else if (hell_hath_no_fury_nw_door_triggered(
                    (hf_saving || hf_oil || hell_hath_no_fury_intro() ||
                     hell_hath_no_fury_fading()) ? 1 : lock)) {
                pending_area = STATE_WINGSCAPE;
                door_anim_start(DOOR_PANEL_WOOD);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            /* THE NORTH-EAST DOOR, to A Woman Scorned, on the same vetoes.
               A CATACOMB door on this side and on the far side too, so the
               catacomb transition both ways (the user's choice). */
            else if (hell_hath_no_fury_ne_door_triggered(
                    (hf_saving || hf_oil || hell_hath_no_fury_intro() ||
                     hell_hath_no_fury_fading()) ? 1 : lock)) {
                pending_area = STATE_A_WOMAN_SCORNED;
                door_anim_start(DOOR_PANEL_CATACOMB);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
            /* THE SOUTH-EAST DOOR, to Ribcage, on the same vetoes. A WOODEN
               door on this side and on the far side too, so the wooden
               transition both ways (the user's choice). */
            else if (hell_hath_no_fury_se_door_triggered(
                    (hf_saving || hf_oil || hell_hath_no_fury_intro() ||
                     hell_hath_no_fury_fading()) ? 1 : lock)) {
                pending_area = STATE_RIBCAGE;
                door_anim_start(DOOR_PANEL_WOOD);
                game_state   = STATE_DOOR_ANIM;
                cdaudio_stop();
            }
        }
    } else if (area == STATE_SHARURS_TRIAL) {
        /* SHARUR'S TRIAL - Chapter 4's second room (src/sharurs_trial.c): a
           lava sea, the shared wall routine (the rim and the outcrops) and ONE
           flat floor zone. No props.

           ONE ENEMY: the NESSIE world_seed_room() puts in the north-west lava
           (src/nessie.h). Its push-out is in apply_collision_reception and its
           fireballs ride update_nessies.

           THE NORTH-EAST DOOR, back to Hell Hath No Fury: a WOODEN door on
           this side, so the wooden transition, though the far side is a
           catacomb door. The latch tells the far side which arrival this is. */
        apply_collision_reception();
        apply_height();
        update_nessies();
        /* NINURTA'S ARM, once the tablet is down. This room had never held a
           pickup, so it had neither this nor the draw - the Blood Pearl's trap
           (tools/ADDING_AN_ITEM.txt STEP 8). The draw is in sharurs_trial.c. */
        item_pickups_update();
        /* SHARUR'S TABLET: the Circle trigger for its examine (from the next
           frame the branch at the top of this function owns everything), and
           its shards' fall once it is broken. Doors are 1300+ away from the
           slab's face, so one Circle cannot do both. */
        sharur_tablet_update(lock);
        if (sharurs_trial_ne_door_triggered(lock)) {
            hhnf_from_sharur = 1;
            pending_area = STATE_HELL_HATH_NO_FURY;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* THE SOUTH DOOR, to Lava U's north-east door: a CATACOMB inner door
           on this side, so the catacomb transition (its texture is this
           room's own, its sound banked for the chapter); the far side is
           wooden and going back plays that. */
        else if (sharurs_trial_s_door_triggered(lock)) {
            lava_u_from_sw = 0;
            pending_area = STATE_LAVA_U;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* THE SOUTH-WEST DOOR, to Lava U's north-west door: wooden both
           sides. */
        else if (sharurs_trial_sw_door_triggered(lock)) {
            lava_u_from_sw = 1;
            pending_area = STATE_LAVA_U;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* THE NORTH-WEST DOOR, to Hero's Plinth's south-east door: wooden
           both sides. */
        else if (sharurs_trial_nw_door_triggered(lock)) {
            plinth_from_wingscape = 0;
            pending_area = STATE_HEROS_PLINTH;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_LAVA_U) {
        /* LAVA U - Chapter 4's third room (src/lava_u.c): a U of lava round a
           rock island, the shared wall routine and ONE flat floor zone. No
           props. The lava burns from lava_update(), like every
           Chapter 4 room's.

           ENEMIES: the three AHRIMANS world_seed_room() puts here
           (src/ahriman.h). No Nessie.

           TWO DOORS, both WOODEN on this side, so both play the wooden
           transition: the north-east to Sharur's Trial's south door (a
           catacomb door over there), the north-west to its south-west door.
           The latch tells Sharur's Trial which arrival this is. */
        apply_collision_reception();
        apply_height();
        update_ahrimans();
        if (lava_u_ne_door_triggered(lock)) {
            sharur_arrival = 1;
            pending_area = STATE_SHARURS_TRIAL;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (lava_u_nw_door_triggered(lock)) {
            sharur_arrival = 2;
            pending_area = STATE_SHARURS_TRIAL;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_WINGSCAPE) {
        /* WINGSCAPE - Chapter 4's fourth room (src/wingscape.c): two storeys,
           the y=0 ground and the y=-500 terrace up two ramps, the shared wall
           routine (Y-gated: multi_level) and eight floor zones. The lava in
           the south-west burns from lava_update(), like every Chapter 4
           room's.

           ONE ENEMY: the GOLEM world_seed_room() plants in front of the west
           wall's door (src/golem.h). It never moves; update_golems() runs
           its breathing, its laser and its punch.

           ONE PROP: the WINGS TABLET on the terrace (src/wings_tablet.h),
           collided from apply_collision_reception: Chapter 4's second
           puzzle. A wrong answer summons the GUARD, Wingscape's second
           Golem; the right one shatters it and leaves NINURTA'S WINGS.

           ONE DOOR, a CATACOMB inner door on this side, so the catacomb
           transition (its texture is uploaded by this room, its sound
           banked for the chapter): to Hell Hath No Fury's north-west door,
           wooden over there. The latch tells that room which arrival this
           is. */
        apply_collision_reception();
        apply_height();
        update_golems();
        /* NINURTA'S WINGS, once the tablet is down: the room's first pickup,
           so this and the draw (in wingscape.c) are new with it - the Blood
           Pearl's trap (tools/ADDING_AN_ITEM.txt STEP 8). */
        item_pickups_update();
        /* THE WINGS TABLET: the Circle trigger for its puzzle (from the next
           frame the branch at the top of this function owns everything), the
           guard's flag, and its shards' fall once it is broken. The door is
           5000+ away, so one Circle cannot do both. */
        wings_tablet_update(lock);
        if (wingscape_se_door_triggered(lock)) {
            hhnf_from_wingscape = 1;
            pending_area = STATE_HELL_HATH_NO_FURY;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        /* THE WEST DOOR, to Hero's Plinth's north-east door: a WOODEN door on
           this side, so the wooden transition (wd_dr is resident); the far
           side is a catacomb door and coming back plays that one. */
        else if (wingscape_w_door_triggered(lock)) {
            plinth_from_wingscape = 1;
            pending_area = STATE_HEROS_PLINTH;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_HEROS_PLINTH) {
        /* HERO'S PLINTH - Chapter 4's fifth room (src/heros_plinth.c): one
           storey, the shared wall routine and four floor zones (the ramp up
           to Destiny's Door's frame and its two corners, then the floor).
           Its two lava pools burn from lava_update(), like every Chapter 4
           room's. No enemies, no props.

           THE NORTH-EAST DOOR, to Wingscape's west door: a CATACOMB inner
           door on this side, so the catacomb transition (its texture is
           uploaded by this room, its sound banked for the chapter); the far
           side is wooden. THE SOUTH-EAST DOOR, to Sharur's Trial's north-west
           door: wooden both sides. The latches tell the far room which
           arrival this is. */
        apply_collision_reception();
        apply_height();
        /* DESTINY'S DOOR's frame: its prompt and Circle. A ceremony it starts
           owns the frame from the next one (the branch at the top of this
           function). The doors are 2400+ away, so one Circle cannot do two
           things.
           DESTINY'S DOOR ITSELF, once open (all three dead, the ceremony run):
           the frame's Circle returns 1 and the player goes through to the
           Chamber of Destiny on the DESTINY transition (silent for now). Its
           texture is this room's own, uploaded on entry. */
        if (heros_plinth_frame_update(lock)) {
            pending_area = STATE_CHAMBER_OF_DESTINY;
            door_anim_start(DOOR_PANEL_DESTINY);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (heros_plinth_ne_door_triggered(lock)) {
            wingscape_from_plinth = 1;
            pending_area = STATE_WINGSCAPE;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (heros_plinth_se_door_triggered(lock)) {
            sharur_arrival = 3;
            pending_area = STATE_SHARURS_TRIAL;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_CHAMBER_OF_DESTINY) {
        /* THE CHAMBER OF DESTINY - Chapter 4's sixth room, behind Destiny's
           Door (src/chamber_of_destiny.c): two storeys, the y=0 floor and the
           y=-200 dais up one ramp, the shared wall routine (Y-gated:
           multi_level) and three floor zones. No enemies, no lava; four lit
           corner sconces (sconces_collide, area-tagged, in the reception
           routine).

           ONE DOOR, Destiny's Door, back to the frame in Hero's Plinth: the
           DESTINY transition (the door on this side is Destiny's Door too;
           its texture is uploaded by this room). The latch tells Hero's
           Plinth which arrival this is. */
        sconces_update();       /* flicker the four corner flames */
        apply_collision_reception();
        apply_height();
        /* THE WEST PLINTHS (src/destiny_plinths.h): Circle at either starts
           its ceremony, which owns the frame from the next one (the branch
           at the top of this function). The door is 5000 away. */
        destiny_plinths_update(lock);
        if (chamber_of_destiny_door_triggered(lock)) {
            plinth_from_chamber = 1;
            pending_area = STATE_HEROS_PLINTH;
            door_anim_start(DOOR_PANEL_DESTINY);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_A_WOMAN_SCORNED) {
        /* A WOMAN SCORNED - Chapter 4's seventh room, behind Hell Hath No
           Fury's north-east door (src/a_woman_scorned.c): one storey, the
           shared wall routine (the rim and the pillars) and ONE flat floor
           zone. Its two lava pools burn from lava_update(), like every
           Chapter 4 room's. No enemies, no props.

           THE SOUTH-WEST DOOR, back to Hell Hath No Fury's north-east door:
           a CATACOMB inner door on both sides, so the catacomb transition
           (its texture is uploaded by this room, its sound banked for the
           chapter). The latch tells HHNF which arrival this is.

           THE SOUTH-EAST DOOR, to the Lava Maze's north door: an inner
           double door on this side, so DOOR_PANEL_INNER (its panel is
           door_anim's own boot copy); the far side is a catacomb door, so
           the way back plays the catacomb transition (the user's choice,
           per direction). The latch tells the Lava Maze which arrival this
           is.

           ENEMIES (world_seed_room): two free-standing GOLEMS, a NESSIE in
           each lava pool and two AHRIMANS. Their pushes ride
           apply_collision_reception; all three updates are area-gated
           inside. */
        apply_collision_reception();
        apply_height();
        item_pickups_update();
        update_golems();
        update_nessies();
        update_ahrimans();
        if (a_woman_scorned_sw_door_triggered(lock)) {
            hhnf_from_aws = 1;
            pending_area = STATE_HELL_HATH_NO_FURY;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (a_woman_scorned_se_door_triggered(lock)) {
            lm_from_aws  = 1;
            pending_area = STATE_LAVA_MAZE;
            door_anim_start(DOOR_PANEL_INNER);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_RIBCAGE) {
        /* RIBCAGE - Chapter 4's eighth room, behind Hell Hath No Fury's
           south-east door (src/ribcage.c): one storey, the shared wall
           routine and ONE flat floor zone. Its lava burns from lava_update(),
           like every Chapter 4 room's. No props.

           ENEMIES (world_seed_room): a NESSIE in each of the four lava pools
           and a GOLEM in front of the east double door, which it BLOCKS
           until it dies (GLM_BLOCKS_RIBCAGE_E_DOOR; the trigger asks). Their pushes ride apply_collision_reception; both updates
           are area-gated inside.

           THE WEST DOOR, back to Hell Hath No Fury's south-east door: a
           WOODEN door on both sides, so the wooden transition (wd_dr is
           resident). The latch tells HHNF which arrival this is.

           THE NORTH DOOR, to the Lava Maze's west door: a CATACOMB inner
           door on this side, so the catacomb transition (this room uploads
           its texture); the far side is a gaol door, so the way back plays
           the gaol transition (the user's choice, per direction).

           THE EAST DOOR, to Lightnings Edge's south gate: a DOUBLE door on
           this side, so DOOR_PANEL_OUTER (door_anim's own boot copy of
           double_door; SFX_DOOR is resident); the far side is a garden
           gate, so the way back plays the gate transition (the user's rule:
           the door on the side being left). */
        apply_collision_reception();
        apply_height();
        item_pickups_update();
        sml_meds_update();
        update_golems();
        update_nessies();
        if (ribcage_w_door_triggered(lock)) {
            hhnf_from_ribcage = 1;
            pending_area = STATE_HELL_HATH_NO_FURY;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (ribcage_n_door_triggered(lock)) {
            pending_area = STATE_LAVA_MAZE;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (ribcage_e_door_triggered(lock)) {
            pending_area = STATE_LIGHTNINGS_EDGE;
            door_anim_start(DOOR_PANEL_OUTER);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_LIGHTNINGS_EDGE) {
        /* LIGHTNINGS EDGE - Chapter 4's tenth room, behind Ribcage's east
           door (src/lightnings_edge.c): one storey, the shared wall routine
           and ONE flat floor zone. No lava, no enemies, no props.

           THE SOUTH GATE, back to Ribcage's east door: a GARDEN GATE on this
           side, so the gate transition (door_anim's own boot copy of
           grdn_gte; SFX_GATE is banked for the chapter). The latch tells
           Ribcage which arrival this is.

           ONE PROP: the LIGHTNING TABLET against the north wall
           (src/lightning_tablet.h), collided from apply_collision_reception:
           Chapter 4's third tablet puzzle. Solved, it shatters and leaves the
           LIGHTNING BOLT - the room's first pickup, so item_pickups_update()
           is new with it (tools/ADDING_AN_ITEM.txt STEP 8). The gate is
           3600 away, so one Circle cannot do both. */
        apply_collision_reception();
        apply_height();
        item_pickups_update();
        lightning_tablet_update(lock);
        if (lightnings_edge_s_gate_triggered(lock)) {
            ribcage_from_le = 1;
            pending_area = STATE_RIBCAGE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_LAVA_MAZE) {
        /* THE LAVA MAZE - Chapter 4's ninth room, between Ribcage's north
           door and A Woman Scorned's south-east door (src/lava_maze.c): one
           storey, the shared wall routine (the rim alone) and ONE flat floor
           zone. The maze is the lava either side of its cobblestone path,
           which burns from lava_update(). No enemies, no props.

           THE WEST DOOR, back to Ribcage's north door: a GAOL door on this
           side, so the gaol transition on this room's copy of the art
           (DOOR_PANEL_GAOL_UW; its sound is the catacomb door's, banked for
           the chapter). THE NORTH DOOR, to A Woman Scorned's south-east
           door: a CATACOMB door, so the catacomb transition. THE
           SOUTH-EAST DOOR, to Heavens Gate's north-west door: a WOODEN door
           on this side, so the wooden transition (wd_dr is resident); the far
           side is a greenhouse door, so the way back plays the greenhouse
           transition (the user's choice, per direction). Each latch tells the
           far room which arrival this is.

           ONE ENEMY (world_seed_room): an ALIVE COLUMN in the middle lava
           pool (src/column.h). Its body rides apply_collision_reception; its
           update is area-gated inside. */
        apply_collision_reception();
        apply_height();
        sml_meds_update();     /* the medipac by the middle column */
        update_columns();
        if (lava_maze_w_door_triggered(lock)) {
            ribcage_from_lm = 1;
            pending_area = STATE_RIBCAGE;
            door_anim_start(DOOR_PANEL_GAOL_UW);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (lava_maze_n_door_triggered(lock)) {
            aws_from_lm  = 1;
            pending_area = STATE_A_WOMAN_SCORNED;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (lava_maze_se_door_triggered(lock)) {
            pending_area = STATE_HEAVENS_GATE;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_HEAVENS_GATE) {
        /* HEAVENS GATE - Chapter 4's eleventh room, behind the Lava Maze's
           south-east door (src/heavens_gate.c): one storey, the shared wall
           routine and ONE flat floor zone. No lava, no enemies, no props;
           the gate is shut and boxed in by the proxy.

           THE NORTH-WEST DOOR, back to the Lava Maze's south-east door: a
           GREENHOUSE door on this side, so the greenhouse transition (this
           room uploads its art; SFX_DOOR is resident). The latch tells the
           Lava Maze which arrival this is.

           THE EAST DOOR, to The Tube's south door: a CATACOMB inner door on
           this side, so the catacomb transition (its art is this room's own
           x832 y0; SFX_CTCMBDR is in SND_BANK_UNDERWORLD). The far side is a
           wooden door - the way back plays the wood panel.

           ONE PROP: the NINURTA STATUE on the lawn (src/ninurta_statue.h),
           collided from apply_collision_reception: the four tablets'
           carvings go back into it. Complete, it unlocks THE GOLD GATE, to
           STAIRWAY TO HEAVEN. The statue is ~1400 from the gate's press
           point, so one Circle cannot do both. */
        apply_collision_reception();
        apply_height();
        item_pickups_update();
        ninurta_statue_update(lock);
        if (heavens_gate_gate_triggered(lock)) {
            /* THE GOLD GATE, to Stairway to Heaven: DOOR_PANEL_HEAVEN, the
               double gate in this room's own two leaves (both rooms upload
               them; SFX_GATE is in SND_BANK_UNDERWORLD). */
            pending_area      = STATE_STAIRWAY_TO_HEAVEN;
            heaven_stairs_dir = STAIR_UP;    /* ...then the climb, to white */
            door_anim_start(DOOR_PANEL_HEAVEN_TOWARD);  /* leaves towards us */
            game_state        = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (heavens_gate_nw_door_triggered(lock)) {
            lm_from_hg   = 1;
            pending_area = STATE_LAVA_MAZE;
            door_anim_start(DOOR_PANEL_GREENHOUSE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (heavens_gate_e_door_triggered(lock)) {
            pending_area = STATE_THE_TUBE;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_THE_TUBE) {
        /* THE TUBE - Chapter 4's twelfth room, behind Heavens Gate's east
           door (src/the_tube.c): a rock cylinder that SPINS about its long
           axis (drawing only - the_tube_update), one storey, the shared wall
           routine and ONE flat floor zone. No lava, no enemies, no props.

           THE SOUTH DOOR, back to Heavens Gate's east door: a WOODEN door on
           this side, so the wood transition (wd_dr and SFX_DOOR are
           resident). The latch tells Heavens Gate which arrival this is.

           THE NORTH DOOR, to Destinys Cabin's west gate: a CATACOMB inner
           door on this side, so the catacomb transition (its art is this
           room's own x832 y0; SFX_CTCMBDR is in SND_BANK_UNDERWORLD). The
           far side is a garden gate - the way back plays the gate panel.
           Refused while the Golem stands (the trigger asks).

           ONE ENEMY (world_seed_room): an ALERT GOLEM in front of the north
           door, attacking from the moment the player arrives, and BLOCKING
           that door (GLM_BLOCKS_TUBE_N_DOOR). Its push rides
           apply_collision_reception; its update is area-gated inside. */
        apply_collision_reception();
        apply_height();
        item_pickups_update();
        update_golems();
        the_tube_update();
        if (the_tube_s_door_triggered(lock)) {
            hg_from_tube = 1;
            pending_area = STATE_HEAVENS_GATE;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (the_tube_n_door_triggered(lock)) {
            pending_area = STATE_DESTINYS_CABIN;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_DESTINYS_CABIN) {
        /* DESTINYS CABIN - Chapter 4's thirteenth room, behind The Tube's
           north door (src/destinys_cabin.c): a wooden cabin on a field of
           rock and grass, one storey, the shared wall routine and ONE flat
           floor zone. Lava along the north and south edges, which burns
           (lava_update, by area - no code here). No enemies.

           THE WEST GATE, back to The Tube's north door: a GARDEN GATE on
           this side, so the gate transition (door_anim's own boot copy;
           SFX_GATE is in SND_BANK_UNDERWORLD). The latch tells The Tube
           which arrival this is.

           ONE PROP: the DESTINY TABLET inside the cabin against its north
           wall (src/destiny_tablet.h), collided from apply_collision_reception:
           Chapter 4's fourth tablet puzzle. Solved, it shatters and leaves the
           FAKE TABLET OF DESTINIES. The gate is ~2900 away, so one Circle
           cannot do both.

           ENEMIES (world_seed_room): two NESSIES in each lava pool, at its
           ends, and two AHRIMANS (heights B and A) in front of the tablet,
           DORMANT until the player enters the zone in front of the door,
           then routed out of the cabin by its waypoints (ahr_routes[]). Their pushes ride
           apply_collision_reception; both updates are area-gated inside. */
        apply_collision_reception();
        apply_height();
        item_pickups_update();
        sml_meds_update();
        update_nessies();
        update_ahrimans();
        destiny_tablet_update(lock);
        if (destinys_cabin_w_gate_triggered(lock)) {
            tube_from_dc = 1;
            pending_area = STATE_THE_TUBE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_STAIRWAY_TO_HEAVEN) {
        /* STAIRWAY TO HEAVEN - Chapter 4's fourteenth room, behind Heavens
           Gate's gold gate (src/stairway_to_heaven.c): the shared wall
           routine and ONE floor zone, the lawn at the head of the stairs
           (the stairs are walled off: scenery). No lava, no
           enemies.

           THE WAY DOWN, at the head of the stairs, back to Heavens Gate:
           the heaven stairs descending to red, THEN DOOR_PANEL_HEAVEN, its
           leaves opening away (the user's, Nov 2026). The latch tells Heavens Gate which
           arrival this is.

           THE ANZU GATE, in the lawn's south fence: the "no turning back"
           prompt (src/anzu_gate_menu.h), whose YES plays DOOR_PANEL_ANZU into
           the Bird Cage - see the STATE_ANZU_GATE_MENU branch of the main
           loop. The two are 2400 apart, so one Circle cannot do both.

           ONE PROP: the save point left of the anzu gate, asked FIRST and
           vetoing both gates - Hell Hath No Fury's order. */
        save_points_update();   /* spin the anzu gate's save point */
        apply_collision_reception();
        apply_height();
        item_pickups_update();
        sml_meds_update();
        int stw_saving = (!lock && save_point_triggered());
        if (stw_saving) {
            /* current_area is already STATE_STAIRWAY_TO_HEAVEN, so the menu
               returns here. */
            save_menu_open();
            game_state = STATE_SAVE_MENU;
        }
        if (stairway_to_heaven_anzu_triggered(stw_saving ? 1 : lock)) {
            /* current_area stays STATE_STAIRWAY_TO_HEAVEN: the room is drawn
               frozen behind the prompt, and NO comes back here. */
            anzu_gate_menu_open();
            game_state = STATE_ANZU_GATE_MENU;
        } else if (stairway_to_heaven_gate_triggered(stw_saving ? 1 : lock)) {
            /* The descent to red FIRST, then the gate (its leaves away). */
            hg_from_stairway  = 1;
            pending_area      = STATE_HEAVENS_GATE;
            heaven_gate_next  = 1;
            stair_anim_start_heaven(STAIR_DOWN);
            game_state        = STATE_STAIR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_BIRD_CAGE) {
        /* THE BIRD CAGE - Chapter 4's fifteenth room, the Anzu's arena behind
           Stairway to Heaven's anzu gate (src/bird_cage.c): the shared wall
           routine and ONE floor zone, the hay. NO DOORS: the anzu gate is a
           way in only ("no turning back"). No lava, no props. THE ANZU
           EMERGENT's fight (src/anzu.h), the director before the body as
           Lamashtu's; its opening runs through its own branch further up. */
        apply_collision_reception();
        apply_height();
        anzu_boss_update();
        anzu_update();
        item_pickups_update();
    } else if (area == STATE_CAGED_PILLARS) {
        /* CAGED PILLARS - the Anzu's second arena (src/caged_pillars.h): the
           Bird Cage's walls, four pillars, one flat floor zone, no doors. Its
           fight runs from anzu_boss2_update(). */
        apply_collision_reception();
        anzu_pillars_collide(&cam_x, &cam_z);
        apply_height();
        anzu_boss2_update();
        item_pickups_update();
    } else if (area == STATE_ANZU_SKY) {
        /* THE SKY - the Anzu's third arena (src/anzu_sky.h): the Bird Cage's walls
           and floor with nothing drawn, no doors. Its fight runs from
           anzu_boss3_update(). */
        apply_collision_reception();
        apply_height();
        anzu_boss3_update();
        item_pickups_update();
    } else if (area == STATE_ROOM_OF_TORSOS) {
        /* THE ROOM OF TORSOS - Chapter 3's eighteenth room: the shared wall
           routine, ONE flat floor zone and one door, the Room of Bones' shape.
           multi_level is 0 (three floor slabs of one plane). The three pointed
           piles of torsos are proxy walls 299 tall under drawn piles that peak
           at 300, so the gun shoots over them.

           ONE PROP: the chapter's fifth CRIB, in the north-west corner. Its
           state machine and the Creeps it pours run from the area-tagged
           cribs_update() / update_creeps() in the shared block, and its box
           collides through apply_collision_reception, so nothing crib-specific
           is needed here. No enemies seeded; both Chapter 3 enemy updates are
           called anyway, on the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        if (room_of_torsos_east_door_triggered(lock)) {
            pending_area = STATE_H_CORRIDOR;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_ROOM_OF_BONES) {
        /* THE ROOM OF BONES - Chapter 3's fourteenth room: the shared wall
           routine, ONE flat floor zone and one door, the Room of Legs' shape.
           multi_level is 0 (three floor slabs of one plane). The mound of bones
           in the middle is proxy walls 600 tall under a drawn mound 150-550
           tall, so the gun shoots over them.

           ONE PROP: the chapter's fourth CRIB, across the ring on the west side.
           Its state machine and the Creeps it pours run from the area-tagged
           cribs_update() / update_creeps() in the shared block, and its box
           collides through apply_collision_reception, so nothing crib-specific
           is needed here. No enemies seeded; both Chapter 3 enemy updates are
           called anyway, on the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        if (room_of_bones_east_door_triggered(lock)) {
            pending_area = STATE_MEAT_PLANT;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_ROOM_OF_LEGS) {
        /* THE ROOM OF LEGS - Chapter 3's twelfth room: the shared wall routine,
           ONE flat floor zone and one door, the Room of Heads' shape. multi_level
           is 0 (two floor slabs of one plane). The C-shaped pile of legs is
           proxy walls 599 tall under a drawn pile 200 tall, so the gun shoots
           over them.

           ONE PROP: the chapter's third CRIB, in front of the pile's spine. Its
           state machine and the Creeps it pours run from the area-tagged
           cribs_update() / update_creeps() in the shared block, and its box
           collides through apply_collision_reception, so nothing crib-specific
           is needed here. No enemies seeded; both Chapter 3 enemy updates are
           called anyway, on the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        if (room_of_legs_east_door_triggered(lock)) {
            pending_area = STATE_SLIDING_BARS_ROOM;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_ROOM_OF_HEADS) {
        /* THE ROOM OF HEADS - Chapter 3's eighth room: the shared wall routine,
           ONE flat floor zone and one door, the Room of Arms' shape without its
           examine. multi_level is 0 (three floor slabs of one plane). The four
           piles of heads are LOW proxy walls (y[-185,0]) the gun shoots over.

           ONE PROP: the chapter's second CRIB, in the western gap. Its state
           machine and the Creeps it pours run from the area-tagged
           cribs_update() / update_creeps() in the shared block, and its box
           collides through apply_collision_reception, so nothing crib-specific
           is needed here. No enemies seeded; both Chapter 3 enemy updates are
           called anyway, on the Tomb's argument. */
        apply_collision_reception();
        apply_height();
        update_crawlers();
        update_lumberers();

        if (room_of_heads_east_door_triggered(lock)) {
            pending_area = STATE_NORTH_CHAMBER;
            door_anim_start(DOOR_PANEL_CATACOMB);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_ASAG_ARENA) {
        /* ASAG'S ARENA — free play, which here means the fight AFTER the opening
           scene has handed the camera back. The scene itself runs in the
           CUTSCENE early-return at the TOP of this function, beside the Hatch's
           and the Attic Exit's, because it must not run update_camera,
           collision or a door trigger. Both branches call asag_boss_update():
           this one because the fight is free play, that one because the opening
           animates too.

           Flat, but no longer a box: the proxy is a perimeter with a RECESS at
           each end — 12 walls and 3 floor planes, from
           tools/gen_asag_arena_collision.py. The BOSS is not in that table; it
           is solid at runtime through asag_collide(), called from
           apply_collision_reception() below, because the position track moves it
           and a CollisionRoom is fixed (src/asag.h). Every floor plane is at
           y=0, so the shared wall routine (generic over current_collision_room)
           and THREE flat floor zones are the whole of it. Re-check that when the
           arena has a terrace in it. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed, and none ever will be: a sealed */
        update_spiders();      /* one-way arena holds the boss and nothing else. */
        update_crawlers();
        update_lumberers();
        update_rabisus();      /* The updaters cost nothing on empty arrays, and */
        item_pickups_update(); /* leaving them in means a debug placement works. */
        sml_meds_update();
        /* >>> THE DIRECTOR FIRST, THEN THE CLOCK, AND THE ORDER IS WORTH ONE
           FRAME. <<< asag_update() is what raises the "holding the last frame"
           flag; asag_boss_update() is what reads it to chain the next clip. In
           this order the flag was raised on the PREVIOUS frame, so every clip's
           final pose has been drawn once before the switch. Swap them and each
           clip ends a beat early. See src/asag_boss.c.

           asag_boss_update() is the real director now: it runs the opening
           scene and then, once control is back, the old clip-cycling demo as a
           stand-in for the fight that has not been written (src/asag_boss.h
           marks which half is which). It wants a call in BOTH places: here,
           because the fight in the middle is free play, and in the cutscene
           early-return at the top of this function, because the opening
           animates too. */
        asag_boss_update();

        /* The body's animation clock. This ADVANCES the playing clip; it does
           not start one. It belongs in free play AND in that cutscene branch,
           for the same reason. See src/asag.h. */
        asag_update();

        /* >>> THE FIGHT GOES AFTER BOTH OF THEM, AND THAT IS THE OPPOSITE ORDER
           TO THE ONE ABOVE. <<< asag_boss_update() reads the "holding the last\nframe" flag and so has to run BEFORE the clock that raises it; the
           fight reads the POSE — where his head is this frame, for the slam's
           impact test, the vomit's mouth and the laser's origin — and so has to
           run AFTER it. Put this first and every attack's effect fires against
           the pose the player was looking at one frame ago, which at 8 fps is an
           eighth of an animation frame out and shows up as a slam whose damage
           lands before the head does. */
        asag_fight_update();

        /* >>> AND THERE IS NO EXIT TEST, BECAUSE THERE IS NO EXIT. <<< The
           previous arena polled asag_arena_exit_triggered() here and sent the
           player back up into The Hatch, which the fiction does not support and
           which was flagged as a placeholder in as many words. The whole exit -
           prompt, trigger and destination - is gone from src/asag_arena.c
           rather than left switched off, and that header says what has to be
           decided before it can come back.

           WHEN IT DOES, the seal goes on the line BEFORE the trigger so the
           trigger is never polled while sealed:

               if (!lock && !asag_arena_exit_sealed() && asag_arena_exit_triggered())

           with asag_arena_exit_arm() called at the moment the seal LIFTS. A
           trigger that has not been polled for four minutes holds a stale
           Circle edge: without the re-arm the player's first press after the
           fight is swallowed, or a press held through the death sequence fires
           instantly. asag_arena_exit_sealed() is the one place that predicate
           belongs, so that this test and the floating sign cannot disagree. */
    } else if (area == STATE_CHAIN_ROOM) {
        /* Flat yard, exactly as the three mazes: all three collision floor
           planes are at y=0, so the shared wall collision routine (generic over
           current_collision_room) and a single floor zone are the whole of it. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed - the room is seeded empty, but */
        update_spiders();      /* the updaters cost nothing on empty arrays   */
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        /* The standpipe first, as in both mazes. */
        int cr_valve = valve_puzzle_update();
        if (!lock && !cr_valve && chain_room_wgate_triggered()) {
            /* West back through the same gate, into Maze Two. */
            pending_area = STATE_MAZE_TWO;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
        if (!lock && !cr_valve && chain_room_sgate_triggered()) {
            /* South through the same gate, into the Keystone Maze. */
            pending_area = STATE_KEYSTONE_MAZE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_OUTSIDE_CATACOMBS) {
        /* Flat ground throughout — all sixteen collision floor planes are at
           y=0 — so the shared wall collision routine (generic over
           current_collision_room) and a single floor zone are the whole of it. */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed — see world_seed_room's note on */
        update_spiders();      /* why this room has to stay empty            */
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();
        sml_meds_update();
        /* THE CATACOMB MOUTH, BEFORE THE GATE: both are on Circle, and a press
           made at the facade is meant for the doorway and not for a gate 5850
           units behind it. Inert until Asag is dead and the leaves have been
           slid apart, and what it does then is post "COMING SOON" — the room
           behind it is not built (src/outside_catacombs.h). Its return value is
           the veto the gate takes, which is The Hatch's lip-before-gate
           arrangement exactly. */
        int oc_mouth = outside_catacombs_mouth_update(lock);
        if (oc_mouth) {
            /* >>> INTO CHAPTER 3, AND THERE IS NO WAY BACK. <<< The Catacombs
               Entry has no exit and never will — that is the design, and it is
               what lets area_bank_sync() hand the mansion's and the garden's
               ~800 KB of texture RAM back at this one door (src/area_bank.h).

               NOT door_anim_start(): the doors are already open, slid apart by
               the scene that ended Asag's fight, so there is nothing to swing.
               The camera walks BETWEEN them instead — src/catacomb_walk.h.

               >>> AND cdaudio_stop() HERE, LIKE THE GATE BELOW. <<< The
               garden's track ends with the garden, on the press that commits to
               the walk — not a bar later under the loading screen. The walk
               plays over its own footsteps, and the music cuts where the player
               chose to leave rather than wherever the drive happened to be.
               catacombs_entry_init()'s own stop in STATE_LOADING stays: it is
               the line every OTHER route into that room passes through (a
               title-screen Load Game, a debug jump), and those never come this
               way. */
            pending_area = STATE_CATACOMBS_ENTRY;
            cdaudio_stop();
            catacomb_walk_start();
            game_state   = STATE_CATACOMB_WALK;
        } else if (!lock && outside_catacombs_gate_triggered()) {
            /* South back through the same gate, into Fountain Square. */
            pending_area = STATE_FOUNTAIN_SQUARE;
            door_anim_start(DOOR_PANEL_GATE);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_CONSERVATORY) {
        /* Flat single-floor room; the shared wall/prop collision routine is
           generic over current_collision_room (other rooms' props gate
           themselves out). */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* the small-room zombie */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        update_demon_dogs();   /* the three dogs at the far end of the hall */
        update_tentacles();    /* the two tentacles near the copper pot */
        sml_meds_update();     /* the small-room medipac */
        copper_pot_update();   /* proximity pickup of the copper pot */
        if (!lock && condoor_triggered()) {
            pending_area = STATE_RECEPTION;
            door_anim_start(DOOR_PANEL_WOOD);    /* same single wooden door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && stairs_triggered()) {
            /* Ascend the stairs to the second-floor hall (stair-climb transition). */
            pending_area = STATE_2F_HALL;
            stair_anim_start(STAIR_UP);
            game_state   = STATE_STAIR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_2F_HALL) {
        /* Flat single-floor room; the shared wall collision routine is generic
           over current_collision_room (other rooms' props gate themselves out). */
        apply_collision_reception();
        apply_height();
        update_zombies();         /* the two hall zombies (enemies act even in menu) */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        if (!lock) trick_drawers_update();   /* proximity "interact" prompt + puzzle trigger */
        if (!lock && hall_2f_stairs_triggered()) {
            /* Descend the stairs back to the conservatory (stair-climb transition). */
            pending_area = STATE_CONSERVATORY;
            stair_anim_start(STAIR_DOWN);
            game_state   = STATE_STAIR_ANIM;
            cdaudio_stop();
        } else if (!lock && hall_2f_edoor_triggered()) {
            /* Far-east door out to reception's 2nd floor. */
            pending_area = STATE_RECEPTION;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && hall_2f_bdoor_e_triggered()) {
            /* East south-wall door into the master bedroom (its east wing). */
            bedroom_door_west = 0;
            pending_area = STATE_MASTER_BEDROOM;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && hall_2f_bdoor_w_triggered()) {
            /* West south-wall door into the master bedroom (its west wing). */
            bedroom_door_west = 1;
            pending_area = STATE_MASTER_BEDROOM;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_MASTER_BEDROOM) {
        /* Flat single-floor room; the shared wall collision routine is generic
           over current_collision_room (other rooms' props gate themselves out,
           and master_bedroom_init clears the two that don't). */
        apply_collision_reception();
        apply_height();
        update_zombies();      /* none placed yet, but keeps the room uniform */
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        item_pickups_update();  /* the box of rounds in front of the bed */
        if (!lock && master_bedroom_wdoor_triggered()) {
            bedroom_door_west = 1;
            pending_area = STATE_2F_HALL;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        } else if (!lock && master_bedroom_edoor_triggered()) {
            bedroom_door_west = 0;
            pending_area = STATE_2F_HALL;
            door_anim_start(DOOR_PANEL_WOOD);
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else if (area == STATE_PIANO_ROOM) {
        /* Flat single-floor room; the reception wall/prop collision routine is
           generic over current_collision_room (reception's props are all out of
           this room's bounds, so their collide calls are no-ops here). */
        apply_collision_reception();
        apply_height();
        /* The room had no collectibles until the Anzu Tablet started dropping
           the Yellow Key Stone in front of the piano — without this tick it
           would never bob or be pickable. */
        item_pickups_update();
        update_adapa();          /* once both puzzles are solved, Adapa */
        adapa_death_update();
        if (!lock) piano_puzzle_update();  /* examine prompt + puzzle trigger */
        if (!lock) anzu_puzzle_update();   /* Anzu frame prompt + puzzle trigger */
        if (!lock && pdoor_triggered()) {
            pending_area = STATE_RECEPTION;
            door_anim_start(DOOR_PANEL_WOOD);    /* same single wooden door */
            game_state   = STATE_DOOR_ANIM;
            cdaudio_stop();
        }
    } else {
        apply_collision();
        apply_height();
        update_demon_dogs();
        update_zombies();
        update_spiders();
        update_crawlers();
        update_lumberers();
        update_rabisus();
        crates_update();
        keys_update();
        sml_meds_update();
        if (!lock) door_update();   /* Circle-to-open front door */
    }
    weapons_update();
    update_particles();
    bullet_hits_update();
    /* Every valve mount, not just this room's: a turn started in one room
       and walked out of should still be finished on the way back, and the
       list is four entries long either way. */
    valve_handles_update();
    /* The crib encounters — the rock, the beam ramp and the spawn cadence.
       Area-tagged like the valve mounts above, so this one call covers every
       room branch and costs one loop over an empty array everywhere else, which
       is what makes adding the mechanic to a room a change to that ROOM and not
       to this function.

       >>> IT IS ABOVE THE NO_AI SWITCH ON PURPOSE, AND update_creeps() IS
       BELOW IT. <<< A crib is a prop with a timeline, not AI, and its beam is
       the one genuinely expensive thing this feature draws (up to 12 additive quads —
       src/crib.h). Leaving the timeline running with the monsters switched off
       is what lets the beam be measured on its own, which is the whole purpose
       of that switch. The encounter cannot COMPLETE in that state, because
       nothing can kill the creeps it is waiting on; that is expected of a
       measurement mode and not a bug to fix. */
    cribs_update();
    /* >>> DEBUG LEVEL 9 STOPS HERE. <<< Everything from this point to
       player_status_update is the area-tagged enemy AI, and it is the only part
       of U that an isolation switch can remove without changing what the room
       IS. Read U at level 1 and again at level 9 and the difference is the
       monsters; what is left is collision, the floor probe, the weapon and the
       room's own triggers. See DBG_EXP_NO_AI.

       It is a MEASUREMENT switch and it makes the game unplayable while it is
       on — nothing chases, nothing bites. That is the point; do not leave it
       cycled on and wonder why the Greenhouse got easy. */
    /* Chapter 4's burning lava (src/lava.h). Above the NO_AI switch: it is the
       floor, not a monster. One call for every room - the mask is found by
       area, so a room with none pays a table walk and nothing else. */
    lava_update(area);
    if (DEBUG_EXPERIMENT() == DBG_EXP_NO_AI) {
        webs_update();
        player_status_update();
        return;
    }
    /* Area-tagged like the webs, so this one call covers every room branch above
       and costs nothing in the rooms with no flowers in them. */
    update_rafflesias();
    /* Likewise area-tagged, so this one call covers every room branch above and
       costs nothing in the rooms with no mushrooms in them. */
    update_mushrooms();
    /* Likewise area-tagged. It is the only enemy that acts on the CAMERA'S
       facing rather than just the player's position, which is exactly why it
       has to be in the camera-locked puzzle branches above too: a puzzle points
       the camera at a board, so a statue behind the player is unwatched for the
       whole of it. */
    update_living_statues();
    /* Likewise area-tagged, and in the camera-locked branches above for the same
       reason the statue is: he keeps walking his corridor through a puzzle, and
       under flag one he is what stands between the player and the way back. */
    update_hadads();
    /* The Creeps a crib has poured out. Area-tagged like everything else in
       this block, so the one call serves every room; and BELOW the NO_AI switch
       because, unlike the crib that made them, they are monsters. */
    update_creeps();
    /* ...and Lamashtu's, on the same terms (src/lms_creep.h). */
    update_lms_creeps();
    /* The Maggots — area-tagged, below the NO_AI switch, on the creeps' terms.
       Also in every camera-locked branch above that updates the crawlers, so a
       swarm keeps biting through a puzzle. */
    update_maggots();
    webs_update();            /* spider webs in flight (area-tagged, so free
                                 in rooms that have none) */
    player_status_update();   /* ticks the web's poison timer down */
}

/* Draw an area's world + entities only (player overlays come separately). */
static void draw_current_area(RenderContext *ctx, GameState area) {
    /* NO ROOM INHERITS ANOTHER ROOM'S LIGHTS. The render.h point lights are a
       per-frame publication — the Catacombs Entry's braziers re-register
       themselves every frame from inside its own draw — so the default for a
       room that publishes none has to be "none", not "whatever the last room
       that bothered left behind". Clearing here, once, ahead of the dispatch,
       is what makes that true for every room including the ones written before
       lights existed; a room WITH lights clears again and re-adds, which costs
       four stores. */
    render_lights_clear();

    if (area == STATE_KITCHEN_DINING)
        kitchen_dining_draw(ctx);
    else if (area == STATE_RECEPTION)
        reception_draw(ctx);
    else if (area == STATE_PIANO_ROOM)
        piano_room_draw(ctx);
    else if (area == STATE_CONSERVATORY)
        conservatory_draw(ctx);
    else if (area == STATE_2F_HALL)
        hall_2f_draw(ctx);
    else if (area == STATE_MASTER_BEDROOM)
        master_bedroom_draw(ctx);
    else if (area == STATE_EAST_HALL)
        east_hall_draw(ctx);
    else if (area == STATE_LIBRARY)
        library_draw(ctx);
    else if (area == STATE_LIBRARY_DESTROYED)
        library_destroyed_draw(ctx);
    else if (area == STATE_EAST_STAIRWELL)
        east_stairwell_draw(ctx);
    else if (area == STATE_ATTIC_STAIRWELL)
        attic_stairwell_draw(ctx);
    else if (area == STATE_ATTIC_EXIT)
        attic_exit_draw(ctx);
    else if (area == STATE_GARDEN_STAIRS)
        garden_stairs_draw(ctx);
    else if (area == STATE_GARDEN_COURTYARD)
        garden_courtyard_draw(ctx);
    else if (area == STATE_FOUNTAIN_SQUARE)
        fountain_square_draw(ctx);
    else if (area == STATE_OUTSIDE_CATACOMBS)
        outside_catacombs_draw(ctx);
    else if (area == STATE_MAZE_ONE)
        maze_one_draw(ctx);
    else if (area == STATE_MAZE_TWO)
        maze_two_draw(ctx);
    else if (area == STATE_KEYSTONE_MAZE)
        keystone_maze_draw(ctx);
    else if (area == STATE_CHAIN_ROOM)
        chain_room_draw(ctx);
    else if (area == STATE_THE_HATCH)
        the_hatch_draw(ctx);
    else if (area == STATE_ASAG_ARENA)
        asag_arena_draw(ctx);
    else if (area == STATE_CATACOMBS_ENTRY)
        catacombs_entry_draw(ctx);
    else if (area == STATE_UP_DOWN_MAZE)
        up_down_maze_draw(ctx);
    else if (area == STATE_INCINERATOR_ROOM)
        incinerator_room_draw(ctx);
    else if (area == STATE_TOMB)
        tomb_draw(ctx);
    else if (area == STATE_ROOM_OF_ARMS)
        room_of_arms_draw(ctx);
    else if (area == STATE_THE_PIT)
        the_pit_draw(ctx);
    else if (area == STATE_NORTH_CHAMBER)
        north_chamber_draw(ctx);
    else if (area == STATE_ROOM_OF_HEADS)
        room_of_heads_draw(ctx);
    else if (area == STATE_CLEAVER_CORRIDOR)
        cleaver_corridor_draw(ctx);
    else if (area == STATE_CRUCIFIX_CORRIDOR)
        crucifix_corridor_draw(ctx);
    else if (area == STATE_SLIDING_BARS_ROOM)
        sliding_bars_room_draw(ctx);
    else if (area == STATE_ROOM_OF_LEGS)
        room_of_legs_draw(ctx);
    else if (area == STATE_MEAT_PLANT)
        meat_plant_draw(ctx);
    else if (area == STATE_ROOM_OF_BONES)
        room_of_bones_draw(ctx);
    else if (area == STATE_CLEAVER_L)
        cleaver_l_draw(ctx);
    else if (area == STATE_ZIG_ZAG_TOMB)
        zig_zag_tomb_draw(ctx);
    else if (area == STATE_H_CORRIDOR)
        h_corridor_draw(ctx);
    else if (area == STATE_ROOM_OF_TORSOS)
        room_of_torsos_draw(ctx);
    else if (area == STATE_THE_SHELF)
        the_shelf_draw(ctx);
    else if (area == STATE_GAOL_ENTRY)
        gaol_entry_draw(ctx);
    else if (area == STATE_GAOL_CELLS)
        gaol_cells_draw(ctx);
    else if (area == STATE_NURSERY)
        nursery_draw(ctx);
    else if (area == STATE_ROOM_OF_BABY_NAMES)
        room_of_baby_names_draw(ctx);
    else if (area_is_dead_end(area))
        dead_end_draw(ctx);
    else if (area == STATE_THROAT)
        throat_draw(ctx);
    else if (area == STATE_ROOM_OF_GUTS)
        room_of_guts_draw(ctx);
    else if (area == STATE_NECK)
        neck_draw(ctx);
    else if (area == STATE_THE_HEAD)
        the_head_draw(ctx);
    else if (area == STATE_KENNELS)
        kennels_draw(ctx);
    else if (area == STATE_LAMASHTU_ARENA)
        lamashtu_arena_draw(ctx);
    else if (area == STATE_SEAL)
        seal_draw(ctx);
    else if (area == STATE_DESCENT_TO_HELL)
        descent_to_hell_draw(ctx);
    else if (area == STATE_HELL_HATH_NO_FURY)
        hell_hath_no_fury_draw(ctx);
    else if (area == STATE_SHARURS_TRIAL)
        sharurs_trial_draw(ctx);
    else if (area == STATE_LAVA_U)
        lava_u_draw(ctx);
    else if (area == STATE_WINGSCAPE)
        wingscape_draw(ctx);
    else if (area == STATE_HEROS_PLINTH)
        heros_plinth_draw(ctx);
    else if (area == STATE_CHAMBER_OF_DESTINY)
        chamber_of_destiny_draw(ctx);
    else if (area == STATE_A_WOMAN_SCORNED)
        a_woman_scorned_draw(ctx);
    else if (area == STATE_RIBCAGE)
        ribcage_draw(ctx);
    else if (area == STATE_LAVA_MAZE)
        lava_maze_draw(ctx);
    else if (area == STATE_LIGHTNINGS_EDGE)
        lightnings_edge_draw(ctx);
    else if (area == STATE_HEAVENS_GATE)
        heavens_gate_draw(ctx);
    else if (area == STATE_THE_TUBE)
        the_tube_draw(ctx);
    else if (area == STATE_DESTINYS_CABIN)
        destinys_cabin_draw(ctx);
    else if (area == STATE_STAIRWAY_TO_HEAVEN)
        stairway_to_heaven_draw(ctx);
    else if (area == STATE_BIRD_CAGE)
        bird_cage_draw(ctx);
    else if (area == STATE_CAGED_PILLARS)
        caged_pillars_draw(ctx);
    else if (area == STATE_ANZU_SKY)
        anzu_sky_draw(ctx);
    else if (area == STATE_REAR_GATE)
        rear_gate_draw(ctx);
    else if (area == STATE_WEST_CORRIDOR)
        west_corridor_draw(ctx);
    else if (area == STATE_STABLES)
        stables_draw(ctx);
    else if (area == STATE_GREENHOUSE)
        greenhouse_draw(ctx);
    else
        delivery_area_draw(ctx);
}

/* Player overlays shared by every area: blood particles, the swingable weapon,
   the poison wash and the debug collision view. NOT the HUD — that is drawn by
   the caller, because the menu and save screens want these overlays but must
   not show the HUD (see src/hud.h for the full visibility rules). */
static void draw_player_systems(RenderContext *ctx) {
    draw_particles(ctx);
    bullet_hits_draw(ctx);  /* brief impact sprites (world-space billboards) */
#ifdef DEBUG_COLLISION
    /* Debug world-space overlays run HERE, right after the bullet-hit sprites and
       BEFORE weapons_draw: at this point the GTE still holds the scene's camera
       view matrix (same as bullet_hits_draw relies on). weapons_draw replaces it
       with the held weapon's view-space matrix, which is why these must precede
       it — running them after left every projected vertex in the wrong space and
       nothing showed. */
    debug_draw_walls(ctx);       /* purple: walls + props that block a shot */
    graveolver_debug_draw(ctx);  /* yellow: the gun's hit cone              */
#endif
    weapons_draw(ctx);
    player_draw_status_overlay(ctx);   /* poison wash: over the scene, under the HUD */
    lava_draw_overlay(ctx);            /* ...and the lava's orange pulse, likewise   */
    ahrimans_draw_flash(ctx);          /* ...and an Ahriman's white flash             */
    sml_med_flash_draw(ctx);           /* ...and the green of a medipac being used    */
#ifdef DEBUG_COLLISION
    debug_draw_coords(ctx);      /* 2D panel — screen space, so it goes last */
#endif
}

/* Debug overlay: held items + the scrolling compass.
   Uses FntSort (sorts the font into the render OT, drawn by the single
   DrawOTagEnv in flip_buffers) rather than FntFlush. FntFlush draws IMMEDIATELY
   on its own — which races/hangs the GPU when it overlays a heavy scene still
   being drawn (Reception's ~951 prims), freezing the game while the music plays.
   FntSort has no immediate draw, so it composes safely with any scene.
   Coordinates are already shown by debug_draw_coords (the top panel), so they
   are not repeated here. */
static void draw_debug_overlay(RenderContext *ctx) {
    if (!debug_mode) return;
    uint32_t *ot = ctx->buffers[ctx->active_buffer].ot;
    int k;

    /* Performance readout (right side): effective FPS, vblanks/frame (1 = full
       rate), GPU vs cpu bound, and packet bytes queued (~scene load; est. prims
       at ~28 B each). */
    {
        /* NOTE ON "GPU-bound": perf_gpu_busy is sampled before the DrawSync, so
           it reports only that the GPU was still working through the previous
           frame — true of any non-trivial scene, at 60fps as well as 30. Treat
           it as "the GPU is doing something", NOT as proof that fill is the
           bottleneck. The isolation switches below are what actually answer
           that, by removing one part of the scene at a time. */
        /* >>> ONE ENTRY PER ISOLATION SWITCH, AND THE LENGTH IS LOAD-BEARING.
           <<< This is indexed by DEBUG_EXPERIMENT() with no bounds check, so a
           switch added to collision.h without a label added here reads a
           garbage pointer straight into snprintf's %s. That is exactly what
           happened when DBG_EXP_NO_ENTITIES was added: level 8 froze the game
           on the frame the meter was drawn. Keep this array in step with the
           DBG_EXP_* list and size it from that list, not from a literal. */
        /* Level 5 (DBG_EXP_NO_FRUSTUM) is the documented A/B slot and is
           currently REPOINTED in the Garden Courtyard at the boss's ADDITIVE
           draws — the reveal's lawn lights, the death glow and the attacks —
           so the label says what it does rather than what the constant is
           called. Every other room that honours it still means "no frustum";
           rename this again when the slot is pointed somewhere else. */
        static const char *exp_name[DBG_EXP_NO_AI + 1] = {
            "", "no mesh", "no frustum/glow", "cull 2000", "cull 1800",
            "no entities", "no AI"
        };
        char pbuf[64];
        int vb  = perf_frame_vblanks < 1 ? 1 : perf_frame_vblanks;
        int fps = 60 / vb;   /* assumes 60Hz NTSC; VB is region-independent */
        int exp = DEBUG_EXPERIMENT();
        if (exp < 0 || exp > DBG_EXP_NO_AI) exp = 0;         /* never index out */
        /* U/D/G are HBLANKS — 262 to a 60Hz frame, so they read almost as
           percentages of one. U = game logic, D = queueing the scene (CPU, and
           where the culls' own cost lands), G = time spent WAITING for the GPU.
           G near zero means the CPU is the wall however busy the GPU looked;
           G large means fill is. See the note in render.h.
           The prim estimate divides by 40, POLY_FT4's real size — the old 28
           overstated every count in this room by 40%. */
        snprintf(pbuf, sizeof(pbuf),
                 "FPS%d VB%d\n%dB ~%dp\nU%d D%d G%d\nT%d %s",
                 fps, vb,
                 perf_packet_bytes, perf_packet_bytes / 40,
                 perf_ticks_update, perf_ticks_draw, perf_ticks_gpu,
                 perf_ticks_now(), exp_name[exp]);
        ctx->next_packet = FntSort(&ot[1], ctx->next_packet, 196, 140, pbuf);
    }

    /* Everything below is the AUTHORING overlay (level 2+). It is deliberately
       NOT drawn at level 1: it costs ~250 primitives a frame and was making the
       perf readout above measure itself. See the Select comment in camera.c. */
    if (debug_mode != 2 && debug_mode != 3) return;

    /* Scrolling compass tape, just below the coordinate panel.
       80 chars = 360deg, 10 chars per 45deg; N->NE->E->SE->S->SW->W->NW matches
       increasing cam_rot (CW). */
    {
        static const char tape[] =
            "N         NE        E         SE        S         SW        W         NW        ";
        int rot   = ((cam_rot % 4096) + 4096) % 4096;
        int pos   = rot * 80 / 4096;
        int start = ((pos - 20) % 80 + 80) % 80;
        char cbuf[41];
        for (k = 0; k < 40; k++)
            cbuf[k] = tape[(start + k) % 80];
        cbuf[40] = '\0';
        ctx->next_packet = FntSort(&ot[1], ctx->next_packet, 0, 32, cbuf);
    }

    /* Held keys down the left side. */
    {
        int y = 44;
        for (k = 0; k < MAX_KEY_TYPES; k++)
            if (player_keys & (1 << k)) {
                ctx->next_packet = FntSort(&ot[1], ctx->next_packet, 4, y,
                                           key_type_names[k]);
                y += 10;
            }
    }

    /* Camera coordinates, bottom-left (as before). */
    {
        char cbuf[32];
        snprintf(cbuf, sizeof(cbuf), "X:%d\nY:%d\nZ:%d", cam_x, cam_y, cam_z);
        ctx->next_packet = FntSort(&ot[1], ctx->next_packet, 4, 210, cbuf);
    }
}

/* Is the red LOADING screen the thing the player is looking at? Gates
   loading_screen_pump below — see the note there. */
static int loading_screen_up = 0;

/* Put the red LOADING screen on the television NOW, part-way through a frame,
   instead of at the bottom of it.

   A frame's drawing is not displayed until the flip at the END of the loop, so
   anything that blocks inside a frame — a title-screen Load Game reading a room
   off the disc — leaves the PREVIOUS frame up for the whole wait. Two draws and
   two flips fill BOTH framebuffers, so whichever one is being displayed holds
   the loading screen before the reads begin; it is the same trick, for the same
   reason, as the pair of flips main() does at boot. The third draw is for the
   frame we are in the middle of: without it the loop's own flip at the bottom
   would put an empty buffer up and the screen would blink to the clear colour
   mid-load. */
static void show_loading_screen_now(RenderContext *ctx) {
    loading_screen_up = 1;
    draw_loading_screen(ctx);
    flip_buffers(ctx);
    draw_loading_screen(ctx);
    flip_buffers(ctx);
    draw_loading_screen(ctx);
}

/* Put ONE fresh frame of the loading screen on the television, from part-way
   through a load.

   A load is a single blocking pass inside one frame: the disc reads, the VRAM
   uploads and the room's setup all run back to back and nothing reaches the
   screen until the flip at the bottom of the loop, minutes of CD access later.
   That is why the LOADING screen used to sit perfectly still through a load and
   read as a hung console. Calling this between the steps of a load draws and
   flips, which advances the animated axe (src/title.c) by one frame — so the
   axe is a genuine progress indicator: it moves when a step finishes, and the
   pauses between its frames are the steps' real durations.

   Costs one VSync per call, which is nothing against the hundreds of
   milliseconds of blocking CD access either side of it. The DrawSync afterwards
   is not optional: flip_buffers kicks an asynchronous DrawOTagEnv, and the very
   next thing a load step does is usually a LoadImage, which must not run while
   the GPU is drawing.

   Does nothing unless the loading screen is actually the thing on screen.
   >>> A DOOR TRANSITION DELIBERATELY DOES NOT SHOW IT. <<< That path has
   already faded to black and has seconds of door animation as runway, so its
   load is invisible and putting a red LOADING screen in the middle of it would
   be a regression, not a progress indicator. loading_screen_up is set only by
   show_loading_screen_now (title-screen Load Game, debug level select) and by
   the startup block, and cleared the moment a room takes the screen over. */
static void loading_screen_pump(RenderContext *ctx) {
    /* THE BOOT SPLASH OUTRANKS THE LOADING SCREEN while it is up. The startup
       block sets loading_screen_up before its first step, but the Electric
       Reload logo is still on the television for the first several seconds of
       it — so those steps pump the splash's animation instead, and the red
       screen only appears underneath once the logo has faded out (or given up
       waiting on a slow drive). See src/splash.h. */
    if (splash_active()) {
        splash_pump(ctx);
        DrawSync(0);
        return;
    }
    if (!loading_screen_up) return;
    draw_loading_screen(ctx);
    flip_buffers(ctx);
    DrawSync(0);
}

/* Game-over / restart screen (area-agnostic). */
static void draw_lose_screen(RenderContext *ctx) {
    if (flash_timer > 0) {
        flash_timer--;
        uint8_t r = (flash_timer / 6) % 2 == 0 ? 200 : 0;
        setRGB0(&ctx->buffers[ctx->active_buffer].draw_env, r, 0, 0);
    } else if (pad_buff_len[0] &&
               (~((PadResponse *)pad_buff[0])->btn & PAD_START)) {
        reset_game(ctx);
        game_state = STATE_TITLE;
    } else {
        setRGB0(&ctx->buffers[ctx->active_buffer].draw_env, 80, 0, 0);
        FntPrint(gameover_fnt, "          GAME OVER\n    PRESS START TO RESTART");
        FntFlush(gameover_fnt);
    }
}

int main(int argc, const char **argv) {
    ResetGraph(0);

    RenderContext ctx;
    setup_context(&ctx, SCREEN_XRES, SCREEN_YRES,
                  TITLE_BG_R, TITLE_BG_G, TITLE_BG_B);

    perf_timer_init();   /* root counter 1: the debug meter's section timers */
    InitGeom();
    gte_SetGeomScreen(256);
    gte_SetGeomOffset(160, 120);

    SPI_Init(&poll_cb);

    /* Cover the startup block. It is the longest freeze in the game, and TWO
       screens share the job now: the Electric Reload splash (src/splash.h) runs
       first and hides the front of it behind an animation, and the red LOADING
       screen picks up whatever is left when the logo fades. Both are driven by
       loading_screen_pump, which is called after every step below and knows
       which of the two is currently up. */
    loading_screen_up = 1;

    /* THE DRIVE COMES UP HERE, not in delivery_area_init() where it used to.
       The whole point of both cover screens is to hide the startup block below,
       so their art has to be read BEFORE that block starts — and nothing can be
       read until CdInit has run. Same for the one sound the splash makes. All
       four are one CD access apiece on an otherwise idle drive. */
    CdInit();
    splash_load_assets();
    sound_splash_init();   /* SPU up + the gunshot the splash's flash fires */
    loading_screen_load_axe();

    /* The logo rolls in and the screen flashes yellow, at a true 60fps with the
       disc idle behind it. This is the ONE part of the boot that is not
       overlapped with a load: it is also the only part with anything moving in
       it. It leaves both framebuffers primed, which is what the two loading
       screen flips that used to sit here were for.

       Everything from here to splash_finish() below draws UNDER the splash's
       later, static phases — the hold and the fade — one frame per step. */
    splash_prelude(&ctx);

    /* ROOM GEOMETRY IS NOT LOADED HERE. Each room's mesh is read into the shared
       arena when the player walks into it (<room>_load_geometry, called from the
       STATE_LOADING branch below) — see src/room_arena.h. What is left in these
       calls is the texture side: texmgr registrations that keep a RAM copy so the
       entry-time VRAM upload stays a pure LoadImage with no CD read.

       LoadImage itself is only safe before the main render loop starts, which is
       why the texture work still happens here and not on entry. */
    loading_screen_pump(&ctx);
    delivery_area_init();
    loading_screen_pump(&ctx);
    kitchen_load_assets();     /* kitchen textures (geometry streams on entry) */
    loading_screen_pump(&ctx);
    reception_load_assets();   /* reception's unique textures -> RAM */
    loading_screen_pump(&ctx);
    piano_room_load_assets();  /* piano room textures (prpl_wlppr streamed) */
    loading_screen_pump(&ctx);
    piano_props_load_assets(); /* piano + bookcase props (streamed textures) */
    loading_screen_pump(&ctx);
    conservatory_load_assets();/* conservatory streamed textures */
    loading_screen_pump(&ctx);
    hall_2f_load_assets();     /* 2F hall streamed textures */
    loading_screen_pump(&ctx);
    master_bedroom_load_assets();/* master bedroom streamed textures */
    loading_screen_pump(&ctx);
    east_hall_load_assets();   /* east hall texture slots (all owned elsewhere) */
    loading_screen_pump(&ctx);
    library_load_assets();     /* library texture slots (all owned elsewhere) */
    loading_screen_pump(&ctx);
    library_destroyed_load_assets();/* same seven slots, likewise all owned elsewhere */
    loading_screen_pump(&ctx);
    east_stairwell_load_assets();/* east stairwell streamed textures */
    loading_screen_pump(&ctx);
    attic_stairwell_load_assets();/* attic stairwell streamed textures */
    loading_screen_pump(&ctx);
    attic_exit_load_assets();  /* attic exit streamed textures */
    loading_screen_pump(&ctx);
    exit_door_puzzle_load_assets();/* the exit door's fixed magenta stone icon */
    loading_screen_pump(&ctx);
    garden_stairs_load_assets();/* garden stairs streamed textures */
    loading_screen_pump(&ctx);
    garden_courtyard_load_assets();/* garden courtyard texture slots */
    loading_screen_pump(&ctx);
    fountain_square_load_assets(); /* fountain square texture slots  */
    loading_screen_pump(&ctx);
    outside_catacombs_load_assets();/* outside catacombs texture slots */
    loading_screen_pump(&ctx);
    maze_one_load_assets();    /* maze one texture slots (owns only PIPE) */
    loading_screen_pump(&ctx);
    maze_two_load_assets();    /* maze two texture slots (owns only PLINTH) */
    loading_screen_pump(&ctx);
    keystone_maze_load_assets();/* keystone maze slots (owns only PLNTHDMD) */
    loading_screen_pump(&ctx);
    chain_room_load_assets();  /* chain room slots — TIM_SLOT only, no CD access
                                  and no registration: its two own textures
                                  (PIPECR/CHAINCR, the pipe and chain retargeted
                                  off the brick_wall and gravel_gs pages this
                                  room draws) are STREAMED on entry, as the
                                  Greenhouse's are */
    loading_screen_pump(&ctx);
    the_hatch_load_assets();   /* the hatch slots - TIM_SLOT only, no CD access
                                  and no registration: its one own texture
                                  (HATCH, the lid, on the trck_clue page) is
                                  STREAMED on entry, as the Chain Room's and the
                                  Greenhouse's are. The heap has no 18 KB to
                                  spare - see the note in src/the_hatch.c */
    loading_screen_pump(&ctx);
    up_down_maze_load_assets();   /* CHAPTER 3's second room, and the cheapest
                                     startup call in this list: TWO compile-time
                                     headers, no registration and no CD access.
                                     It draws the Catacombs Entry's cobblestone
                                     and its inner door through that room's two
                                     narrow uploaders and owns no texture at all,
                                     so it must come AFTER the call below rather
                                     than before it - not for the headers, which
                                     are constants, but because that is the order
                                     that reads correctly: the owner registers,
                                     the borrower borrows. */
    loading_screen_pump(&ctx);
    incinerator_room_load_assets();/* CHAPTER 3's third room, and the same two
                                     compile-time headers for the same two
                                     borrowed textures as the call above: no
                                     registration and no CD access. AFTER the
                                     owner's call below for that call's reason -
                                     the owner registers, the borrower borrows. */
    loading_screen_pump(&ctx);
    tomb_load_assets();           /* CHAPTER 3's fourth room. THREE compile-time
                                     headers for three borrowed textures - the
                                     two the two calls above borrow, plus the
                                     LOCULUS, which no room but the burial hall
                                     itself had drawn until now. No registration
                                     and no CD access, and AFTER the owner's call
                                     below for that call's reason - the owner
                                     registers, the borrower borrows. */
    loading_screen_pump(&ctx);
    room_of_arms_load_assets();   /* CHAPTER 3's fifth room, and the first one
                                     that is NOT purely a borrower: two of its
                                     three headers are borrowed like the four
                                     calls above, and the third is its OWN
                                     deferred registration for ARMS2.TIM, art
                                     nothing else in the game draws. Deferred, so
                                     still no CD access here - only the header is
                                     read at startup and the pixels wait for the
                                     chapter door (src/texmgr.h).
                                     ORDER STILL MATTERS FOR THE TWO IT BORROWS,
                                     so this stays above the owner's call below
                                     for that call's reason. Its own
                                     registration has no ordering constraint at
                                     all, because nothing else registers it. */
    loading_screen_pump(&ctx);
    the_pit_load_assets();        /* CHAPTER 3's sixth room, and the second that
                                     is not purely a borrower: two borrowed
                                     headers like the calls above, plus its OWN
                                     deferred registration for RUSTY.TIM - the
                                     ironwork lining the shaft, art nothing else
                                     in the game draws. Deferred, so still no CD
                                     access here (src/texmgr.h).
                                     >>> AND IT WAS THE 72nd REGISTRATION OF 72.
                                     <<< TEXMGR_MAX is 80 now; see the comment in
                                     src/texmgr.c. Count with
                                     py tools/heap_budget.py before adding another.
                                     ORDER STILL MATTERS FOR THE TWO IT BORROWS, so
                                     this stays above the owner's call below for
                                     that call's reason. */
    loading_screen_pump(&ctx);
    north_chamber_load_assets();  /* CHAPTER 3's seventh room: three borrowed
                                     headers (cobble, inner door, bars) and its
                                     OWN deferred registration for LADDER.TIM,
                                     on the incinerator's page. Deferred, so no
                                     CD access here. Above the owner's call
                                     below, for the same reason as the line
                                     above. */
    loading_screen_pump(&ctx);
    room_of_heads_load_assets();  /* CHAPTER 3's eighth room: two borrowed
                                     headers (cobble, inner door) and its OWN
                                     deferred registration for HEADS.TIM, on the
                                     arms' page and palette. Deferred, so no CD
                                     access here. Above the owner's call below,
                                     for the same reason as the lines above. */
    loading_screen_pump(&ctx);
    cleaver_corridor_load_assets(); /* CHAPTER 3's ninth room: three borrowed
                                     headers (cobble, inner door, ladder) and
                                     NO registration - it owns nothing. No CD
                                     access. */
    loading_screen_pump(&ctx);
    crucifix_corridor_load_assets(); /* CHAPTER 3's tenth room: two borrowed
                                     headers (cobble, inner door) and NO
                                     registration - it owns nothing. No CD
                                     access. */
    loading_screen_pump(&ctx);
    sliding_bars_room_load_assets(); /* CHAPTER 3's eleventh room: five borrowed
                                     headers (cobble, inner door, loculus,
                                     incinerator, bars) and NO registration - it
                                     owns nothing. No CD access. */
    loading_screen_pump(&ctx);
    room_of_legs_load_assets();   /* CHAPTER 3's twelfth room: two borrowed
                                     headers (cobble, inner door) and its OWN
                                     deferred registration for LEGS.TIM, on the
                                     arms' page and palette, the heads' terms.
                                     Deferred, so no CD access here. Above the
                                     owner's call below, for the same reason as
                                     the Room of Heads' line. */
    loading_screen_pump(&ctx);
    meat_plant_load_assets();     /* CHAPTER 3's thirteenth room: three
                                     borrowed headers (rusty, legs, inner door)
                                     and NO registration - it owns nothing. No
                                     CD access. */
    loading_screen_pump(&ctx);
    room_of_bones_load_assets();  /* CHAPTER 3's fourteenth room: two borrowed
                                     headers (cobble, inner door) and its OWN
                                     deferred registration for BONES.TIM, on the
                                     arms' page and palette, the legs' terms.
                                     Deferred, so no CD access here. Above the
                                     owner's call below, for the same reason as
                                     the Room of Heads' line. */
    loading_screen_pump(&ctx);
    cleaver_l_load_assets();      /* CHAPTER 3's fifteenth room: two borrowed
                                     headers (cobble, inner door) and NO
                                     registration - it owns nothing, and the
                                     blades' rusty is The Pit's. No CD access. */
    loading_screen_pump(&ctx);
    zig_zag_tomb_load_assets();   /* CHAPTER 3's sixteenth room: four borrowed
                                     headers (cobble, inner door, loculus,
                                     bars) and NO registration - it owns
                                     nothing. No CD access. */
    loading_screen_pump(&ctx);
    h_corridor_load_assets();     /* CHAPTER 3's seventeenth room: three
                                     borrowed headers (cobble, inner door,
                                     ladder) and NO registration - it owns
                                     nothing. No CD access. */
    loading_screen_pump(&ctx);
    room_of_torsos_load_assets(); /* CHAPTER 3's eighteenth room: two borrowed
                                     headers (cobble, inner door) and its OWN
                                     deferred registration for TORSOS.TIM, on
                                     the arms' page and palette, the legs' and
                                     bones' terms - the 79th of TEXMGR_MAX's 80.
                                     Deferred, so no CD access here. Above the
                                     owner's call below, for the same reason as
                                     the Room of Heads' line. */
    loading_screen_pump(&ctx);
    the_shelf_load_assets();      /* CHAPTER 3's nineteenth room: four borrowed
                                     headers (cobble, inner door, ladder, bars)
                                     and its OWN deferred registration for
                                     SHLFINCN.TIM, the incinerator's art on the
                                     arms' page and palette - the torsos'
                                     terms. Deferred, so no CD access here. */
    loading_screen_pump(&ctx);
    gaol_entry_load_assets();     /* CHAPTER 3's twentieth room: three borrowed
                                     headers (cobble, inner door, bars) and its
                                     OWN deferred registration for GAOLDOOR.TIM,
                                     4bpp on the arms' page with a palette of
                                     its own. Deferred, so no CD access here. */
    loading_screen_pump(&ctx);
    gaol_cells_load_assets();     /* CHAPTER 3's twenty-first room: four borrowed
                                     headers (cobble, inner door, bars, gaol
                                     door) and its OWN deferred registration for
                                     GAOLMUD.TIM, on the crib's page and
                                     palette. Deferred, so no CD access here. */
    loading_screen_pump(&ctx);
    nursery_load_assets();        /* CHAPTER 3's twenty-second room: three
                                     borrowed headers (cobble, the gula tablet,
                                     inner door) and no registration of its own.
                                     No CD access here. */
    loading_screen_pump(&ctx);
    room_of_baby_names_load_assets(); /* CHAPTER 3's twenty-third room: one
                                     DEFERRED registration (BBYNAMES.TIM, the
                                     name plates) and four headers. No CD
                                     access here. */
    loading_screen_pump(&ctx);
    dead_end_load_assets();       /* CHAPTER 3's five Dead Ends, one module:
                                     two borrowed headers (cobble, inner door)
                                     and no registration. No CD access here. */
    loading_screen_pump(&ctx);
    throat_load_assets();         /* CHAPTER 3's twenty-ninth room: the Dead
                                     End's two borrowed headers and no
                                     registration. No CD access here. */
    loading_screen_pump(&ctx);
    room_of_guts_load_assets();   /* CHAPTER 3's thirtieth room: two borrowed
                                     headers (cobble, inner door) and its OWN
                                     deferred registration for GUTS.TIM, 4bpp
                                     on the arms' page with its own palette -
                                     the baby names' terms. Deferred, so no CD
                                     access here. */
    loading_screen_pump(&ctx);
    neck_load_assets();           /* CHAPTER 3's thirty-first room: the
                                     Throat's two borrowed headers and no
                                     registration. No CD access here. */
    loading_screen_pump(&ctx);
    the_head_load_assets();       /* CHAPTER 3's thirty-second room: the
                                     Throat's two borrowed headers and ONE
                                     deferred registration for LMSPEARL.TIM,
                                     4bpp on the arms' page with its own
                                     palette. No CD access here. */
    loading_screen_pump(&ctx);
    kennels_load_assets();        /* CHAPTER 3's thirty-third room: five
                                     compile-time headers and no
                                     registration - its own GULACODE.TIM is
                                     STREAMED on entry. No CD access here. */
    loading_screen_pump(&ctx);
    lamashtu_arena_load_assets(); /* CHAPTER 3's thirty-fourth room: the
                                     Tomb's three borrowed headers and no
                                     registration. No CD access here. */
    lamashtu_load_assets();       /* ...and its boss's skin: ONE deferred
                                     registration, header only. Her mesh and
                                     clips are ROOM-SCOPED, read on the way
                                     into the arena (see STATE_LOADING). */
    seal_load_assets();           /* CHAPTER 3's thirty-fifth room, the Seal:
                                     ONE deferred registration, header only. */
    descent_to_hell_load_assets();/* CHAPTER 4's first room, Descent to Hell:
                                     TWO deferred registrations, headers only.
                                     Its tube is ROOM-SCOPED, read on entry. */
    hell_hath_no_fury_load_assets();/* ...and Hell Hath No Fury: ONE deferred
                                     registration, header only. */
    sharurs_trial_load_assets();  /* ...and Sharur's Trial: ONE deferred
                                     registration, header only. */
    sharur_tablet_load_assets();  /* ...and its tablet: a 2.8 KB mesh held for
                                     the run (measured here into its box) and
                                     TWO deferred registrations. */
    item_pickups_register_textures(); /* ...and Ninurta's Arm, re-stamped in
                                     every Underworld room: ONE deferred
                                     registration (src/item_pickup.c). */
    lava_u_load_assets();        /* ...and Lava U: TIM_SLOTs only - every
                                     texture is borrowed. */
    wingscape_load_assets();     /* ...and Wingscape: TIM_SLOTs only - every
                                     room texture is borrowed. */
    wings_tablet_load_assets();  /* ...and its tablet: a 2.6 KB mesh held for
                                     the run (measured here into its box) and
                                     ONE deferred registration. */
    heros_plinth_load_assets();  /* ...and Hero's Plinth: FIVE deferred
                                     registrations (Destiny's Door and its
                                     frame); the rest is borrowed. */
    chamber_of_destiny_load_assets(); /* ...and the Chamber of Destiny: SIX
                                     deferred registrations (the marble, the
                                     night sky, the tablet's four); the door
                                     is Hero's Plinth's. */
    a_woman_scorned_load_assets(); /* ...and A Woman Scorned: TIM_SLOTs only -
                                     every texture is borrowed. */
    ribcage_load_assets();        /* ...and Ribcage: one deferred registration
                                     (its double door's copy), the rest
                                     TIM_SLOTs. */
    lava_maze_load_assets();      /* ...and the Lava Maze: one deferred
                                     registration (its gaol door's copy),
                                     the rest TIM_SLOTs. */
    lightnings_edge_load_assets();/* ...and Lightnings Edge: TIM_SLOTs only. */
    heavens_gate_load_assets();   /* ...and Heavens Gate: five deferred
                                     registrations, the rest TIM_SLOTs. */
    the_tube_load_assets();       /* ...and The Tube: TIM_SLOTs only. */
    destinys_cabin_load_assets(); /* ...and Destinys Cabin: TIM_SLOTs only. */
    stairway_to_heaven_load_assets(); /* ...and Stairway to Heaven: four
                                     registrations + TIM_SLOTs. */
    bird_cage_load_assets();      /* ...and the Bird Cage: ONE registration
                                     (the hay) + TIM_SLOTs. */
    caged_pillars_load_assets();  /* ...and its second arena: ONE (the pillar)
                                     + a TIM_SLOT. */
    anzu_enraged_load_assets();   /* ...and that stage's skin. */
    anzu_sky_load_assets();       /* ...and the third's: ONE (the clouds) */
    anzu_enlightened_load_assets(); /* ...and that stage's skin. */
    credits_load_assets();        /* ...and the end credits': FOUR, in a bank of
                                     their own. */
    anzu_load_assets();           /* ...and its boss's skin: ONE deferred
                                     registration, header only. Its mesh and
                                     clip are ROOM-SCOPED, read on the way
                                     into the cage (see STATE_LOADING). */
    lightning_tablet_load_assets(); /* ...and its tablet: ONE deferred
                                     registration. Its mesh is ROOM-SCOPED,
                                     read into the room arena's tail on
                                     entry (no heap). */
    destiny_tablet_load_assets();   /* ...and Destinys Cabin's tablet, on the
                                     same terms. */
    underworld_sky_load_assets(); /* ...and the chapter's sky: THREE deferred
                                     registrations. Its model is read on entry
                                     to the first room that draws it. */
    loading_screen_pump(&ctx);
    catacombs_entry_load_assets();/* CHAPTER 3: four DEFERRED registrations and
                                     four compile-time headers, and NO CD ACCESS
                                     AT ALL. The names are recorded; the bytes
                                     are read at the one-way door, by
                                     area_bank_sync(), in the same breath as the
                                     mansion's and the garden's ~800 KB being
                                     handed back. See src/area_bank.h. */
    loading_screen_pump(&ctx);
    sconce_load_assets();      /* CHAPTER 3's sconce prop. Its TEXTURE is one
                                  more deferred registration on the same terms
                                  as the four above; its GEOMETRY is a real CD
                                  read here, ~4 KB held for the whole run, and
                                  it is deliberately absent from area_bank.c's
                                  free list because it is one of the few props
                                  the chapter purge has to leave standing. The
                                  mesh is also the prop's collision data - see
                                  src/sconce.h. */
    loading_screen_pump(&ctx);
    oil_dispenser_load_assets();/* CHAPTER 3's oil dispenser, on exactly the
                                  sconce's terms above: a deferred texture
                                  registration, ~2 KB of geometry read here and
                                  held for the run, and out of area_bank.c's
                                  free list so the chapter purge leaves it
                                  standing. Its mesh is its collision data too -
                                  see src/oil_dispenser.h. */
    loading_screen_pump(&ctx);
    incinerator_load_assets(); /* CHAPTER 3's Incinerator, on the same terms
                                  again: a deferred texture registration, ~6 KB
                                  of geometry read here and held for the run,
                                  and out of area_bank.c's free list so the
                                  chapter purge leaves it standing. Its mesh is
                                  its collision data AND its position - the
                                  model is authored in room coordinates, which
                                  is the one thing about it that is not the oil
                                  dispenser's arrangement. See
                                  src/incinerator.h. */
    loading_screen_pump(&ctx);
    crib_load_assets();        /* CHAPTER 3's crib, on the oil dispenser's terms
                                  exactly: a deferred texture registration, ~3.6
                                  KB of geometry read here and held for the run,
                                  and out of area_bank.c's free list so the
                                  chapter purge leaves it standing. Its mesh is
                                  its collision data too - see src/crib.h. */
    loading_screen_pump(&ctx);
    bars_load_assets();        /* CHAPTER 3's bars (The Pit's portcullis), on the
                                  crib's terms: a deferred texture registration
                                  and one sector of geometry held for the run,
                                  measured for collision AND re-centred in RAM
                                  here, because it was exported in The Pit's
                                  world coordinates - see src/bars.h. */
    loading_screen_pump(&ctx);
    gula_tablet_load_assets(); /* CHAPTER 3's Gula Tablet (the Nursery's west
                                  door), on the crib's terms: a deferred texture
                                  registration - GULATBLT.TIM, which the
                                  Nursery's floor tiles draw too - and one
                                  sector of geometry held for the run. Its mesh
                                  is its collision AND its position: exported
                                  in the Nursery's coordinates and drawn there,
                                  the Incinerator's arrangement - see
                                  src/gula_tablet.h. */
    loading_screen_pump(&ctx);
    arm_switch_load_assets();  /* CHAPTER 3's Arm Switch (The Head's east
                                  wall, eight of them), on the Gula Tablet's
                                  terms: a deferred LMSHARM.TIM registration
                                  and one sector of geometry held for the run.
                                  Exported in The Head's coordinates, which
                                  fix X and Y; each is the mesh slid along Z -
                                  see src/arm_switch.h. */
    loading_screen_pump(&ctx);
    cleavers_load_assets();    /* CHAPTER 3's cleaver blades (the Cleaver
                                  Corridor), on the bars' terms: one sector of
                                  geometry held for the run, measured for
                                  collision and re-centred in RAM, its authored
                                  position kept as the placement. No texture of
                                  its own - see src/cleaver.h. */

    asag_arena_load_assets();  /* ASAG'S ARENA: does NOTHING, on purpose. It owns
                                  no texture yet, and when it does they will be
                                  streamed on entry with their tpage/clut
                                  captured from the TIM rather than baked here —
                                  so this stays empty even then. It is called
                                  anyway because a room missing from this list is
                                  the sort of thing that is noticed three
                                  features later. See src/asag_arena.h */
    loading_screen_pump(&ctx);
    rear_gate_load_assets();   /* rear gate texture slots (owns the two retargets,
                                  PLNTHRG and DBLDRRG) */
    loading_screen_pump(&ctx);
    west_corridor_load_assets();/* west corridor texture slots — TIM_SLOT only; it
                                   owns no texture and registers nothing */
    loading_screen_pump(&ctx);
    stables_load_assets();     /* stables textures: the FOUR it owns — the most
                                  of any room — plus four TIM_SLOT lines for the
                                  garden chain's. See src/stables.h on the
                                  garden-west VRAM bank they are the start of */
    loading_screen_pump(&ctx);
    greenhouse_load_assets();  /* greenhouse texture slots — TIM_SLOT only. It
                                  owns FIVE textures, more than any room, but it
                                  registers NOTHING: five come through the
                                  Stables' and the courtyard's uploaders and its
                                  own five are streamed on entry into a scratch
                                  buffer that is freed again. That is not a style
                                  choice — see the table in src/greenhouse.c and
                                  tools/HEAP_BUDGET.txt. Costs no CD access at
                                  all here. */
    loading_screen_pump(&ctx);
    chainlink_doors_load_assets();/* chainlink gate prop geometry + texture header */
    loading_screen_pump(&ctx);
    levers_load_assets();      /* wall lever prop geometry (flat-shaded, no texture) */
    loading_screen_pump(&ctx);
    trick_drawers_load_assets();/* 2F hall chest-of-drawers prop + texture */
    loading_screen_pump(&ctx);
    concrete_props_load_assets();/* concrete block/chair props + shared texture */
    loading_screen_pump(&ctx);
    copper_pot_load_assets();  /* copper pot collectible (texture deferred, key slot) */
    loading_screen_pump(&ctx);
    fatdoors_load_assets();    /* kitchen entryway doors (texture + geometry) */
    loading_screen_pump(&ctx);
    fatdoors_init();
    loading_screen_pump(&ctx);
    vines_load_assets();       /* vine curtains: GEOMETRY ONLY. Their texture
                                  is streamed by the Greenhouse on entry, not
                                  held resident — the prop appears in that
                                  room and nowhere else. See src/vines.c. */
    loading_screen_pump(&ctx);
    vines_init();
    loading_screen_pump(&ctx);
    valve_handles_load_assets();/* valve handle: geometry only too, and not
                                  even that much texture work — it draws with
                                  whichever pipe texture the room it is in
                                  already has up. */
    loading_screen_pump(&ctx);
    valve_handles_init();
    loading_screen_pump(&ctx);
    tentacles_load_assets();   /* tentacle enemy sprites (resident) */
    loading_screen_pump(&ctx);
    tentacles_init();          /* conservatory + attic exit tentacles */
    loading_screen_pump(&ctx);
    door_anim_load_assets();   /* level-transition door panel (texture) */
    loading_screen_pump(&ctx);
    stair_anim_load_assets();  /* conservatory<->2F stair-climb transition (upstairs tex) */
    loading_screen_pump(&ctx);
    collision_init();
    loading_screen_pump(&ctx);
    floor_zones_init();
    loading_screen_pump(&ctx);
    crates_init();
    loading_screen_pump(&ctx);
    dining_tables_init();      /* static kitchen props (loads DINTABLE.SMD) */
    loading_screen_pump(&ctx);
    save_points_init();        /* reusable save-point prop (loads SAVEPT.SMD) */
    loading_screen_pump(&ctx);
    dresser_load_assets();     /* reusable dresser prop: geometry + preload its
                                  streamed texture (uploaded on reception entry) */
    loading_screen_pump(&ctx);
    grinder_load_assets();     /* reusable grinder prop: geometry + its texture,
                                  which owns its VRAM outright and so goes up
                                  here ONCE — there is no per-entry upload */
    loading_screen_pump(&ctx);
    keys_init();
    loading_screen_pump(&ctx);
    sml_meds_init();
    loading_screen_pump(&ctx);
    anzu_tex_load();               /* the six Anzu tiles (LoadImage: startup only) */
    loading_screen_pump(&ctx);
    item_pickups_load_textures();  /* Grave-olver + rounds sprites (LoadImage: startup only) */
    loading_screen_pump(&ctx);
    bullet_hits_load_texture();    /* bullet-impact sprite (resident, all levels) */
    loading_screen_pump(&ctx);
    door_init();
    loading_screen_pump(&ctx);
    demon_dogs_init();
    loading_screen_pump(&ctx);
    zombies_load_textures();   /* LoadImage at startup only (see TEXTURING_NOTES) */
    loading_screen_pump(&ctx);
    zombies_init();            /* capture spawn defaults (none placed yet) */
    loading_screen_pump(&ctx);
    spiders_load_textures();   /* same rule: CD read at startup only. The two body
                                  sprites go through texmgr because the Rafflesia
                                  time-shares their VRAM slots — see below. */
    loading_screen_pump(&ctx);
    spiders_init();
    loading_screen_pump(&ctx);
    crawlers_load_textures(); /* Chapter 3's monster: REGISTERED here (one
                                 128x128 sheet, four frames), uploaded on
                                 entry to a Catacombs room — it takes the
                                 spiders' x320 y128 slot, see below */
    loading_screen_pump(&ctx);
    crawlers_init();
    loading_screen_pump(&ctx);
    lumberers_load_textures(); /* Chapter 3's second monster: REGISTERED here
                                  (one 256x256 sheet, six frames, shipped as two
                                  256x128 halves), uploaded on entry to the TOMB
                                  ALONE — it takes the crawler's two pages and
                                  both its CLUT lines, see below */
    loading_screen_pump(&ctx);
    lumberers_init();
    loading_screen_pump(&ctx);
    nessies_load_textures();  /* CHAPTER 4's monster: REGISTERED here (one
                                 256x256 sheet, six frames, two 256x128 halves
                                 on Adapa's pages), uploaded on entry to
                                 Sharur's Trial - see STATE_LOADING */
    nessies_init();
    ahrimans_load_textures(); /* CHAPTER 4's floating eye: REGISTERED here (one
                                 256x256 sheet, four frames, two 256x128 halves
                                 on the crawler's pages), uploaded on entry to
                                 the rooms ahriman_room_has_sheet() names */
    ahrimans_init();
    golems_load_textures();   /* CHAPTER 4's rock giant: REGISTERED here (one
                                 256x256 sheet, six frames, two 256x128 halves
                                 beside the Ahriman's), uploaded on entry to
                                 the rooms golem_room_has_sheet() names */
    golems_init();
    columns_load_textures();  /* CHAPTER 4's column: REGISTERED here (one
                                 128x128 8bpp sheet, idle + arch), uploaded on
                                 entry to the rooms column_room_has_sheet()
                                 names */
    columns_init();
    loading_screen_pump(&ctx);
    creeps_load_textures();   /* Chapter 3's third monster, and the only one in
                                 the game that is SPAWNED rather than placed —
                                 the Room of Arms' crib pours ten of them out
                                 (src/creep.h). REGISTERED here (one 64x64
                                 frame), uploaded on entry to a room that holds
                                 a crib. Its VRAM page x[960,1024) y[0,64) is
                                 OWNED outright and time-shares with nothing, so
                                 there is no line in the STATE_LOADING block
                                 pairing it against a donor. */
    loading_screen_pump(&ctx);
    creeps_init();
    /* THE LAMASHTU CREEP (src/lms_creep.h): the Creep's copy that Lamashtu
       pours, on a time-share of the Creep's own slot. Registered here, uploaded
       by the Lamashtu Arena's uploader. */
    lms_creeps_load_textures();
    lms_creeps_init();
    loading_screen_pump(&ctx);
    maggots_load_textures();  /* Chapter 3's fourth monster (src/maggot.h).
                                 REGISTERED here, deferred to TEXBANK_CATACOMBS,
                                 uploaded on entry to every Catacombs room by
                                 the STATE_LOADING line beside the lumberer's.
                                 Its page x[672,704) y[320,384) is owned
                                 outright, so nothing has to be put back. */
    maggots_init();
    loading_screen_pump(&ctx);
    adapas_load_textures();   /* the Library / Piano Room mini-boss (src/adapa.h).
                                 REGISTERED here in TEXBANK_MANSION, uploaded on
                                 entry to his two rooms by the STATE_LOADING line
                                 after the lumberer's — over the exit door's
                                 leaves, which that block's restore puts back. */
    adapas_init();
    loading_screen_pump(&ctx);
    rafflesias_load_assets();  /* garden flower sprites: REGISTERED here, uploaded
                                  on entry to the Outside Catacombs (they sit in
                                  the spiders' two VRAM slots; see rafflesia.h) */
    loading_screen_pump(&ctx);
    rafflesias_init();         /* the three Outside Catacombs beds */
    loading_screen_pump(&ctx);
    mushrooms_load_textures(); /* startup CD read only, as above. The four
                                  sprites OWN their VRAM slots (no time-share,
                                  so nothing to re-upload on a transition) —
                                  see mushroom.h */
    loading_screen_pump(&ctx);
    mushrooms_init();
    loading_screen_pump(&ctx);
    living_statues_load_textures(); /* startup CD read only, as above. Both
                                  sprites OWN their VRAM slots in the 96-row
                                  band under the HUD — see living_statue.h */
    loading_screen_pump(&ctx);
    living_statues_init();
    loading_screen_pump(&ctx);
    hadads_load_textures();    /* startup CD read only, as above. All THREE
                                  sprites own their VRAM slots in the same
                                  96-row band under the HUD — see hadad.h */
    loading_screen_pump(&ctx);
    hadads_init();
    loading_screen_pump(&ctx);
    rabisus_load_assets();     /* the boss's SKIN only: one texmgr registration.
                                  The MODEL is room-scoped — loaded and freed by
                                  STATE_LOADING. See src/rabisu.c. */
    loading_screen_pump(&ctx);
    rabisus_init();            /* array starts empty; world_enter places it */
    loading_screen_pump(&ctx);
    weapons_init();
    loading_screen_pump(&ctx);
    sound_init();
    loading_screen_pump(&ctx);
    cdaudio_init();
    loading_screen_pump(&ctx);

    /* THE STARTUP BLOCK IS DONE — tell the splash so. If the logo is still up
       it releases its hold and fades to black at 60fps with nothing competing
       for the CPU; if it already timed out and handed over to the red screen
       partway through the block, this returns immediately. Either way the
       screen is black or red when it does, and the title takes over. */
    splash_finish(&ctx);

    /* The title screen is about to take the television over, so the pump goes
       quiet until the next real load. */
    loading_screen_up = 0;

    FntLoad(960, 0);
    gameover_fnt = FntOpen(40,  104, 240, 32, 0, 128);

    /* >>> A FULL TEXTURE MANAGER STOPS THE GAME HERE, ON PURPOSE. <<< A
       registration past TEXMGR_MAX returns -1 and its texture is then wrong in
       every room that draws it, with no other symptom. Every registration is in
       the startup block above, so this is the one place the count is final.
       tools/check_texmgr_cap.py should have failed the build first; this is the
       backstop for a call its scan cannot see. Raise TEXMGR_MAX in
       src/texmgr.c. */
    if (texmgr_refused()) {
        char msg[96];
        sprintf(msg, "TEXMGR_MAX EXCEEDED\n\n%d OF %d REGISTERED\n%d REFUSED\n\n"
                     "RAISE TEXMGR_MAX IN\nSRC/TEXMGR.C",
                texmgr_registered(), texmgr_capacity(), texmgr_refused());
        render_set_clear_colour(&ctx, 120, 0, 0);
        for (;;) {
            ctx.next_packet = FntSort(&ctx.buffers[ctx.active_buffer].ot[1],
                                      ctx.next_packet, 40, 80, msg);
            flip_buffers(&ctx);
        }
    }

    /* menu_init and title_init open their own font streams, so call them
       after FntLoad above. */
    hud_load_texture();        /* resident in VRAM for every room; startup-only */
    menu_init();
    title_init();
    title_load_logo();   /* LAST: it borrows VRAM the loads above may write to */

    /* The title's piano, ONCE (see the return-to-title hook at the foot of the
       loop for the other way in). This is the cold-boot path, and it is a
       separate call because that hook is keyed on a state CHANGE into the title
       and prev_state starts out as STATE_TITLE already — so nothing there ever
       fires on the first screen the player sees. The drive is idle by now: every
       startup read is above this line, and the title itself reads nothing. */
    cdaudio_play(CDAUDIO_TITLE_TRACK, 0);

    GameState prev_state = STATE_TITLE;

    for (;;) {
        /* Look mode (hold Circle) only belongs to free roam, where game_state is
           the area itself. Every other state either takes the camera or freezes
           the game on a frame where Circle may still be down — title, loading,
           the door/stair transitions, the save flow — and none of them run
           update_camera to unwind the offset themselves, so drop it here.
           STATE_MENU is exempt: update_camera still runs and cancels it there. */
        if (game_state != current_area && game_state != STATE_MENU)
            camera_look_cancel();

        if (game_state == STATE_TITLE) {
            update_title();
            /* update_title may have routed us OUT of the title on this very
               frame — a Load Game, or a debug level-select jump. Both are about
               to block for seconds building the saved room, either in the
               STATE_LOADING branch on the next frame or in the frontend hook at
               the bottom of THIS one, and neither of them flips until it has
               finished. This is therefore the last chance to put anything on
               screen before the wait, so the title's own draw is REPLACED by the
               loading screen rather than followed by it — otherwise the player
               sits looking at a title with its menu already gone (which is
               exactly what they were).
               New Game is deliberately not included: it goes to STATE_INTRO,
               which opens on a white flash and reads nothing off the disc. */
            /* ...and if it did route us out, CUT THE MUSIC HERE. One test
               covers every exit — New Game, a memory-card Load, a debug level
               jump — because all three do the same thing: set game_state and
               return. It has to be on THIS line rather than in the destination
               state, because what comes next on two of those three paths is
               seconds of blocking disc reads, and CD-DA streaming over a CdRead
               hangs the drive. (Only New Game would otherwise be covered, and
               only incidentally, by intro_end's own stop.) */
            if (game_state != STATE_TITLE) cdaudio_stop();

            if (title_fmv) {
                static const char *const film[] = {
                    "\\FMV\\BADEND.STR;1", "\\FMV\\INTRO.STR;1", "\\FMV\\TEST.STR;1"
                };
                fmv_play(&ctx, film[title_fmv - 1], title_fmv == 1);
                title_fmv = 0;
                title_input_arm();
                cdaudio_play(CDAUDIO_TITLE_TRACK, 0);
            }

            if (game_state == STATE_TITLE)
                draw_title(&ctx);
            else if (game_state == STATE_LOADING ||
                     game_state == STATE_DELIVERY_AREA)
                show_loading_screen_now(&ctx);
        } else if (game_state == STATE_INTRO) {
            /* Opening sequence (src/intro.c): the title's flash, voice and fade,
               and then the opening video. No room is loaded yet, so the heap has
               room for it, and the video leaves the drive idle for the hook
               below, which reads the Delivery Area's mesh at once. */
            intro_update();
            intro_draw(&ctx);
            if (intro_finished()) {
                if (!intro_skipped()) fmv_play(&ctx, "\\FMV\\INTRO.STR;1", 0);
                handle_menu_open_arm();   /* Start may still be down from a skip */
                game_state = STATE_DELIVERY_AREA;
            }
        } else if (game_state == STATE_CREDITS) {
            /* THE END CREDITS (src/credits.h), out of the fade below. */
            credits_update();
            credits_draw(&ctx);
            if (credits_finished()) {
                reset_game(&ctx);
                game_state = STATE_TITLE;
            }
        } else if (game_state == STATE_MENU) {
            /* The area keeps running in the background (enemies move, gravity
               applies); update_camera and weapon input self-disable while in
               STATE_MENU, so the player is effectively frozen. */
            if (game_over) {
                game_state = current_area; /* death closes menu, shows game over */
            } else {
                update_current_area(current_area);
                draw_current_area(&ctx, current_area);
                draw_player_systems(&ctx);   /* no HUD: the menu is open */
                menu_update();
                menu_draw(&ctx);
            }
        } else if (game_state == STATE_ANZU_GATE_MENU) {
            /* THE ANZU GATE'S PROMPT (src/anzu_gate_menu.h), over the frozen
               Stairway to Heaven - the save menu's arrangement: the room is
               drawn, not updated. NO returns to the room with its triggers
               re-armed (the answering Circle must not re-open this, or press
               the save point); YES is the anzu gate: DOOR_PANEL_ANZU, then
               STATE_LOADING into the Bird Cage. */
            if (game_over) {
                game_state = current_area;
            } else {
                draw_current_area(&ctx, current_area);
                draw_player_systems(&ctx);   /* no HUD: the prompt is a menu */
                int agm = anzu_gate_menu_update();
                anzu_gate_menu_draw(&ctx);
                if (agm == ANZU_GATE_MENU_NO) {
                    stairway_to_heaven_doors_arm();
                    save_point_arm();
                    game_state = current_area;
                } else if (agm == ANZU_GATE_MENU_YES) {
                    pending_area = STATE_BIRD_CAGE;
                    door_anim_start(DOOR_PANEL_ANZU);
                    game_state   = STATE_DOOR_ANIM;
                    cdaudio_stop();
                }
            }
        } else if (game_state == STATE_SAVE_MENU) {
            if (game_over) {
                game_state = current_area;   /* death cancels the save flow */
            } else {
                /* Frozen room backdrop (drawn, not updated: player, gravity and
                   enemies all hold still during the save flow) + the menu on top.
                   save_menu_update() defers the blocking card write by one frame
                   so the "SAVING" screen is already on-screen when it runs. */
                draw_current_area(&ctx, current_area);
                draw_player_systems(&ctx);   /* no HUD: the save flow is a menu */
                save_menu_update();
                save_menu_draw(&ctx);
            }
        } else if (game_state == STATE_LOADING) {
            /* Switch areas. This is where the incoming room is actually BUILT:
               its geometry is read off the disc, its textures are pushed into
               VRAM, and its sound bank is swapped in. The door animation has
               already faded to black and has five seconds of runway behind it,
               so a few hundred milliseconds of blocking CD access here is
               invisible — which is the whole reason the geometry is allowed to
               live on the disc instead of in RAM.

               Everything here runs on EVERY path into a room: a door, a stair
               climb, a title-screen Load Game, a debug level-select jump. Keying
               any of it off a door trigger instead would leave the other paths
               entering a room that was never built. */


            /* Idle the GPU first so the previous frame's async DrawOTagEnv is
               finished, then do the loads while quiescent (no draw is kicked
               until flip_buffers at the loop bottom). */
            DrawSync(0);

            /* RELEASE THE OUTGOING BOSS'S MODEL FIRST, BEFORE ANYTHING ELSE
               ALLOCATES — AND "ANYTHING ELSE" INCLUDES THE GEOMETRY STEP THAT
               USED TO RUN AHEAD OF IT.

               >>> THIS PAIR USED TO SIT BELOW load_area_geometry(), AND IT
               CRASHED THE GAME THE DAY ASAG'S ARENA GREW AN EXIT. <<< The
               comment here always said "FIRST, BEFORE ANYTHING ELSE ALLOCATES"
               and the code did not do it. load_area_geometry() reads the
               incoming room's MESH into the shared BSS arena, which costs no
               heap — but it ALSO loads that room's per-room PROPS, and those are
               mallocs. The Outside Catacombs' are the two catacomb door leaves.

               For every transition that existed before, the outgoing boss was
               either already absent or the incoming room's props were small
               enough that a stale model on the heap did not matter. Asag's arena
               had NO EXIT AT ALL until the ending was built, so "leave a room
               with 92 KB of boss still resident and then allocate" had never
               once been executed. The first time it was:

                   LOADSTEP 0 enter
                   Attempted unaligned JR to 0x0476003a from 0x800945dc
                   -> VSync

               which is tools/DIAGNOSING_A_BOOT_CRASH.txt section 2 exactly: the
               top of the heap IS the stack, malloc does not know it, and CdRead
               DMA'd a door leaf through a saved return address. In the arena the
               clips reach 0x801da63c against an $sp of 0x801dbd40 — 5,892 bytes
               for two 2,048-byte reads and their headers, and it does not fit.

               Freeing here costs nothing and makes the comment true: the boss is
               gone before the geometry, before the sound bank swap and before the
               texture stream. See the block below sound_bank_select for the load
               half and for why the two are split apart rather than written as
               one if/else. */
            /* ALWAYS, even into the same room again (a debug jump): the pointers are
               in the boss's overlay, which load_area_geometry() is about to read
               over, and what they point at would never be freed (overlay.h). */
            rabisus_free_model();
            asags_free_model();
            lamashtus_free_model();
            anzus_free_model();
            anzu_enraged_free_model();
            anzu_enlightened_free_model();
            loading_screen_pump(&ctx);

            /* THE CHAPTER BOUNDARY, and it goes HERE for the reason the boss
               frees do: it is the biggest free and the biggest read in this
               whole function, and everything below it allocates.

               Walking into the Catacombs hands back the mansion's and the
               garden's ~800 KB of texture RAM and prop models and reads
               Chapter 3's own art in its place; coming back the other way — a
               title-screen Load Game or a debug level-select jump into a
               Chapter 1 or 2 room after a session that reached Chapter 3 —
               does the mirror. Both are no-ops on every other transition in
               the game, which is the overwhelming majority of them, and the
               function decides that for itself. See src/area_bank.h.

               >>> BEFORE load_area_geometry, NOT AFTER. <<< That call reads the
               incoming room's mesh into the BSS arena (no heap) but ALSO
               mallocs that room's per-room props, and this is a transition
               where 800 KB is about to change hands. Freeing first makes the
               peak the larger of the two sets rather than their sum — the same
               argument, and the same crash, as the boss frees above.

               >>> AND BEFORE sound_bank_select, whose EMERGE read is the
               largest single malloc in the program. <<< Same reason again. */
            area_bank_sync(pending_area);
            loading_screen_pump(&ctx);

            /* Geometry: read the incoming room's mesh into the shared arena,
               evicting the one the player just left, and load that room's own
               props. room_arena_load brackets its own CdRead with
               cdaudio_suspend/resume — a data read issued while CD-DA streams
               hangs the drive (tools/TEXTURE_STREAMING_DEBUG.txt). */
            load_area_geometry(pending_area);
            loading_screen_pump(&ctx);

            /* Per-room SOUND streaming, and the one thing here that DOES touch
               the drive. The Rabisu's reveal clips are too big to keep in SPU
               RAM alongside the monster effects, so the sets timeshare one
               region (see sound.h). Three-way now:

                 GARDEN COURTYARD  -> BOSS.   The fight needs EMERGE/DMNSPEAK,
                                     and they leave too little spare for the
                                     flower's four, so no rafflesia can sound
                                     in that room. It is the one exception.
                 FOUNTAIN SQUARE   -> GARDEN. Both of these used to be on the
                 OUTSIDE CATACOMBS    boss bank purely to reach SFX_GATE, which
                                      cost them every monster sound in the game
                                      — Fountain Square was seeded empty for
                                      exactly that reason. The garden bank
                                      carries its own copy of the gate, so they
                                      get monster sounds back.
                 EVERYTHING ELSE   -> HOUSE. Including the Garden Stairs, kept
                                     there deliberately so house monsters stay
                                     placeable on it.

               sound_bank_select suspends
               CD-DA around its own reads and returns immediately when the right
               bank is already in, so this is safe to run unconditionally on
               every transition — including a title-screen load or a debug
               level-select jump, both of which arrive through here. Keyed on
               pending_area rather than on a door trigger for exactly that
               reason: every path into a room passes this line. */
            sound_bank_select(
                (pending_area == STATE_GARDEN_COURTYARD) ? SND_BANK_BOSS :
                (pending_area == STATE_FOUNTAIN_SQUARE ||
                 pending_area == STATE_OUTSIDE_CATACOMBS ||
                 pending_area == STATE_MAZE_ONE ||
                 pending_area == STATE_MAZE_TWO ||
                 pending_area == STATE_KEYSTONE_MAZE ||
                 pending_area == STATE_CHAIN_ROOM ||
                 pending_area == STATE_THE_HATCH ||
                 pending_area == STATE_REAR_GATE ||
                 pending_area == STATE_STABLES ||
                 pending_area == STATE_GREENHOUSE) ? SND_BANK_GARDEN :
                /* ASAG'S ARENA -> its OWN bank, and that bank is EMPTY. The room
                   is reached only by the one-way drop down The Hatch's shaft, so
                   no monster in the game can be heard down there and nothing has
                   to be carried in. Everything the PLAYER makes a noise with —
                   the axe, the gun, the footsteps, the hurt and the death, the
                   menu blips — is RESIDENT and unaffected by which bank is in.
                   The whole 232 KB region is the fight's. See src/sound.h. */
                (pending_area == STATE_ASAG_ARENA) ? SND_BANK_ASAG :
                /* THE CATACOMBS -> their OWN bank, and that bank is EMPTY, for
                   a stronger version of the arena's reason. The mouth is a
                   ONE-WAY door: no monster in Chapters 1 or 2 can be heard down
                   there because none of them can be PLACED down there, and
                   everything the player makes a noise with is SND_RESIDENT. So
                   the whole 232 KB region is Chapter 3's. See src/sound.h.

                   >>> AND THIS LINE IS ONLY HALF OF WHAT HAPPENS AT THIS DOOR.
                   <<< area_bank_sync(), a few lines above, hands back the
                   mansion's and the garden's texture RAM at the same
                   transition. The two are deliberately separate calls because
                   they need different places in this function's ordering. */
                /* ...EXCEPT THE KENNELS, which has a bank of its own: Gula's
                   howl and her spirit's woosh did not fit in the chapter's,
                   so everything the room plays was copied into one made for
                   it (SND_BANK_KENNELS in src/sound.h). Before the chapter
                   test, which it would otherwise match. */
                (pending_area == STATE_KENNELS) ? SND_BANK_KENNELS :
                /* ...AND THE LAMASHTU ARENA, the same move for the same reason:
                   her three clips and the Creep's cry did not fit the chapter's
                   bank (SND_BANK_LAMASHTU in src/sound.h). */
                (pending_area == STATE_LAMASHTU_ARENA) ? SND_BANK_LAMASHTU :
                /* ...AND THE SEAL, a bank of its own: the emerge it plays as
                   its lines light did not fit hers (SND_BANK_SEAL). */
                (pending_area == STATE_SEAL) ? SND_BANK_SEAL :
                /* ...AND DESCENT TO HELL KEEPS IT. The room plays nothing, and
                   the Seal is the only way in, so naming the bank already
                   loaded makes this transition read no sound at all. */
                (pending_area == STATE_DESCENT_TO_HELL) ? SND_BANK_SEAL :
                /* ...AND THE REST OF CHAPTER 4 -> its OWN bank, EMPTY for the
                   Catacombs' reason: the way in is one-way, and everything the
                   player makes a noise with is resident (SND_BANK_UNDERWORLD).
                   Read under the Descent's white. */
                /* ...EXCEPT HERO'S PLINTH, split off the chapter's so it (and
                   the room behind Destiny's Door) can have sounds of their own:
                   SND_BANK_PLINTH in src/sound.h. Before the chapter test,
                   which it would otherwise match. */
                (pending_area == STATE_HEROS_PLINTH ||
                 pending_area == STATE_CHAMBER_OF_DESTINY) ? SND_BANK_PLINTH :
                /* ...AND THE BIRD CAGE, the Anzu's arena: a bank of its own,
                   EMPTY to begin with on Asag's argument - one way in, and
                   every global sound (weapons, menus, steps) resident.
                   SND_BANK_ANZU in src/sound.h. Before the chapter test,
                   which it would otherwise match. */
                (pending_area == STATE_BIRD_CAGE ||
                 pending_area == STATE_CAGED_PILLARS) ? SND_BANK_ANZU :
                (pending_area == STATE_ANZU_SKY) ? SND_BANK_ANZU_SKY :
                area_is_underworld(pending_area) ? SND_BANK_UNDERWORLD :
                area_is_catacombs(pending_area) ? SND_BANK_CATACOMBS :
                SND_BANK_HOUSE);

            /* LOAD THE INCOMING BOSS'S MODEL — AND IT GOES *AFTER* THE BANK
               SWAP, WHICH IS NOT A STYLE CHOICE. IT IS THE FIX FOR A CRASH.
               =====================================================================
               RABISU.SMD + RBSIDLE.PVA are 104,448 bytes, held only while the
               player is in the Garden Courtyard. They used to be read at startup
               and never freed, which cost that much permanently for a boss that
               exists in one room — the largest avoidable item in
               tools/HEAP_BUDGET.txt, and what was blocking a second boss from
               having a model at all.

               >>> THE GARDEN COURTYARD IS THE TIGHTEST MOMENT IN THE GAME. <<<
               It is the only transition that loads SND_BANK_BOSS, and that bank
               contains EMERGE — 70,208 bytes, which load_vag_at mallocs whole
               (71,680 rounded to sectors). That is the single largest transient
               allocation anywhere in this program.

               Load the model BEFORE the bank swap and both are live at once:
               104,448 + 71,680 = 176,128 bytes on top of everything permanent.
               That is what the ORIGINAL startup-resident code also cost here,
               and it was already close enough to the edge that adding Asag's
               arena (12,316 bytes of permanent RAM) tipped it over. The failure
               is the one tools/DIAGNOSING_A_BOOT_CRASH.txt section 2 describes:
               the heap top IS the stack, malloc succeeds on memory the stack is
               using, and the next CdRead DMAs through a saved return address —

                   Attempted unaligned JR to 0xe00628e5 from 0x8008b6a0
                   First chance exception: LoadAddressError from 0x8008b6a0

               0x8008b6a0 is inside CdReadSync, exactly as that document says it
               will be. The function named is never the culprit.

               Ordered THIS way, the bank's 71,680 has been allocated, DMA'd to
               SPU RAM and freed before the model is asked for, so the peak here
               is 104,448 — SEVENTY KILOBYTES BELOW what the shipped code used to
               reach at this door.

               >>> AND THAT IS WHY THE FREE IS SPLIT OFF ABOVE. <<< Leaving the
               courtyard has the mirror problem: the outgoing 104 KB must be gone
               before the incoming room's bank is read, or the two overlap on the
               way out instead of on the way in. One if/else in a single place
               cannot do both. Free first, load last.

               Keyed on pending_area like sound_bank_select, so every path in —
               door, drop, title-screen Load Game, debug level-select jump — is
               covered by one line. Idempotent: re-entering does not re-read.
               rabisus_load_model brackets its own CdRead with
               cdaudio_suspend/resume.

               >>> ASAG'S ARENA GETS ITS OWN LINE HERE when the boss exists, and
               it goes in THIS block, not in a startup init, and not above the
               bank swap. Its bank is empty today, so its peak is its model
               alone — but that is a property of the bank being empty, and the
               moment the fight has clips it stops being true. See
               tools/ADDING_THE_ASAG_FIGHT.txt PART 6. <<< */
            if (pending_area == STATE_GARDEN_COURTYARD) rabisus_load_model();
            loading_screen_pump(&ctx);
            /* >>> ASAG'S MODEL IS NOT LOADED HERE. IT IS LOADED AFTER ITS
               TEXTURE STREAM, further down. <<< The FREE half is still above
               the bank swap with the Rabisu's, exactly as PART 6 requires -
               only the LOAD half moved, and it moved to shrink the peak.

               asag_arena_upload_textures() takes a 20 KB scratch buffer and
               frees it again. Loading the model first means those 20 KB are
               taken while 119 KB of meshes and clips are already held, so the
               transition peaks at the sum. Loading it after means the scratch
               has been freed before the big read starts and the peak is the
               larger of the two, not the total.

               THAT MATTERS BECAUSE THE REAL BUDGET IS 171 KB, NOT 371.
               tools/heap_budget.py used to count the top 145 KB of RAM as heap
               when it is main()'s RenderContext sitting on the stack; sized
               against that phantom figure, this room crashed inside CdReadSync
               with $sp INSIDE the buffer being read. See the head of that
               script. */

            /* Upload reception's unique textures into VRAM from their resident RAM
               copies. Pure LoadImage, no CD access (the bytes were preloaded at
               startup), so no CD-DA suspend is needed and the drive never hangs. */
            if (pending_area == STATE_RECEPTION) {
                reception_upload_textures();
                dresser_upload_texture();   /* dresser prop texture -> kchn_wl slot */
            } else if (pending_area == STATE_PIANO_ROOM) {
                piano_room_upload_textures();   /* prpl_wlppr -> stove slot,
                                                   props -> stn_stl/kchn_tile */
                /* The six Anzu tiles, off the CD into a scratch buffer that is
                   freed again — this room is the only place they are drawn (the
                   puzzle and the Tablets prop's face, both gated to it). It is
                   what makes their three half-page columns (x480, x608, x736 at
                   y0..128) borrowable, and it is what puts them back after the
                   Catacombs' sconce has stomped anzu1/anzu4 — see the note above
                   anzu_tex_stream(). Unlike the calls above this one touches the
                   drive, so it brackets its own cdaudio_suspend/resume. */
                anzu_tex_stream();
            } else if (pending_area == STATE_CONSERVATORY) {
                conservatory_upload_textures(); /* 6 streamed slots (see module) */
                demon_dogs_upload_texture();    /* its three dogs' sheet: a CD
                                                   read, bracketed itself */
            } else if (pending_area == STATE_2F_HALL) {
                hall_2f_upload_textures();       /* 4 streamed slots (see module) */
            } else if (pending_area == STATE_MASTER_BEDROOM) {
                master_bedroom_upload_textures();/* red_crpt + bed + dresser */
            } else if (pending_area == STATE_EAST_HALL) {
                east_hall_upload_textures();     /* cncrte + dresser */
            } else if (pending_area == STATE_LIBRARY) {
                library_upload_textures();       /* cncrte + prpl_wlppr + bookshelf */
            } else if (pending_area == STATE_LIBRARY_DESTROYED) {
                library_destroyed_upload_textures();/* the same three, same slots */
            } else if (pending_area == STATE_EAST_STAIRWELL) {
                east_stairwell_upload_textures();/* upstairs + chnlnk + cncrte */
            } else if (pending_area == STATE_ATTIC_STAIRWELL) {
                attic_stairwell_upload_textures();/* trck_clue + cncrte + upstairs
                                                     + strs + con_tile */
            } else if (pending_area == STATE_ATTIC_EXIT) {
                attic_exit_upload_textures();    /* xt_dr_lckd + chnlnk */
            } else if (pending_area == STATE_GARDEN_STAIRS) {
                garden_stairs_upload_textures(); /* xt_dr_cg + xt_dr_outr
                                                    + brick_wall + chnlnk */
            } else if (pending_area == STATE_GARDEN_COURTYARD) {
                garden_courtyard_upload_textures(); /* the same slot set — it
                                                       delegates to the above */
            } else if (pending_area == STATE_FOUNTAIN_SQUARE) {
                fountain_square_upload_textures();  /* ditto, plus fountain +
                                                       drain over brick_wall
                                                       and xt_dr_cg */
            } else if (pending_area == STATE_OUTSIDE_CATACOMBS) {
                outside_catacombs_upload_textures();/* ditto, plus con_tile and
                                                       the tablet + flower bed
                                                       over xt_dr_cg,
                                                       brick_wall and chnlnk */
            } else if (pending_area == STATE_MAZE_ONE) {
                maze_one_upload_textures();         /* ditto, plus the drain and
                                                       flower bed through their
                                                       owners' NARROW uploads,
                                                       and its own pipe over
                                                       brick_wall and chain over
                                                       gravel_gs */
            } else if (pending_area == STATE_MAZE_TWO) {
                maze_two_upload_textures();         /* ditto, plus the flower bed
                                                       and Maze One's pipe through
                                                       NARROW uploads, and its own
                                                       plinth over xt_dr_cg */
            } else if (pending_area == STATE_KEYSTONE_MAZE) {
                keystone_maze_upload_textures();    /* the courtyard's four, plus
                                                       Maze Two's plinth through a
                                                       NARROW upload, and its own
                                                       plinth_diamond over
                                                       brick_wall */
            } else if (pending_area == STATE_CHAIN_ROOM) {
                chain_room_upload_textures();       /* the courtyard's four plus
                                                       brick_wall, then its own
                                                       retargeted pipe and chain
                                                       over chnlnk and xt_dr_cg */
            } else if (pending_area == STATE_THE_HATCH) {
                the_hatch_upload_textures();        /* the courtyard's four plus
                                                       brick_wall, Maze Two's
                                                       plinth and Maze One's
                                                       chain through NARROW
                                                       uploads, then its own
                                                       STREAMED hatch over
                                                       chnlnk */
            } else if (pending_area == STATE_REAR_GATE) {
                rear_gate_upload_textures();        /* ditto, plus the drain
                                                       through Fountain Square's
                                                       NARROW upload, and its own
                                                       retargeted plinth and
                                                       double door over chnlnk
                                                       and frnt_dr */
            } else if (pending_area == STATE_STABLES) {
                stables_upload_textures();          /* the courtyard's four, then
                                                       the FOUR this room owns —
                                                       the garden-west VRAM
                                                       bank's first occupants.
                                                       Three of the four land on
                                                       pages the courtyard's
                                                       uploader has just stamped
                                                       (x640, x704, x832), so the
                                                       order inside that function
                                                       is load-bearing; see
                                                       stables_upload_textures */
            } else if (pending_area == STATE_GREENHOUSE) {
                greenhouse_upload_textures();       /* the Stables' whole set
                                                       (which itself runs the
                                                       courtyard's), then this
                                                       room's own FIVE — and
                                                       those are STREAMED OFF
                                                       THE CD here, not uploaded
                                                       from RAM, the only room
                                                       that does so. It brackets
                                                       its own read with
                                                       cdaudio_suspend/resume,
                                                       like room_arena_load
                                                       above. Three of the five
                                                       land on pages the Stables
                                                       has just stamped (x384 y0,
                                                       x512 y0, x704 y0),
                                                       palettes included, so the
                                                       order inside that function
                                                       is load-bearing. */
            } else if (pending_area == STATE_CATACOMBS_ENTRY) {
                /* CATACOMBS ENTRY. Like Asag's arena it BORROWS NOTHING and
                   RESTORES NOTHING, and for a stronger version of the same
                   reason — that room is a one-way pocket, this is a one-way
                   CHAPTER. But unlike the arena it does not stream: its four
                   textures are texmgr entries that area_bank_sync() has already
                   read into RAM a few lines above, so this is a pure LoadImage
                   with the drive idle.

                   IF area_bank_sync HAS NOT RUN, THIS UPLOADS NOTHING — quietly.
                   texmgr_upload() on an unloaded entry is a no-op by design, so
                   the failure mode is the previous room's art in these pages
                   rather than a crash. That is why the ordering above is
                   written down rather than left to chance. */
                catacombs_entry_upload_textures();
            } else if (pending_area == STATE_UP_DOWN_MAZE) {
                /* THE UP DOWN MAZE. Two pages, and it owns neither: this is the
                   Catacombs Entry's cobblestone and its inner door, put back up
                   through that room's two NARROW uploaders. The full uploader
                   would also stamp the lamashtu tablet, the loculus, the sconce
                   and the oil dispenser, none of which this room draws.

                   Same guarantee and same failure mode as the branch above: the
                   entries are already in RAM because area_bank_sync() read them
                   a few lines up, so this is a pure LoadImage with the drive
                   idle - and if that call has not run, this uploads nothing,
                   quietly, leaving the previous room's art in these pages. */
                up_down_maze_upload_textures();
            } else if (pending_area == STATE_INCINERATOR_ROOM) {
                /* THE INCINERATOR ROOM. The same two pages and the same two
                   narrow uploaders as the branch above, for the same reason: it
                   owns neither texture, and the Catacombs Entry's FULL uploader
                   would also stamp the lamashtu tablet, the loculus, the sconce
                   and the oil dispenser, none of which this room draws.

                   Same guarantee and same failure mode too: the entries are
                   already in RAM because area_bank_sync() read them a few lines
                   up, so this is a pure LoadImage with the drive idle - and if
                   that call has not run, this uploads nothing, quietly, leaving
                   the previous room's art in these pages. */
                incinerator_room_upload_textures();
            } else if (pending_area == STATE_ROOM_OF_ARMS) {
                /* THE ROOM OF ARMS. Two of the Catacombs Entry's narrow
                   uploaders - cobble and the inner door, NOT the loculus, which
                   this room does not draw - and then its OWN page, x640 y0.
                   That third one is the first upload in this chapter that is
                   not somebody else's art being put back.

                   NO ORDERING RULE between the three: nothing else in the
                   chapter touches x640 y0, and the two borrowed pages are the
                   ones every Chapter 3 room stamps on entry anyway.

                   Same guarantee and same failure mode as the branches above:
                   the entries are already in RAM because area_bank_sync() read
                   them a few lines up, so this is a pure LoadImage with the
                   drive idle - and if that call has not run, this uploads
                   nothing, quietly, leaving the previous room's art in these
                   pages. For the arms that would be whatever last held x640 y0,
                   which outside this chapter is a hatch lid or a pile of
                   gravel. */
                room_of_arms_upload_textures();
            } else if (pending_area == STATE_THE_PIT) {
                /* THE PIT. The two pages the Room of Arms' branch stamps, plus
                   this room's OWN - RUSTY.TIM on x704 y0, the last whole mesh-art
                   page in the Catacombs bank. Same two narrow uploaders and the
                   same reason for using them rather than the Catacombs Entry's
                   full one, which would also stamp the lamashtu tablet, the
                   loculus, the sconce and the oil dispenser, none of which this
                   room draws.

                   Same guarantee and same failure mode as the branches around it:
                   the entries are already in RAM because area_bank_sync() read
                   them a few lines up, so this is a pure LoadImage with the drive
                   idle - and if that call has not run, this uploads nothing,
                   quietly, leaving the previous room's art in these pages. For the
                   ironwork that would be whatever last held x704 y0, which outside
                   this chapter is a stretch of rusty FENCE, a stairwell wall or a
                   pile of gravel - close enough to be mistaken for a UV bug, which
                   is what py tools/check_tex_banks.py is for. */
                the_pit_upload_textures();
            } else if (pending_area == STATE_NORTH_CHAMBER) {
                /* THE NORTH CHAMBER. The Pit's borrowed pages (cobble, inner
                   door, bars) plus its OWN - LADDER.TIM on x704 y256, the
                   INCINERATOR's page and palette, which the Incinerator Room's
                   branch puts back on the way in there. Same guarantee and
                   same silent failure mode as the branches around it. */
                north_chamber_upload_textures();
            } else if (pending_area == STATE_ROOM_OF_HEADS) {
                /* THE ROOM OF HEADS. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders, plus its OWN - HEADS.TIM on
                   x640 y0, the ROOM OF ARMS' page and palette, which that room's
                   branch puts back on the way in there. Same guarantee and same
                   silent failure mode as the branches around it. */
                room_of_heads_upload_textures();
            } else if (pending_area == STATE_CLEAVER_CORRIDOR) {
                /* THE CLEAVER CORRIDOR. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders, and the LADDER through the
                   North Chamber's - x704 y256, the incinerator's page, which the
                   Incinerator Room's branch puts back on the way in there. It
                   owns nothing. Same guarantee and same silent failure mode as
                   the branches around it. */
                cleaver_corridor_upload_textures();
            } else if (pending_area == STATE_CRUCIFIX_CORRIDOR) {
                /* THE CRUCIFIX CORRIDOR. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders, and the SCONCE's page
                   through its own module's. It owns nothing. Same guarantee and
                   same silent failure mode as the branches around it. */
                crucifix_corridor_upload_textures();
            } else if (pending_area == STATE_SLIDING_BARS_ROOM) {
                /* THE SLIDING BARS ROOM. Cobble, the inner door and the loculus
                   through the Catacombs Entry's narrow uploaders, the
                   incinerator panel and the bars through their own modules'. It
                   owns nothing. Same guarantee and same silent failure mode as
                   the branches around it. */
                sliding_bars_room_upload_textures();
            } else if (pending_area == STATE_ROOM_OF_LEGS) {
                /* THE ROOM OF LEGS. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders, plus its OWN - LEGS.TIM on
                   x640 y0, the ROOM OF ARMS' page and palette (the heads' too),
                   which each of those rooms' branches puts back on the way in
                   there. Same guarantee and same silent failure mode as the
                   branches around it. */
                room_of_legs_upload_textures();
            } else if (pending_area == STATE_MEAT_PLANT) {
                /* THE MEAT PLANT. Owns nothing: rusty through The Pit's narrow
                   uploader (x704 y0), the legs through the Room of Legs' (x640
                   y0, the arms' page and palette) and the inner door through the
                   Catacombs Entry's. Same guarantee and same silent failure mode
                   as the branches around it. */
                meat_plant_upload_textures();
            } else if (pending_area == STATE_ROOM_OF_BONES) {
                /* THE ROOM OF BONES. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders, plus its OWN - BONES.TIM
                   on x640 y0, the ROOM OF ARMS' page and palette (the heads' and
                   the legs' too), which each of those rooms' branches puts back
                   on the way in there. Same guarantee and same silent failure
                   mode as the branches around it. */
                room_of_bones_upload_textures();
            } else if (pending_area == STATE_CLEAVER_L) {
                /* CLEAVER L. Cobble and the inner door through the Catacombs
                   Entry's narrow uploaders, and The Pit's rusty for the blades,
                   the Cleaver Corridor's three pages. It owns nothing. Same
                   guarantee and same silent failure mode as the branches around
                   it. */
                cleaver_l_upload_textures();
            } else if (pending_area == STATE_ZIG_ZAG_TOMB) {
                /* THE ZIG ZAG TOMB. Cobble, the inner door and the loculus
                   through the Catacombs Entry's narrow uploaders, and the bars
                   through their own module's - the Sliding Bars Room's set less
                   its panel. It owns nothing. Same guarantee and same silent
                   failure mode as the branches around it. */
                zig_zag_tomb_upload_textures();
            } else if (pending_area == STATE_H_CORRIDOR) {
                /* THE H CORRIDOR. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders, and the ladder through
                   the North Chamber's - the Cleaver Corridor's three pages. It
                   owns nothing. Same guarantee and same silent failure mode as
                   the branches around it. */
                h_corridor_upload_textures();
            } else if (pending_area == STATE_ROOM_OF_TORSOS) {
                /* THE ROOM OF TORSOS. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders, plus its OWN - TORSOS.TIM
                   on x640 y0, the ROOM OF ARMS' page and palette (the heads',
                   legs' and bones' too), which each of those rooms' branches
                   puts back on the way in there - and the crib's and the
                   Creep's. Same guarantee and same silent failure mode as the
                   branches around it. */
                room_of_torsos_upload_textures();
            } else if (pending_area == STATE_THE_SHELF) {
                /* THE SHELF. Cobble and the inner door through the Catacombs
                   Entry's narrow uploaders, the ladder through the North
                   Chamber's and the bars through bars.c's, plus its OWN -
                   SHLFINCN.TIM on x640 y0, the ROOM OF ARMS' page and palette,
                   which each of those rooms' branches puts back on the way in
                   there. Same guarantee and same silent failure mode as the
                   branches around it. */
                the_shelf_upload_textures();
            } else if (pending_area == STATE_GAOL_ENTRY) {
                /* THE GAOL ENTRY. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders and the bars through
                   bars.c's, plus its OWN - GAOLDOOR.TIM on x640 y0, the ROOM
                   OF ARMS' page, which each of that page's owners' branches
                   puts back on the way in there. Same guarantee and same silent
                   failure mode as the branches around it. */
                gaol_entry_upload_textures();
            } else if (pending_area == STATE_GAOL_CELLS) {
                /* THE GAOL CELLS. The Gaol Entry's four pages through their
                   narrow uploaders (the gaol door's is gaol_entry's), plus its
                   OWN - GAOLMUD.TIM on x576 y0 with the CLUT at (256,484), the
                   CRIB's page and palette, which every crib room's branch puts
                   back on the way in there. Same guarantee and same silent
                   failure mode as the branches around it. */
                gaol_cells_upload_textures();
            } else if (pending_area == STATE_NURSERY) {
                /* THE NURSERY. Cobble and the inner door through the Catacombs
                   Entry's narrow uploaders, the gula tablet (x640 y0, the ROOM
                   OF ARMS' page, its own CLUT) through the Gula Tablet's, and
                   the crib's page - which the Gaol Cells' mud borrows - through
                   the crib's. Same guarantee and same silent failure mode as
                   the branches around it. */
                nursery_upload_textures();
            } else if (pending_area == STATE_ROOM_OF_BABY_NAMES) {
                /* THE ROOM OF BABY NAMES. Cobble and the inner door through
                   the Catacombs Entry's narrow uploaders and the plinth's gold
                   through the sconce's, plus its OWN - BBYNAMES.TIM on x640 y0,
                   the ROOM OF ARMS' page, its own CLUT - which each of that
                   page's owners' branches puts back on the way in there. Same
                   guarantee and same silent failure mode as the branches
                   around it. */
                room_of_baby_names_upload_textures();
            } else if (area_is_dead_end(pending_area)) {
                /* THE DEAD ENDS. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders, and nothing of their
                   own. */
                dead_end_upload_textures();
            } else if (pending_area == STATE_THROAT) {
                /* THE THROAT. The Dead End's two, the same way. */
                throat_upload_textures();
            } else if (pending_area == STATE_ROOM_OF_GUTS) {
                /* THE ROOM OF GUTS. Cobble and the inner door through the
                   Catacombs Entry's narrow uploaders, plus its OWN - GUTS.TIM,
                   4bpp on x640 y0, the ROOM OF ARMS' page, which each of that
                   page's owners puts back on the way in there - and the crib's
                   and the Creep's. */
                room_of_guts_upload_textures();
            } else if (pending_area == STATE_NECK) {
                /* THE NECK. The Throat's two, the same way. */
                neck_upload_textures();
            } else if (pending_area == STATE_THE_HEAD) {
                /* THE HEAD. The Throat's two, plus its own relief over the
                   arms' page (x640 y0) and the arm switches' page (x768 y0).
                   Every other owner of either page puts its own art back on
                   the way in there. */
                the_head_upload_textures();
            } else if (pending_area == STATE_KENNELS) {
                /* THE KENNELS. Cobble and the inner door through the Catacombs
                   Entry's narrow uploaders, the gula tablet through the Gula
                   Tablet's and the bars through bars.c's, plus its OWN -
                   GULACODE.TIM on x768 y0 over the arm switch, pixels AND
                   palette, which The Head's branch puts back on the way in
                   there. That one is STREAMED (a CdRead into a freed scratch
                   buffer, bracketed by cdaudio_suspend/resume), not banked:
                   the heap had no registration to spare. */
                kennels_upload_textures();
            } else if (pending_area == STATE_LAMASHTU_ARENA) {
                /* THE LAMASHTU ARENA. The Tomb's three - cobble, the loculus
                   and the inner door - through the Catacombs Entry's narrow
                   uploaders - plus LAMASHTU's skin over the crib's page, the
                   Creep's sheet and the bars (src/lamashtu_arena.c). */
                lamashtu_arena_upload_textures();

                /* HER MESH AND CLIPS, after the textures as Asag's are, and with
                   the free up above the bank swap: free early, load late. ~65 KB
                   (src/lamashtu.h). */
                lamashtus_load_model();
            } else if (pending_area == STATE_SEAL) {
                /* THE SEAL. Its one texture, its own: seal.tim over the crib's
                   page with Lamashtu's palette (src/seal.c). */
                seal_upload_textures();
            } else if (pending_area == STATE_DESCENT_TO_HELL) {
                /* DESCENT TO HELL. Its two textures, its own: the lava on a
                   free y256 page, the hell backdrop on the gaol door's page
                   and palette (src/descent_to_hell.c). */
                descent_to_hell_upload_textures();
            } else if (pending_area == STATE_HELL_HATH_NO_FURY) {
                /* HELL HATH NO FURY. Its volcanic rock, cobble and the inner
                   door through the Catacombs Entry's narrow uploaders, the
                   seal through the Seal's, and the Descent's lava and (for
                   the sky) hell bg through its own (src/hell_hath_no_fury.c).
                   The wooden door is resident. */
                hell_hath_no_fury_upload_textures();
            } else if (pending_area == STATE_SHARURS_TRIAL) {
                /* SHARUR'S TRIAL. Its rocks, and the rest borrowed through
                   narrow uploaders: Hell Hath No Fury's volcanic, the
                   Descent's lava, the Catacombs Entry's cobble and inner
                   door, and the sky's hell bg. The wooden door is resident
                   (src/sharurs_trial.c). */
                sharurs_trial_upload_textures();
            } else if (pending_area == STATE_LAVA_U) {
                /* LAVA U. Owns nothing: Hell Hath No Fury's volcanic, the
                   Descent's lava, Sharur's Trial's rocks and the sky's hell
                   bg through narrow uploaders. The wooden door is resident
                   (src/lava_u.c). */
                lava_u_upload_textures();
            } else if (pending_area == STATE_WINGSCAPE) {
                /* WINGSCAPE. Owns no room texture: Hell Hath No Fury's
                   volcanic, the Descent's lava, Sharur's Trial's rocks, the
                   Catacombs Entry's inner door (also the catacomb panel out
                   of here) and the sky's hell bg through narrow uploaders,
                   plus its tablet's own art. The wooden door is resident
                   (src/wingscape.c). */
                wingscape_upload_textures();
            } else if (pending_area == STATE_HEROS_PLINTH) {
                /* HERO'S PLINTH. Its five (Destiny's Door's frame and the
                   door), and Hell Hath No Fury's volcanic, the Descent's lava,
                   the Catacombs Entry's inner door (also the catacomb panel
                   out of here) and the sky's hell bg through narrow
                   uploaders. The wooden door is resident
                   (src/heros_plinth.c). */
                heros_plinth_upload_textures();
            } else if (pending_area == STATE_CHAMBER_OF_DESTINY) {
                /* THE CHAMBER OF DESTINY. Its six (the marble, the night sky -
                   also its dome's - and the Ninurta tablet's four quarters),
                   Destiny's Door through Hero's Plinth's narrow uploader (also
                   the DESTINY panel out of here), and the sky's uploader for
                   the chapter's item art (src/chamber_of_destiny.c). */
                chamber_of_destiny_upload_textures();
            } else if (pending_area == STATE_A_WOMAN_SCORNED) {
                /* A WOMAN SCORNED. Owns nothing: Hell Hath No Fury's
                   volcanic, the Descent's lava, Sharur's Trial's rocks, the
                   Catacombs Entry's inner door (also the catacomb panel out
                   of here) and the sky's hell bg through narrow uploaders.
                   The double door (inr_dbl_dr) is resident
                   (src/a_woman_scorned.c). */
                a_woman_scorned_upload_textures();
            } else if (pending_area == STATE_RIBCAGE) {
                /* RIBCAGE. Owns one texture, its copy of the double door
                   (x576 y0, the seal's page); Hell Hath No Fury's volcanic,
                   the Descent's lava, Sharur's Trial's rocks, the Catacombs
                   Entry's inner door and the sky's hell bg through narrow
                   uploaders. The wooden door (wd_dr, also the panel out of
                   here) is resident (src/ribcage.c). */
                ribcage_upload_textures();
            } else if (pending_area == STATE_LAVA_MAZE) {
                /* THE LAVA MAZE. Owns one texture, its copy of the gaol door
                   (x576 y0, the seal's page; also the gaol panel out of
                   here); the Catacombs Entry's cobble and inner door (also
                   the catacomb panel out of here), the Descent's lava and the
                   sky's hell bg through narrow uploaders. The east wooden
                   door (wd_dr) is resident (src/lava_maze.c). */
                lava_maze_upload_textures();
            } else if (pending_area == STATE_LIGHTNINGS_EDGE) {
                /* LIGHTNINGS EDGE. Owns nothing: Hell Hath No Fury's volcanic,
                   the Garden Courtyard's gate and the sky's hell bg through
                   narrow uploaders (src/lightnings_edge.c). */
                lightnings_edge_upload_textures();
            } else if (pending_area == STATE_HEAVENS_GATE) {
                /* HEAVENS GATE. Owns five (the four heavens textures and its
                   128 copy of the greenhouse door); the Conservatory's grss,
                   the Catacombs Entry's inner door, the Stables' greenhouse
                   door (the greenhouse panel out of here) and the sky's hell
                   bg through narrow uploaders (src/heavens_gate.c). */
                heavens_gate_upload_textures();
            } else if (pending_area == STATE_THE_TUBE) {
                /* THE TUBE. Owns nothing: Sharur's Trial's rocks, the
                   Catacombs Entry's inner door and the sky's hell bg through
                   narrow uploaders; wd_dr is resident (src/the_tube.c). */
                the_tube_upload_textures();
            } else if (pending_area == STATE_DESTINYS_CABIN) {
                /* DESTINYS CABIN. Owns nothing: the lava, the volcanic rock,
                   the Stables' wood, the lawn, the garden gate and the sky's
                   hell bg through narrow uploaders (src/destinys_cabin.c). */
                destinys_cabin_upload_textures();
            } else if (pending_area == STATE_STAIRWAY_TO_HEAVEN) {
                /* STAIRWAY TO HEAVEN. Owns four (the anzu gate's halves and
                   copies of rocks and bars); Heavens Gate's bricks, stairs
                   and gate leaves, grss and the sky's hell bg through narrow
                   uploaders (src/stairway_to_heaven.c). */
                stairway_to_heaven_upload_textures();
            } else if (pending_area == STATE_BIRD_CAGE) {
                /* THE BIRD CAGE. Owns one (the hay); Stairway to Heaven's
                   bars and anzu gate halves and the sky's hell bg through
                   narrow uploaders (src/bird_cage.c). */
                bird_cage_upload_textures();

                /* THE ANZU EMERGENT's mesh and four clips, after the textures as
                   Lamashtu's are, with the free up above the bank swap: free
                   early, load late. ~226 KB (src/anzu.h). */
                anzus_load_model();
            } else if (pending_area == STATE_CAGED_PILLARS) {
                /* CAGED PILLARS. Owns one (the pillar); Hell Hath No Fury's
                   volcanic through its narrow uploader. Then the ANZU ENRAGED,
                   after the textures as every boss is. */
                caged_pillars_upload_textures();
                anzu_enraged_load_model();
            } else if (pending_area == STATE_ANZU_SKY) {
                /* THE SKY. Owns one (the clouds). Then the ANZU ENLIGHTENED. */
                anzu_sky_upload_textures();
                anzu_enlightened_load_model();
            } else if (pending_area == STATE_TOMB) {
                /* THE TOMB. The two pages the two branches above stamp, plus a
                   THIRD - the loculus - through a third narrow uploader added
                   to src/catacombs_entry.c for this room. Still narrow rather
                   than that room's FULL uploader, which would also stamp the
                   lamashtu tablet, the sconce and the oil dispenser, none of
                   which this room draws.

                   Same guarantee and same failure mode as the two above: the
                   entries are already in RAM because area_bank_sync() read them
                   a few lines up, so this is a pure LoadImage with the drive
                   idle - and if that call has not run, this uploads nothing,
                   quietly, leaving the previous room's art in these pages. */
                tomb_upload_textures();
            } else if (pending_area == STATE_ASAG_ARENA) {
                /* ASAG'S ARENA. It BORROWS NOTHING — no neighbour's uploader at
                   the head of the chain, unlike every other garden room — and it
                   RESTORES NOTHING on the way out. Both follow from the same
                   fact: the room is a one-way pocket, so no art it overwrites
                   can be seen again until the player leaves through a transition
                   that puts the destination's own art back.

                   That is what makes tools/VRAM_MAP_ASAG.txt's "reclaimable"
                   column so large, and it is the room's whole VRAM budget.

                   >>> IT STREAMS OFF THE CD, like the Greenhouse's and the Chain
                   Room's uploaders and unlike every other room's, so that it
                   costs ZERO permanent main RAM (tools/HEAP_BUDGET.txt is the
                   budget that actually binds here — see src/asag_arena.h). It
                   brackets its own read with cdaudio_suspend/resume. With no
                   textures on the disc yet it returns immediately. <<< */
                asag_arena_upload_textures();

                /* THE BOSS'S MESHES AND CLIPS, AFTER the stream above and not
                   before it. The uploader's 20 KB scratch is freed by the time
                   this line runs, so the transition's peak is this read alone
                   (~119 KB) instead of this read plus that scratch. See the
                   long note where the Rabisu's load lives, and PART 6 of
                   tools/ADDING_THE_ASAG_FIGHT.txt for why a boss model is
                   room-scoped in the first place.

                   asags_free_model() is still up with the Rabisu's, above the
                   bank swap: free early, load late is the whole contract. */
                asags_load_model();
            } else if (pending_area == STATE_WEST_CORRIDOR) {
                west_corridor_upload_textures();    /* owns nothing: three NARROW
                                                       uploads on the kitchen's
                                                       and the piano room's RAM
                                                       copies (double_door,
                                                       red_crpt, prpl_wlppr) */
            } else if (pending_area == STATE_DELIVERY_AREA) {
                /* The conservatory streams over gravel/fence/brick/double_door
                   — restore them. Unconditional for the same reason as the
                   kitchen's restore below. */
                delivery_restore_textures();
                /* ...and its three dogs' sheet, streamed off the disc (src/
                   demondog.c, THE SHEET): a CD read, bracketed itself. */
                demon_dogs_upload_texture();
            } else if (pending_area == STATE_KITCHEN_DINING) {
                /* Reception overwrites the kitchen's stn_stl/kchn_tile/red_crpt
                   slots (plus kchn_wl via the dresser), and the piano room
                   overwrites stove/stn_stl/kchn_tile — restore them all. Done
                   unconditionally: a title-screen load into the kitchen can
                   arrive from ANY current_area, and a redundant re-upload from
                   RAM is harmless (pure LoadImage, GPU idled above). */
                kitchen_restore_textures();
                /* And the five pages this room owns outright, off the CD into a
                   scratch buffer that is freed again — the Greenhouse's shape,
                   for the Greenhouse's reason: 59 KB of permanent heap in the
                   peak bank is what this avoids. It is what MAKES those five
                   pages borrowable (x448 y0, x576 y0, x448 y256, x576 y256,
                   x896 y256); nothing borrows them yet. Disjoint from the set
                   restored above, so the order of the two is free. */
                kitchen_stream_owned_textures();
            }
            /* Once the copper pot is owned, keep its texture resident in the
               (spent) key slot on every room load so the menu icon is correct
               in any room — not just the conservatory that streams it for the
               world sprite. Harmless re-upload when the destination is the
               conservatory (already done above). */
            if (copper_pot_owned())
                copper_pot_upload_texture();

            /* THE SHARED ENEMY-SPRITE SLOTS. The spiders' two 128x128 sprites
               and the Rafflesia's live at the same VRAM x320/x384, y128 — VRAM
               had no 128-row hole left for a second pair, and the two enemies
               never share a room (spiders are house-interior, the flowers are
               garden). So exactly one pair is streamed in on every room entry,
               unconditionally, from their resident RAM copies: pure LoadImage,
               GPU already idled above. Keyed on pending_area so a title-screen
               load or a debug level-select jump gets it right too.

               >>> AND SINCE CHAPTER 3 IT IS FOUR SLOTS AND THREE ENEMIES. <<<
               The Crawler's art is two 256x128 sheets, one over the pair above
               and one over the ZOMBIES' pair at x704/x768 y128, because its
               frames are 128x128 and a 256-row sheet cannot be placed anywhere
               in this VRAM at all (V is eight bits: y%256 + height <= 256, so a
               256-tall texture must start at y 0 or 256, and both are spoken
               for). The argument is the same one enemy further out: no two of
               spider, flower and crawler can ever be in a room together.

               THE ZOMBIE PAIR IS NEW TO THIS BLOCK and it is the half that
               needed real work: those two sprites were a startup-only
               LoadImage, so nothing could borrow their slots — there was no way
               to put them back. zombies_upload_textures() (src/zombie.c) is
               that way back, and it runs on entry to every room the crawler is
               not in, exactly as the spider/flower line does.

               >>> THE LUMBERER IS NOT IN THIS CHAIN, AND THAT IS THE POINT.
               <<< Chapter 3's second enemy (src/lumberer.c) has art of exactly
               the same shape and it briefly shared the crawler's pages, which
               worked and cost a rule nobody wanted: the two could never stand in
               the same room. They have a block each now — the lumberer's are on
               loan from the FRONT END rather than from another enemy, four door
               leaves and the opening still that Chapter 3 cannot reach — so
               there is nothing to arbitrate between them and the upload below is
               keyed on the BANK rather than on a room list. See
               tools/VRAM_MAP_CATACOMBS.txt for the sweep that found the blocks,
               and the lumberer's own upload a few lines down for the two
               restores that pay them back.

               KEYED ON THE DESTINATION'S BANK, like the zombies' line below and
               for the same reason: it means "put the crawler back where crawlers
               can exist", and every Chapter 3 room falls out of that without
               being named. */
            /* >>> NOT IN THE KENNELS. <<< GULA's two halves are on the
               crawler's two blocks while the player is in there (src/gula.h),
               streamed by kennels_upload_textures() above; no crawler is ever
               placed in the Kennels, and every other Chapter 3 room puts the
               crawler back through this same line on the way in. */
            if ((area_bank_of(pending_area) & TEXBANK_CATACOMBS) &&
                pending_area != STATE_KENNELS)
                crawlers_upload_textures();
            else if (pending_area == STATE_KENNELS) {
                /* Gula's, and not the spiders' or the flowers' either */
            }
            else if (pending_area == STATE_OUTSIDE_CATACOMBS ||
                pending_area == STATE_MAZE_ONE ||
                pending_area == STATE_MAZE_TWO ||
                pending_area == STATE_STABLES ||
                pending_area == STATE_GREENHOUSE)
                rafflesias_upload_textures();
            /* ASAG'S ARENA takes NEITHER. It is a sealed one-way pocket holding
               one boss, so no spider and no flower can be in it, and both slots
               (x320/x384, y128 — a 128-row pair, the largest contiguous hole in
               VRAM) are listed RECLAIMABLE in tools/VRAM_MAP_ASAG.txt for the
               arena's own art. Skipping the upload is what makes that true
               rather than merely intended: uploading a pair here and then
               overwriting it would work, but it would also mean the map was
               describing something the code did not do.
               Nothing has to be put back on the way out — the exit is a
               transition and this same line runs on the far side of it. */
            /* ...AND NEITHER DOES DESCENT TO HELL, a cutscene with nothing in
               it but the tube - nor any of CHAPTER 4: no spider can follow the
               player down, and their page's row below is the sky's. */
            else if (pending_area != STATE_ASAG_ARENA &&
                     !area_is_underworld(pending_area))
                spiders_upload_textures();

            /* THE ZOMBIE PAIR, x704/x768 y128 — the other half of what the
               crawler took, and restored on its own line because it is its own
               PAIR OF SLOTS. Folding it into the else-chain above would mean a
               garden room got the flowers OR the zombies and never both.

               >>> KEYED ON THE DESTINATION'S BANK, NOT ON A ROOM LIST. <<< The
               two sprites are TEXBANK_MANSION, so this upload is a no-op
               anywhere else by construction (texmgr_upload on an entry whose
               bank is not loaded does nothing, silently — src/texmgr.h). Asking
               area_bank_of() says that out loud instead of relying on it: the
               line means "put the zombies back where zombies can exist", and
               the Catacombs and Asag's arena — the two places that overwrite
               this band — fall out of it without being named. Both get the pair
               back through this same line on the far side of the transition
               out, which is the whole contract the spiders have too. */
            if (area_bank_of(pending_area) & TEXBANK_MANSION)
                zombies_upload_textures();

            /* THE LUMBERER'S TWO BLOCKS, x[448,576) and x[832,960) y128 — and
               the other half of that lend, which is the only one of these lines
               that puts something back for a module OUTSIDE this block.

               Its sheet sits on four door-panel leaves and the New Game opening
               still, none of which Chapter 3 draws (src/lumberer.h). The still is
               gone (the opening is a video now), so only the panels need putting
               back, and this line does it.

               >>> THE RESTORE IS ON THE WAY IN, NOT ON THE WAY OUT. <<<
               door_anim draws its panel BETWEEN the outgoing room's last update
               and STATE_LOADING, so a panel has to be in VRAM before its own
               door starts opening — restoring it on the far side of the
               transition that uses it would be one transition too late. Keying
               both halves on the DESTINATION's bank is what makes that true: the
               first non-Catacombs room the player reaches puts the leaves back,
               and every door after it is already correct.

               door_anim_restore_panels() is a no-op until a lumberer upload has
               actually happened, so this costs a branch and nothing else in a
               playthrough that never reaches Chapter 3. */
            if (area_bank_of(pending_area) & TEXBANK_CATACOMBS)
                lumberers_upload_textures();
            else
                door_anim_restore_panels();
            /* THE MAGGOT, x[672,704) y[320,384). Keyed on the bank like the two
               lines above, so every Catacombs room can hold one without being
               named. NO else: the slot is free everywhere else in VRAM, so
               there is nobody to restore. */
            if (area_bank_of(pending_area) & TEXBANK_CATACOMBS)
                maggots_upload_textures();
            /* ADAPA, over the LUMBERER's second block x[832,960) y128, i.e. over
               the exit door's two leaves (src/adapa.h). AFTER the restore two
               lines up, so on entry to his rooms the leaves go back and he goes
               straight over them; adapas_upload_textures() then marks them
               taken, and the restore puts them back on entry to whichever room
               comes next. Neither of his rooms opens the exit door.
               Uploaded on EVERY entry to the two rooms, not only when he is
               due: on a title-screen load the flags that decide that are not
               restored until after this block (src/adapa.h). It is a pure
               LoadImage from RAM. */
            if (pending_area == STATE_PIANO_ROOM || pending_area == STATE_LIBRARY)
                adapas_upload_textures();
            /* NESSIE, on Adapa's exact pages (src/nessie.h), and on his terms:
               AFTER the restore above, which would otherwise put the exit
               door's leaves straight back over her on every Underworld entry
               once she has been uploaded once. nessies_upload_textures() marks
               the leaves taken, so the restore puts them back on the far side
               of the title. Which rooms: nessie_room_has_sheet(), mirrored as
               NESSIE_ROOMS in tools/gen_tex_rooms.py. */
            if (nessie_room_has_sheet(pending_area))
                nessies_upload_textures();
            /* THE AHRIMAN, on the CRAWLER's two blocks x320 / x704 y128
               (src/ahriman.h). No Underworld room draws anything there, and
               nothing above writes them for an Underworld destination - the
               crawler, flower, spider and zombie lines are all keyed to rooms
               that hold their owners, and are what put those pages back on the
               far side of the title. Which rooms: ahriman_room_has_sheet(),
               mirrored as AHRIMAN_ROOMS in tools/gen_tex_rooms.py. */
            if (ahriman_room_has_sheet(pending_area))
                ahrimans_upload_textures();
            /* THE GOLEM, on the SECOND halves of the same two blocks, x384 /
               x768 y128 (src/golem.h) - beside the Ahriman's, never over it,
               and put back on the far side of the title by the same lines.
               Which rooms: golem_room_has_sheet(), mirrored as GOLEM_ROOMS in
               tools/gen_tex_rooms.py. */
            if (golem_room_has_sheet(pending_area))
                golems_upload_textures();
            /* THE COLUMN, on the intro still's / lumberer_a's block x448 y128
               (src/column.h). No Underworld room draws anything there; the
               intro re-reads its still and the Catacombs re-upload
               lumberer_a, which is the way back. Which rooms:
               column_room_has_sheet(), mirrored as COLUMN_ROOMS in
               tools/gen_tex_rooms.py. */
            if (column_room_has_sheet(pending_area))
                columns_upload_textures();
            {
                /* WHITE, NOT BLACK, INTO DESCENT TO HELL: the Seal hands off in
                   full white and the room fades up out of it, so this one
                   frame between them must not flash black. */
                /* ...AND INTO HELL HATH NO FURY, out of the Descent's white, the
                   same again (white_transition). */
                uint8_t k = (pending_area == STATE_DESCENT_TO_HELL ||
                             white_transition) ? 255 : 0;
                TILE *bg = (TILE *)ctx.next_packet;
                setTile(bg);
                setXY0(bg, 0, 0);
                setWH(bg, SCREEN_XRES, SCREEN_YRES);
                setRGB0(bg, k, k, k);
                addPrim(&ctx.buffers[ctx.active_buffer].ot[OT_LENGTH - 1], bg);
                ctx.next_packet += sizeof(TILE);
            }
            loading_screen_pump(&ctx);
            /* Snapshot the room we're leaving so its progress (defeated enemies,
               smashed crates, collected pickups, door state) persists. */
            world_leave(current_area);
            /* >>> NO SCENE'S ANCHOR OUTLIVES ITS ROOM. <<< A scene that ends in a
               room change has no free roam to hand the player back to, and the
               Seal's forgot to: Chapter 4 then began with player_x/y/z() stuck on
               the seal, and Wingscape's Golem aimed at that spot and hit the
               player wherever they stood. Before the new room's own init and
               scenes, which may anchor again (camera.h). */
            camera_release_player();
            /* Back to the default wall standoff before the room sets itself up:
               a room that wants more says so in its own _init(), and one that
               says nothing must not inherit the last room's value. */
            collision_set_wall_radius(0);
            if (pending_area == STATE_KITCHEN_DINING) {
                kitchen_dining_init();
                /* Coming back from reception: spawn at the kitchen's "to\nreception" door (far west wall), facing east into the kitchen,
                   instead of the default delivery-side spawn. */
                if (current_area == STATE_RECEPTION) {
                    cam_x   = -3100;
                    cam_y   = -149;
                    cam_vy  = 0;
                    cam_z   = -26;
                    cam_rot = 1024;   /* face +X, into the kitchen */
                }
                /* Start the music on arrival, from every direction — including
                   from the delivery area, which plays this same track. The two
                   used to share it across the transition without stopping, but
                   streaming the room's mesh suspends CD-DA mid-track, so what
                   the player heard was the score pausing over the load. Cheaper
                   to be consistent with every other door than to hide the seam. */
                cdaudio_play(CDAUDIO_MUSIC_TRACK, 1);
                kitchen_door_arm();
            } else if (pending_area == STATE_RECEPTION) {
                reception_init();
                /* Coming back from the piano room or conservatory: spawn at the
                   matching west-wall door, facing east into the room, instead
                   of the default east-door spawn. */
                if (current_area == STATE_PIANO_ROOM) {
                    cam_x   = -1290;
                    cam_y   = -189;
                    cam_vy  = 0;
                    cam_z   = -756;
                    cam_rot = 1024;   /* face +X, into reception */
                } else if (current_area == STATE_CONSERVATORY) {
                    cam_x   = -1290;
                    cam_y   = -189;
                    cam_vy  = 0;
                    cam_z   = 757;
                    cam_rot = 1024;   /* face +X, into reception */
                } else if (current_area == STATE_2F_HALL) {
                    /* Arrive at the 2nd-floor south door (upper floor y=-600),
                       facing +X into the room. apply_height settles cam_y. */
                    cam_x   = -1290;
                    cam_y   = -789;   /* upper-floor standing eye (-600 - 189) */
                    cam_vy  = 0;
                    cam_z   = -750;
                    cam_rot = 1024;   /* face +X, into reception */
                    hdoor_arm();      /* don't re-trigger on the held Circle */
                } else if (current_area == STATE_EAST_HALL) {
                    /* Arrive at the 2nd-floor EAST double door (upper floor
                       y=-600), facing -X back into the room. */
                    cam_x   = 1290;
                    cam_y   = -789;   /* upper-floor standing eye (-600 - 189) */
                    cam_vy  = 0;
                    cam_z   = 1071;
                    cam_rot = 3072;   /* face -X, into reception */
                    edoor_arm();      /* don't re-trigger on the held Circle */
                } else if (current_area == STATE_WEST_CORRIDOR) {
                    /* Arrive at the 2nd-floor NORTH-WEST door (upper floor
                       y=-600), facing +X into the room. The helper sets the
                       camera and arms that door itself. */
                    reception_spawn_northwest();
                }
                /* This room's music depends on a saved flag (FLAG_HADAD_TWO
                   silences it), so it is chosen AFTER savegame_apply_pending()
                   below rather than here — same as the piano room. */
            } else if (pending_area == STATE_PIANO_ROOM) {
                piano_room_init();
                /* This room's music depends on a saved flag, so it is chosen
                   AFTER savegame_apply_pending() below rather than here — see
                   the note there. */
            } else if (pending_area == STATE_CONSERVATORY) {
                conservatory_init();
                /* Coming back down from the 2F hall: spawn at the bottom of the
                   conservatory stairs (south-west corner), facing north (+Z)
                   into the room, instead of the default east-door spawn. */
                if (current_area == STATE_2F_HALL) {
                    cam_x   = -2450;
                    cam_y   = -189;
                    cam_vy  = 0;
                    cam_z   = -230;
                    cam_rot = 0;      /* face +Z, into the conservatory */
                    stairs_arm();     /* don't re-trigger the ascend on a held Circle */
                }
                cdaudio_play(CDAUDIO_PIANO_TRACK, 1);   /* shares the piano room music */
            } else if (pending_area == STATE_2F_HALL) {
                hall_2f_init();
                /* Coming in from reception's 2nd-floor door: spawn just inside the
                   hall's east door, facing west (-X) into the corridor, instead of
                   the default stairwell-top spawn. */
                if (current_area == STATE_RECEPTION) {
                    cam_x   = -120;
                    cam_y   = -189;
                    cam_vy  = 0;
                    cam_z   = -320;
                    cam_rot = 3072;   /* face -X, into the hall */
                    hall_2f_edoor_arm();
                } else if (current_area == STATE_MASTER_BEDROOM) {
                    /* Coming back up out of the bedroom: stand just north of
                       whichever south-wall door was used, facing into the
                       corridor (the spawn helper arms all three interactions). */
                    if (bedroom_door_west) hall_2f_spawn_bdoor_w();
                    else                   hall_2f_spawn_bdoor_e();
                }
                cdaudio_play(CDAUDIO_PIANO_TRACK, 1);   /* shares the piano room music */
            } else if (pending_area == STATE_MASTER_BEDROOM) {
                master_bedroom_init();
                /* master_bedroom_init defaults to the east-wing door; override
                   when the player came through the west one. */
                if (bedroom_door_west)
                    master_bedroom_spawn_west();
                cdaudio_play(CDAUDIO_PIANO_TRACK, 1);   /* shares the 2F music */
            } else if (pending_area == STATE_EAST_HALL) {
                east_hall_init();   /* defaults to the west (reception) door */
                /* Coming back out of the library, arrive at the east door; out
                   of the stairwell, at the south offshoot's door. Either version
                   of the library lands on the same east door — they share the
                   doorway, only what is behind it changes. */
                if (current_area == STATE_LIBRARY ||
                    current_area == STATE_LIBRARY_DESTROYED)
                    east_hall_spawn_east();
                else if (current_area == STATE_EAST_STAIRWELL)
                    east_hall_spawn_south();
                /* Out of the WRECKED library specifically: the house shakes and
                   the door behind the player is buried (east_hall_quake.h). The
                   module owns the rest of the rule — the two flags, and whether
                   it has already happened — so all this line decides is where
                   the player came from. Armed rather than started, so the base
                   to shake around is taken a frame later, after everything below
                   has finished placing the player.

                   A title-screen Load Game cannot reach this: that path sets
                   current_area to STATE_DELIVERY_AREA before the loading branch
                   runs, so the saved flags installed further down can never
                   arrive after an arm and undo it. */
                east_hall_quake_reset();
                if (current_area == STATE_LIBRARY_DESTROYED)
                    east_hall_quake_arm_on_entry();
                cdaudio_play(CDAUDIO_RECEPTION_TRACK, 1);  /* shares reception's music */
            } else if (pending_area == STATE_LIBRARY) {
                library_init();     /* defaults to the west (east hall) door */
                /* Coming back out of the stairwell, arrive at the south door. */
                if (current_area == STATE_EAST_STAIRWELL)
                    library_spawn_south();
                cdaudio_play(CDAUDIO_RECEPTION_TRACK, 1);  /* shares the east hall's music */
            } else if (pending_area == STATE_LIBRARY_DESTROYED) {
                library_destroyed_init();  /* defaults to the west (east hall) door */
                /* Coming back out of the stairwell, arrive at the south door. */
                if (current_area == STATE_EAST_STAIRWELL)
                    library_destroyed_spawn_south();
                /* NO music here — the collapsed Library is silent on entry, and
                   the only thing that ever sounds in it is Hadad's stalker track
                   once he appears (update_hadads brings that up over this).
                   STOPPED rather than merely not started, for the Garden Stairs'
                   reason: a title-screen load or a debug level-select jump does
                   not pass through the door transition's own cdaudio_stop and
                   would otherwise arrive with the previous room's music running. */
                cdaudio_stop();
            } else if (pending_area == STATE_EAST_STAIRWELL) {
                east_stairwell_init();  /* defaults to the west landing */
                /* The two landings are separate rooms in practice: the Library
                   door lands on the east one, the East Hall door on the west,
                   and the attic stairs land at the foot of the east landing's
                   stair alcove. */
                if (current_area == STATE_LIBRARY ||
                    current_area == STATE_LIBRARY_DESTROYED)
                    east_stairwell_spawn_east();
                else if (current_area == STATE_ATTIC_STAIRWELL)
                    east_stairwell_spawn_stairs();
                cdaudio_play(CDAUDIO_RECEPTION_TRACK, 1);  /* shares the east hall's music */
            } else if (pending_area == STATE_ATTIC_STAIRWELL) {
                attic_stairwell_init(); /* defaults to the stair head */
                /* Coming back out of the Attic Exit, arrive at the west room's
                   north door instead. */
                if (current_area == STATE_ATTIC_EXIT)
                    attic_stairwell_spawn_exit_door();
                cdaudio_play(CDAUDIO_PIANO_TRACK, 1);      /* shares the conservatory's music */
            } else if (pending_area == STATE_ATTIC_EXIT) {
                attic_exit_init();  /* defaults to the south-wall door */
                /* Coming back down from the Garden Stairs, arrive at the north
                   exit door instead. */
                if (current_area == STATE_GARDEN_STAIRS)
                    attic_exit_spawn_north();
                cdaudio_play(CDAUDIO_PIANO_TRACK, 1);      /* shares the conservatory's music */
            } else if (pending_area == STATE_GARDEN_STAIRS) {
                garden_stairs_init();  /* defaults to the exit door, at the TOP
                                          of the stairs */
                /* Coming back up out of the Garden Courtyard, arrive at the cage
                   door on the BOTTOM landing instead. */
                if (current_area == STATE_GARDEN_COURTYARD)
                    garden_stairs_spawn_bottom();
                /* NO music here — the stairway is silent by design. Stopped
                   rather than merely not started, so a title-screen load or a
                   debug level-select jump (neither of which passes through the
                   door transition's cdaudio_stop) also arrives in silence. */
                cdaudio_stop();
            } else if (pending_area == STATE_GARDEN_COURTYARD) {
                garden_courtyard_init();  /* defaults to the east cage door */
                /* Coming back south out of Fountain Square, arrive at the gate
                   in the north hedge instead, down on the lawn. */
                if (current_area == STATE_FOUNTAIN_SQUARE)
                    garden_courtyard_spawn_north();
                /* NO music here. The courtyard's track is the BOSS's track, and
                   src/rabisu_boss.c starts it at the moment the reveal's lights
                   die back — not on walking in. The garden is silent from the
                   cage door until then, and silent again once the boss is
                   destroyed, which is why this is a cdaudio_stop rather than
                   simply omitting the play: a debug level-select jump straight
                   into this room does not pass through the door transition's
                   own stop. */
                cdaudio_stop();
            } else if (pending_area == STATE_FOUNTAIN_SQUARE) {
                fountain_square_init();  /* defaults to the south gate, back
                                            into the courtyard */
                /* Coming back south out of the Outside Catacombs, arrive at the
                   gate in the north hedge instead; coming back west out of Maze
                   One, at the gate in the east hedge; coming back east out of
                   the Rear Gate, at the gate in the west hedge. Each spawn arms
                   all FOUR gates, so whichever branch runs the other three are
                   safe. */
                if (current_area == STATE_OUTSIDE_CATACOMBS)
                    fountain_square_spawn_north();
                else if (current_area == STATE_MAZE_ONE)
                    fountain_square_spawn_east();
                else if (current_area == STATE_REAR_GATE)
                    fountain_square_spawn_west();
                /* Music of its own, unlike the rest of the garden — the stairs
                   and the courtyard are silent by design, and the courtyard's
                   track belongs to the boss. Played HERE rather than on the door
                   trigger so every route in gets it: the gate, a title-screen
                   load and a debug level-select jump all pass through this
                   branch. The transition's own cdaudio_stop has already killed
                   whatever was playing next door. */
                cdaudio_play(CDAUDIO_FOUNTAIN_TRACK, 1);
            } else if (pending_area == STATE_OUTSIDE_CATACOMBS) {
                outside_catacombs_init();  /* only one gate is connected: the
                                              south one, back into the square */
                /* The SAME track as Fountain Square next door, restarted on
                   arrival. The two could in principle have shared it across the
                   gate without a stop, but streaming this room's mesh suspends
                   CD-DA mid-track and what the player would hear is the score
                   pausing over the load — the kitchen/delivery pair settled that
                   argument already. Played HERE rather than on the gate trigger
                   so every route in gets it: the gate, a title-screen load and a
                   debug level-select jump all pass through this branch. */
                cdaudio_play(CDAUDIO_FOUNTAIN_TRACK, 1);
            } else if (pending_area == STATE_MAZE_ONE) {
                maze_one_init();  /* defaults to the west gate, back into the
                                     square */
                /* Coming back south out of Maze Two, arrive at the gate in the
                   north hedge instead. Either spawn arms BOTH gates, so
                   whichever branch runs the other is safe. */
                if (current_area == STATE_MAZE_TWO)
                    maze_one_spawn_north();
                else if (current_area == STATE_KEYSTONE_MAZE)
                    maze_one_spawn_east();
                /* The SAME track as Fountain Square through the gate, restarted
                   on arrival, exactly as the Outside Catacombs does it. Sharing
                   it across the gate without a stop is not an option: streaming
                   this room's 117 KB mesh — the largest on the disc — suspends
                   CD-DA for longer than any other transition in the game, and
                   what the player would hear is the score pausing over the load.
                   Played HERE rather than on the gate trigger so every route in
                   gets it: the gate, a title-screen load and a debug
                   level-select jump all pass through this branch. */
                cdaudio_play(CDAUDIO_FOUNTAIN_TRACK, 1);
            } else if (pending_area == STATE_MAZE_TWO) {
                maze_two_init();  /* defaults to the south gate, back into
                                     Maze One. */
                /* Coming back west out of the Chain Room, arrive at the gate in
                   the east wall instead. Both spawns arm both gates, so
                   whichever branch runs the other one is safe. */
                if (current_area == STATE_CHAIN_ROOM)
                    maze_two_spawn_east();
                /* THE SAME TRACK as Maze One through the gate — the user asked
                   for it explicitly, and it is what the rest of the garden runs
                   on anyway. Restarted on arrival rather than carried across:
                   streaming this room's 107 KB mesh suspends CD-DA for nearly as
                   long as Maze One's does, and what the player would hear is the
                   score pausing over the load. Played HERE rather than on the
                   gate trigger so every route in gets it: the gate, a
                   title-screen load and a debug level-select jump all pass
                   through this branch. */
                cdaudio_play(CDAUDIO_FOUNTAIN_TRACK, 1);
            } else if (pending_area == STATE_KEYSTONE_MAZE) {
                keystone_maze_init();  /* defaults to the west gate, back into
                                          Maze One. */
                /* Coming back south out of the Chain Room, arrive at the gate in
                   the north hedge instead. Both spawns arm both gates, so
                   whichever branch runs the other one is safe. */
                if (current_area == STATE_CHAIN_ROOM)
                    keystone_maze_spawn_north();
                /* Coming back west out of The Hatch, arrive at the gate in the
                   east hedge instead. Every spawn arms all three gates, so
                   whichever branch runs the others are safe. */
                if (current_area == STATE_THE_HATCH)
                    keystone_maze_spawn_east();
                /* THE SAME TRACK as the rest of the garden, restarted on
                   arrival rather than carried across: streaming this room's
                   83 KB mesh suspends CD-DA over the load, and what the player
                   would hear is the score pausing. Played HERE rather than on
                   the gate trigger so every route in gets it: the gate, a
                   title-screen load and a debug level-select jump all pass
                   through this branch. */
                cdaudio_play(CDAUDIO_FOUNTAIN_TRACK, 1);
            } else if (pending_area == STATE_THE_HATCH) {
                the_hatch_init();   /* the west gate back into the Keystone Maze
                                       is still the only spawn this room has. The
                                       drop off the well is a SCENE and sets its
                                       own camera (src/hatch_arrival.h), armed in
                                       the re-derive block below. */
                /* THE SAME TRACK as the rest of the garden, restarted on arrival
                   rather than carried across, exactly as the three mazes and the
                   Chain Room do it. This room's mesh is 37 KB and its load does
                   interrupt CD-DA, but what decides this is the route and not
                   the size: played HERE so the gate, a title-screen load and a
                   debug level-select jump all get it.

                   >>> WITH ONE EXCEPTION, AND IT IS THE LAST BEAT OF ASAG'S
                   ENDING. <<< Coming in out of the Outside Catacombs, the room
                   is silent until the player's feet hit the grass: the boss's
                   track was cut on the killing blow, the door scene played over
                   nothing, and the garden comes back on the landing frame —
                   src/hatch_arrival.c plays it there. Starting it here would
                   have the score arrive a second and a half early, under a shot
                   of a camera standing on a well. */
                if (ending_beat != ENDING_LANDING)
                    cdaudio_play(CDAUDIO_FOUNTAIN_TRACK, 1);
            } else if (pending_area == STATE_CATACOMBS_ENTRY) {
                /* TWO arrivals now. catacombs_entry_init() places the default —
                   the walk in through the doors, at the tablet — and the Up Down
                   Maze's door overrides it, keyed on where the player came FROM.

                   >>> KEYED ON current_area, WHICH IS STILL THE ROOM BEING LEFT
                   AT THIS POINT. <<< That is the same test every other arrival
                   override in this function makes, and it is only safe because
                   this branch runs before current_area is advanced. It is NOT a
                   route: a title-screen Load Game or a debug jump arrives with
                   current_area set to something else entirely, which is exactly
                   why the default has to be the walk-in spawn and not this one
                   (src/world.h has the longer version of this warning). */
                catacombs_entry_init();
                if (current_area == STATE_UP_DOWN_MAZE)
                    catacombs_entry_spawn_inner();
                /* NO MUSIC LINE HERE, and that is not an omission: Chapter 3's
                   music is decided ONCE for the whole chapter, below the foot of
                   this if/else chain. This room is the chapter's one silent
                   room and it says so there, beside the rule it is the exception
                   to. */
            } else if (pending_area == STATE_UP_DOWN_MAZE) {
                /* ONE ARRIVAL, the west door, so up_down_maze_init()'s default
                   spawn is also the only one and there is nothing to override.
                   The five other doors drawn in this room's outer walls are
                   sealed until the rooms behind them exist; each will want its
                   own spawn helper and an override keyed on current_area here
                   (src/up_down_maze.h lists them with their coordinates). */
                up_down_maze_init();
                /* Coming back UP out of the Incinerator Room, arrive at the
                   SOUTH door on the LOWER floor instead of the west door's
                   landing upstairs - the one override this room has so far, and
                   the first arrival in the game that lands the player on a
                   different STOREY from the default.

                   >>> KEYED ON current_area, WHICH IS STILL THE ROOM BEING LEFT
                   AT THIS POINT, and which is NOT a route: a title-screen Load
                   Game or a debug jump arrives with it set to something else
                   entirely, which is exactly why the default has to be the west
                   door's landing and not this. <<< */
                if (current_area == STATE_INCINERATOR_ROOM)
                    up_down_maze_spawn_south();
                /* ...and back from the CLEAVER CORRIDOR, at the north door on
                   the UPPER storey. Same terms. */
                if (current_area == STATE_CLEAVER_CORRIDOR)
                    up_down_maze_spawn_north();
                /* ...and back from THE SHELF, at the south-upper door on the
                   UPPER storey. Same terms. */
                if (current_area == STATE_THE_SHELF)
                    up_down_maze_spawn_south_upper();
                /* ...and back from the GAOL ENTRY, at the east-upper door on
                   the UPPER storey. Same terms. */
                if (current_area == STATE_GAOL_ENTRY)
                    up_down_maze_spawn_east_upper();
                /* ...and back from the CRUCIFIX CORRIDOR, at the east door on
                   the LOWER storey. Same terms. */
                if (current_area == STATE_CRUCIFIX_CORRIDOR)
                    up_down_maze_spawn_east();
                /* NO MUSIC LINE HERE EITHER, and a new Chapter 3 room does not
                   get one: see the chapter rule below the foot of this chain. */
            } else if (pending_area == STATE_INCINERATOR_ROOM) {
                /* ONE ARRIVAL, the north door, so incinerator_room_init()'s
                   default spawn is also the only one and there is nothing to
                   override. The west door drawn in this room's outer wall is
                   sealed until the room behind it exists; it will want its own
                   spawn helper and an override keyed on current_area here
                   (src/incinerator_room.h has its coordinates). */
                incinerator_room_init();
                /* Coming back EAST out of the Tomb, arrive at the WEST door
                   instead of the north door's default.

                   >>> KEYED ON current_area, WHICH IS STILL THE ROOM BEING LEFT
                   AT THIS POINT, and which is NOT a route: a title-screen Load
                   Game or a debug jump arrives with it set to something else
                   entirely, which is exactly why the default has to stay the
                   north door and not this. <<< */
                if (current_area == STATE_TOMB)
                    incinerator_room_spawn_west();
                /* NO MUSIC LINE, same chapter rule as the two rooms above. */
            } else if (pending_area == STATE_TOMB) {
                /* TWO ARRIVALS NOW. tomb_init()'s default is the EAST door, so
                   only the west one needs an override. The north door drawn in
                   this room's outer wall is still sealed until the room behind
                   it exists; it will want its own spawn helper and a third
                   branch here (src/tomb.h lists it with its coordinates).

                   >>> KEYED ON current_area, WHICH IS STILL THE ROOM BEING LEFT
                   AT THIS POINT, and which is NOT a route: a title-screen Load
                   Game or a debug jump arrives with it set to something else
                   entirely, which is exactly why the EAST door has to stay the
                   default and not this. <<< */
                tomb_init();
                if (current_area == STATE_ROOM_OF_ARMS)
                    tomb_spawn_west();
                /* ...and the third arrival, back down from THE PIT through the
                   north door. Keyed on current_area on exactly the terms the west
                   override above states: it is the room being LEFT at this point
                   and it is NOT a route, so the EAST door stays the default and
                   neither of the other two may be. */
                if (current_area == STATE_THE_PIT)
                    tomb_spawn_north();
                /* NO MUSIC LINE, same chapter rule as the three rooms above. */
            } else if (pending_area == STATE_ROOM_OF_ARMS) {
                /* ONE ARRIVAL, the east door, so room_of_arms_init()'s default
                   spawn is also the only one and there is nothing to override.
                   This room has exactly one door; the screen wall across its
                   north-west third is a wall and not a sealed doorway, so there
                   is no second arrival waiting to be built here
                   (src/room_of_arms.h). */
                room_of_arms_init();
                /* NO MUSIC LINE, same chapter rule as the four rooms above. */
            } else if (pending_area == STATE_THE_PIT) {
                /* ONE ARRIVAL, the south door, so the_pit_init()'s default spawn
                   is also the only one and there is nothing to override. This room
                   has a second DRAWN door - north, on the pit floor - but it is in
                   the half the player cannot reach, so there is no second arrival
                   waiting to be built here yet (src/the_pit.h).

                   >>> AND THE DEFAULT SPAWN IS THE ONE THING THAT MAKES A DEBUG
                   JUMP INTO THIS ROOM WORK. <<< the_pit_spawn_south() puts the
                   camera at the GALLERY's eye height (y=-1000 less GROUND_FLOOR_Y
                   and the standoff). A jump that arrived at the ground-floor eye
                   would land on the pit floor, which is the one surface in the room
                   with no way off it. */
                the_pit_init();
                /* ...and the second arrival, back from the NORTH CHAMBER
                   through the north door onto the pit floor. Keyed on
                   current_area on the Tomb's terms: it is the room being LEFT
                   and NOT a route, so the gallery stays the default. */
                if (current_area == STATE_NORTH_CHAMBER)
                    the_pit_spawn_north();
                /* NO MUSIC LINE, same chapter rule as the five rooms above. */
            } else if (pending_area == STATE_NORTH_CHAMBER) {
                /* ONE ARRIVAL, the south door, so north_chamber_init()'s default
                   spawn is also the only one. The west door on the gallery is
                   drawn and sealed (src/north_chamber.h). */
                north_chamber_init();
                /* ...and the second arrival, back from the ROOM OF HEADS through
                   the west door onto the gallery. Keyed on current_area, the
                   room being LEFT and not a route, so a debug jump or a title
                   load still lands at the south door. */
                if (current_area == STATE_ROOM_OF_HEADS)
                    north_chamber_spawn_west();
                /* ...and the third, back DOWN the ladder from the Cleaver
                   Corridor, into the east alcove on the gallery. Same terms. */
                if (current_area == STATE_CLEAVER_CORRIDOR)
                    north_chamber_spawn_ladder();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_ROOM_OF_HEADS) {
                /* ONE ARRIVAL, the east door, so room_of_heads_init()'s default
                   spawn is also the only one. */
                room_of_heads_init();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_CLEAVER_CORRIDOR) {
                /* The default is the top of the ladder, and it is what a debug
                   jump lands on too. */
                cleaver_corridor_init();
                /* ...and the second arrival, from the UP DOWN MAZE through the
                   south door. Keyed on current_area, the room being LEFT and not
                   a route. */
                if (current_area == STATE_UP_DOWN_MAZE)
                    cleaver_corridor_spawn_south();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_CRUCIFIX_CORRIDOR) {
                /* THREE ARRIVALS. crucifix_corridor_init()'s default is the
                   west door, from the Up Down Maze; back from the Sliding Bars
                   Room it is the north door at the head of the arm, and back
                   from the Zig Zag Tomb the south door at its foot. Keyed on
                   current_area, the room being LEFT and not a route. */
                crucifix_corridor_init();
                if (current_area == STATE_SLIDING_BARS_ROOM)
                    crucifix_corridor_spawn_north();
                else if (current_area == STATE_ZIG_ZAG_TOMB)
                    crucifix_corridor_spawn_south();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_SLIDING_BARS_ROOM) {
                /* THREE ARRIVALS. sliding_bars_room_init()'s default is the
                   south-west door, from the Crucifix Corridor; back from the
                   Room of Legs it is the north-east door, and back from the Meat
                   Plant the south-east one. Keyed on current_area, the room
                   being LEFT and not a route, so a debug jump or a title load
                   still lands at the south-west door. */
                sliding_bars_room_init();
                if (current_area == STATE_ROOM_OF_LEGS)
                    sliding_bars_room_spawn_ne();
                else if (current_area == STATE_MEAT_PLANT)
                    sliding_bars_room_spawn_se();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_ROOM_OF_LEGS) {
                /* ONE ARRIVAL, the east door, so room_of_legs_init()'s default
                   spawn is also the only one. */
                room_of_legs_init();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_MEAT_PLANT) {
                /* THREE ARRIVALS. meat_plant_init()'s default is the west door,
                   from the Sliding Bars Room; back from the Room of Bones it is
                   the west-alcove door, and back from Cleaver L the south-alcove
                   one. Keyed on current_area, the room being LEFT and not a
                   route, so a debug jump or a title load still lands at the
                   west door. */
                meat_plant_init();
                if (current_area == STATE_ROOM_OF_BONES)
                    meat_plant_spawn_west_alcove();
                else if (current_area == STATE_CLEAVER_L)
                    meat_plant_spawn_south_alcove();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_ROOM_OF_BONES) {
                /* ONE ARRIVAL, the east door, so room_of_bones_init()'s default
                   spawn is also the only one. */
                room_of_bones_init();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_CLEAVER_L) {
                /* TWO ARRIVALS. cleaver_l_init()'s default is the north door,
                   from the Meat Plant; back from the Zig Zag Tomb it is the
                   west door at the end of the E-W shaft. Keyed on current_area,
                   the room being LEFT and not a route, so a debug jump or a
                   title load still lands at the north door. */
                cleaver_l_init();
                if (current_area == STATE_ZIG_ZAG_TOMB)
                    cleaver_l_spawn_west();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_ZIG_ZAG_TOMB) {
                /* THREE ARRIVALS. zig_zag_tomb_init()'s default is the north
                   door, from the Crucifix Corridor; back from Cleaver L it is
                   the east door, and back from the H Corridor the south one.
                   Keyed on current_area, the room being LEFT and not a route,
                   so a debug jump or a title load still lands at the north
                   door. */
                zig_zag_tomb_init();
                if (current_area == STATE_CLEAVER_L)
                    zig_zag_tomb_spawn_east();
                else if (current_area == STATE_H_CORRIDOR)
                    zig_zag_tomb_spawn_south();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_H_CORRIDOR) {
                /* TWO ARRIVALS. h_corridor_init()'s default is the north door,
                   from the Zig Zag Tomb; back from the Room of Torsos it is the
                   south door at the foot of the east leg. Keyed on current_area,
                   the room being LEFT and not a route, so a debug jump or a
                   title load still lands at the north door. */
                h_corridor_init();
                if (current_area == STATE_ROOM_OF_TORSOS)
                    h_corridor_spawn_south();
                /* ...and back DOWN the ladder from The Shelf, at its foot. */
                else if (current_area == STATE_THE_SHELF)
                    h_corridor_spawn_ladder();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_ROOM_OF_TORSOS) {
                /* ONE ARRIVAL, the east door, so room_of_torsos_init()'s
                   default spawn is also the only one. */
                room_of_torsos_init();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_THE_SHELF) {
                /* TWO ARRIVALS. the_shelf_init()'s default is the north door,
                   from the Up Down Maze; up the ladder from the H Corridor it
                   is the top of the ladder. Keyed on current_area, the room
                   being LEFT and not a route, so a debug jump or a title load
                   still lands at the door. */
                the_shelf_init();
                if (current_area == STATE_H_CORRIDOR)
                    the_shelf_spawn_ladder();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_GAOL_ENTRY) {
                /* TWO ARRIVALS. gaol_entry_init() places the player at the
                   west door, from the Up Down Maze; back from the Gaol Cells
                   they come in through the gaol door instead. */
                gaol_entry_init();
                if (current_area == STATE_GAOL_CELLS)
                    gaol_entry_spawn_gaol_door();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_GAOL_CELLS) {
                /* THREE ARRIVALS. gaol_cells_init() places the player at the
                   west gaol door, from the Gaol Entry; back from the Nursery
                   they come in through the south door instead, and back from
                   the Room of Baby Names through the east door. */
                gaol_cells_init();
                if (current_area == STATE_NURSERY)
                    gaol_cells_spawn_south();
                else if (current_area == STATE_ROOM_OF_BABY_NAMES)
                    gaol_cells_spawn_east();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_NURSERY) {
                /* TWO ARRIVALS. nursery_init()'s default is the east door,
                   from the Gaol Cells; back from the Kennels it is the west
                   door. Keyed on current_area, the room being LEFT and not a
                   route, so a debug jump or a title load still lands at the
                   east door. */
                nursery_init();
                if (current_area == STATE_KENNELS)
                    nursery_spawn_west();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_ROOM_OF_BABY_NAMES) {
                /* EIGHT ARRIVALS. room_of_baby_names_init()'s default is the
                   west door, from the Gaol Cells; back out of a Dead End or
                   the Throat or the Neck it is that room's named door. Keyed on
                   current_area, the room being LEFT and not a route, so a
                   debug jump or a title load still lands at the west door. */
                room_of_baby_names_init();
                if (area_is_dead_end(current_area) ||
                    current_area == STATE_THROAT ||
                    current_area == STATE_NECK)
                    room_of_baby_names_spawn_from_named_door(current_area);
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (area_is_dead_end(pending_area)) {
                /* ONE ARRIVAL, the south door, in all five. Which Dead End
                   it is lives in pending_area alone: world_enter() has
                   already swapped in that one's pickups, and its enemy is
                   tagged with it. */
                dead_end_init();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_THROAT) {
                /* TWO ARRIVALS. throat_init()'s default is the north door,
                   from the Room of Baby Names; back out of the Room of Guts it
                   is the south door. Keyed on current_area, the room being
                   LEFT and not a route, so a debug jump or a title load still
                   lands at the north door. */
                throat_init();
                if (current_area == STATE_ROOM_OF_GUTS)
                    throat_spawn_south();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_ROOM_OF_GUTS) {
                /* ONE ARRIVAL, the east door, so room_of_guts_init()'s spawn
                   is the only one. */
                room_of_guts_init();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_NECK) {
                /* TWO ARRIVALS. neck_init()'s default is the west door, from
                   the Room of Baby Names; back from the Head it is the east
                   door. Keyed on current_area, the room being LEFT and not a
                   route, so a debug jump or a title load still lands at the
                   west door. (A save loaded here restores cam_x/z after.) */
                neck_init();
                if (current_area == STATE_THE_HEAD)
                    neck_spawn_east();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_THE_HEAD) {
                /* TWO ARRIVALS. the_head_init()'s default is the west door,
                   from the Neck; back from the Lamashtu Arena it is the east
                   door. Keyed on current_area, the room being LEFT and not a
                   route, so a debug jump or a title load still lands at the
                   west door. (A save loaded here restores cam_x/z after.) */
                the_head_init();
                if (current_area == STATE_LAMASHTU_ARENA)
                    the_head_spawn_east();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_KENNELS) {
                /* ONE ARRIVAL, the south door, so kennels_init()'s spawn is
                   the only one. (A save loaded here restores cam_x/z after.) */
                kennels_init();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_LAMASHTU_ARENA) {
                /* ONE ARRIVAL, the west door, so lamashtu_arena_init()'s spawn
                   is the only one. (A save loaded here restores cam_x/z
                   after.) */
                lamashtu_arena_init();
                /* NO MUSIC LINE, same chapter rule as the rooms above. */
            } else if (pending_area == STATE_SEAL) {
                /* ONE ARRIVAL, the arena's hand-off, into the south-east
                   corner (src/seal.h). A debug jump lands there too. */
                seal_init();
                /* NO MUSIC LINE: the Seal is silent, which the chapter's
                   block below says. */
            } else if (pending_area == STATE_DESCENT_TO_HELL) {
                /* ONE ARRIVAL, the Seal's white, and no spawn to speak of: the
                   camera is the scene's from the first frame (src/
                   descent_to_hell.h). A debug jump lands there too. THE WIND,
                   ONCE (16.8 s, longer than the scene), from this frame - the
                   room's first, which is the first frame of its fade in. The
                   sign-off screen's track replaces it. cdaudio_play switches
                   tracks outright, so a debug jump's leftover piano goes. */
                descent_to_hell_init();
                cdaudio_play(CDAUDIO_WIND_TRACK, 0);
            } else if (pending_area == STATE_HELL_HATH_NO_FURY) {
                /* ONE ARRIVAL, the Descent's white, into the centre of the
                   platform (src/hell_hath_no_fury.h); a debug jump lands in
                   the same place. Only the hand-off fades up out of white and
                   plays the opening drop. NO MUSIC LINE: the chapter's block
                   below plays the Underworld's track.
                   (A save loaded here restores cam_x/z after.) */
                hell_hath_no_fury_init();
                if (white_transition) hell_hath_no_fury_from_white();
                /* ...OR back through the south-west door from Sharur's Trial,
                   told by the latch its door set (never by current_area). */
                else if (hhnf_from_sharur) hell_hath_no_fury_spawn_sw();
                /* ...OR back through the north-west door from Wingscape. */
                else if (hhnf_from_wingscape) hell_hath_no_fury_spawn_nw();
                /* ...OR back through the north-east door from A Woman
                   Scorned. */
                else if (hhnf_from_aws) hell_hath_no_fury_spawn_ne();
                /* ...OR back through the south-east door from Ribcage. */
                else if (hhnf_from_ribcage) hell_hath_no_fury_spawn_se();
                hhnf_from_sharur = 0;
                hhnf_from_wingscape = 0;
                hhnf_from_aws = 0;
                hhnf_from_ribcage = 0;
            } else if (pending_area == STATE_SHARURS_TRIAL) {
                /* THREE ARRIVALS: the north-east door from Hell Hath No Fury
                   (the init's default, and where a debug jump lands), and the
                   south and south-west doors from Lava U, told apart by the
                   latch Lava U's doors set. NO MUSIC LINE: the chapter's
                   block below. */
                sharurs_trial_init();
                if (sharur_arrival == 1)      sharurs_trial_spawn_s();
                else if (sharur_arrival == 2) sharurs_trial_spawn_sw();
                else if (sharur_arrival == 3) sharurs_trial_spawn_nw();
                sharur_arrival = 0;
            } else if (pending_area == STATE_LAVA_U) {
                /* TWO ARRIVALS, both from Sharur's Trial: the north-east door
                   (the init's default, and where a debug jump lands) and the
                   north-west, told by the latch Sharur's doors set. NO MUSIC
                   LINE: the chapter's block below. */
                lava_u_init();
                if (lava_u_from_sw) lava_u_spawn_nw();
                lava_u_from_sw = 0;
            } else if (pending_area == STATE_WINGSCAPE) {
                /* TWO ARRIVALS: the south-east door from Hell Hath No Fury
                   (the init's spawn, and where a debug jump lands) and the
                   west door from Hero's Plinth, told by the latch that
                   room's door set. The latch is NOT cleared here: the Golem's
                   re-plant after world_enter reads it too. NO MUSIC LINE:
                   the chapter's block below. */
                wingscape_init();
                if (wingscape_from_plinth) wingscape_spawn_w();
            } else if (pending_area == STATE_HEROS_PLINTH) {
                /* TWO ARRIVALS: the south-east door from Sharur's Trial (the
                   init's spawn, and where a debug jump lands) and the
                   north-east door from Wingscape, told by the latch
                   Wingscape's door set. NO MUSIC LINE: the chapter's block
                   below. */
                heros_plinth_init();
                /* ...and a THIRD: back out of Destiny's Door from the Chamber
                   of Destiny, in front of the frame. */
                if (plinth_from_chamber)        heros_plinth_spawn_destiny();
                else if (plinth_from_wingscape) heros_plinth_spawn_ne();
                plinth_from_wingscape = 0;
                plinth_from_chamber   = 0;
            } else if (pending_area == STATE_CHAMBER_OF_DESTINY) {
                /* ONE ARRIVAL, through Destiny's Door - the init's spawn, and
                   where a debug jump lands. NO MUSIC LINE: the chapter's
                   block below. */
                chamber_of_destiny_init();
            } else if (pending_area == STATE_A_WOMAN_SCORNED) {
                /* TWO ARRIVALS: the south-west door from Hell Hath No Fury -
                   the init's spawn, and where a debug jump lands - and the
                   south-east door from the Lava Maze. NO MUSIC LINE: the
                   chapter's block below. */
                a_woman_scorned_init();
                if (aws_from_lm) a_woman_scorned_spawn_se();
                aws_from_lm = 0;
            } else if (pending_area == STATE_RIBCAGE) {
                /* THREE ARRIVALS: the west door from Hell Hath No Fury - the
                   init's spawn, and where a debug jump lands - the north
                   door from the Lava Maze and the east door from Lightnings
                   Edge. NO MUSIC LINE: the chapter's block below. */
                ribcage_init();
                if (ribcage_from_lm) ribcage_spawn_n();
                else if (ribcage_from_le) ribcage_spawn_e();
                ribcage_from_lm = 0;
                ribcage_from_le = 0;
            } else if (pending_area == STATE_LAVA_MAZE) {
                /* TWO ARRIVALS: the west door from Ribcage - the init's
                   spawn, and where a debug jump lands - and the north door
                   from A Woman Scorned. NO MUSIC LINE: the chapter's block
                   below. */
                lava_maze_init();
                /* ...and a THIRD: the south-east door from Heavens Gate. */
                if (lm_from_aws)     lava_maze_spawn_n();
                else if (lm_from_hg) lava_maze_spawn_se();
                lm_from_aws = 0;
                lm_from_hg  = 0;
            } else if (pending_area == STATE_LIGHTNINGS_EDGE) {
                /* ONE ARRIVAL, through the south gate from Ribcage - the
                   init's spawn, and where a debug jump lands. NO MUSIC LINE:
                   the chapter's block below. */
                lightnings_edge_init();
            } else if (pending_area == STATE_HEAVENS_GATE) {
                /* THREE ARRIVALS: through the north-west door from the Lava
                   Maze - the init's spawn, and where a debug jump lands -
                   through the east door from The Tube, and back through the
                   gold gate from Stairway to Heaven. NO MUSIC LINE: the
                   chapter's block below. */
                heavens_gate_init();
                if (hg_from_tube)          heavens_gate_spawn_e();
                else if (hg_from_stairway) heavens_gate_spawn_gate();
                hg_from_tube     = 0;
                hg_from_stairway = 0;
            } else if (pending_area == STATE_THE_TUBE) {
                /* TWO ARRIVALS: through the south door from Heavens Gate -
                   the init's spawn, and where a debug jump lands - and
                   through the north door from Destinys Cabin. NO MUSIC
                   LINE: the chapter's block below. */
                the_tube_init();
                if (tube_from_dc) the_tube_spawn_n();
                tube_from_dc = 0;
            } else if (pending_area == STATE_DESTINYS_CABIN) {
                /* ONE ARRIVAL, through the west gate from The Tube - the
                   init's spawn, and where a debug jump lands. NO MUSIC
                   LINE: the chapter's block below. */
                destinys_cabin_init();
            } else if (pending_area == STATE_STAIRWAY_TO_HEAVEN) {
                /* ONE ARRIVAL, through the gold gate from Heavens Gate - the
                   init's spawn, and where a debug jump lands. NO MUSIC
                   LINE: the chapter's block below. */
                stairway_to_heaven_init();
            } else if (pending_area == STATE_BIRD_CAGE) {
                /* ONE ARRIVAL, through the anzu gate from Stairway to Heaven -
                   the init's spawn, and where a debug jump lands. NO MUSIC
                   LINE: the chapter's block below names this room. */
                bird_cage_init();
            } else if (pending_area == STATE_CAGED_PILLARS) {
                /* ONE ARRIVAL, out of the first stage's black - and where a
                   debug jump lands. The spawn is where the scene puts the
                   player back; the scene has the camera from here. */
                caged_pillars_init();
            } else if (pending_area == STATE_ANZU_SKY) {
                /* ONE ARRIVAL, out of the second stage's white, on Caged Pillars'
                   terms. */
                anzu_sky_init();
            } else if (pending_area == STATE_ASAG_ARENA) {
                asag_arena_init();   /* one arrival — the drop — so its spawn is
                                        not a default but the only one. Nothing
                                        to override. */
                /* >>> cdaudio_stop(), NOT cdaudio_play(). <<< The arena's track
                   is the BOSS'S track, not the room's, so the room is silent
                   before the encounter and after it and the phase machine starts
                   CDAUDIO_ASAG_TRACK at the beat the brief names
                   (tools/ADDING_A_BOSS_ENCOUNTER.txt STEP 9).

                   Stopping is not the same as doing nothing, and doing nothing
                   is the bug: the drop's own transition stops the music, but a
                   title-screen Load Game or a debug level-select jump into this
                   room does not pass through it and would arrive with The
                   Hatch's track still playing under a silent arena. Every route
                   in passes through THIS line. */
                cdaudio_stop();
            } else if (pending_area == STATE_CHAIN_ROOM) {
                chain_room_init();  /* defaults to the west gate, back into Maze
                                       Two. */
                /* Coming north out of the Keystone Maze, arrive at the south
                   gate instead. Every spawn arms BOTH gates, so whichever branch
                   runs the other one is safe. */
                if (current_area == STATE_KEYSTONE_MAZE)
                    chain_room_spawn_south();
                /* THE SAME TRACK as the rest of the garden, restarted on arrival
                   rather than carried across, exactly as both mazes and the
                   Keystone Maze do it. This room's mesh is only 14 KB and its
                   load barely interrupts CD-DA at all, but what decides this is
                   the route and not the size: played HERE so the gate, a
                   title-screen load and a debug level-select jump all get it. */
                cdaudio_play(CDAUDIO_FOUNTAIN_TRACK, 1);
            } else if (pending_area == STATE_REAR_GATE) {
                rear_gate_init();  /* defaults to the east gate, back into
                                      Fountain Square. */
                /* Coming back out of the West Corridor, arrive at the south
                   door instead — on the ramp, not down on the lawn; coming back
                   east out of the Stables, at the gate in the west hedge. Every
                   spawn arms BOTH gates, the plinth and the south door, so
                   whichever branch runs the others are safe. */
                if (current_area == STATE_WEST_CORRIDOR)
                    rear_gate_spawn_south();
                else if (current_area == STATE_STABLES)
                    rear_gate_spawn_west();
                /* NO MUSIC HERE — the user asked for this room to be silent.
                   Stopped rather than merely not started, exactly as the Garden
                   Stairs and the Garden Courtyard do it: a title-screen load or
                   a debug level-select jump does not pass through the gate
                   transition's own cdaudio_stop, and without this line either
                   would carry Fountain Square's track in with it.

                   >>> THE ROOM IS SILENT; HADAD IS NOT. <<< update_hadads owns a
                   CD track of its own and brings it up the moment he is active
                   in here, so this stop is the room's BASELINE rather than its
                   whole story. It has to run first either way — arriving with
                   the square's track still going and then layering the stalk on
                   top is not something cdaudio can do. See hadad.h. */
                cdaudio_stop();
            } else if (pending_area == STATE_STABLES) {
                stables_init();  /* defaults to the east gate, back into the
                                    Rear Gate. */
                /* Coming back east out of the Greenhouse, arrive at the
                   greenhouse door in the west wall instead. Either spawn arms
                   BOTH openings, so whichever branch runs the other is safe. */
                if (current_area == STATE_GREENHOUSE)
                    stables_spawn_west();
                /* FOUNTAIN SQUARE'S TRACK, which the user asked for. Note it is
                   NOT carried across the gate: the Rear Gate next door is silent
                   (and its transition cdaudio_stops whatever Hadad had going),
                   so this is a clean start rather than the Catacombs/Square
                   case. Played HERE rather than on the gate trigger so every
                   route in gets it: the gate, a title-screen load and a debug
                   level-select jump all pass through this branch. */
                cdaudio_play(CDAUDIO_FOUNTAIN_TRACK, 1);
            } else if (pending_area == STATE_GREENHOUSE) {
                greenhouse_init();  /* the east door is the only spawn — there is
                                       nowhere else to arrive from — so no
                                       override is needed here. */
                /* THE SAME TRACK as the Stables and the rest of the garden,
                   restarted on arrival rather than carried across: the
                   transition's own cdaudio_stop has already killed it, and
                   streaming this room's 69 KB mesh would have paused it anyway.
                   Played HERE rather than on the door trigger so every route in
                   gets it: the door, a title-screen load and a debug
                   level-select jump all pass through this branch. */
                cdaudio_play(CDAUDIO_FOUNTAIN_TRACK, 1);
            } else if (pending_area == STATE_WEST_CORRIDOR) {
                west_corridor_init();  /* defaults to the east door, back into
                                          Reception */
                /* Coming south out of the Rear Gate, arrive at the north
                   double door instead. Either spawn arms BOTH doors, so
                   whichever branch runs the other is safe. */
                if (current_area == STATE_REAR_GATE)
                    west_corridor_spawn_north();
                /* NO MUSIC HERE — the user asked for this room to be silent.
                   Stopped rather than merely not started, exactly as the Rear
                   Gate and the Garden Stairs do it: a title-screen load or a
                   debug level-select jump does not pass through the door
                   transition's own cdaudio_stop, and without this line either
                   would carry Reception's track in with it. */
                cdaudio_stop();
            } else {
                /* Return to the delivery area: restore its collision/floor and
                   place the player just inside the front door, facing in, armed
                   so a held Circle won't bounce them straight back. */
                collision_init();
                floor_zones_init();
                cam_x   = DOOR_X + 150;   /* delivery side of the door */
                cam_y   = DOOR_Y;         /* upper-floor eye level */
                cam_vy  = 0;
                cam_z   = DOOR_Z;
                cam_rot = 1024;           /* face +X, into the delivery area */
                door_arm();
                cdaudio_play(CDAUDIO_MUSIC_TRACK, 1);   /* same track as the
                                                           kitchen, restarted on
                                                           arrival — see there */
            }

            /* ---- CHAPTER 3'S MUSIC, FOR THE WHOLE CHAPTER, IN ONE PLACE -----
               Every Catacombs room plays CDAUDIO_CATACOMBS_TRACK. The Catacombs
               ENTRY is the one exception and is silent.

               >>> THIS IS A RULE RATHER THAN A ROW OF PER-ROOM LINES BECAUSE
               THAT IS WHAT WAS ASKED FOR: the track plays in every Catacombs
               room from here on. <<< A per-room cdaudio_play in the chain above
               would make that a thing to remember, and a Chapter 3 room added
               without it would be silently wrong in a way nothing checks. Keyed
               on area_is_catacombs() so a new room inherits the track by being
               added THERE (src/area_bank.c) — which it must be regardless, or
               its textures land in the wrong bank and draw as whatever the last
               room left in those pages. The two facts cannot drift apart.

               A future Chapter 3 room that wants SILENCE, or a track of its own,
               is an exception and belongs in this block beside the entry — not
               back in the chain above, where the next person to read it would
               have to check both places to know what a room plays.

               IT RUNS AFTER THE CHAIN, not inside it, so it is reached by every
               route into every one of these rooms: the door, a title-screen Load
               Game and a debug level-select jump all pass through here. That is
               the same guarantee each room's own music line used to state for
               itself, now stated once.

               AND STOPPING IS NOT THE SAME AS DOING NOTHING for the entry. The
               walk in already stopped the garden's track on the press that
               started it, so by that route the stop is a no-op — but a title
               load or a debug jump straight into the entry does not pass through
               that transition and would otherwise arrive with the previous
               room's music still running under a room meant to be silent.

               The rooms above have already had their say on the drive by this
               point (none of them touches CD-DA), so ordering against them is
               not a concern; this is simply the first place every Chapter 3
               route has converged. */
            if (area_is_catacombs(pending_area)) {
                if (pending_area == STATE_CATACOMBS_ENTRY)
                    cdaudio_stop();
                /* THE LAMASHTU ARENA: silent until her encounter starts the
                   bosses' music on its first line (src/lamashtu_boss.h) - the
                   Rabisu's and Asag's rule - and silent again once she is
                   dead, by request (it used to fall back to the chapter's). */
                else if (pending_area == STATE_LAMASHTU_ARENA)
                    cdaudio_stop();
                /* THE SEAL: silent, start to finish (src/seal.h). */
                else if (pending_area == STATE_SEAL)
                    cdaudio_stop();
                /* THE GAOL SIDE, Gaol Entry through the Kennels: its own
                   track (src/cdaudio.h, area_is_gaol()). */
                else if (area_is_gaol(pending_area))
                    cdaudio_play(CDAUDIO_GAOL_TRACK, 1);
                else
                    cdaudio_play(CDAUDIO_CATACOMBS_TRACK, 1);
            }
            /* CHAPTER 4 MUSIC, the Catacombs' rule above: every Underworld
               room plays the chapter's track (src/cdaudio.h) from its first
               frame, by every route in. DESCENT TO HELL is the exception: a
               cutscene that started its own wind in the chain above.
               THE CHAMBER OF DESTINY plays its own track instead
               (CDAUDIO_DESTINY_TRACK, src/cdaudio.h). */
            /* THE BIRD CAGE: silent until the Anzu's opening starts the bosses'
               track (src/anzu_boss.c), the other three arenas' rule. */
            /* ...and CAGED PILLARS the same: its scene starts the track again.
               THE SKY's own starts here, with the scene. */
            /* STAIRWAY TO HEAVEN has no music at all, by the user's order (Dec
               2026): silence from the gold gate to the Anzu. */
            if (pending_area == STATE_STAIRWAY_TO_HEAVEN ||
                pending_area == STATE_BIRD_CAGE ||
                pending_area == STATE_CAGED_PILLARS)
                cdaudio_stop();
            else if (pending_area == STATE_ANZU_SKY)
                cdaudio_play(CDAUDIO_ENLIGHTENED_TRACK, 1);
            else if (pending_area == STATE_CHAMBER_OF_DESTINY)
                cdaudio_play(CDAUDIO_DESTINY_TRACK, 1);
            else if (area_is_underworld(pending_area) &&
                     pending_area != STATE_DESCENT_TO_HELL)
                cdaudio_play(CDAUDIO_UNDERWORLD_TRACK, 1);

            /* The room is built; it draws itself from the bottom of this frame
               on, so the loading screen is finished with. */
            loading_screen_up = 0;
            silent_transition = 0;
            white_transition  = 0;

            /* Restore the entered room's entities into the live arrays. */
            world_enter(pending_area);
            /* Adapa: cash in "the player has left the room" for whichever room
               he was watching, and park him (and his death) for this one.
               After world_enter so the Library's enemies are in the live
               arrays; it decides nothing that needs the saved flags, which a
               title-screen load only restores further down. */
            adapa_room_enter(pending_area);
            adapa_death_enter();
            /* Gula: parked for this room - watching, in the Kennels. Whether
               she is due is asked every frame (the dogs-dead byte a load
               installs arrives further down). */
            gula_room_enter(pending_area);
            gula_death_enter();
            current_area = pending_area;
            game_state   = pending_area;
            /* If this transition came from a title-screen Load Game, overwrite
               the room's default spawn/player state with the saved one (no-op
               otherwise). Must run after the area init above, which sets its
               own spawn position. */
            savegame_apply_pending();
            /* The debug menu's grants, latched so this fires only on the jump
               that armed it and not on every door transition.

               >>> BEFORE THE RE-DERIVE BLOCK, NOT AFTER. <<< These are not only
               inventory cheats any more: DBG_HADAD_FLAG_ONE also solves the exit
               door puzzle and retires the stove and the Anzu tablets (see
               debug_opts.c), and every one of those is a flag the block below
               re-reads. Granted afterwards they landed a frame too late — the
               room had already placed its props and picked its door art from the
               pre-grant flags. */
            debug_opts_apply_grants();
            /* game_flags has only just been installed, so anything a room
               DERIVES from a saved flag has to be re-derived here: the area
               init above ran while the flags still held the pre-load values,
               which on a "Load Game" straight into this room is the previous
               playthrough's. */
            if (pending_area == STATE_PIANO_ROOM) {
                anzu_puzzle_place();   /* re-reads FLAG_ANZU_SOLVED */
                if (game_flag(FLAG_ANZU_SOLVED)) piano_props_tablets_hide();
                cdaudio_play(game_flag(FLAG_ANZU_SOLVED) ? CDAUDIO_ANZU_TRACK
                                                         : CDAUDIO_PIANO_TRACK, 1);
            }
            if (pending_area == STATE_RECEPTION) {
                reception_apply_flags();    /* re-reads FLAG_HADAD_TWO: the save
                                               point goes with the rest of the
                                               room's comforts */
                /* ...and the music goes with it. Stopped rather than merely not
                   started, as the West Corridor does it: a title-screen load or
                   a debug level-select jump does not pass through the door
                   transition's own cdaudio_stop, and without this line either
                   would carry the previous room's track into the encounter. */
                if (reception_sealed()) cdaudio_stop();
                else cdaudio_play(CDAUDIO_RECEPTION_TRACK, 1);
                /* The house shakes as they walk in, and Hadad comes through the
                   ceiling once they cross the balcony. Armed HERE and not in
                   the loading branch above, for the reason the two lines above
                   are: this reads FLAG_HADAD_TWO and FLAG_RECEPTION_HADAD, and
                   neither is correct until savegame_apply_pending() has run.
                   The module owns the rest of the rule — whether the room is
                   sealed, and whether it has already happened. */
                reception_hadad_arm_on_entry();
            }
            if (pending_area == STATE_ATTIC_EXIT)
                attic_exit_apply_flags();   /* re-reads FLAG_LIGHTS_SOLVED, and
                                               the two behind the door's art */
            if (pending_area == STATE_EAST_HALL)
                east_hall_apply_flags();    /* re-reads FLAG_HADAD_TWO: the hall's
                                               monsters die with the Library */
            /* THE VALVE PUZZLE, and it runs for EVERY area rather than for one,
               because two of the three things it reconciles are not about the
               room the puzzle is in:
                 - the looping water, started or stopped for whatever room is
                   being entered (it plays in three of them and must be silenced
                   in all the rest);
                 - Maze One's caged Hatch Key, gone once the chain has been wound
                   in;
                 - the Rear Gate's Hatch Key, placed the first time that room is
                   entered after the drain has washed the cage key down it.
               HERE and not in any area init, for keystone_plinths_apply_flags's
               reason exactly: it writes to item_pickups, which world_enter above
               has only just restored, and it reads flags that
               savegame_apply_pending has only just installed. */
            valve_puzzle_apply_flags(pending_area);
            /* ---- ASAG'S ENDING, ARMED HERE AND NOWHERE ELSE ---------------
               Both halves need the SAME two things this block is for: flags that
               savegame_apply_pending() has only just installed, and a spawn that
               the area init has already applied. And both are armed on exactly
               one route, and which route that is comes from the ENDING LATCH
               (see begin_loading_transition) rather than from current_area,
               which the frontend hook at the foot of the main loop does not
               leave intact.

               THE DOORS: catacomb_doors_init() re-reads FLAG_ASAG_DEAD and poses
               the two leaves shut or fully slid apart. The room's own init calls
               it too — see the note there for why BOTH calls are needed and
               neither is redundant. The SCENE is then armed on top of it, and
               only when the room being left is Asag's arena, which is a journey
               nothing else in the game makes. */
            if (pending_area == STATE_OUTSIDE_CATACOMBS) {
                catacomb_doors_init();
                if (ending_beat == ENDING_DOORS) {
                    catacomb_open_start();
                    ending_beat = ENDING_NONE;
                }
            }
            /* THE LANDING: the drop off the well, on the one route in out of the
               Outside Catacombs — which, again, nothing else in the game does.
               The Hatch's own arrival is the west gate and stays that way. */
            if (pending_area == STATE_THE_HATCH && ending_beat == ENDING_LANDING) {
                hatch_arrival_start();
                ending_beat = ENDING_NONE;
            }
            if (pending_area == STATE_KEYSTONE_MAZE)
                keystone_plinths_apply_flags();  /* re-reads the five keystone
                                                    flags, and spawns the reward
                                                    if the payoff never got to.
                                                    HAS to be here and not in the
                                                    area init: it writes to
                                                    item_pickups, which
                                                    world_enter above has only
                                                    just restored. */
            if (pending_area == STATE_SHARURS_TRIAL)
                sharur_tablet_apply_flags();     /* Ninurta's Arm back where the
                                                    tablet stood, if it broke and
                                                    the arm was never taken: a
                                                    run-time spawn, so a load
                                                    (which rebuilds the room from
                                                    its seed) cannot restore it,
                                                    and the flags it reads are a
                                                    load's and a grant's */
            if (pending_area == STATE_WINGSCAPE) {
                /* THE GOLEM stands in front of the door FURTHEST from the
                   one the player came in by (src/world.c, beside its seed):
                   re-planted here, after world_enter, because golems_rest
                   left it at whichever spawn it had last. The latch is
                   Hero's Plinth's door's, never current_area - a title load
                   or a debug jump lands by the south-east door's rules. */
                world_place_wingscape_golem(wingscape_from_plinth);
                wingscape_from_plinth = 0;
            }
            if (pending_area == STATE_WINGSCAPE)
                wings_tablet_apply_flags();      /* ...and Ninurta's Wings where
                                                    the Wings Tablet stood, on
                                                    the same terms; and its
                                                    guard back on its feet if
                                                    FLAG_WINGS_GUARD_UP says it
                                                    was left standing (every
                                                    seed plants it absent) */
            if (pending_area == STATE_LIGHTNINGS_EDGE)
                lightning_tablet_apply_flags();  /* ...and the Lightning Bolt
                                                    where the Lightning Tablet
                                                    stood, on the same terms */
            if (pending_area == STATE_THE_TUBE)
                the_tube_apply_flags();          /* ...and the Golem the Destiny
                                                    Tablet's solve puts in front
                                                    of the south door, until it
                                                    is killed */
            if (pending_area == STATE_DESTINYS_CABIN)
                destiny_tablet_apply_flags();    /* ...and the Fake Tablet of
                                                    Destinies where the Destiny
                                                    Tablet stood, likewise */
            if (pending_area == STATE_INCINERATOR_ROOM)
                incinerator_room_apply_flags();  /* the pearl / Gaol Key back
                                                    on the east tray: writes to
                                                    item_pickups, and reads a
                                                    flag a load installs */
            if (pending_area == STATE_SLIDING_BARS_ROOM)
                sliding_bars_room_apply_flags(); /* the four gates re-placed
                                                    from the byte a load has
                                                    only just installed */
            if (pending_area == STATE_KENNELS)
                kennels_puzzle_place();          /* the levers and gates, the
                                                    same: from the byte a load
                                                    has only just installed */
            if (pending_area == STATE_THE_PIT)
                the_pit_after_world_enter();     /* stows the ambush's two
                                                    Lumberers, which world_enter
                                                    above has just seeded or
                                                    restored ACTIVE. The area
                                                    init is too early for the
                                                    same reason as the line
                                                    above. */
            /* THE ROOM IS UP: close texmgr's late-load window, opened by
               area_bank_sync() at the top of this branch. Last of all, because
               room inits and the flag re-derives above upload too (the Attic
               Exit's door). From here an unheld texture is a silent no-op
               again rather than a CD read in the middle of play (texmgr.h,
               TEXTURES BY ROOM). */
            texmgr_loading_done();

            /* A BOSS'S ROOM WHOSE BOSS COULD NOT BE READ has no way out, so give
               up on it, by the soft reset's own route (overlay.h). */
            if (overlay_missing) {
                reset_game(&ctx);
                game_state = STATE_TITLE;
            }
        } else if (game_state == STATE_DOOR_ANIM) {
            /* RE-style door transition: a black screen with the door swinging
               open, then a fade to black. Draws nothing of the live room — when
               it finishes we hand off to STATE_LOADING, which switches areas. */
            door_anim_update();
            door_anim_draw(&ctx);
            if (door_anim_finished()) {
                if (heaven_stairs_dir >= 0) {
                    /* THE GOLD GATE'S SECOND STAGE: the heaven stairs, which
                       hand over to STATE_LOADING themselves. Its texture is
                       still the room's being left - nothing has loaded. */
                    stair_anim_start_heaven(heaven_stairs_dir);
                    heaven_stairs_dir = -1;
                    game_state = STATE_STAIR_ANIM;
                } else {
                    game_state = STATE_LOADING;
                }
            }
        } else if (game_state == STATE_STAIR_ANIM) {
            /* Stair-climb transition (conservatory <-> 2F hall): shows the
               upstairs texture and lurches up/down three times with footstep
               sounds, then fades to black and hands off to STATE_LOADING. */
            stair_anim_update();
            stair_anim_draw(&ctx);
            if (stair_anim_finished()) {
                if (heaven_gate_next) {
                    /* THE WAY DOWN'S SECOND STAGE: the gold gate, leaves away,
                       which hands over to STATE_LOADING itself. Its leaves
                       are still the room's being left - nothing has loaded. */
                    heaven_gate_next = 0;
                    door_anim_start(DOOR_PANEL_HEAVEN);
                    game_state = STATE_DOOR_ANIM;
                } else {
                    game_state = STATE_LOADING;
                }
            }
        } else if (game_state == STATE_CATACOMB_WALK) {
            /* The walk into the Catacombs — the Chapter 2 -> 3 transition, and
               the third that is not a door. The camera paces between the two
               open door leaves and fades; src/catacomb_walk.h. It draws the
               tablet out of the VRAM the room being LEFT put there, so it has
               to finish before STATE_LOADING runs area_bank_sync() over that same
               texture's RAM copy — which it does, because that is the state it
               hands off to. */
            catacomb_walk_update();
            catacomb_walk_draw(&ctx);
            if (catacomb_walk_finished())
                game_state = STATE_LOADING;
        } else if (game_state == STATE_LADDER_ANIM) {
            /* The ladder climb (North Chamber <-> Cleaver Corridor): a column of
               ladder tiles lurches past a fixed camera in four eased pulls, then
               fades to black and hands off to STATE_LOADING. The stair climb
               without the forward motion; src/ladder_anim.h. */
            ladder_anim_update();
            ladder_anim_draw(&ctx);
            if (ladder_anim_finished())
                game_state = STATE_LOADING;
        } else if (game_state == STATE_DELIVERY_AREA ||
                   game_state == STATE_KITCHEN_DINING ||
                   game_state == STATE_RECEPTION ||
                   game_state == STATE_PIANO_ROOM ||
                   game_state == STATE_CONSERVATORY ||
                   game_state == STATE_2F_HALL ||
                   game_state == STATE_MASTER_BEDROOM ||
                   game_state == STATE_EAST_HALL ||
                   game_state == STATE_LIBRARY ||
                   game_state == STATE_LIBRARY_DESTROYED ||
                   game_state == STATE_EAST_STAIRWELL ||
                   game_state == STATE_ATTIC_STAIRWELL ||
                   game_state == STATE_ATTIC_EXIT ||
                   game_state == STATE_GARDEN_STAIRS ||
                   game_state == STATE_GARDEN_COURTYARD ||
                   game_state == STATE_FOUNTAIN_SQUARE ||
                   game_state == STATE_OUTSIDE_CATACOMBS ||
                   game_state == STATE_MAZE_ONE ||
                   game_state == STATE_MAZE_TWO ||
                   game_state == STATE_KEYSTONE_MAZE ||
                   game_state == STATE_CHAIN_ROOM ||
                   game_state == STATE_THE_HATCH ||
                   game_state == STATE_ASAG_ARENA ||
                   game_state == STATE_REAR_GATE ||
                   game_state == STATE_WEST_CORRIDOR ||
                   game_state == STATE_STABLES ||
                   game_state == STATE_GREENHOUSE ||
                   game_state == STATE_CATACOMBS_ENTRY ||
                   game_state == STATE_UP_DOWN_MAZE ||
                   game_state == STATE_INCINERATOR_ROOM ||
                   game_state == STATE_TOMB ||
                   game_state == STATE_ROOM_OF_ARMS ||
                   game_state == STATE_THE_PIT ||
                   game_state == STATE_NORTH_CHAMBER ||
                   game_state == STATE_ROOM_OF_HEADS ||
                   game_state == STATE_CLEAVER_CORRIDOR ||
                   game_state == STATE_CRUCIFIX_CORRIDOR ||
                   game_state == STATE_SLIDING_BARS_ROOM ||
                   game_state == STATE_ROOM_OF_LEGS ||
                   game_state == STATE_MEAT_PLANT ||
                   game_state == STATE_ROOM_OF_BONES ||
                   game_state == STATE_CLEAVER_L ||
                   game_state == STATE_ZIG_ZAG_TOMB ||
                   game_state == STATE_H_CORRIDOR ||
                   game_state == STATE_ROOM_OF_TORSOS ||
                   game_state == STATE_THE_SHELF ||
                   game_state == STATE_GAOL_ENTRY ||
                   game_state == STATE_GAOL_CELLS ||
                   game_state == STATE_NURSERY ||
                   game_state == STATE_ROOM_OF_BABY_NAMES ||
                   area_is_dead_end(game_state) ||
                   game_state == STATE_THROAT ||
                   game_state == STATE_ROOM_OF_GUTS ||
                   game_state == STATE_NECK ||
                   game_state == STATE_THE_HEAD ||
                   game_state == STATE_KENNELS ||
                   game_state == STATE_LAMASHTU_ARENA ||
                   game_state == STATE_SEAL ||
                   game_state == STATE_DESCENT_TO_HELL ||
                   game_state == STATE_HELL_HATH_NO_FURY ||
                   game_state == STATE_SHARURS_TRIAL ||
                   game_state == STATE_LAVA_U ||
                   game_state == STATE_WINGSCAPE ||
                   game_state == STATE_HEROS_PLINTH ||
                   game_state == STATE_CHAMBER_OF_DESTINY ||
                   game_state == STATE_A_WOMAN_SCORNED ||
                   game_state == STATE_RIBCAGE ||
                   game_state == STATE_LAVA_MAZE ||
                   game_state == STATE_LIGHTNINGS_EDGE ||
                   game_state == STATE_HEAVENS_GATE ||
                   game_state == STATE_THE_TUBE ||
                   game_state == STATE_DESTINYS_CABIN ||
                   game_state == STATE_STAIRWAY_TO_HEAVEN ||
                   game_state == STATE_BIRD_CAGE ||
                   game_state == STATE_CAGED_PILLARS ||
                   game_state == STATE_ANZU_SKY) {
            if (game_over) {
                draw_lose_screen(&ctx);
            } else if (credits_fading()) {
                /* AN ENDING, FADING TO THE CREDITS (src/credits.h). Nothing in the
                   room ticks, no menu, no HUD; it is drawn, frozen, because it is
                   what is being faded. */
                credits_fade_update();
                if (bad_ending || credits_fade_done()) {
                    begin_credits(&ctx);
                } else {
                    draw_current_area(&ctx, game_state);
                    credits_fade_draw(&ctx);
                }
            } else {
                /* Capture the area first: handle_menu_open may switch game_state
                   to STATE_MENU mid-frame, but the rest of this frame must keep
                   using the real area so the correct collision runs (otherwise
                   the kitchen would fall through to delivery-area collision and
                   its back-face push would catapult the player). */
                GameState area = game_state;
                /* While a camera-locked puzzle (drawers / stove / piano) owns
                   the screen, suppress the Start menu and the player weapon/HUD
                   overlays. */
                int puzzle = (area == STATE_2F_HALL && trick_drawers_puzzle_active()) ||
                             (area == STATE_KITCHEN_DINING && stove_puzzle_active()) ||
                             (area == STATE_INCINERATOR_ROOM && incinerator_panel_active()) ||
                             (area == STATE_THE_HEAD && arm_puzzle_active()) ||
                             (area == STATE_PIANO_ROOM && piano_puzzle_active()) ||
                             (area == STATE_PIANO_ROOM && anzu_puzzle_active()) ||
                             /* The Room of Arms' overhead shot of the arms
                                field. In THIS list and not the cutscene one
                                for the valve's reason — the whole payload of
                                the shot is its log line, and only `puzzle`
                                keeps the log box up. */
                             (area == STATE_ROOM_OF_ARMS && room_of_arms_examine_active()) ||
                             (area == STATE_ATTIC_EXIT && lightswitch_puzzle_active()) ||
                             (area == STATE_ATTIC_EXIT && exit_door_puzzle_active()) ||
                             /* The Greenhouse's pipe-button payoff: the shot of
                                the vine curtain winding into the roof. */
                             (area == STATE_GREENHOUSE && greenhouse_puzzle_active()) ||
                             /* ...and the same room's flood: the shot over the
                                nave while the sprinklers run. In THIS list and
                                not the cutscene one below for the East Hall
                                quake's reason — its arrival posts a log line
                                and only `puzzle` keeps the log box up. */
                             (area == STATE_GREENHOUSE && greenhouse_flood_active()) ||
                             /* The Keystone Maze's plinth picker, and the cut to
                                the keystone that ends the puzzle. */
                             (area == STATE_KEYSTONE_MAZE && keystone_plinths_active()) ||
                             /* The Valve Puzzle's board and the fit animation
                                after it. NOT area-qualified like its neighbours:
                                it is the one puzzle that lives in three rooms,
                                and it can only ever be active in one of them, so
                                the module's own flag is the whole test. It
                                belongs in THIS list rather than the cutscene one
                                below for the East Hall quake's reason — the fit
                                ends on a log line, and only `puzzle` keeps the
                                log box up. */
                             valve_puzzle_active() ||
                             /* The Hatch's keyhole board, the swing after the
                                second key, and the descent into the pit. In
                                THIS list rather than the cutscene one below for
                                the valve's reason: every beat of it lands on a
                                log line, and only `puzzle` keeps the log box
                                up — including the drop, which has the board's
                                own "A hatch..." still on screen behind it. */
                             (area == STATE_THE_HATCH && hatch_puzzle_active()) ||
                             /* The East Hall's collapse. A cutscene by shape,
                                but it belongs in THIS list and not the one
                                below: the quake's whole payload is a log line
                                ("You feel the ground shake violently") and only
                                `puzzle` keeps the log box up. The Attic Exit's
                                quake gets the same treatment by riding inside
                                exit_door_puzzle_active() on the line above. */
                             (area == STATE_EAST_HALL && east_hall_quake_active()) ||
                             /* ...and the Reception's, which is the same quake
                                with the same log line and belongs in the same
                                list for the same reason. */
                             (area == STATE_RECEPTION && reception_hadad_active()) ||
                             /* The Destiny Tablet's flight and word board. In
                                THIS list, not the cutscene one with its
                                siblings: a wrong answer's whole payload is the
                                log line "That doesn't make sense", and only
                                `puzzle` keeps the log box up (the board keeps
                                clear of it). Its solve scene is a cutscene,
                                below. */
                             (area == STATE_DESTINYS_CABIN &&
                              destiny_tablet_examining() && !destiny_tablet_scene()) ||
                             /* The Ninurta Statue's squares and picker: the
                                stove's board, so the stove's list. */
                             (area == STATE_HEAVENS_GATE && ninurta_statue_examining());
                int cutscene = (area == STATE_GARDEN_COURTYARD && rabisu_boss_cutscene()) ||
                               /* Asag's opening: the faint, the pan, the boils
                                  and the two lines of speech. In the CUTSCENE
                                  list and not the puzzle one — it posts no log
                                  line, and the subtitles are its own, drawn from
                                  asag_arena_draw(). A log box left up over it
                                  would park stale text across the scene, which
                                  is the same reason the Rabisu's reveal is
                                  here. */
                               (area == STATE_ASAG_ARENA && asag_boss_cutscene()) ||
                               /* ...and the two beats that follow it, in two
                                  other rooms: the catacomb doors sliding apart
                                  and the drop off the well. Both are in the
                                  CUTSCENE list for the same reason the opening
                                  is — neither posts a log line, so a log box
                                  left up over either would be parking stale
                                  text across a shot. */
                               (area == STATE_OUTSIDE_CATACOMBS && catacomb_open_active()) ||
                               (area == STATE_THE_HATCH && hatch_arrival_active()) ||
                               /* The Pit's descent: a camera move with no log
                                  line, so the cutscene list, like the drop off
                                  the well. */
                               (area == STATE_THE_PIT && the_pit_descent_active()) ||
                               (area == STATE_DELIVERY_AREA && delivery_intro_active()) ||
                               (area == STATE_LIBRARY_DESTROYED && hadad_library_cutscene()) ||
                               (area == STATE_REAR_GATE && hadad_grinder_cutscene()) ||
                               /* Adapa's death: the log line is posted as
                                  control returns, so the cutscene list. */
                               ((area == STATE_PIANO_ROOM ||
                                 area == STATE_LIBRARY) && adapa_death_cutscene()) ||
                               /* ...and Gula's, the same scene. */
                               (area == STATE_KENNELS && gula_death_cutscene()) ||
                               /* ...and Lamashtu's opening and death. */
                               (area == STATE_LAMASHTU_ARENA &&
                                lamashtu_boss_cutscene()) ||
                               /* ...and the Anzu's opening and death, and its
                                  second stage's opening. */
                               (area == STATE_BIRD_CAGE &&
                                anzu_boss_cutscene()) ||
                               (area == STATE_CAGED_PILLARS &&
                                anzu_boss2_cutscene()) ||
                               (area == STATE_ANZU_SKY &&
                                anzu_boss3_cutscene()) ||
                               /* ...and the Seal's scene. */
                               (area == STATE_SEAL && seal_cutscene()) ||
                               /* ...and Descent to Hell, which is nothing
                                  else. */
                               (area == STATE_DESCENT_TO_HELL) ||
                               /* ...and Hell Hath No Fury's fade up out of
                                  the Descent's white and its opening drop:
                                  no HUD over either. */
                               (area == STATE_HELL_HATH_NO_FURY &&
                                (hell_hath_no_fury_fading() ||
                                 hell_hath_no_fury_intro())) ||
                               /* ...and Sharur's Tablet's examine. The
                                  CUTSCENE list: it posts no log line, and the
                                  inscription is its own text at the foot of
                                  the screen, where a stale log box would sit
                                  over it. */
                               (area == STATE_SHARURS_TRIAL &&
                                sharur_tablet_examining()) ||
                               /* ...and the Wings Tablet's puzzle: its
                                  answers sit at the foot of the screen,
                                  where a stale log box would cover them. */
                               (area == STATE_WINGSCAPE &&
                                wings_tablet_examining()) ||
                               /* ...and the Lightning Tablet's: its cursor
                                  over the squares, then the solve's scene. */
                               (area == STATE_LIGHTNINGS_EDGE &&
                                lightning_tablet_examining()) ||
                               /* ...and the Destiny Tablet's solve: the words
                                  glowing in turn, then the shatter. */
                               (area == STATE_DESTINYS_CABIN &&
                                destiny_tablet_scene()) ||
                               /* ...and Destiny's Door's jewel ceremony: no
                                  log line, no HUD, no weapon in shot. */
                               (area == STATE_HEROS_PLINTH &&
                                heros_plinth_scene_active()) ||
                               /* ...and the Chamber of Destiny's plinth
                                  ceremony: no HUD, no weapon in shot. */
                               (area == STATE_CHAMBER_OF_DESTINY &&
                                destiny_plinths_active());
                if (!puzzle && !cutscene) handle_menu_open();
                {
                    int t0 = perf_ticks_now();
                    update_current_area(area);
                    perf_ticks_update = (perf_ticks_now() - t0) & 0xFFFF;
                }
                if (game_state == STATE_LOADING) {
                    /* >>> A SCENE TOOK A DOORLESS TRANSITION ON THIS FRAME, AND
                       THE ROOM MUST NOT BE DRAWN OVER THE TOP OF IT. <<< Asag's
                       ending leaves two rooms without using a door — the cut out
                       of the arena when the death's fade ends, and the cut out
                       of the Outside Catacombs when the facade has finished
                       opening — and begin_loading_transition() is what both of
                       them call. See the note on that function.

                       This is the title branch's move, and it has to be: STATE_
                       LOADING is about to block for several hundred milliseconds
                       reading the next room off the disc, and nothing reaches the
                       television until the flip at the bottom of the loop. So the
                       red screen has to be put up NOW, by the two-draws-two-flips
                       trick in show_loading_screen_now(), or the player sits
                       looking at the last frame of a cutscene for the whole wait.

                       AND IT REPLACES THE ROOM'S DRAW RATHER THAN FOLLOWING IT.
                       draw_loading_screen() lays its full-screen red tile at
                       ot[OT_LENGTH-1], the BACK of the table, so anything the
                       room had already queued would draw straight over the top
                       of it — a loading screen with a scene still showing
                       through. The HUD and the debug overlay go with it for the
                       same reason. */
                    /* ...EXCEPT THE SEAL'S HAND-OFF, which happens in the black
                       the arena has already faded to and must stay black: no
                       red screen. The frame is drawn as usual - black, and the
                       HUD the player still has - and STATE_LOADING flips onto
                       the black clear colour after it. */
                    /* ...and the Seal's own hand-off into Descent to Hell, out
                       of its scene's white: no HUD there, as there is none
                       over the scene. */
                    if (silent_transition) {
                        draw_current_area(&ctx, area);
                        if (!cutscene) {
                            draw_player_systems(&ctx);
                            hud_draw(&ctx);
                        }
                    } else {
                        show_loading_screen_now(&ctx);
                    }
                } else {
                    {
                        int t0 = perf_ticks_now();
                        draw_current_area(&ctx, area);
                        perf_ticks_draw = (perf_ticks_now() - t0) & 0xFFFF;
                    }
                    /* The HUD belongs to the player having the camera. While a
                       puzzle or cutscene owns it, the panel goes with it. */
                    if (!puzzle && !cutscene) {
                        draw_player_systems(&ctx);
                        hud_draw(&ctx);
                    } else if (puzzle) {
                        /* The camera is not the player's: no bars, no weapon box.
                           The log box alone stays, because puzzles post lines the
                           player has to read. A CUTSCENE gets nothing at all — log
                           lines no longer expire on their own, so leaving the box up
                           would park stale text over the Rabisu reveal and death. */
                        hud_draw_log_only(&ctx);
                    }
                    draw_debug_overlay(&ctx);
                }
            }
        }

        /* THE SOFT RESET (see soft_reset_allowed, above the main loop). Checked
           HERE, at the bottom of the dispatch rather than the top of the loop,
           because this is the spot the game-over screen's own exit occupies: the
           state the player was looking at has already updated and DRAWN for this
           frame, and the title takes over on the next one. Putting it at the top
           instead ran the title's branch on the same frame as the teardown —
           drawing the title letters over gameplay's black clear colour, and
           worse, stepping the title's input before the hook below had a chance
           to swallow the six buttons that are still held.

           The teardown itself is entirely the return-to-title hook's: this sets
           the two things game over sets and nothing more.

           THE EDGE DETECTOR COMES FIRST IN THE TEST on purpose: it has to see
           every frame, including the ones the quit is not allowed on, or its
           idea of "already held" goes stale across them. Holding the title's
           debug combo all the way through a level-select load would otherwise
           arrive in the room looking like a fresh press and bounce straight
           back out. */
        if (soft_reset_pressed() && soft_reset_allowed(game_state)) {
            reset_game(&ctx);
            game_state = STATE_TITLE;
        }

        /* CD-DA music: start once when leaving the title for gameplay, stop
           when returning to the title. In-game area transitions do their CD work
           inside STATE_LOADING, which suspends playback around it. */
        if (IS_FRONTEND(prev_state) && !IS_FRONTEND(game_state)) {
            if (game_state == STATE_DELIVERY_AREA) {
                /* This path enters delivery directly (no STATE_LOADING pass), so
                   everything that branch would have done has to happen here.
                   Geometry first: the arena may hold any room at all — the player
                   could have quit to the title from the Garden Courtyard — and
                   delivery's own mesh has not been resident since startup stopped
                   loading it. Music is not playing yet on this path, so the read
                   is uncontended. */
                delivery_load_geometry();
                loading_screen_pump(&ctx);
                /* >>> THE TEXTURE BANK, AND ON THIS PATH IT IS NOT AN
                   OPTIMISATION — IT IS WHERE THE MANSION'S ART FIRST ARRIVES.
                   <<< Startup no longer reads any texture's pixels; a
                   registration takes its TIM HEADER and nothing else, and the
                   pixels come when a bank is selected (src/texmgr.h). Every
                   other route into a room does that inside STATE_LOADING. This
                   one does not pass through it, so without this line the
                   delivery area would draw its first frame out of whatever was
                   in those VRAM pages — silently, because texmgr_upload() on an
                   unloaded entry does nothing.

                   It is also the mirror of the three frees below: a session that
                   reached the garden and came back to the title starts the new
                   game with the garden's bank in, and this is what puts the
                   mansion's back. Idempotent, so a cold boot pays for it once
                   and a repeat New Game pays nothing. */
                area_bank_sync(STATE_DELIVERY_AREA);
                loading_screen_pump(&ctx);
                /* Then the slots the conservatory may have streamed over in a
                   previous session segment. GPU idled first (pure LoadImage from
                   RAM, same rule as the loading branch). */
                DrawSync(0);
                delivery_restore_textures();
                /* ...and the spider pair, which STATE_LOADING streams on every
                   other route in. spiders_load_textures() used to do this at
                   startup off its own RAM copy; under banking there is no copy
                   until the line above ran, so the upload has to be here. */
                spiders_upload_textures();
                /* ...and the zombie pair, for the identical reason and since the
                   same commit: those two sprites are texmgr entries now rather
                   than a startup LoadImage (src/zombie.c), so like the spiders'
                   they hold no pixels until a bank containing them is in. */
                zombies_upload_textures();
                /* ...and the demon dogs' sheet. It is streamed on entry to the
                   rooms that have dogs, and this path does not pass through
                   STATE_LOADING where that happens. */
                demon_dogs_upload_texture();
                texmgr_loading_done();   /* the late-load window, as above */
                /* Same reason, for the sound banks: a session that reached the
                   Garden Courtyard and then went back to the title would
                   otherwise start the new game with the boss bank still in and
                   every monster in the house silent. */
                sound_bank_select(SND_BANK_HOUSE);
                /* ...and the boss's model, for the third time on that same
                   reasoning: this path does NOT go through STATE_LOADING, so a
                   session that reached the Garden Courtyard and then went back
                   to the title would otherwise start the new game still holding
                   104 KB of a boss it has just left behind. Idempotent, so the
                   usual cold-boot case does nothing. */
                rabisus_free_model();
                /* ...and Asag's, on identical reasoning. A session that reached
                   the arena and then went back to the title would otherwise
                   start the new game still holding 204 KB of a boss it has just
                   left behind. Idempotent, so a cold boot does nothing. */
                asags_free_model();
                lamashtus_free_model();   /* ...and Lamashtu's, the same way */
                anzus_free_model();       /* ...and the Anzu's, all three stages */
                anzu_enraged_free_model();
                anzu_enlightened_free_model();
                loading_screen_pump(&ctx);
                /* COLLISION, for the same "the arena may hold any room at all"
                   reason as the geometry above. These two install the delivery
                   area's wall list and floor zones; every other room's _init
                   overwrites both, so a session that reached any other room and
                   came back to the title would otherwise re-enter delivery
                   walking on the LAST room's walls and floor heights. It only
                   looked right on a cold boot because main()'s startup inits
                   happen to leave delivery's data in place.
                   The standoff is reset first for the same reason main.c resets
                   it before every room init: the garden rooms raise it, and
                   delivery wants the default back. */
                collision_set_wall_radius(0);
                collision_init();
                floor_zones_init();
                reset_game(&ctx);   /* fresh-start spawn/state */

                /* >>> AND PUT THE DOOR PANELS BACK, BECAUSE THIS PATH DOES NOT
                   GO THROUGH STATE_LOADING. <<< Every other arrival restores
                   them in that branch, keyed on the destination's bank; delivery
                   is the one room the game can enter directly from the front end
                   (New Game via the intro, or a title-screen Load Game straight
                   into it), so the line there never runs for it.

                   The route that makes this matter is real and short: play into
                   Chapter 3, where the Lumberer's sheet takes two of the panel
                   leaves (src/lumberer.h), quit to the title, start a New Game.
                   Without this the first double door in the house opens on a
                   slice of that creature. A no-op unless a lumberer upload has
                   actually happened. */
                door_anim_restore_panels();

                /* THE ARRIVAL SEQUENCE (src/delivery_intro.h): the camera walks
                   up to the yard's east fence from the grass outside and vaults
                   it into the starting spot. Armed HERE, after reset_game, which
                   would otherwise stamp the normal spawn back over the camera —
                   and gated on prev_state so it fires on a NEW GAME only. A
                   title-screen Load Game reaches this same block straight from
                   STATE_TITLE and must drop the player in unceremoniously. */
                if (prev_state == STATE_INTRO) delivery_intro_start();

                /* Delivery is built and takes the screen from the bottom of this
                   frame, so the loading screen is finished with. Cleared INSIDE
                   this branch, not outside it: a title-screen Load Game into any
                   OTHER room reaches this same block with game_state still
                   STATE_LOADING, and its load — the one that most needs the axe
                   — has not run yet. */
                loading_screen_up = 0;
            } else {
                /* Any other room: STATE_LOADING builds it, but the session starts
                   from the same clean slate. >>> NOT ONLY TIDINESS. <<< This is
                   what sets a Hard game's enemies down with twice the health: the
                   ones placed once for the whole game (the tentacles, the
                   rafflesias) take it from game_flags2 here, and the rest from it
                   as STATE_LOADING seeds their rooms. */
                reset_game(&ctx);
            }
            /* The room we are "coming from" is now the fresh start, not
               whatever room the previous session ended in. STATE_LOADING reads
               current_area to pick arrival spawns and to snapshot the outgoing
               room, and enemies read it for their per-room behaviour, so a
               stale value here mis-places the player on the first door
               transition of the new game and writes delivery's entities into
               another room's slot. */
            current_area = STATE_DELIVERY_AREA;
            world_new_game();       /* reset rooms; capture the fresh starting room */
            /* Loading into the delivery area enters it directly (no
               STATE_LOADING pass), so apply the staged save here, after
               reset_game's defaults. STATE_LOADING targets apply theirs at the
               end of the loading branch instead; no-op when not loading. */
            if (game_state != STATE_LOADING) {
                savegame_apply_pending();
                /* Delivery is entered directly, so its debug grants land here —
                   after reset_game() above, which clears the inventory. */
                debug_opts_apply_grants();
                /* Ownership is only known after the save/grants above, and
                   delivery_restore_textures() has just put the key back in the
                   slot the two share. Same rule as the STATE_LOADING branch:
                   once the pot is owned it stays resident so the menu icon is
                   right in every room. */
                if (copper_pot_owned()) {
                    DrawSync(0);
                    copper_pot_upload_texture();
                }
            }
            cdaudio_play(CDAUDIO_MUSIC_TRACK, 1);
        }
        if (!IS_FRONTEND(prev_state) && game_state == STATE_TITLE) {
            cdaudio_stop();
            /* Every route back to this screen arrives with buttons still down —
               Start from the game-over screen, Circle from the credits, all six
               of the soft-reset combo from a quit — and the title's edge
               detector would otherwise treat the release-and-repress of nothing as a fresh
               press. Swallow the lot. */
            title_input_arm();
            /* A session abandoned part way through Asag's ending must not arm a
               scene in the next one. See the latch's note. */
            ending_beat = ENDING_NONE;
            /* >>> THE BOSS MODELS GO BACK FIRST, AND THIS IS A CRASH FIX. <<<
               Both bosses are ROOM-SCOPED reads — 104 KB for the Rabisu, 204 KB
               for Asag — and the ONLY thing that frees them is the pass through
               STATE_LOADING that carries the player to another room. Quitting to
               the title does not go through it, and neither does DYING: the
               game-over screen calls reset_game() and sets STATE_TITLE directly,
               which lands here. So this path used to arrive still holding the
               boss.

               THAT WOULD BE A LEAK IF THE NEXT LINE DID NOT READ FROM THE DISC.
               It does. sound_bank_select() below mallocs a buffer per VAG and
               CdReads into it, and unlike src/asag.c's read_file() it has no
               stack guard — so with 204 KB of Asag still resident the intro
               bank's loads allocate up against the stack and DMA over it. The
               observed failure is exactly the one
               tools/ADDING_THE_ASAG_FIGHT.txt PART 6A describes: no bad free, no
               null pointer, just a smashed return address and a jump into
               nowhere. Measured here as `Encountered reserved opcode from
               0xcf73fca0` on the frame after Start was pressed on the game-over
               screen in Asag's arena — which is why dying to that boss looked
               like a game-over screen whose Start button did nothing.

               THE ORDER IS THE RULE src/asag.h ALREADY STATES: the free goes
               BEFORE the sound-bank swap, the load after it, because the peak is
               what matters and not the total. Getting it the other way round
               cost a crash at the Garden Courtyard's door once already.

               Both are idempotent, so this costs nothing on the paths that have
               no boss loaded. The New Game hook above frees the same two for the
               same reason and says so; this is the half of that fix that was
               missing, and the two are now symmetric.

               NOT WHILE ANYTHING STILL DRAWS FROM THEM. The Anzu's packets are in
               his model's own block (src/anzu_model.h): the last frame may still be
               on the GPU, and this one, already built, goes to it at the bottom of
               the loop. Freed under either, the GPU reads whatever is there next and
               hangs: the title then ran at half a frame a second. So this frame is
               dropped, and is blank. */
            DrawSync(0);
            ClearOTagR(ctx.buffers[ctx.active_buffer].ot, OT_LENGTH);
            ctx.next_packet = ctx.buffers[ctx.active_buffer].buffer;
            rabisus_free_model();
            asags_free_model();
            lamashtus_free_model();
            anzus_free_model();
            anzu_enraged_free_model();
            anzu_enlightened_free_model();
            /* Put the opening sequence's voice back in the shared SPU region,
               the way it was at boot. Doing it HERE — while the player is
               looking at the title with the drive idle — is what keeps the
               white flash instant on New Game: intro_start()'s own request is
               then always a no-op. (The read is safe because cdaudio_stop above
               has just freed the drive.) */
            sound_bank_select(SND_BANK_INTRO);
            /* The logo, whose VRAM the room just left may have been using.
               After the model frees (it mallocs) and before the music (it reads
               the disc). */
            title_load_logo();
            /* The title's piano again, once. AFTER the bank select, not before:
               that call is a CD read, and starting the music first would only
               make it suspend and resume the drive around it for nothing. */
            cdaudio_play(CDAUDIO_TITLE_TRACK, 0);
            /* Put the title's purple back. The screen we are coming from owns
               the clear colour and left its own in place — gameplay's black,
               or the game-over screen's red — and draw_title paints only the
               logo, so without this the title comes up in whatever
               colour the last screen happened to be using. Both buffers, since
               either may be the next one drawn into. */
            setRGB0(&ctx.buffers[0].draw_env, TITLE_BG_R, TITLE_BG_G, TITLE_BG_B);
            setRGB0(&ctx.buffers[1].draw_env, TITLE_BG_R, TITLE_BG_G, TITLE_BG_B);
        }
        cdaudio_update();
        prev_state = game_state;

        flip_buffers(&ctx);
    }

    return 0;
}