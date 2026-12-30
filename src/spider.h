#ifndef SPIDER_H
#define SPIDER_H

#include <stdint.h>
#include "render.h"
#include "player.h"   /* enemy_hp */
#include "damage.h"
#include "title.h"   /* GameState — each spider is tagged with its area */

/* -----------------------------------------------------------------------
 * Spider — a reusable ceiling ambusher.
 *
 * Built the same way as the zombie (see zombie.h/.c, the reference enemy):
 * a camera-facing textured quad, a DORMANT -> ALERT wake, feeler-based steering
 * while chasing, and contact damage on a cooldown. What it adds on top:
 *
 *   - It starts stuck to the CEILING, upside down, on the spdr_rst texture.
 *     The placement tables in world.c author the ceiling height explicitly
 *     (spider_add_at) so a room can be rebuilt from a save without its geometry
 *     resident; spider_add probes collision_ceiling_y for the loaded room.
 *   - It wakes when the player comes within SPD_WAKE_RADIUS of its XZ position
 *     (a true radial distance, not the Manhattan approximation the zombie's
 *     much larger wake radius uses) or when anything damages it.
 *   - Waking drops it fast, rotating from upside down to upright on the way,
 *     and it chases on the floor once it lands.
 *   - Once landed it is a KITER, not a straight chaser. Three concentric bands
 *     around the player decide what it does (see SPD_ATTACK_RADIUS below).
 *
 * The sprite is a 3-wide by 2-tall quad (SPD_HALF_W/SPD_HALF_H), roughly the
 * same scale as the zombie's 1x2 body.
 *
 * Unlike the zombie's per-room array, spiders are ONE global array tagged by
 * area (update/draw/hit skip any spider whose area != current_area — NOT
 * game_state; see the note on current_area in title.h), the same way
 * the fat doors and tentacles work. That keeps them out of world.c's per-room
 * RoomState: a copy of the array in every room would have eaten almost all the
 * memory card blob's remaining headroom (see the _Static_assert in world.c) to
 * store empty copies.
 *
 * Because it IS one global array, MAX_SPIDERS is the budget for the WHOLE GAME,
 * not per room — every placement in world_enter() draws on the same pool, and
 * spider_add() returns -1 and silently places nothing once it is full. Raise it
 * when adding placements: 3 in the East Hall + 3 in the Library = 6.
 * ----------------------------------------------------------------------- */

#define MAX_SPIDERS           6
#define SPD_MAX_HEALTH        enemy_hp(6) /* six crucifaxe swings or six rounds       */
#define SPD_SPEED             8    /* same ground speed as a zombie            */
#define SPD_WAKE_RADIUS     600    /* true radial XZ distance to the player    */
#define SPD_CATCH_DIST      180
#define SPD_DAMAGE_AMOUNT    15    /* same bite as ZMB_DAMAGE_AMOUNT           */
#define SPD_DAMAGE_COOLDOWN  60
#define SPD_BAR_TIMER_MAX   120

/* --- Ranged behaviour: three concentric bands around the player ---
   A landed spider measures its TRUE radial XZ distance to the player (not the
   Manhattan approximation used for the contact bite, which is a reach test and
   wants to match the sprite's own footprint) and picks one of three modes:

     d <= SPD_ATTACK_RADIUS   close in and bite, exactly as it always has
     d <= SPD_SPIT_RADIUS     BACK OFF at half speed
     d >  SPD_SPIT_RADIUS     close the gap at full speed until inside it

   MOVEMENT and FIRING are separate decisions. The bands above choose only where
   the spider walks; it spits at ANY range beyond SPD_ATTACK_RADIUS, so the
   outermost band closes the gap and webs the player on the way in rather than
   running at them silently. Only the melee band holds fire.

   The effect is that it settles at arm's length around SPD_SPIT_RADIUS and
   pelts the player from there, and only commits to melee once the player has
   closed to SPD_ATTACK_RADIUS. Backing off is deliberately HALF speed so the
   player can always win the chase and force the melee band. */
#define SPD_ATTACK_RADIUS   500    /* inside this it closes in and bites, and
                                      holds fire; outside it, it always spits  */
#define SPD_SPIT_RADIUS     800    /* stand-off distance it retreats to        */
#define SPD_RETREAT_SPEED     4    /* half of SPD_SPEED, backing away          */
#define SPD_SPIT_INTERVAL   180    /* frames between webs                      */

/* Sprite: 3 wide by 2 tall. Half-height is set so the feet land where a
   zombie's do — SPD_Y_OFFSET + SPD_HALF_H == 150, the zombie's 25 + 125.
   That sum is the invariant: growing SPD_HALF_H has to come back out of
   SPD_Y_OFFSET or the spider floats above the floor (and hangs off the
   ceiling, which is derived from the same pair — see spider_add_at). */
#define SPD_HALF_W          140
#define SPD_HALF_H           93
#define SPD_Y_OFFSET         57

/* The drop. Seeding vy at MAX_FALL_VEL makes apply_ddog_height fall at its
   terminal rate from frame one (a standing start takes ~20 frames to get
   there), so a ~375-unit ceiling is cleared in well under a second.

   SPD_TURN_FRAMES must stay comfortably UNDER that fall time or the spider is
   still rolling when it lands. Hung under the East Hall's 520-high ceiling it
   falls about 335 units to the floor, i.e. ~17 frames at SPD_DROP_VEL, so 10
   leaves plenty of margin. A taller room simply finishes the roll earlier in
   the fall, which still looks right; a ceiling less than ~200 above the floor
   would land it mid-turn, but a spider needs that much headroom anyway. */
#define SPD_DROP_VEL         20
#define SPD_TURN_FRAMES      10
#define SPD_ANGLE_HUNG     2048    /* 180 degrees in PS1 angle units (4096 = 360) */

/* Frames per texture swap while active: the spdr_rst/spdr_wk oscillation that
   fakes a scuttle, the spider's version of the zombie's walk-cycle flip. */
#define SPD_ANIM_RATE        10

/* Steering / flocking, mirroring the zombie's. No doorway nav graph: a spider
   ambushes and fights within the room it drops into, so the feelers and the
   wall-follow commit are all it needs to get round furniture and corners. */
#define SPD_SEP_RADIUS      150
#define SPD_SEP_WEIGHT        2
#define SPD_BODY_RADIUS      90
#define SPD_DOOR_CLEARANCE  100    /* fat-door clearance, as ZMB_DOOR_CLEARANCE */
#define SPD_FEELER_LEN      150
#define SPD_TURN_RATE         3
#define SPD_STEER_COMMIT     30
#define SPD_KNOCKBACK        20

#define SPD_SHADOW_W        150
#define SPD_SHADOW_D         60
#define SPD_SHADOW_R          0
#define SPD_SHADOW_G          0
#define SPD_SHADOW_B          0

typedef enum {
    SPD_CEILING,    /* hung upside down, at rest, on the spdr_rst texture */
    SPD_DROPPING,   /* falling and turning upright                        */
    SPD_ALERT,      /* on the floor, chasing                              */
    SPD_DEAD,
} SpiderState;

typedef struct {
    int32_t     x, y, z;
    int32_t     spawn_x, spawn_y, spawn_z;   /* ceiling perch; spiders_rest()
                                                hangs them back up here */
    int32_t     vy;
    int32_t     kb_vx, kb_vz;
    int         health;
    int         damage_timer;
    int         hit_timer;
    SpiderState state;
    int32_t     active;
    int         on_upper_floor;
    int         on_ramp;
    int         anim_tick;
    int         drop_tick;      /* frames since the drop began (drives the turn) */
    int32_t     facing;         /* last move dir, packed: hi16 = X, lo16 = Z */
    int         steer_timer;
    int         steer_dir;
    int         spit_timer;     /* frames until the next web (spit band only) */
    GameState   area;
} Spider;

extern Spider spiders[MAX_SPIDERS];
extern int    spider_count;

/* Load the spider sprite TIMs into VRAM. Call ONCE at startup (LoadImage is
   only safe before the main render loop begins). */
void spiders_load_textures(void);
/* Re-stream the two body sprites into their VRAM slots on a room transition.
   The slots are time-shared with the Rafflesia's sprites (see rafflesia.h), so
   main.c uploads one enemy's pair or the other's on every room entry. */
void spiders_upload_textures(void);

/* Hang a spider from the ceiling at `ceiling_y` above (x,z) in `area`. The
   ceiling height is AUTHORED, not probed, so this works for a room that is not
   loaded — which is what lets world.c rebuild every visited room from a save
   delta without its geometry resident. Returns its index, or -1 if full. */
int  spider_add_at(int32_t x, int32_t z, int32_t ceiling_y, GameState area);

/* Same, but reading the ceiling out of the CURRENT room's collision mesh, so
   this must be called while that room is loaded. */
int  spider_add(int32_t x, int32_t z, GameState area);

void spiders_init(void);
void spiders_reset(void);
/* Put every still-living spider back on its ceiling perch, at rest, at full
   health (deaths stick). Called when leaving a room and when saving. */
void spiders_rest(void);
/* Kill every living spider tagged to `area`, silently and permanently — for a
   room the STORY empties rather than the player. See the note on the definition
   in spider.c; the East Hall is the one caller (east_hall.h). */
void spiders_kill_area(GameState area);
/* Stop the shared scuttle loop and clear its latch (room transitions). */
void spiders_silence(void);
void update_spiders(void);
void draw_spiders(RenderContext *ctx);

/* Deal damage from any source. Wakes a resting spider — dropping it off the
   ceiling — flashes its health bar, and handles death. Both the crucifaxe and
   a Grave-olver round pass 1. */
void spider_damage(Spider *s, int dmg);

/* Scale a hit by this enemy's weaknesses (see damage.h). */
int32_t spider_scale_damage(int32_t base, DamageType type);

/* Tell the spider renderer which texture window the current area has active, so
   each sprite can be drawn unmasked and then the area's window restored. Pass
   NULL for areas that use no texture window. */
void spiders_set_texwindow(const RECT *tw);

#endif
