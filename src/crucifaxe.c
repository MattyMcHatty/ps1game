#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <psxgpu.h>
#include <psxgte.h>
#include <psxpad.h>
#include <psxcd.h>
#include <inline_c.h>
#include <smd/smd.h>
#include "render.h"
#include "camera.h"
#include "vampire.h"
#include "particles.h"
#include "crucifaxe.h"
#include "asag.h"
#include "asag_fight.h"
#include "weapon.h"
#include "crate.h"
#include "title.h"
#include "demondog.h"
#include "zombie.h"
#include "spider.h"
#include "crawler.h"
#include "sound.h"
#include "fatdoor.h"
#include "vines.h"
#include "tentacle.h"
#include "rafflesia.h"
#include "mushroom.h"
#include "lumberer.h"
#include "nessie.h"
#include "ahriman.h"
#include "golem.h"
#include "column.h"
#include "living_statue.h"
#include "hadad.h"
#include "creep.h"
#include "lms_creep.h"
#include "maggot.h"
#include "crib.h"
#include "sharur_tablet.h"
#include "gula.h"
#include "lamashtu.h"
#include "anzu.h"

static SMD  *crucifaxe_smd  = NULL;
static void *crucifaxe_buff = NULL;

int swing_timer    = 0;
/* What one connected swing takes off an enemy, in that enemy's own swing units
   (1 for most, AHR_HP_SCALE/GLM_HP_SCALE for the two that count half points).
   1 for the Crucifaxe; SHARUR raises it to 2 for the length of its own tick
   (src/sharur.c) - "double damage to every enemy" - and puts it back. Every
   hit path below and every module's *_try_hit() reads it, so no enemy can be
   missed by a Sharur that forgot one. */
int melee_damage   = 1;
static int square_prev          = 0;   /* Square state last frame, for edge-detect */
static int hit_this_swing       = 0;
static int crate_hit_this_swing = 0;
static int shtab_hit_this_swing = 0;   /* Sharur's Tablet: one blow per swing */
static int ddog_hit_this_swing  = 0;
static int zomb_hit_this_swing  = 0;
static int spdr_hit_this_swing  = 0;
static int fatdoor_hit_this_swing = 0;
/* Vine curtains get their own per-swing latch rather than sharing the fat
   door's: the two families are independent, and one swing that reaches both
   should damage both. */
static int vine_hit_this_swing    = 0;
static int tent_hit_this_swing  = 0;
static int raf_hit_this_swing   = 0;
static int crw_hit_this_swing   = 0;
static int msh_hit_this_swing   = 0;
static int lmb_hit_this_swing   = 0;
static int nss_hit_this_swing   = 0;
static int ahr_hit_this_swing   = 0;
static int glm_hit_this_swing   = 0;
static int col_hit_this_swing   = 0;
static int gula_hit_this_swing  = 0;
static int lms_hit_this_swing   = 0;
static int anz_hit_this_swing   = 0;
static int lst_hit_this_swing   = 0;
static int had_hit_this_swing   = 0;
static int crp_hit_this_swing   = 0;
static int lcr_hit_this_swing   = 0;
static int mgt_hit_this_swing   = 0;
/* The crib gets its own per-swing latch and does NOT share the creeps'. One
   swing should be able to kill a creep AND wake the cot it is standing beside;
   they are independent things that happen to be in the same alcove. */
static int crib_hit_this_swing  = 0;
static int asag_hit_this_swing  = 0;

void crucifaxe_init(void) {
    CdlFILE file;
    if (!CdSearchFile(&file, "\\CRFAXE.SMD;1")) return;
    int sectors    = (file.size + 2047) / 2048;
    crucifaxe_buff = malloc(sectors * 2048);
    if (!crucifaxe_buff) return;
    CdControl(CdlSetloc, &file.pos, NULL);
    CdRead(sectors, (uint32_t *)crucifaxe_buff, CdlModeSpeed);
    CdReadSync(0, NULL);
    crucifaxe_smd = smdInitData(crucifaxe_buff);
}

extern volatile uint8_t pad_buff[2][34];
extern volatile size_t  pad_buff_len[2];

void update_crucifaxe(void) {
    /* Edge-detect Square so the axe swings ONCE per press — holding it no longer
       auto-repeats. The swing_timer==0 gate already blocks a new swing until the
       current swing+return animation finishes (SWING_TOTAL frames), so that whole
       animation doubles as the cooldown: a fresh press is required after it.
       The slow return is sized to be the whole cooldown (crucifaxe.h). */
    int square_held = 0;
    if (pad_buff_len[0]) {
        PadResponse *pad = (PadResponse *)pad_buff[0];
        square_held = (~pad->btn & PAD_SQUARE) ? 1 : 0;
    }
    int square_just = square_held && !square_prev;
    square_prev = square_held;

    if (game_state != STATE_MENU && swing_timer == 0 &&
        square_just)
        melee_start_swing();
    melee_swing_tick(1);
}

/* ---- The swing, shared with SHARUR ----------------------------------------
   Split out of update_crucifaxe() when Sharur arrived (src/sharur.c): the same
   swing, the same hit tests, the same latches. Sharur differs only in STEP -
   swing_timer advances 2 a frame, so the hit window (1,3,5,7) and the return
   both take half as long - and in melee_damage. Advancing the timer rather
   than shortening SWING_DURATION keeps every reader of swing_timer (the
   Rabisu's and Nessie's parry windows) right without touching them. */
void melee_start_swing(void) {
    {
        swing_timer            = 1;
        hit_this_swing         = 0;
        crate_hit_this_swing   = 0;
        shtab_hit_this_swing   = 0;
        ddog_hit_this_swing    = 0;
        zomb_hit_this_swing    = 0;
        spdr_hit_this_swing    = 0;
        fatdoor_hit_this_swing = 0;
        vine_hit_this_swing    = 0;
        tent_hit_this_swing    = 0;
        raf_hit_this_swing     = 0;
        crw_hit_this_swing     = 0;
        msh_hit_this_swing     = 0;
        lmb_hit_this_swing     = 0;
        nss_hit_this_swing     = 0;
        ahr_hit_this_swing     = 0;
        glm_hit_this_swing     = 0;
        col_hit_this_swing     = 0;
        gula_hit_this_swing    = 0;
        lms_hit_this_swing     = 0;
        anz_hit_this_swing     = 0;
        lst_hit_this_swing     = 0;
        had_hit_this_swing     = 0;
        crp_hit_this_swing     = 0;
        lcr_hit_this_swing     = 0;
        mgt_hit_this_swing     = 0;
        crib_hit_this_swing    = 0;
        asag_hit_this_swing    = 0;
        sound_play(SFX_SWING);
    }
}

void melee_swing_tick(int step) {
    if (swing_timer > 0) {
        if (swing_timer <= SWING_DURATION && !hit_this_swing && vampire_health > 0) {
            int32_t dx     = vampire_x - cam_x;
            int32_t dy     = vampire_y - cam_y;
            int32_t dz     = vampire_z - cam_z;
            int32_t dist2d = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
            int32_t dist3d = dist2d + (dy < 0 ? -dy : dy);
            if (dist3d < SWING_RANGE) {
                int32_t dot = ((int32_t)dx * isin(cam_rot) +
                               (int32_t)dz * icos(cam_rot)) >> 12;
                if (dot > 0) {
                    vampire_kb_vx    = dist2d > 0 ? (dx * KNOCKBACK_SPEED) / dist2d : 0;
                    vampire_kb_vz    = dist2d > 0 ? (dz * KNOCKBACK_SPEED) / dist2d : 0;
                    vampire_health -= melee_damage;
                    if (vampire_health <= 0)
                        spawn_blood_burst(vampire_x, vampire_y, vampire_z);
                    vampire_hit_timer = VAMPIRE_BAR_TIMER_MAX;
                    hit_this_swing = 1;
                }
            }
        }
        /* Demon dog hit — checked independently of vampire hit */
        if (swing_timer <= SWING_DURATION && !ddog_hit_this_swing) {
            int di;
            for (di = 0; di < demon_dog_count; di++) {
                DemonDog *d = &demon_dogs[di];
                if (!d->active || d->state == DDOG_DEAD) continue;
                int32_t dx     = d->x - cam_x;
                int32_t dy     = d->y - cam_y;
                int32_t dz     = d->z - cam_z;
                int32_t dist2d = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
                int32_t dist3d = dist2d + (dy < 0 ? -dy : dy);
                if (dist3d < SWING_RANGE) {
                    int32_t dot = ((int32_t)dx * isin(cam_rot) +
                                   (int32_t)dz * icos(cam_rot)) >> 12;
                    if (dot > 0) {
                        d->kb_vx = dist2d > 0 ? (dx * DDOG_KNOCKBACK) / dist2d : 0;
                        d->kb_vz = dist2d > 0 ? (dz * DDOG_KNOCKBACK) / dist2d : 0;
                        d->health -= melee_damage;
                        d->hit_timer = DDOG_BAR_TIMER_MAX;
                        if (d->health <= 0) {
                            d->state = DDOG_DEAD;
                            spawn_blood_burst(d->x, d->y, d->z);
                            sound_play(SFX_DOGDIE);
                        } else {
                            sound_play(SFX_AXEHIT);
                        }
                        ddog_hit_this_swing = 1;
                        break;
                    }
                }
            }
        }

        /* Zombie hit — checked independently of vampire and dog hits */
        if (swing_timer <= SWING_DURATION && !zomb_hit_this_swing) {
            int zi;
            for (zi = 0; zi < zombie_count; zi++) {
                Zombie *z = &zombies[zi];
                if (!z->active || z->state == ZMB_DEAD) continue;
                int32_t dx     = z->x - cam_x;
                int32_t dy     = z->y - cam_y;
                int32_t dz     = z->z - cam_z;
                int32_t dist2d = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
                int32_t dist3d = dist2d + (dy < 0 ? -dy : dy);
                if (dist3d < SWING_RANGE) {
                    int32_t dot = ((int32_t)dx * isin(cam_rot) +
                                   (int32_t)dz * icos(cam_rot)) >> 12;
                    if (dot > 0) {
                        z->kb_vx = dist2d > 0 ? (dx * ZMB_KNOCKBACK) / dist2d : 0;
                        z->kb_vz = dist2d > 0 ? (dz * ZMB_KNOCKBACK) / dist2d : 0;
                        z->health -= melee_damage;
                        z->hit_timer = ZMB_BAR_TIMER_MAX;
                        if (z->health <= 0) {
                            z->state = ZMB_DEAD;
                            spawn_blood_burst(z->x, z->y, z->z);
                            sound_stop(SFX_ZOMBIE);     /* cut the groan immediately */
                            sound_play(SFX_ZOMBIEDIE);  /* play the death sound */
                        } else {
                            sound_play(SFX_AXEHIT);    /* non-fatal hit */
                        }
                        zomb_hit_this_swing = 1;
                        break;
                    }
                }
            }
        }

        /* Spider hit — checked independently of the other enemies. One
           damage per swing, and spider_damage drops a ceiling spider that gets
           hit before it has noticed the player. Knockback only applies once it
           is on the floor; shoving a hanging or falling one sideways would slide
           it away from the ceiling it is dropping off. */
        if (swing_timer <= SWING_DURATION && !spdr_hit_this_swing) {
            int si;
            for (si = 0; si < spider_count; si++) {
                Spider *s = &spiders[si];
                if (!s->active || s->state == SPD_DEAD ||
                    s->area != current_area) continue;
                int32_t dx     = s->x - cam_x;
                int32_t dy     = s->y - cam_y;
                int32_t dz     = s->z - cam_z;
                int32_t dist2d = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
                int32_t dist3d = dist2d + (dy < 0 ? -dy : dy);
                if (dist3d < SWING_RANGE) {
                    int32_t dot = ((int32_t)dx * isin(cam_rot) +
                                   (int32_t)dz * icos(cam_rot)) >> 12;
                    if (dot > 0) {
                        if (s->state == SPD_ALERT) {
                            s->kb_vx = dist2d > 0 ? (dx * SPD_KNOCKBACK) / dist2d : 0;
                            s->kb_vz = dist2d > 0 ? (dz * SPD_KNOCKBACK) / dist2d : 0;
                        }
                        spider_damage(s, melee_damage);
                        spdr_hit_this_swing = 1;
                        break;
                    }
                }
            }
        }

        /* Tentacle hit — checked independently of the other enemies */
        if (swing_timer <= SWING_DURATION && !tent_hit_this_swing) {
            if (tentacles_try_hit())
                tent_hit_this_swing = 1;
        }

        /* Rafflesia hit — same shape as the tentacle's: rooted enemy, so the
           whole test (reach, facing, one hit per swing) lives in its module. */
        if (swing_timer <= SWING_DURATION && !raf_hit_this_swing) {
            if (rafflesias_try_hit())
                raf_hit_this_swing = 1;
        }

        /* Crawler hit. The tentacle's and the Rafflesia's shape rather than the
           spider's: the whole test lives in the enemy's module, because a
           crawler can be halfway up a wall and every inline block here assumes a
           body standing on the floor. No knockback either — crawler_damage
           already turns an advancing one round into a full retreat, so a shove
           on top would only fight the steering for the first few frames of a
           move it is making anyway. */
        if (swing_timer <= SWING_DURATION && !crw_hit_this_swing) {
            if (crawlers_try_hit())
                crw_hit_this_swing = 1;
        }

        /* Mushroom Head hit. Same shape as the spider's, with one difference:
           the knockback is MSH_KNOCKBACK (45, decaying 7/8 a frame, so ~360
           units all told) rather than the spider's 20 — the axe is supposed to
           buy real breathing room against this one. It is skipped mid-LEAP,
           because the arc is interpolated between two fixed endpoints and a
           sideways shove would slide the body off the line it is committed to.
           mushroom_damage handles waking a pacing one into its scream. */
        if (swing_timer <= SWING_DURATION && !msh_hit_this_swing) {
            int mi;
            for (mi = 0; mi < mushroom_count; mi++) {
                Mushroom *m = &mushrooms[mi];
                if (!m->active || m->state == MSH_DEAD ||
                    m->area != current_area) continue;
                int32_t dx     = m->x - cam_x;
                int32_t dy     = (m->y + MSH_Y_OFFSET) - cam_y;
                int32_t dz     = m->z - cam_z;
                int32_t dist2d = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
                int32_t dist3d = dist2d + (dy < 0 ? -dy : dy);
                if (dist3d < SWING_RANGE) {
                    int32_t dot = ((int32_t)dx * isin(cam_rot) +
                                   (int32_t)dz * icos(cam_rot)) >> 12;
                    if (dot > 0) {
                        if (!mushroom_airborne(m)) {
                            m->kb_vx = dist2d > 0 ? (dx * MSH_KNOCKBACK) / dist2d : 0;
                            m->kb_vz = dist2d > 0 ? (dz * MSH_KNOCKBACK) / dist2d : 0;
                        }
                        mushroom_damage(m, melee_damage);
                        msh_hit_this_swing = 1;
                        break;
                    }
                }
            }
        }

        /* Lumberer hit. The mushroom's block with the airborne test dropped —
           this one never leaves the ground — and a much smaller shove:
           LMB_KNOCKBACK slides it ~85 units, nowhere near out of the 450 the
           arm reaches. The axe does not buy distance from this one; it is a
           plug, and the shove only nudges it.

           >>> THE SHOVE LANDS DURING THE WIND-UP TOO, AND IT DOES NOT STOP IT.
           <<< update_lumberers lets the two attack phases tick through a
           knockback on purpose (see the note there), so a well-timed swing
           pushes the body back mid-swing — dragging the wave's centre with it,
           because the wave is centred on the body — without letting the player
           hold the enemy in its wind-up forever. lumberer_damage handles waking
           a patrolling one.

           >>> MEASURED TO THE PUSH SURFACE, NOT THE CENTRE, SINCE IT BECAME A
           PLUG. <<< lumberers_collide holds the player 395 off its centre and
           a centre test reached ~240, so the test lives in lumberer.c now —
           see LMB_AXE_REACH. */
        if (swing_timer <= SWING_DURATION && !lmb_hit_this_swing) {
            if (lumberers_try_hit())
                lmb_hit_this_swing = 1;
        }

        /* Nessie (src/nessie.h): the lumberer's surface-measured test, no
           shove — a knockback would only push the head out of its lava. The
           same swing can also turn one of her fireballs round; that lives in
           nessie.c and reads swing_timer, so it needs nothing here. */
        if (swing_timer <= SWING_DURATION && !nss_hit_this_swing) {
            if (nessies_try_hit())
                nss_hit_this_swing = 1;
        }

        /* The Ahriman (src/ahriman.h): one whole hit point of its three, and a
           KNOCKBACK - the axe is how a frozen player buys a second against its
           charge. Measured radially to the body's surface, in the module. */
        if (swing_timer <= SWING_DURATION && !ahr_hit_this_swing) {
            if (ahrimans_try_hit())
                ahr_hit_this_swing = 1;
        }

        /* The Golem (src/golem.h): one whole hit point of its ten, measured to
           its push surface like the lumberer's. No knockback - it never moves.
           The first hit wakes it. */
        if (swing_timer <= SWING_DURATION && !glm_hit_this_swing) {
            if (golems_try_hit())
                glm_hit_this_swing = 1;
        }

        /* The Column (src/column.h): its ORB square and nothing else, measured
           to the orb's surface. A static Column has no orb to hit. */
        if (swing_timer <= SWING_DURATION && !col_hit_this_swing) {
            if (columns_try_hit())
                col_hit_this_swing = 1;
        }

        /* Gula (src/gula.h). Measured to her push surface like the lumberer,
           for the lumberer's reason: she is a solid body that holds the player
           off her centre. No knockback - she does not move, at all. */
        if (swing_timer <= SWING_DURATION && !gula_hit_this_swing) {
            if (gula_try_hit())
                gula_hit_this_swing = 1;
        }

        /* Lamashtu (src/lamashtu.h): the glowing spot on her back and nothing
           else, measured to the spot and only from behind her. No knockback -
           she does not move. */
        if (swing_timer <= SWING_DURATION && !lms_hit_this_swing) {
            if (lamashtu_try_hit())
                lms_hit_this_swing = 1;
        }

        /* The Anzu (src/anzu.h): head, chest, belly or rump, to the surface. */
        if (swing_timer <= SWING_DURATION && !anz_hit_this_swing) {
            if (anzu_try_hit())
                anz_hit_this_swing = 1;
        }

        /* Living Statue hit. Same shape as the mushroom's above, with two
           differences, both of which are the enemy's design rather than an
           omission:

             - NO KNOCKBACK. It is a block of stone that moves by teleporting;
               there is nowhere for a shove to put it that its own next teleport
               would not immediately overrule.
             - >>> IT IS SKIPPED UNLESS IT IS IN ATTACK. <<< The axe is
               ineffective against an idle or stalking statue, and the skip is
               BEFORE the reach test on purpose: it leaves lst_hit_this_swing
               unset, so the same swing can still go on to land on something
               that can actually be hurt. (The second half of the same rule
               lives in living_statue_damage, which refuses a hit in any other
               state.)

           There is no Grave-olver block for this enemy ANYWHERE, for the same
           reason. The HELLUMINATOR is the one weapon that reaches past this
           rule — it can burn a statue that is still stalking, provided the
           statue has teleported at least once, and doing so drops it into
           ATTACK. That exception lives entirely in living_statue_burn and
           deliberately does NOT come through living_statue_damage, so the axe's
           rule here could not be loosened by a change made for the lantern.

           The whole test lives in the module — the shape the tentacle and the
           Rafflesia already use — rather than being inlined here like the
           dog/zombie/spider/mushroom blocks above. It has to be: a statue's
           solid body holds the player 265 off its centre, which is further than
           the Manhattan dist3d those blocks measure can reach, so the reach must
           be taken to its SURFACE from the same radius the push-out uses. See
           LST_BODY_RADIUS in living_statue.h. */
        if (swing_timer <= SWING_DURATION && !lst_hit_this_swing) {
            if (living_statues_try_hit())
                lst_hit_this_swing = 1;
        }

        /* HADAD — the Living Statue's arrangement in every respect, and for
           every one of the same reasons. The axe is the ONLY thing that can
           hurt him (1 a swing against 100 HP, so a hundred connected swings),
           there is no Grave-olver block for him anywhere, he is SKIPPED rather
           than reported as hit while he is on his plinth or out of the room so
           the swing stays live for anything else, and the reach is measured in
           his own module because his 495 stop distance is far past the
           Manhattan dist3d the inlined blocks above use. See HAD_BODY_RADIUS.

           The other way to kill him is not a weapon at all: under FLAG_HADAD_THREE
           the corridor grinders close on him and empty the whole bar at the end
           of the Hadad Death Scene (src/hadad_grinder.c). */
        if (swing_timer <= SWING_DURATION && !had_hit_this_swing) {
            if (hadads_try_hit())
                had_hit_this_swing = 1;
        }

        /* ASAG'S HEAD, and the axe reaches it for exactly one of his attacks.
           >>> THE SLAM PUTS HIS HEAD ON THE FLOOR AT (x -15, z 1487), WHICH IS
           WHY THIS BLOCK EXISTS AT ALL. <<< Measured off the clip: from t 112
           to t 337 the front of him is at y -66 against a y=0 floor, in the
           middle of the arena, and the whole of that window is an exposure
           window. So a player who runs in under the slam can answer it with the
           axe, which is the one thing in this fight the gun is not better at.
           The faint drops him to y -170 as well, so that window is reachable
           too if the player is standing close.

           Every other beat is out of reach by tens of units of height or
           hundreds of Z, and correctly so — asag_head_box() reports where he
           genuinely is, and this is a plain distance test against it rather
           than a rule about which attacks the axe may answer.

           THE SHAPE IS THE LIVING STATUE'S AND HADAD'S: skipped rather than
           reported as hit when he is not exposed, so the same swing stays live
           for anything else in the room (there is nothing else in this room, but
           the rule is the rule). The reach is taken to the head's SURFACE,
           because a 170-unit half-size is further than the Manhattan dist3d the
           inlined blocks above measure would otherwise allow.

           >>> AND UNLIKE THE RABISU, THE SWING IS NOT A PARRY. <<< Asag has no
           attack that can be deflected, so swing_timer is not read anywhere in
           src/asag_fight.c. The axe is simply a weapon here, at 1 damage a
           connected swing against 20 HP — the brief's "every weapon deals 1x
           damage to Asag". */
        if (swing_timer <= SWING_DURATION && !asag_hit_this_swing &&
            asag_exposed()) {
            int32_t hx, hy, hz, hw, hh;
            if (asag_head_box(&hx, &hy, &hz, &hw, &hh)) {
                int32_t dx     = hx - cam_x;
                int32_t dy     = hy - cam_y;
                int32_t dz     = hz - cam_z;
                int32_t dist2d = (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz);
                int32_t dist3d = dist2d + (dy < 0 ? -dy : dy);
                if (dist3d < SWING_RANGE + hw + hh) {
                    int32_t dot = ((int32_t)dx * isin(cam_rot) +
                                   (int32_t)dz * icos(cam_rot)) >> 12;
                    if (dot > 0) {
                        asag_damage(melee_damage);
                        asag_hit_this_swing = 1;
                    }
                }
            }
        }

        /* >>> THERE IS DELIBERATELY NO RABISU BLOCK HERE. <<< The boss is the
           one enemy the crucifaxe cannot damage (see RBS_MAX_HEALTH in
           rabisu.h). The axe is not useless against it — it is the PARRY, and
           rabisu.c reads swing_timer directly for both of its deflect windows,
           so a swing still counts for everything without ever landing a hit.
           Adding a hit block back here would quietly undo the whole fight.
           (SHARUR does wound it - but from src/sharur.c's
           sharur_swing_extras(), never from this shared pass.) */

        /* Creep hit. The tentacle's, the Rafflesia's and the Living Statue's
           shape — the whole test lives in the enemy's module — rather than the
           zombie's inlined block, and for the Living Statue's reason one size
           down: a creep's body is 90 units across and sits 105 below its own
           anchor, so the reach has to be measured to ITS geometry rather than
           to the one-size Manhattan budget the blocks above use. No knockback
           either: it has one hit point, so there is never anything left to
           shove (see creeps_try_hit). */
        if (swing_timer <= SWING_DURATION && !crp_hit_this_swing) {
            if (creeps_try_hit())
                crp_hit_this_swing = 1;
        }
        /* ...and Lamashtu's, the same test at their own size, own latch. */
        if (swing_timer <= SWING_DURATION && !lcr_hit_this_swing) {
            if (lms_creeps_try_hit())
                lcr_hit_this_swing = 1;
        }

        /* Maggot hit (1 damage of its 2 HP): the creep's block exactly, with its own latch so one swing
           through a mixed swarm can take one of each. maggots_try_hit() measures
           to the floating body, as creeps_try_hit() does. */
        if (swing_timer <= SWING_DURATION && !mgt_hit_this_swing) {
            if (maggots_try_hit())
                mgt_hit_this_swing = 1;
        }

        /* NO ADAPA BLOCK, AND THAT IS THE DESIGN, NOT AN OVERSIGHT. Only the
           Helluminator can hurt him (src/adapa.h); the axe passes through a
           ghost. There is deliberately no adapas_try_hit() to call.
           SHARUR is the exception, in src/sharur.c's sharur_swing_extras(). */

        /* THE CRIB, and this one is not a weapon hit at all — it is the TRIGGER
           for the whole Room of Arms encounter (src/crib.h). A connected swing
           wakes an idle cot into its rock/beam/spawn sequence, gives a solved
           one a single rock, and does nothing to one that is already moving.
           Nothing is damaged and the prop has no health.

           It is in the module for the Living Statue's reason, and more acutely:
           the player is held 75 clear of an AABB with a 194 plan half-extent, so
           a swing from the corner is a Manhattan 538 from the cot's centre
           against SWING_RANGE's 350. The reach has to be taken to the box's
           SURFACE, which only cribs_try_hit() knows how to do.

           Like the statue's, a crib that cannot respond is SKIPPED rather than
           reported as hit, so the same swing stays live for anything else in
           the room — which here is the ten creeps the cot is pouring out. */
        if (swing_timer <= SWING_DURATION && !crib_hit_this_swing) {
            if (cribs_try_hit())
                crib_hit_this_swing = 1;
        }

        /* SHARUR'S TABLET (src/sharur_tablet.h): five blows break it. The
           crib's shape - reach measured to the slab's SURFACE in the module,
           because a 1200-long face is out of SWING_RANGE of its own centre
           from most of where the player can stand. It counts the blow and
           plays its own sound (axehit, or the rumble on the 4th and 5th).
           Not a weapon hit: the slab has no health, only a count. */
        if (swing_timer <= SWING_DURATION && !shtab_hit_this_swing) {
            if (sharur_tablet_try_hit())
                shtab_hit_this_swing = 1;
        }

        /* Crate smash — checked independently of vampire hit */
        if (swing_timer <= SWING_DURATION && !crate_hit_this_swing) {
            if (crate_try_smash())
                crate_hit_this_swing = 1;
        }

        /* Breakable door smash. The doors are a single global array and
           fatdoors_try_smash already skips every door whose area != current_area,
           so areas with no doors (menu/delivery) fall out of its loop for free.
           There used to be an explicit allowlist of door-bearing areas here as
           well; it was a second source of truth that had to be hand-updated per
           room, and the East Hall's door was dead on arrival because it was
           missed. Don't reintroduce it — let the area tag be the only gate. */
        if (swing_timer <= SWING_DURATION && !fatdoor_hit_this_swing) {
            if (fatdoors_try_smash())
                fatdoor_hit_this_swing = 1;
        }
        if (swing_timer <= SWING_DURATION && !vine_hit_this_swing) {
            /* Five hits to clear a destructible curtain; an indestructible
               one reports the hit and loses nothing. vines_try_smash skips
               every curtain whose area != current_area, as the doors do. */
            if (vines_try_smash())
                vine_hit_this_swing = 1;
        }

        swing_timer += step;
        if (swing_timer > SWING_TOTAL) {
            swing_timer = 0;
        }
    }
}

void draw_crucifaxe(RenderContext *ctx) {
    melee_draw_model(ctx, crucifaxe_smd, 4096 /* 1.0x */, NULL);
}

/* The held melee weapon's pose, off swing_timer, and its flat-shaded draw.
   Shared with Sharur, which hands in its own model, a GAIN that rises as it
   charges, and wants the pose matrix back to hang its glow on (out_vs, may be
   NULL). */
void melee_draw_model(RenderContext *ctx, SMD *smd, int32_t gain,
                      MATRIX *out_vs) {
    if (!smd) return;

    int32_t t;
    if (swing_timer == 0) {
        t = 0;
    } else if (swing_timer <= SWING_DURATION) {
        t = (swing_timer * 256) / SWING_DURATION;
    } else {
        int32_t ret = swing_timer - SWING_DURATION;
        t = 256 - (ret * 256) / SWING_RETURN;
    }

    /* Weapon position in view/camera space — fixed offset from camera centre,
       plus the weapon-switch slide (off the bottom when swapping). */
    int32_t vs_x =  40;
    int32_t vs_y =  80 + (( 7 * t) >> 8) + weapon_switch_offset();
    int32_t vs_z = 125;

    /* Swing: reversed (away from camera), axis at 35° to match weapon yaw.
       cos(35°)/cos(45°) ≈ 1.158 → vx; sin(35°)/sin(45°) ≈ 0.812 → vz.
       Base pitch of -150 tilts the weapon top toward the player at rest
       so the top face is slightly visible. */
    int32_t swing_mag   = (t * 1024) >> 8;
    int16_t swing_vx    = (int16_t)((-(swing_mag * 4744) >> 12) - 150);
    int16_t swing_vz    = (int16_t)(-(swing_mag * 3326) >> 12);

    /* Build a pure view-space weapon matrix.
       Rotation: diagonal pitch+roll swing (X+Z), 35° yaw for hold (Y). */
    SVECTOR swing_rot = {swing_vx, 398, swing_vz, 0};
    MATRIX  weapon_vs;
    RotMatrix(&swing_rot, &weapon_vs);
    weapon_vs.t[0] = vs_x;
    weapon_vs.t[1] = vs_y;
    weapon_vs.t[2] = vs_z;

    if (out_vs) *out_vs = weapon_vs;

    /* Flat-shaded view-space render (shared with the grave-olver); restores the
       camera view matrix before returning. */
    weapon_render_model(ctx, smd, &weapon_vs, gain);
}
