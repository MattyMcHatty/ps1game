#include "overlay.h"
#include "credits_ovl.h"
#include "asag.h"
#include "asag_fight.h"
#include "asag_boss.h"
#include "rabisu.h"
#include "rabisu_boss.h"
#include "gula.h"
#include "gula_death.h"
#include "anzu.h"
#include "anzu_fx.h"
#include "anzu_boss.h"
#include "anzu_enraged.h"
#include "anzu_pillars.h"
#include "anzu_boss2.h"
#include "anzu_enlightened.h"
#include "anzu_boss3.h"

/* THE WAY INTO AN OVERLAY (overlay.h). Collision, the weapons, a new game's resets
   and main.c's room loop call a boss's functions whether or not it is there. Each
   such call lands here instead (CMakeLists.txt gives the linker a --wrap for every
   GATE in this file), and goes on only if the overlay is in: otherwise it does
   nothing, or answers `none`.

   A NEW CALL INTO AN OVERLAY needs a line here, and the link says so: ldscripts/
   game.ld.in forbids any other reference. The name must be the second argument, on the
   line the macro is on: CMake reads this file. */
#define IN(id) (overlay_now == (id) || ((id) == OVL_ANZU && overlay_now > OVL_ANZU))
#define GATE_V(id, name, params, args) \
    void __real_##name params; void __wrap_##name params; \
    void __wrap_##name params { if (IN(id)) __real_##name args; }
#define GATE(id, name, ret, params, args, none) \
    ret __real_##name params; ret __wrap_##name params; \
    ret __wrap_##name params { return IN(id) ? __real_##name args : (none); }

/* ---- The end credits: src/credits.c only */
GATE_V(OVL_CREDITS, credits_ovl_start, (int with_tablet, int since), (with_tablet, since))
GATE_V(OVL_CREDITS, credits_ovl_palettes, (void), ())
GATE_V(OVL_CREDITS, credits_ovl_update, (void), ())
GATE_V(OVL_CREDITS, credits_ovl_draw, (RenderContext *ctx), (ctx))

/* ---- Asag */
GATE_V(OVL_ASAG, asags_load_model, (void), ())
GATE_V(OVL_ASAG, asags_free_model, (void), ())
GATE_V(OVL_ASAG, asag_reset, (void), ())
GATE_V(OVL_ASAG, asag_update, (void), ())
GATE_V(OVL_ASAG, asag_draw, (RenderContext *ctx), (ctx))
GATE_V(OVL_ASAG, asag_collide, (int32_t *px, int32_t py, int32_t *pz, int32_t radius), (px, py, pz, radius))
GATE(OVL_ASAG, asag_head_box, int,
     (int32_t *cx, int32_t *cy, int32_t *cz, int32_t *hw, int32_t *hh), (cx, cy, cz, hw, hh), 0)
GATE_V(OVL_ASAG, asag_boss_reset, (void), ())
GATE_V(OVL_ASAG, asag_boss_update, (void), ())
GATE(OVL_ASAG, asag_boss_cutscene, int, (void), (), 0)
GATE(OVL_ASAG, asag_boss_leaving, int, (void), (), 0)
GATE_V(OVL_ASAG, asag_boss_draw, (RenderContext *ctx), (ctx))
GATE_V(OVL_ASAG, asag_boss_draw_overlay, (RenderContext *ctx), (ctx))
GATE_V(OVL_ASAG, asag_fight_update, (void), ())
GATE_V(OVL_ASAG, asag_fight_draw, (RenderContext *ctx), (ctx))
GATE_V(OVL_ASAG, asag_fight_draw_bar, (RenderContext *ctx), (ctx))
GATE(OVL_ASAG, asag_exposed, int, (void), (), 0)
GATE_V(OVL_ASAG, asag_damage, (int32_t amount), (amount))
GATE(OVL_ASAG, asag_boil_target, int,
     (int i, int32_t *cx, int32_t *cy, int32_t *cz, int32_t *hw, int32_t *hh), (i, cx, cy, cz, hw, hh), 0)
GATE(OVL_ASAG, asag_boil_clear_depth, int32_t, (int32_t boil_z, int32_t depth), (boil_z, depth), 0)
GATE(OVL_ASAG, asag_boil_reach, int32_t, (int32_t range), (range), range)
GATE_V(OVL_ASAG, asag_boil_damage, (int which, int32_t amount), (which, amount))
GATE(OVL_ASAG, asag_boil_scale_damage, int32_t, (int32_t base, DamageType type), (base, type), base)

/* ---- The Rabisu. Its record is not in here: src/rabisu_store.c */
GATE_V(OVL_RABISU, rabisus_load_model, (void), ())
GATE_V(OVL_RABISU, rabisus_free_model, (void), ())
GATE_V(OVL_RABISU, rbs_fireballs_reset, (void), ())
GATE_V(OVL_RABISU, rabisu_go_dormant, (Rabisu *r), (r))
GATE_V(OVL_RABISU, rabisus_update_all, (void), ())
GATE_V(OVL_RABISU, draw_rabisus, (RenderContext *ctx), (ctx))
GATE_V(OVL_RABISU, rbs_attacks_draw, (RenderContext *ctx), (ctx))
GATE_V(OVL_RABISU, rabisus_collide, (int32_t *px, int32_t py, int32_t *pz, int32_t radius), (px, py, pz, radius))
GATE_V(OVL_RABISU, rabisu_damage, (Rabisu *r, int dmg), (r, dmg))
GATE_V(OVL_RABISU, rabisu_body, (const Rabisu *r, int32_t *cyc, int32_t *hh, int32_t *hw), (r, cyc, hh, hw))
GATE(OVL_RABISU, rabisu_scale_damage, int32_t, (int32_t base, DamageType type), (base, type), base)
GATE_V(OVL_RABISU, rabisu_boss_enter, (void), ())
GATE_V(OVL_RABISU, rabisu_boss_reset, (void), ())
GATE_V(OVL_RABISU, rabisu_boss_update, (void), ())
GATE_V(OVL_RABISU, rabisu_boss_draw, (RenderContext *ctx), (ctx))
GATE_V(OVL_RABISU, rabisu_boss_draw_overlay, (RenderContext *ctx), (ctx))
GATE(OVL_RABISU, rabisu_boss_cutscene, int, (void), (), 0)
GATE(OVL_RABISU, rabisu_boss_seals_door, int, (void), (), 0)

/* ---- Gula */
GATE_V(OVL_GULA, gula_upload_textures, (void), ())
GATE_V(OVL_GULA, gula_reset, (void), ())
GATE_V(OVL_GULA, gula_room_enter, (GameState area), (area))
GATE_V(OVL_GULA, update_gula, (void), ())
GATE_V(OVL_GULA, draw_gula, (RenderContext *ctx), (ctx))
GATE_V(OVL_GULA, gula_set_texwindow, (const RECT *tw), (tw))
GATE(OVL_GULA, gula_seals_door, int, (void), (), 0)
GATE(OVL_GULA, gula_reveal, int32_t, (void), (), 0)
GATE_V(OVL_GULA, gula_collide, (int32_t *px, int32_t py, int32_t *pz, int32_t radius), (px, py, pz, radius))
GATE(OVL_GULA, gula_hittable, int, (void), (), 0)
GATE_V(OVL_GULA, gula_body, (int32_t *x, int32_t *cy, int32_t *z, int32_t *hh, int32_t *hw), (x, cy, z, hh, hw))
GATE_V(OVL_GULA, gula_damage, (int dmg), (dmg))
GATE(OVL_GULA, gula_scale_damage, int32_t, (int32_t base, DamageType type), (base, type), base)
GATE(OVL_GULA, gula_try_hit, int, (void), (), 0)
GATE_V(OVL_GULA, gula_death_enter, (void), ())
GATE_V(OVL_GULA, gula_death_reset, (void), ())
GATE_V(OVL_GULA, gula_death_update, (void), ())
GATE_V(OVL_GULA, gula_death_draw, (RenderContext *ctx), (ctx))
GATE(OVL_GULA, gula_death_cutscene, int, (void), (), 0)

/* ---- The Anzu, any stage: what the walls and the weapons ask */
GATE_V(OVL_ANZU, anzu_collide, (int32_t *px, int32_t *pz, int32_t radius), (px, pz, radius))
GATE(OVL_ANZU, anzu_part, int, (int i, AnzuPart *p), (i, p), 0)
GATE(OVL_ANZU, anzu_aim_part, int,
     (int32_t fx, int32_t fz, int32_t rx, int32_t ry, int32_t range, AnzuPart *out), (fx, fz, rx, ry, range, out), 0)
GATE_V(OVL_ANZU, anzu_damage, (int dmg), (dmg))
GATE(OVL_ANZU, anzu_try_hit, int, (void), (), 0)

/* ...the Emergent */
GATE(OVL_ANZU1, anzu_body, const AnzuBody *, (void), (), NULL)
GATE_V(OVL_ANZU1, anzu_draw, (RenderContext *ctx, const MATRIX *view), (ctx, view))
GATE_V(OVL_ANZU1, anzu_emergent_damage, (int dmg), (dmg))
GATE_V(OVL_ANZU1, anzu_update, (void), ())
GATE_V(OVL_ANZU1, anzus_load_model, (void), ())
GATE_V(OVL_ANZU1, anzus_free_model, (void), ())
GATE_V(OVL_ANZU1, anzu_boss_enter, (void), ())
GATE_V(OVL_ANZU1, anzu_boss_reset, (void), ())
GATE_V(OVL_ANZU1, anzu_boss_update, (void), ())
GATE(OVL_ANZU1, anzu_boss_cutscene, int, (void), (), 0)
GATE(OVL_ANZU1, anzu_boss_leaving, int, (void), (), 0)
GATE(OVL_ANZU1, anzu_boss_room_light, int32_t, (void), (), 256)
GATE_V(OVL_ANZU1, anzu_boss_draw_overlay, (RenderContext *ctx), (ctx))

/* ...the Enraged */
GATE(OVL_ANZU2, anzu_enraged_body, const AnzuBody *, (void), (), NULL)
GATE_V(OVL_ANZU2, anzu_enraged_draw, (RenderContext *ctx, const MATRIX *view, const CageLook *look), (ctx, view, look))
GATE_V(OVL_ANZU2, anzu_enraged_damage, (int dmg), (dmg))
GATE(OVL_ANZU2, anzu_enraged_vulnerable, int, (void), (), 0)
GATE_V(OVL_ANZU2, anzu_enraged_fight_draw, (RenderContext *ctx, const MATRIX *view), (ctx, view))
GATE_V(OVL_ANZU2, anzu_enraged_load_model, (void), ())
GATE_V(OVL_ANZU2, anzu_enraged_free_model, (void), ())
GATE_V(OVL_ANZU2, anzu_pillars_load, (void), ())
GATE_V(OVL_ANZU2, anzu_pillars_collide, (int32_t *px, int32_t *pz), (px, pz))
GATE_V(OVL_ANZU2, anzu_pillars_draw, (RenderContext *ctx, const CageLook *look), (ctx, look))
GATE_V(OVL_ANZU2, anzu_boss2_enter, (void), ())
GATE_V(OVL_ANZU2, anzu_boss2_reset, (void), ())
GATE_V(OVL_ANZU2, anzu_boss2_update, (void), ())
GATE(OVL_ANZU2, anzu_boss2_cutscene, int, (void), (), 0)
GATE(OVL_ANZU2, anzu_boss2_opening, int, (void), (), 0)
GATE(OVL_ANZU2, anzu_boss2_finished, int, (void), (), 0)
GATE_V(OVL_ANZU2, anzu_boss2_look, (CageLook *l), (l))
GATE_V(OVL_ANZU2, anzu_boss2_draw_overlay, (RenderContext *ctx), (ctx))

/* ...the Enlightened */
GATE(OVL_ANZU3, anzu_enlightened_body, const AnzuBody *, (void), (), NULL)
GATE_V(OVL_ANZU3, anzu_enlightened_draw, (RenderContext *ctx, const MATRIX *view, const CageLook *look), (ctx, view, look))
GATE_V(OVL_ANZU3, anzu_enlightened_damage, (void), ())
GATE(OVL_ANZU3, anzu_enlightened_vulnerable, int, (void), (), 0)
GATE_V(OVL_ANZU3, anzu_enlightened_load_model, (void), ())
GATE_V(OVL_ANZU3, anzu_enlightened_free_model, (void), ())
GATE_V(OVL_ANZU3, anzu_boss3_enter, (void), ())
GATE_V(OVL_ANZU3, anzu_boss3_reset, (void), ())
GATE_V(OVL_ANZU3, anzu_boss3_update, (void), ())
GATE(OVL_ANZU3, anzu_boss3_cutscene, int, (void), (), 0)
GATE(OVL_ANZU3, anzu_boss3_finished, int, (void), (), 0)
GATE_V(OVL_ANZU3, anzu_boss3_draw, (RenderContext *ctx), (ctx))
GATE_V(OVL_ANZU3, anzu_boss3_draw_overlay, (RenderContext *ctx), (ctx))
