#include "collision.h"
#include "title.h"
#include "texmgr.h"
#include "overlay.h"
#include "rabisu.h"

/* THE RABISU: THE PART THAT IS ALWAYS IN RAM. Its record, which world.c saves and the
   weapons walk, and its skin's registration. The rest, src/rabisu.c and
   src/rabisu_boss.c, is on the disc until its courtyard is entered (src/overlay.h). */
Rabisu rabisus[MAX_RABISUS];
int    rabisu_count = 0;

/* The boss's one skin, via texmgr rather than a private RAM copy (the rule in
   tools/ADDING_A_3D_ENEMY.txt STEP 3 for a textured model). Its VRAM slot at
   (704,256) is the boss's alone — nothing else streams over it — so it is
   uploaded ONCE at startup and stays resident, and no room needs a
   rabisus_upload_textures() on its transition.

   -1 until registered, which is also what a failed registration leaves behind
   (texmgr's cap fails SILENTLY); the draw falls back to the flat-colour path
   on that value rather than drawing the model in whatever art happens to sit
   at tpage 0. */
int rabisu_tex = -1;

/* Startup: the SKIN only. >>> THE MODEL AND THE CLIP ARE NO LONGER LOADED HERE.
   <<< See rabisus_load_model below for where they went and why. */
void rabisus_load_assets(void) {
    /* BANK: the skin is RESTORED by garden_courtyard_upload_textures, which every garden room runs. Derived, not guessed - py tools/check_tex_banks.py
       walks the uploader call graph and fails the build if this is short. */
    texmgr_set_bank(TEXBANK_GARDEN | TEXBANK_RABISU | TEXBANK_WEST_GARDEN);
    /* Uploaded on entry to every room that can see this VRAM slot, by
       rabisus_restore_texture() below - which garden_courtyard_upload_textures()
       runs at the head of the courtyard's, the Stables' and the Greenhouse's
       chains, because the Greenhouse's vines share the page.

       >>> IT USED TO UPLOAD HERE TOO, AT STARTUP, AND THAT LINE IS GONE. <<<
       Under banking there is nothing to upload at this point: a registration
       takes the TIM header and no pixels, and the pixels arrive with the bank
       (src/texmgr.h), so the call would have been a silent no-op. The entry-time
       hook was always the one doing the real work - the startup upload only ever
       covered the frames before the first transition, and there are none in the
       one room this is drawn in. */
    rabisu_tex = texmgr_register("\\TEX\\RABISU.TIM;1");
}

/* PUT THE SKIN BACK. x704 y256 stopped being the boss's alone when the
   Greenhouse's vine curtain took the page (it was the cheapest full 8bpp page
   left in the garden-west bank — every other one carried the Anzu tiles, the
   kitchen's resident set, the global door-panel art or stn_gls). The boss fights
   in the Garden Courtyard, which the player reaches by walking back out of the
   Greenhouse, so that room's uploader calls this on the way in.

   It is one LoadImage off the RAM copy texmgr_register already keeps — no CD
   access, so it is safe on a transition — and a no-op if the registration failed
   (past texmgr's cap), which is the same condition the draw already falls back
   on. See tools/VRAM_MAP_GARDEN_WEST.txt. */
void rabisus_restore_texture(void) {
    if (rabisu_tex >= 0) texmgr_upload(rabisu_tex);
}

uint32_t rbs_rng = 0x9E3779B9u;

void rabisus_init(void) {
    /* Placements are seeded on a room's first entry by the world system (see
       world_enter in world.c). The array starts empty. */
    rabisu_count = 0;
    rbs_fireballs_reset();
}

void rabisus_reset(void) {
    rabisu_count = 0;
    rbs_fireballs_reset();
}

/* Put a slot into its pristine, full-health, spawn-point state. The spawn and
   the area tag are read out of the slot first and put back, so this is the one
   routine both the initial placement and every later rest go through — there
   is no second list of fields to keep in step. */
static void rbs_reset_state(Rabisu *r) {
    int32_t sx = r->spawn_x, sy = r->spawn_y, sz = r->spawn_z;
    GameState area = r->area;

    *r = (Rabisu){0};
    r->x = sx; r->y = sy; r->z = sz;
    r->spawn_x = sx; r->spawn_y = sy; r->spawn_z = sz;
    r->health = RBS_MAX_HEALTH;
    r->active = 1;
    r->area   = area;
    /* Looking down world +Z until the first update turns it toward the player.
       The negation matches the one the steering applies, so this seed agrees
       with every value that follows it — set it to +ONE and the boss spends
       its first frame, and the whole of its dormant wait, pointing the way it
       used to before the yaw was corrected. */
    r->face_s = 0;
    r->face_c = RBS_FACE_BACKWARD ? -ONE : ONE;
    /* Solid and unclipped. The zero-fill above would otherwise leave it fully
       burnt out AND cut off at world y=0 — invisible twice over from the moment
       it was placed. */
    r->fade   = 256;
    r->clip_y = RBS_NO_CLIP;
    /* Dormant until the encounter director says otherwise: a boss must not
       start throwing fireballs while its own reveal cutscene is playing. */
    r->ai_state = RBS_AI_DORMANT;
}

int rabisu_add(int32_t x, int32_t ground_y, int32_t z, GameState area) {
    if (rabisu_count >= MAX_RABISUS) return -1;
    int i = rabisu_count++;
    Rabisu *r = &rabisus[i];
    /* The anchor is the model's UNDERSIDE — the lowest point it reaches across
       the WHOLE animation, not in one pose — so the hover height is just a
       subtraction (-Y is up) and the boss never dips below it mid-flap.
       RBS_FOOT_OFF, which cancels the model's authored origin offset, belongs
       to the DRAW: folding it in here would make every other user of r->y (the
       hit box, the melee reach, the collision cylinder) silently wrong by that
       amount. */
    r->spawn_x = x;
    r->spawn_y = ground_y - RBS_HOVER;
    r->spawn_z = z;
    r->area    = area;
    rbs_reset_state(r);
    return i;
}

void rabisus_rest(void) {
    int i;
    for (i = 0; i < rabisu_count; i++) {
        Rabisu *r = &rabisus[i];
        if (!r->active || r->dead) continue;
        rbs_reset_state(r);
    }
    /* Fireballs are transient and area-scoped; a boss put back at its spawn
       must not still have one of its shots in the air. */
    rbs_fireballs_reset();
}

/* Kill every living Rabisu tagged to `area`, SILENTLY: no blood burst, no death
   sequence, no explosion. It is for a room being emptied by the story rather
   than by the player — the East Hall once FLAG_HADAD_TWO is set (east_hall.h) —
   and it runs during a transition, with nobody there to see or hear it.

   >>> BOTH FLAGS, NOT JUST `dying`. <<< A killing BLOW sets `dying` alone and
   hands the body to the encounter director for nine seconds of coming apart
   (rbs_damage_sfx). There is no director here and no one watching, so this skips
   straight to `dead` — the state that means "gone", which every loop skips,
   rabisus_rest() refuses to stand back up, and world.c's save delta records
   (rabisus_dead). */
void rabisus_kill_area(GameState area) {
    int i;
    for (i = 0; i < rabisu_count; i++) {
        Rabisu *r = &rabisus[i];
        if (!r->active || r->area != area || r->dead) continue;
        r->health = 0;
        r->dying  = 1;
        r->dead   = 1;
        /* Anything it had in the air dies with it — a shockwave mid-expansion
           would otherwise still be hitting the player on the far side of the
           transition. */
        rabisu_go_dormant(r);
    }
}

/* THE GLOW'S CLOCK TICKS WITH OR WITHOUT A RABISU: Asag's lights run on it too, and
   every room's update calls this. */
void update_rabisus(void) {
    if (DEBUG_EXPERIMENT() == DBG_EXP_NO_AI) return;
    rabisus_update_all();
    rbs_glow_clock++;
}
