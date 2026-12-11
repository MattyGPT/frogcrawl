/**
 * @file
 * @brief FrogCrawl PR-2 tactical systems (Dual-Wielding, Altar Smashing,
 *        Pakellas, Branded Staves, Ranged Sweet-Spot/Ricochet/Piercing,
 *        Bunker Shields, Immunity Shredding, Terrain Bridges, Trade-Off
 *        Curses, Multi-Piece Artifact Sets, Reforge Anvils, Wind-Up &
 *        Slot-Suppression primitives).
 **/

#pragma once

#include <string>

#include "beam-type.h"
#include "coord-def.h"
#include "god-type.h"
#include "item-def.h"
#include "monster-type.h"
#include "size-type.h"
#include "spl-cast.h"
#include "stat-type.h"

using std::string;

class actor;
class monster;

// Player / item / monster props keys (TAG_MAJOR_VERSION 34 safe).
#define FROG_RETALIATION_TURN_KEY    "frog_retaliation_turn"
#define FROG_ALTARS_SMASHED_KEY      "frog_altars_smashed"
#define FROG_SMASHED_GODS_MASK_KEY   "frog_smashed_gods_mask"
#define FROG_PAKELLAS_SURGE_KEY      "frog_pakellas_surge"
#define FROG_PAKELLAS_SUPER_RANK_KEY "frog_pakellas_super_rank"
#define FROG_PAKELLAS_GIFTS_KEY      "frog_pakellas_gifts"
#define FROG_STAFF_BRAND_KEY         "frog_staff_brand"
#define FROG_BUNKER_SHIELD_KEY       "frog_bunker_shield"
#define FROG_BUNKER_CD_TURN_KEY      "frog_bunker_cd_turn"
#define FROG_SHRED_STACKS_KEY        "frog_shred_stacks"
#define FROG_SHRED_TIMER_KEY         "frog_shred_timer"
#define FROG_TRADEOFF_CURSE_KEY      "frog_tradeoff_curse"
#define FROG_REFORGED_KEY            "frog_reforged"
#define FROG_ANVILS_KEY              "frog_reforge_anvils"
#define FROG_WINDUP_TARGET_KEY       "frog_windup_target"
#define FROG_SLOT_SUPPRESS_KEY       "frog_slot_suppress_turns"
#define FROG_POSSESS_HOST_KEY        "frog_possess_host"
#define FROG_POSSESS_COOLDOWN_KEY    "frog_possess_cooldown"
#define FROG_POSSESS_CORPSES_KEY     "frog_possess_corpses"
#define FROG_MIRROR_SEQ_KEY          "frog_mirror_seq"
#define FROG_BT_ASPECT_KEY           "frog_bt_aspect"
#define FROG_BT_ATTUNE_CD_KEY        "frog_bt_attune_cd"
#define FROG_BT_SURGE_CD_KEY         "frog_bt_surge_cd"
#define FROG_KIKU_CORPSE_RITUAL_KEY  "kiku_corpse_ritual"
#define FROG_YRED_TWISTED_PET_KEY    "yred_twisted_pet"
#define FROG_YRED_TWISTED_TRAITS_KEY "yred_twisted_traits"
#define FROG_ALTAR_GOD_KEY           "frog_altar_god"

enum frog_staff_brand_type
{
    FROG_STAFF_NONE = 0,
    FROG_STAFF_WARPED,
    FROG_STAFF_SCOPED,
    FROG_STAFF_FLAYED,
    FROG_STAFF_SHIELDED,
    FROG_STAFF_ENERGETIC,
    FROG_STAFF_CHAOS_WEAVING,
    NUM_FROG_STAFF_BRANDS,
};

enum frog_tradeoff_curse_type
{
    FROG_CURSE_NONE = 0,
    FROG_CURSE_BLOODLUST,    // +6 Slay, *Corrode risk
    FROG_CURSE_ARCANE_PACT,  // +10% MP & Wiz boost, -Scroll risk
    FROG_CURSE_GLASS_STEP,   // +4 EV, -10% Max HP
    NUM_FROG_TRADEOFF_CURSES,
};

enum frog_artifact_set_type
{
    FROG_SET_NONE = 0,
    FROG_SET_GOLEM,          // Golem Mech-Panoply (Helm, Plate, Gauntlets)
    FROG_SET_ARCHMAGE,       // Archmage's Regalia (Staff, Robe, Hat)
    FROG_SET_OLYMPIAN,       // Olympian Aegis (Trident, Mirror Shield, Cloak)
    FROG_SET_SHADOWSTALKER,  // Shadowstalker's Kit (Dagger, Leather, Boots)
    NUM_FROG_ARTIFACT_SETS,
};

// 1. Generalized Dual-Wielding & Retaliation Cap
bool frog_can_dual_wield();
int frog_dual_wield_delay_penalty(const item_def *primary,
                                  const item_def *offhand);
bool frog_retaliation_allowed();
void frog_reset_retaliation_cap();

// 2. Kimchi Altar Smashing
int frog_altars_smashed();
int frog_altar_smash_stat_bonus(stat_type st);
int frog_altar_smash_will_bonus();
bool frog_smash_altar(const coord_def &pos, bool interactive = false);
void frog_forfeit_altar_smash_bonuses();

// 3. Zero-Decay Pakellas
void frog_pakellas_on_kill(int hd);
int frog_pakellas_evoke_power_mult();
bool frog_pakellas_device_surge();
bool frog_pakellas_consume_surge();
bool frog_pakellas_supercharge();
bool frog_pakellas_maybe_gift();

// 4. 6 Branded Caster Staves
string frog_staff_brand_name(frog_staff_brand_type brand);
frog_staff_brand_type frog_get_staff_brand(const item_def &item);
void frog_set_staff_brand(item_def &item, frog_staff_brand_type brand);
bool frog_player_has_staff_brand(frog_staff_brand_type brand);
int frog_shielded_staff_sh();
bool frog_chaos_weaving_proc();

// 5. Ranged Sweet-Spot, Ricochet Slings & Piercing Crossbows
int frog_ranged_sweet_spot_mult(int dist);
bool frog_is_piercing_crossbow(const item_def *wpn);
bool frog_try_sling_ricochet(const actor &attacker,
                             const actor &primary_target,
                             int base_damage);

// 6. Bunker Shields
bool frog_is_bunker_shield(const item_def &item);
void frog_set_bunker_shield(item_def &item, bool enabled = true);
bool frog_player_has_bunker_shield();
int frog_bunker_cooldown_turns();
bool frog_deploy_bunker_wall(const coord_def &target);

// 7. Elemental Immunity Shredding
void frog_apply_immunity_shred(monster &mon, int stacks = 1);
int frog_immunity_shred_stacks(const monster &mon);
void frog_tick_immunity_shred(monster &mon);
int frog_shredded_res(const monster &mon, int base_res);

// 8. Ice & Obsidian Terrain Bridges
bool frog_try_terrain_bridge(const coord_def &pos, beam_type flavour);

// 9. Trade-Off Curses
string frog_tradeoff_curse_name(frog_tradeoff_curse_type curse);
frog_tradeoff_curse_type frog_get_tradeoff_curse(const item_def &item);
void frog_set_tradeoff_curse(item_def &item, frog_tradeoff_curse_type curse);
bool frog_player_has_tradeoff_curse(frog_tradeoff_curse_type curse);

// 10. 4 Multi-Piece Artifact Sets
string frog_artifact_set_name(frog_artifact_set_type set);
frog_artifact_set_type frog_item_artifact_set(const item_def &item);
int frog_set_equipped_count(frog_artifact_set_type set);
int frog_set_ac_bonus();
int frog_set_ev_bonus();
int frog_set_hp_bonus();
int frog_set_mp_pct_bonus();
int frog_set_int_bonus();
int frog_set_slay_bonus();
int frog_set_will_bonus();
int frog_set_rf_bonus();
int frog_set_rc_bonus();
int frog_set_relec_bonus();
bool frog_set_rcorr();
bool frog_set_clarity();
bool frog_set_see_invis();
int frog_set_spellpower_pct();
int frog_set_stab_pct();

// 11. Reforge Anvils
void frog_place_reforge_anvil(const coord_def &pos);
bool frog_is_reforge_anvil(const coord_def &pos);
bool frog_reforge_item(item_def &item, int gold_cost = 500, int new_brand = -1);
void frog_interact_reforge_anvil();

// 12. Wind-Up Telegraph & Slot-Suppression Primitives
void frog_start_windup(monster &mon, const coord_def &target);
bool frog_is_winding_up(const monster &mon);
coord_def frog_windup_target(const monster &mon);
void frog_clear_windup(monster &mon);

void frog_suppress_jewellery(int turns);
int frog_jewellery_suppressed_turns();
void frog_tick_jewellery_suppression();

// 13. v0.3 Invariant-Safe Possessor (SP_POSSESSOR)
monster_type frog_possessor_host();
int frog_possessor_cooldown();
void frog_tick_possessor_cooldown();
void frog_record_possessable_corpse(const monster &mons);
monster_type frog_possessable_corpse_at(const coord_def &pos);
int frog_possessor_ac_bonus();
int frog_possessor_hp_bonus();
int frog_possessor_uc_bonus();
size_type frog_possessor_size();
int frog_possessor_res_fire();
int frog_possessor_res_cold();
int frog_possessor_res_elec();
int frog_possessor_res_poison();
bool frog_possess_monster_type(monster_type mtype, bool quiet = false);
bool frog_possess_corpse(const coord_def &target);
bool frog_leave_possessed_body(bool quiet = false);
bool frog_possessor_try_lethal_eject();
bool frog_possessor_host_special(const coord_def &target);

// 14. v0.3 4 Bespoke Mirror-Master Spells
int frog_count_player_mirrors();
int frog_mirror_shard_damage(int pow, int bounces);
spret frog_cast_place_mirror(const coord_def &target, int pow, bool fail);
spret frog_cast_mirror_shard(const coord_def &target, int pow, bool fail);
spret frog_cast_refracted_blink(const coord_def &target, int pow, bool fail);
spret frog_cast_shatter_mirrors(int pow, bool fail);

// 15. v0.3 Bahamut & Tiamat (GOD_BAHAMUT_TIAMAT)
enum frog_bt_aspect_type
{
    FROG_BT_PLATINUM = 0,
    FROG_BT_CHROMATIC = 1,
};

bool frog_bt_is_draconic();
frog_bt_aspect_type frog_bt_aspect();
int frog_bt_ac_bonus();
int frog_bt_rf_bonus();
int frog_bt_rc_bonus();
int frog_bt_will_bonus();
int frog_bt_breath_mult_pct();
void frog_tick_bt_cooldowns();
bool frog_bt_attune_breath();
bool frog_bt_summon_drake();
bool frog_bt_wing_surge(const coord_def &target);
bool frog_bt_twin_nova(const coord_def &target);
void frog_bt_on_ancalagon_kill();
god_type frog_altar_god_at(const coord_def &pos);

// 16. v0.3 Ritual Kikubaaqudgha
bool frog_kiku_blood_sublimation();
bool frog_kiku_corpse_ritual_enabled();
bool frog_kiku_toggle_corpse_ritual();
void frog_kiku_on_necro_kill(const coord_def &pos);

// 17. v0.3 Twisted Yredelemnul
enum frog_yred_abom_trait
{
    FROG_YRED_TRAIT_NONE       = 0,
    FROG_YRED_TRAIT_VAMPIRIC   = 1 << 0,
    FROG_YRED_TRAIT_ACIDIC     = 1 << 1,
    FROG_YRED_TRAIT_REACHING   = 1 << 2,
    FROG_YRED_TRAIT_BONE_PLATE = 1 << 3,
};

monster *frog_yred_find_abomination();
int frog_yred_abomination_traits(const monster &mon);
bool frog_yred_twisted_abomination();
