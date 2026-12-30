#ifndef ASAG_FIGHT_H
#define ASAG_FIGHT_H

#include <stdint.h>
#include "asag_arena.h"   /* ASAG_BOIL_COUNT/_LEFT/_RIGHT and the boils' geometry:
                             a caller that loops over the boils needs the count,
                             and every one of them already needs this header. */
#include "render.h"
#include "player.h"   /* enemy_hp */
#include "damage.h"   /* DamageType, for asag_boil_scale_damage() */

/* =========================================================================
   ASAG'S FIGHT — the combat AI, the boils, and everything the attacks throw.
   =========================================================================
   >>> WHY THIS IS A THIRD FILE AND NOT PART OF EITHER EXISTING ONE. <<<
   tools/ADDING_A_BOSS_ENCOUNTER.txt STEP 1 splits a boss in two: the BODY
   (model, animation, damage, collision and the combat AI) and the DIRECTOR
   (camera, lights, subtitles, music, the seal, the death sequence). That split
   is right and this file does not break it — it is the BODY half's combat AI,
   living in its own translation unit because src/asag.c's half was already 900
   lines of model and animation and its header opens by saying, in capitals,
   that it is not the fight and decides nothing.

   So the division is:

     src/asag.c        the mesh, the clips, the position track, the collider and
                       the four geometry accessors. Still decides nothing.
     src/asag_fight.c  THIS. Health, exposure, the two boils, the attack loop
                       and every attack's effect and damage. Would work
                       unchanged if the opening scene were deleted.
     src/asag_boss.c   the encounter script: the opening scene, the handover,
                       and the death sequence. Owns the camera.

   The traffic between them is small and one-way in each direction: the director
   calls asag_fight_begin() when it hands the player their camera back and
   watches asag_fight_dying() to know when to start the death; the fight calls
   into src/asag.c and src/asag_arena.c and knows nothing about a camera.

   ---- THE FIGHT, AS BRIEFED ------------------------------------------------
   ASAG has 20 HP and is INVULNERABLE except while his head is EXPOSED. Hitting
   the body never does anything; while exposed, any contact with the head
   counts. Every weapon does 1.

   THE ATTACK LOOP runs forever:

       LASER -> idle 2 s -> SLAM -> idle 2 s -> VOMIT -> idle 2 s -> (repeat)

   (The idle was the briefed FOUR seconds and has been halved; AF_T_IDLE in the
   .c says what else that changes.)

   THE TWO BOILS are the way in. Each has 3 HP. Burst one and its lights go out
   and it throws three puss balls; it comes back to full 30 s later. Burst BOTH
   and Asag FAINTS — which is the long exposure — and both restore timers
   restart from zero at that moment.

   >>> THE FAINT IS AN INTERRUPT AND NOT A QUEUED ONE. <<< It takes over on the
   frame the second boil pops, whatever he was in the middle of, and the loop
   picks up at the move AFTER the one it cut into. It used to wait for the
   running attack to finish, which made the reward for the hardest shot in the
   fight land up to four seconds later and read as unreliable. See
   af_begin_faint() in the .c.

   THE PUSS BALLS REACH THE FAR END OF THE ARENA, which is not a detail either:
   at their first speed they died about halfway down it and the landing was a
   safe place to burst a boil from. See AF_PUSS_SPEED.

   EXPOSURE, all four windows:
       LASER    never
       SLAM     from the first frame until 0.5 s before the clip ends
       VOMIT    from the first frame until 0.5 s before the clip ends
       FAINT    from the first frame until 1.0 s before the clip ends

   >>> THE VOMIT'S END IS THE ONE ASSUMPTION IN THAT TABLE. <<< The brief gives
   the half-second rule for the slam and says only "as soon as this attack
   starts Asag becomes exposed" for the vomit. The slam's rule is reused; it is
   AF_EXPOSE_LEAD in the .c and it is one constant to change.

   ---- WHAT THE ATTACKS DO, AND WHERE --------------------------------------
   >>> EVERY ATTACK HITS A THIRD OF THE ARENA, NOT A RADIUS. <<< The grid is
   15 x 15, so a third is exactly five rows or five columns:

       LASER   THE LANDING THIRD, rows 0..4 (z 0..933). The beam rakes across
               it and sets it ALL alight; it burns for 3 s and standing on lit
               floor is what hurts.                                   30 damage
       SLAM    ASAG'S THIRD, rows 10..14 (z 1867..2800), PLUS THE MIDDLE ROW'S
               TWO FLANKS - an L opening toward the landing. Four boulders fall
               in it: two either side of him and two out in the flanks.
                                                                      20 damage
               ...plus the head itself, which lands at z=1487 and hurts anyone
               caught under it.                                       20 damage
       VOMIT   THE CENTRE LANE, columns 5..9 (x -500..500), from the back wall
               to the landing, PLUS THE WHOLE MIDDLE ROW across it - a plus.
                                                           20 damage and POISON
       PUSS    a thrown ball, and the one thing here that is not a zone: three
               of them out of each bursting boil.                     10 damage

   THE THREE ZONES COVER DIFFERENT GROUND AND THAT IS THE WHOLE LOOP. The laser
   drives the player FORWARD off the landing; the boulders drive them BACK off
   Asag's end; the vomit splits the room LEFT/RIGHT.

   >>> THE SLAM AND THE VOMIT GREW INTO THE MIDDLE ROW'S FLANKS BECAUSE NOTHING
   REACHED THEM. <<< Read the arena as the 3x3 the thirds make it, numbered from
   Asag's end: the slam had 1-2-3, the laser 7-8-9 and the vomit 2-5-8, which
   left SQUARES 4 AND 6 hit by nothing at all and gave the player a seat to
   fight the whole boss from. The .c has the full argument and the leftover
   table. Change one zone and check it against the other two AND against what
   none of them covers - the second half is the one that was missed.

   All damage figures are PERCENTAGES OF MAX_HEALTH and therefore flat amounts,
   which is how every other attack in this game works.

   THE FLOOR SAYS WHERE. Each zone lights its own polygons while it is live -
   burning orange for the laser, light blue for the slam, green for the vomit -
   and the damage test is the same set of cells, so what is lit and what hurts
   cannot disagree.

   ---- WHERE THE NUMBERS CAME FROM ------------------------------------------
   >>> EVERY PLACEMENT IN THE .c WAS MEASURED OFF THE CLIPS, NOT CHOSEN. <<<
   Asag cannot turn — his vertices are baked in world space (src/asag.h) — so an
   attack lands where the animator put his head and nowhere else, and the only
   thing code can aim is the part that leaves him. Dumping the .pva files frame
   by frame with the position track applied gives, for each clip, the tick at
   which the head settles and where:

       LASER   settles t 75    at x   65  y -850  z 1923   (held to t 280)
       SLAM    settles t 112   at x  -15  y  -66  z 1487   ON THE FLOOR
       VOMIT   settles t 112   at x  -20  y -625  z 1657   twitches t 150-265
       FAINT   settles t 150   at x  -10  y -170  z 1929   near the floor

   Those are why the slam is the attack the axe can answer (the head comes to
   the floor in front of the player) and why the laser is the one that has to
   sweep (its head never leaves the back half of the room, so a fixed beam would
   be dodged by standing anywhere).

   Re-measure them if the clips are ever re-baked. The command is in the .c.
   ========================================================================= */

/* ---- Lifetime -------------------------------------------------------------
   asag_fight_reset() is called from asag_boss_reset(), i.e. on every arrival,
   and puts the whole fight back to its start — full health, both boils lit and
   whole, nothing in flight, no attack running. It does NOT start the fight:
   the opening scene runs first and hands over.

   asag_fight_begin() is that handover, called from the last frame of
   ABE_HANDOVER. The loop starts on the laser, as briefed.

   asag_fight_stop() parks everything: the attack loop stops, every projectile
   and every burning cell is cleared, and the boils go dark. The death sequence
   calls it so that nothing the boss threw can still be in the air while it
   comes apart — tools/ADDING_A_BOSS_ENCOUNTER.txt STEP 12 asks for exactly one
   call that does this rather than a field cleared at each call site. */
void asag_fight_reset(void);
void asag_fight_begin(void);
void asag_fight_stop(void);

/* 1 while the attack loop is running. False before the handover and from the
   moment health hits 0. */
int  asag_fight_active(void);

/* One game frame of the fight. Call from main.c's free-play branch for this
   room, after asag_boss_update() and asag_update() — it reads the pose those
   two leave, and an attack's effects must line up with the frame the player is
   looking at rather than the one before it. Safe with no model loaded, safe
   before the handover, and safe during the death. */
void asag_fight_update(void);

/* ---- Health and vulnerability ---------------------------------------------
   >>> asag_exposed() IS THE WHOLE OF THE FIGHT'S DIFFICULTY AND EVERY WEAPON
   MUST ASK IT. <<< src/asag.h's asag_head_box() says where the head is; this
   says whether hitting it does anything. A weapon that tests only the box
   damages a boss the brief makes invulnerable for most of the fight, and
   nothing on screen would say why it was working.

   asag_damage() is the one entry point. It ignores everything while not
   exposed, while not fighting, and once dying — so a call site does not have to
   re-check any of that. */
#define ASAG_MAX_HEALTH  enemy_hp(20)

int     asag_exposed(void);
int32_t asag_health(void);
void    asag_damage(int32_t amount);

/* ---- `dying` vs `dead`, which are two flags and not one --------------------
   tools/ADDING_A_BOSS_ENCOUNTER.txt STEP 11. `dying` goes up the instant health
   reaches 0: the attack loop stops, nothing he threw can still hurt anyone, the
   health bar goes away and every weapon skips him — but THE BODY IS STILL
   DRAWN, because that is the whole point of a death sequence. `dead` is set by
   the DIRECTOR at the end of the fade, and means gone.

   The director owns the transition between them; this module only reports. */
int  asag_fight_dying(void);
int  asag_fight_dead(void);
void asag_fight_set_dead(void);

/* ---- The boils, as targets ------------------------------------------------
   The eight polygons the arena already draws, in two clusters of four, with
   3 HP each. See asag_arena.h for where they are and gen_asag_arena_tex_map.py
   for how the two clusters are told apart.

   asag_boil_target() fills the (centre, half-width, half-height) cylinder the
   weapon layer tests, and returns 0 for a boil that is currently BURST — which
   is what makes a burst one un-shootable rather than merely dark.

   >>> AND A SHOT AT A BOIL MUST BE CLEARED SHORT OF IT. <<< The boil faces sit
   at z=2734 and the collision proxy's back wall is at z=2700, i.e. 34 units in
   FRONT of them: the proxy is a rectangle and the lumps stand proud of the
   visual wall it approximates. So weapon_aim_clear() out to the boil's own
   depth reports every shot blocked, by a wall that is standing inside the thing
   being aimed at. This is the runbook's mistake 2 wearing a different hat — the
   arena's own geometry eating the shots that define the fight — and the fix is
   to clear the line to just short of that wall instead of past it.

   ASAG_BOIL_CLEAR_BACKOFF is that "just short". >>> AND IT IS MEASURED IN Z,
   NOT ALONG THE CROSSHAIR, WHICH IS THE WHOLE OF THE FIX BELOW. <<< It was a
   flat 80 world units subtracted from the target's depth, and that is only
   correct for a shot taken square on to the wall. Step off the axis and the
   line to the boil crosses z=2700 a LONG way short of it: the ray covers the
   34-unit gap in 34/cos(theta) of its own length, so at 45 degrees off the
   wall's normal it needs 48, at 63 degrees 75, and at 71 degrees 104 — past the
   flat 80, and the shot is reported blocked by the wall standing inside the
   target.

   THE GRAVE-OLVER HID IT AND THE HELLUMINATOR COULD NOT. The gun reaches 4000
   and is fired from down the arena, where the angle is shallow and 80 is
   always enough. The lantern reaches 1800, so the player has to walk up to the
   back of the room to burn a boil — and from there almost every position that
   is not directly in front of it is past 63 degrees. Standing at (-589, 2034)
   and aiming at the right-hand boil is 71 degrees and was simply dead. That is
   the "it only works looking straight on" this replaces.

   asag_boil_clear_depth() is the angle-independent form and it is exact rather
   than generous: the wall gap and the ray's total Z travel are BOTH covered at
   the same rate along the line, so the fraction of the shot to give up is
   (backoff / (boil_z - cam_z)) whatever the heading — no trigonometry and no
   per-angle fudge. It hands back the depth to pass weapon_aim_clear(), and
   both the gun and the lantern must use it. */
#define ASAG_BOIL_CLEAR_BACKOFF  80

/* ---- ...AND A BOIL IS REACHABLE FURTHER THAN ANYTHING ELSE IN THE GAME -----
   >>> THE SECOND HALF OF "IT ONLY WORKS LOOKING STRAIGHT ON", AND THE BACKOFF
   ABOVE WAS ONLY THE FIRST. <<< Fixing the clear test made every ANGLE work
   from a given spot. It did nothing about the spots themselves, and the lantern
   is still the weapon that cannot reach: HELL_RANGE is 1800, and it is applied
   as a RADIUS while the argument for it was about DEPTH — "the boils are 2400
   from the landing, so the player has to walk most of the way up the arena"
   (src/helluminator.c). In a room 3000 WIDE, the sideways component eats the
   budget before the walk does.

   MEASURED, by sweeping the arena floor in a headless build and running the
   real weapon_aim_in_circle / asag_boil_clear_depth / weapon_aim_clear on every
   cell. The clear test never once failed — the backoff above is doing its job —
   and every failure was the range:

       standing at x=1200, the LEFT boil is unreachable at ANY depth  (dx 1900)
       standing at x=-1200, the RIGHT boil is unreachable at any depth (dx 2100)

   The vomit is what makes that bite rather than being a curiosity: its zone is
   the CENTRE LANE, so the attack loop's job is to drive the player out to the
   flanks — to exactly the x where the far boil goes dead. The player stands at
   the back wall, level with a lit boil, with the crosshair on it, and the flame
   does nothing and says nothing.

   SO THE BOILS GET THEIR OWN REACH, beside their own backoff and their own
   weakness table. 2400 is the worst case over the whole BACK THIRD — the
   corner at (-1305, 1867) is 2369 from the right boil, and 1305 is the furthest
   out the perimeter's 195-unit standoff lets the player stand.

   >>> IT DOES SOFTEN THE TRADE AND THAT WAS THE CHOICE MADE. <<< A radius
   cannot separate "2369 from the far corner of the back third" (must work)
   from "1801 from the front edge of the landing third" (used not to), because
   the first number is bigger. So 2400 also buys the player a burn from z=933
   standing square in line with a boil. That is the front edge of the LASER's
   own five rows, not a safe seat, and src/helluminator.c says in as many words
   that the reach trade is "the room's geometry making it, not a rule written
   anywhere" — an emergent limit worth less than a weapon that answers when it
   is pointed at a target.

   asag_boil_reach() is the one place the rule lives, and BOTH weapons ask it,
   exactly as both ask asag_boil_clear_depth(). It returns the weapon's own
   range whenever that is already longer, so the Grave-olver's 4000 is untouched
   and the gun needs no special case of its own. Nothing outside the boils is
   affected: this is not a change to HELL_RANGE. */
#define ASAG_BOIL_REACH  2400

int  asag_boil_target(int which, int32_t *cx, int32_t *cy, int32_t *cz,
                      int32_t *half_w, int32_t *half_h);
int32_t asag_boil_clear_depth(int32_t boil_z, int32_t depth);
int32_t asag_boil_reach(int32_t weapon_range);
void asag_boil_damage(int which, int32_t amount);

/* Scale a hit by the BOILS' weaknesses (see damage.h and the table in
   asag_fight.c). Asag's HEAD has no such call and no table — "every weapon
   deals 1x damage to Asag" still holds for it; the boils are the exception,
   and they are 3x weak to holy fire so that one second of Helluminator bursts
   one. Both the gun and the lantern go through here. */
int32_t asag_boil_scale_damage(int32_t base, DamageType type);

/* ---- Drawing --------------------------------------------------------------
   asag_fight_draw() is everything the fight puts in the WORLD: the laser beam
   and its burning trail, the slam's marker pools and the boulders falling into
   them, the vomit's spray, and the puss balls. All of it additive, all of it in
   world space, so it wants the PLAIN camera view matrix — which is what
   asag_arena_draw() has loaded and what src/asag.c's body draw leaves alone.

   asag_fight_draw_bar() is Asag's health bar, which projects a world point and
   so wants the same matrix, but is drawn LAST of the two so it sits in front of
   whatever the attacks lit up. Both are no-ops outside the fight.

   THE BAR IS THE RABISU'S, EXACTLY: two seconds of a RED bar when something
   connects, and nothing the rest of the time. It is deliberately NOT an
   exposure read-out - that was tried, in green, and dropped. What tells the
   player a hit landed is the BODY, which flashes red the same way the Rabisu's
   does (asag_set_hit_glow in src/asag.h), and what tells them he is vulnerable
   is the attack he is playing.

   >>> asag_fight_draw_bar() DRAWS THREE BARS, NOT ONE. <<< The two BOILS carry
   the same bar, on the same rule, and they are the more useful pair: a boil has
   3 HP against Asag's 20 and is what the player actually spends the fight
   shooting, so without one a boil at 3 and a boil at 1 looked identical. They
   are narrower (40 px against 60) because two of them share a wall, and they
   are not drawn for a BURST boil - a bar over a dark organ is the same mistake
   as a bar over a corpse. One call site, because the three are one piece of UI
   and the projection they share has four separate traps in it; see the .c. */
void asag_fight_draw(RenderContext *ctx);
void asag_fight_draw_bar(RenderContext *ctx);

#endif /* ASAG_FIGHT_H */
