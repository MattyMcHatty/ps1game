#ifndef DEMONDOG_H
#define DEMONDOG_H

#include <stdint.h>
#include "render.h"
#include "player.h"   /* enemy_hp */
#include "damage.h"

#define MAX_DEMON_DOGS        8
#define DDOG_MAX_HEALTH       enemy_hp(3)
#define DDOG_SPEED           10
#define DDOG_WAKE_RADIUS      2400
#define DDOG_WAKE_RADIUS_CONS 1800  /* conservatory dogs: at most the ~1880 gap
                                       from their cluster to the entrance door */
#define DDOG_CATCH_DIST       180
#define DDOG_DAMAGE_AMOUNT    10
#define DDOG_DAMAGE_COOLDOWN  60
/* Sprite size. Y_OFFSET + HALF_H == 150 puts the feet on the floor, so any
   change to HALF_H must come back out of Y_OFFSET or the dog floats/sinks. */
#define DDOG_HALF_W           90
#define DDOG_HALF_H           75
#define DDOG_Y_OFFSET         75
#define DDOG_KNOCKBACK        40
/* Bite "lunge": on a damage hit the sprite snaps to a fixed spot in front of the
   camera and STAYS there (a bite in the face) until the dog is knocked back or the
   player retreats out of catch range. Purely visual — position/collision are
   unaffected. Size is controlled by LUNGE_HALF_W/H (not by getting closer, which
   would clip), so make them BIGGER here rather than reducing DIST. Framing is
   controlled relative to the camera: SIDE shifts along the view's right axis
   (+ = right), DROP shifts down in world Y (+ = down) so the body falls below the
   frame and only the head/upper body shows. Keep DROP+HALF_H modest so the sprite
   doesn't project past the ~1023 vertex-coord limit. */
#define DDOG_LUNGE_DIST      100    /* depth in front of camera (safe, no clip)   */
#define DDOG_LUNGE_HALF_W    128    /* on-screen half width  (normal is 90)       */
#define DDOG_LUNGE_HALF_H    105    /* on-screen half height (normal is 75)       */
#define DDOG_LUNGE_SIDE       50    /* + = to the right of the view centre         */
#define DDOG_LUNGE_DROP       45    /* + = downward (drop the body below frame)    */
#define DDOG_LUNGE_FLIP        0    /* fixed facing during a bite (0/1); 0 = face  */
#define DDOG_BAR_TIMER_MAX    120
#define DDOG_BARK_INTERVAL    100   /* frames between repeated barks while alert (~1.7s) */

/* --- Steering / flocking tuning --- */
#define DDOG_SEP_RADIUS      180    /* dogs try to stay this far apart (soft push) */
#define DDOG_SEP_WEIGHT        2    /* separation strength vs. pursuit */
#define DDOG_BODY_RADIUS     180    /* hard collision radius (dog-vs-dog spacing) */
#define DDOG_FEELER_LEN      150    /* obstacle look-ahead distance */
#define DDOG_TURN_RATE         3    /* turn smoothing: 1=sluggish .. 8=instant snap */
#define DDOG_STEER_COMMIT     30    /* frames to commit to a wall-follow side once blocked */

#define DDOG_SHADOW_W         105
#define DDOG_SHADOW_D          45
#define DDOG_SHADOW_R           0
#define DDOG_SHADOW_G           0
#define DDOG_SHADOW_B           0

typedef enum {
    DDOG_DORMANT,
    DDOG_ALERT,
    DDOG_DEAD,
} DDogState;

typedef struct {
    int32_t   x, y, z;
    int32_t   spawn_x, spawn_y, spawn_z;   /* where this dog rests back to on room
                                              exit/save (its own start, per-dog —
                                              NOT a global default; mirrors Zombie) */
    int32_t   vy;
    int32_t   kb_vx, kb_vz;
    int       health;
    int       damage_timer;
    int       hit_timer;
    int       lunging;        /* 1 = latched into the player's face after a bite */
    DDogState state;
    int32_t   active;
    int       on_upper_floor;
    int       on_ramp;
    int       anim_tick;
    int       bark_timer;
    int32_t   facing;         /* last move dir, packed: hi16 = X, lo16 = Z */
    int       steer_timer;    /* frames left committed to a wall-follow side */
    int       steer_dir;      /* committed side: -1 = left, +1 = right */
} DemonDog;

extern DemonDog demon_dogs[MAX_DEMON_DOGS];
extern int      demon_dog_count;

void demon_dogs_init(void);
void demon_dogs_reset(void);

/* Room entry: stream the one "demon dog" sheet (DDOG.TIM) into VRAM - nothing
   is held in RAM. Call on entry to every room that has dogs (the Delivery Area,
   the Conservatory, the Kennels) and on the New Game path. A CD read with its
   own cdaudio_suspend/resume; see THE SHEET in demondog.c. */
void demon_dogs_upload_texture(void);

/* Wake dog i: DORMANT -> ALERT, with the bark. The Kennels' dogs never wake by
   distance (they are caged); the lever puzzle calls this when a cell's gate
   starts to lift. */
void demon_dog_wake(int i);
/* Put every still-living dog back at its spawn point, asleep, at full health
   (deaths stick). Called when leaving a room and when saving. */
/* Scale a hit by this enemy's weaknesses (see damage.h). */
int32_t demon_dog_scale_damage(int32_t base, DamageType type);

/* Apply `dmg` and handle the death. The counterpart of spider_damage /
   mushroom_damage, which the dog and the zombie went without for as long as the
   Grave-olver was the only thing that shot them — it lived as a static in
   graveolver.c. The Helluminator burns the same enemies from a second call site,
   so it moved here rather than being copied. No knockback: the gun and the
   lantern both damage at range. */
void demon_dog_damage(DemonDog *d, int32_t dmg);

void demon_dogs_rest(void);
void update_demon_dogs(void);
void draw_demon_dogs(RenderContext *ctx);
/* Set the area's texture window so dog sprites/shadow can bracket it (their VRAM
   sits at Voff>=128). Pass NULL for areas with no window (delivery). */
void demon_dogs_set_texwindow(const RECT *tw);

#endif
