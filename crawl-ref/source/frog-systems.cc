/**
 * @file
 * @brief FrogCrawl PR-2 tactical systems implementation.
 **/

#include "AppHdr.h"

#include "frog-systems.h"

#include "act-iter.h"
#include "art-enum.h"
#include "artefact.h"
#include "beam.h"
#include "coordit.h"
#include "env.h"
#include "frog-settings.h"
#include "frogcrawl.h"
#include "god-companions.h"
#include "god-item.h"
#include "item-prop.h"
#include "items.h"
#include "los.h"
#include "losglobal.h"
#include "makeitem.h"
#include "message.h"
#include "mgen-data.h"
#include "mon-death.h"
#include "mon-ench.h"
#include "mon-place.h"
#include "mon-util.h"
#include "monster.h"
#include "notes.h"
#include "player.h"
#include "player-equip.h"
#include "prompt.h"
#include "random.h"
#include "ray.h"
#include "religion.h"
#include "shout.h"
#include "skills.h"
#include "species.h"
#include "state.h"
#include "stringutil.h"
#include "terrain.h"
#include "viewchar.h"

// ============================================================================
// 1. Generalized Dual-Wielding & Retaliation Cap
// ============================================================================

bool frog_can_dual_wield()
{
    if (you.has_mutation(MUT_WIELD_OFFHAND))
        return true;
    if (you.has_mutation(MUT_NO_GRASPING) || you.has_mutation(MUT_MISSING_HAND))
        return false;
    if (frog_universal_dual_wield())
        return true;
    return you.body_size(PSIZE_TORSO, true) >= SIZE_SMALL;
}

int frog_dual_wield_delay_penalty(const item_def *primary,
                                  const item_def *offhand)
{
    if (!primary || !offhand || you.has_mutation(MUT_WIELD_OFFHAND))
        return 0;

    const auto mode = frog_offhand_delay_setting();
    if (mode == FROG_OFFHAND_ZERO)
        return 0;

    const skill_type sk1 = item_attack_skill(*primary);
    const skill_type sk2 = item_attack_skill(*offhand);
    const int avg_skill = (you.skill(sk1) + you.skill(sk2)) / 2;
    // 0.7 aut penalty at 0 skill, scaling smoothly down to 0.2 aut at 20 skill.
    int pen = max(2, 7 - avg_skill / 4);
    if (mode == FROG_OFFHAND_HALF)
        pen = pen / 2;
    return pen;
}

bool frog_retaliation_allowed()
{
    const int cur_turn = you.num_turns;
    if (you.props.exists(FROG_RETALIATION_TURN_KEY)
        && you.props[FROG_RETALIATION_TURN_KEY].get_int() == cur_turn)
    {
        return false;
    }
    you.props[FROG_RETALIATION_TURN_KEY] = cur_turn;
    return true;
}

void frog_reset_retaliation_cap()
{
    you.props.erase(FROG_RETALIATION_TURN_KEY);
}

// ============================================================================
// 2. Kimchi Altar Smashing
// ============================================================================

int frog_altars_smashed()
{
    if (!you_worship(GOD_NO_GOD))
        return 0;
    if (!you.props.exists(FROG_ALTARS_SMASHED_KEY))
        return 0;
    return min(12, max(0, you.props[FROG_ALTARS_SMASHED_KEY].get_int()));
}

int frog_altar_smash_stat_bonus(stat_type st)
{
    const int n = frog_altars_smashed();
    if (n < 2)
        return 0;

    // Scaling up to +7 total across Str/Int/Dex at 12 smashed altars:
    // 2:+Str, 4:+Int, 6:+Dex, 8:+Str, 10:+Int, 11:+Dex, 12:+Str
    int str_b = 0, int_b = 0, dex_b = 0;
    if (n >= 2)  str_b++;
    if (n >= 4)  int_b++;
    if (n >= 6)  dex_b++;
    if (n >= 8)  str_b++;
    if (n >= 10) int_b++;
    if (n >= 11) dex_b++;
    if (n >= 12) str_b++;

    switch (st)
    {
    case STAT_STR: return str_b;
    case STAT_INT: return int_b;
    case STAT_DEX: return dex_b;
    default:       return 0;
    }
}

int frog_altar_smash_will_bonus()
{
    return frog_altars_smashed() >= 6 ? WL_PIP : 0;
}

bool frog_smash_altar(const coord_def &pos, bool interactive)
{
    if (!you_worship(GOD_NO_GOD) || !frog_can_smash_altar())
    {
        if (interactive)
            mpr("You cannot smash altars right now.");
        return false;
    }

    const dungeon_feature_type feat = env.grid(pos);
    if (!feat_is_altar(feat))
        return false;

    const god_type altar_god = feat_altar_god(feat);
    if (interactive
        && !yesno(make_stringf("Really smash the altar of %s?",
                               god_name(altar_god).c_str()).c_str(),
                  false, 'n'))
    {
        return false;
    }

    dungeon_terrain_changed(pos, DNGN_SHATTERED_ALTAR);
    noisy(20, pos, MID_PLAYER);

    int64_t mask = you.props.exists(FROG_SMASHED_GODS_MASK_KEY)
                   ? you.props[FROG_SMASHED_GODS_MASK_KEY].get_int64()
                   : 0;
    const int god_idx = (altar_god == GOD_ECUMENICAL)
                        ? 60
                        : static_cast<int>(altar_god);
    const int64_t bit = (god_idx > 0 && god_idx < 62)
                        ? (1LL << god_idx)
                        : 0;
    const bool fresh_god = (bit != 0) && ((mask & bit) == 0);
    if (fresh_god)
    {
        mask |= bit;
        you.props[FROG_SMASHED_GODS_MASK_KEY] = mask;
        const int prev = you.props.exists(FROG_ALTARS_SMASHED_KEY)
                         ? you.props[FROG_ALTARS_SMASHED_KEY].get_int()
                         : 0;
        you.props[FROG_ALTARS_SMASHED_KEY] = min(12, prev + 1);
    }

    if (altar_god != GOD_NO_GOD && altar_god != GOD_ECUMENICAL
        && altar_god < NUM_GODS)
    {
        you.penance[altar_god] = min(200, you.penance[altar_god] + 10);
    }

    mprf("You shatter the altar of %s into rubble! (%d smashed)",
         god_name(altar_god).c_str(), frog_altars_smashed());
    take_note(Note(NOTE_MESSAGE, 0, 0,
                   make_stringf("Smashed the altar of %s.",
                                god_name(altar_god).c_str())));
    you.redraw_stats.init(true);
    frog_emit_web_fx("altar_smash", pos, frog_altars_smashed(),
                     "ALTAR SMASHED!");
    return true;
}

void frog_forfeit_altar_smash_bonuses()
{
    if (you.props.exists(FROG_ALTARS_SMASHED_KEY)
        && you.props[FROG_ALTARS_SMASHED_KEY].get_int() > 0)
    {
        mpr("Your iconoclastic resolve fades as you kneel to a deity.");
    }
    you.props.erase(FROG_ALTARS_SMASHED_KEY);
    you.props.erase(FROG_SMASHED_GODS_MASK_KEY);
    you.redraw_stats.init(true);
}

// ============================================================================
// 3. Zero-Decay Pakellas
// ============================================================================

void frog_pakellas_on_kill(int hd)
{
    if (!you_worship(GOD_PAKELLAS) || you.has_mutation(MUT_HP_CASTING))
        return;

    const int gain = max(1, min(4, 1 + hd / 5));
    if (you.magic_points < you.max_magic_points)
    {
        inc_mp(gain);
        dprf("Pakellas MP-on-kill: +%d MP", gain);
    }
}

int frog_pakellas_evoke_power_mult()
{
    int mult = 100;
    if (you_worship(GOD_PAKELLAS) && !player_under_penance(GOD_PAKELLAS))
    {
        if (you.piety() >= piety_breakpoint(0))
            mult = 125;
        if (you.props.exists(FROG_PAKELLAS_SURGE_KEY)
            && you.props[FROG_PAKELLAS_SURGE_KEY].get_bool())
        {
            mult = 150;
        }
    }
    return mult;
}

bool frog_pakellas_device_surge()
{
    if (!you_worship(GOD_PAKELLAS) || player_under_penance(GOD_PAKELLAS))
        return false;

    you.props[FROG_PAKELLAS_SURGE_KEY] = true;
    mpr("Pakellas supercharges your next evocable device (+50% power)!");
    return true;
}

bool frog_pakellas_consume_surge()
{
    if (you.props.exists(FROG_PAKELLAS_SURGE_KEY)
        && you.props[FROG_PAKELLAS_SURGE_KEY].get_bool())
    {
        you.props[FROG_PAKELLAS_SURGE_KEY] = false;
        return true;
    }
    return false;
}

bool frog_pakellas_supercharge()
{
    if (!you_worship(GOD_PAKELLAS) || player_under_penance(GOD_PAKELLAS))
        return false;

    // Supercharge the first carried wand (+3 charges) or recharge an xp evoker.
    for (auto &item : you.inv)
    {
        if (!item.defined())
            continue;
        if (item.base_type == OBJ_WANDS)
        {
            item.charges += 3;
            mprf("Pakellas infuses %s with +3 charges!",
                 item.name(DESC_YOUR).c_str());
            return true;
        }
        if (item.base_type == OBJ_MISCELLANY && is_xp_evoker(item))
        {
            evoker_debt(item.sub_type) = 0;
            mprf("Pakellas fully recharges %s!",
                 item.name(DESC_YOUR).c_str());
            return true;
        }
    }

    mpr("You aren't carrying a wand or rechargeable device to supercharge.");
    return false;
}

bool frog_pakellas_maybe_gift()
{
    if (!you_worship(GOD_PAKELLAS) || player_under_penance(GOD_PAKELLAS))
        return false;
    if (you.piety() < piety_breakpoint(2))
        return false;

    const int gifts = you.props.exists(FROG_PAKELLAS_GIFTS_KEY)
                      ? you.props[FROG_PAKELLAS_GIFTS_KEY].get_int()
                      : 0;
    const int allowed_gifts = piety_rank(you.piety()) - 2; // 1 at 3*, up to 4 at 6*
    if (gifts >= allowed_gifts)
        return false;

    int thing = items(true, OBJ_WANDS, OBJ_RANDOM, 10);
    if (thing == NON_ITEM)
        return false;

    env.item[thing].charges += 3;
    move_item_to_grid(&thing, you.pos());
    you.props[FROG_PAKELLAS_GIFTS_KEY] = gifts + 1;
    simple_god_message(" grants you a finely calibrated device!");
    return true;
}

// ============================================================================
// 4. 6 Branded Caster Staves
// ============================================================================

string frog_staff_brand_name(frog_staff_brand_type brand)
{
    switch (brand)
    {
    case FROG_STAFF_WARPED:        return "warped";
    case FROG_STAFF_SCOPED:        return "scoped";
    case FROG_STAFF_FLAYED:        return "flayed";
    case FROG_STAFF_SHIELDED:      return "shielded";
    case FROG_STAFF_ENERGETIC:     return "energetic";
    case FROG_STAFF_CHAOS_WEAVING: return "chaos-weaving";
    default:                       return "";
    }
}

frog_staff_brand_type frog_get_staff_brand(const item_def &item)
{
    if (item.base_type != OBJ_STAVES || !item.props.exists(FROG_STAFF_BRAND_KEY))
        return FROG_STAFF_NONE;
    const int raw = item.props[FROG_STAFF_BRAND_KEY].get_int();
    if (raw <= FROG_STAFF_NONE || raw >= NUM_FROG_STAFF_BRANDS)
        return FROG_STAFF_NONE;
    return static_cast<frog_staff_brand_type>(raw);
}

void frog_set_staff_brand(item_def &item, frog_staff_brand_type brand)
{
    if (brand <= FROG_STAFF_NONE || brand >= NUM_FROG_STAFF_BRANDS)
        item.props.erase(FROG_STAFF_BRAND_KEY);
    else
        item.props[FROG_STAFF_BRAND_KEY] = static_cast<int>(brand);
}

bool frog_player_has_staff_brand(frog_staff_brand_type brand)
{
    for (const item_def *wpn : you.equipment.get_slot_items(SLOT_WEAPON))
        if (wpn && frog_get_staff_brand(*wpn) == brand)
            return true;
    return false;
}

int frog_shielded_staff_sh()
{
    if (!frog_player_has_staff_brand(FROG_STAFF_SHIELDED))
        return 0;
    const int bonus = 6 + (you.skill(SK_EVOCATIONS) + you.skill(SK_SPELLCASTING)) / 8;
    return bonus;
}

bool frog_chaos_weaving_proc()
{
    return frog_player_has_staff_brand(FROG_STAFF_CHAOS_WEAVING)
           && x_chance_in_y(15, 100);
}

// ============================================================================
// 5. Ranged Sweet-Spot (3-5 tiles), Ricochet Slings & Piercing Crossbows
// ============================================================================

int frog_ranged_sweet_spot_mult(int dist)
{
    if (dist >= 3 && dist <= 5)
        return 115;
    if (dist <= 1)
        return 85;
    return 100;
}

bool frog_is_piercing_crossbow(const item_def *wpn)
{
    if (!wpn || wpn->base_type != OBJ_WEAPONS)
        return false;
    return wpn->sub_type == WPN_ARBALEST
           || wpn->sub_type == WPN_TRIPLE_CROSSBOW;
}

bool frog_try_sling_ricochet(const actor &attacker,
                             const actor &primary_target,
                             int base_damage)
{
    if (!attacker.is_player() || base_damage <= 0)
        return false;

    const item_def *wpn = you.weapon();
    if (!wpn || wpn->base_type != OBJ_WEAPONS || wpn->sub_type != WPN_SLING)
        return false;

    if (!x_chance_in_y(35, 100))
        return false;

    monster *best = nullptr;
    int best_dist = 4;
    for (monster_near_iterator mi(primary_target.pos(), LOS_NO_TRANS); mi; ++mi)
    {
        if (*mi == &primary_target || !mi->alive() || mi->wont_attack())
            continue;
        const int d = grid_distance(primary_target.pos(), mi->pos());
        if (d <= 3 && d < best_dist)
        {
            best = *mi;
            best_dist = d;
        }
    }

    if (!best)
        return false;

    const int ricochet_dmg = max(1, div_rand_round(base_damage * 70, 100));
    mprf("Your sling shot ricochets into %s!", best->name(DESC_THE).c_str());
    best->hurt(&you, ricochet_dmg, BEAM_MISSILE, KILLED_BY_BEAM,
               "", "", true);
    return true;
}

// ============================================================================
// 6. Bunker Shields
// ============================================================================

bool frog_is_bunker_shield(const item_def &item)
{
    return is_shield(item) && item.props.exists(FROG_BUNKER_SHIELD_KEY)
           && item.props[FROG_BUNKER_SHIELD_KEY].get_bool();
}

void frog_set_bunker_shield(item_def &item, bool enabled)
{
    if (enabled)
        item.props[FROG_BUNKER_SHIELD_KEY] = true;
    else
        item.props.erase(FROG_BUNKER_SHIELD_KEY);
}

bool frog_player_has_bunker_shield()
{
    for (const item_def *item : you.equipment.get_slot_items(SLOT_OFFHAND))
        if (item && frog_is_bunker_shield(*item))
            return true;
    return false;
}

int frog_bunker_cooldown_turns()
{
    return frog_set_equipped_count(FROG_SET_GOLEM) >= 3 ? 7 : 15;
}

bool frog_deploy_bunker_wall(const coord_def &target)
{
    if (!frog_player_has_bunker_shield())
        return false;

    if (you.props.exists(FROG_BUNKER_CD_TURN_KEY)
        && you.num_turns < you.props[FROG_BUNKER_CD_TURN_KEY].get_int())
    {
        return false;
    }

    if (grid_distance(you.pos(), target) != 1)
        return false;
    if (env.grid(target) != DNGN_FLOOR || actor_at(target))
        return false;

    // Box-in safety guard: ensure at least 1 other adjacent walkable tile exists.
    int other_open = 0;
    for (adjacent_iterator ai(you.pos()); ai; ++ai)
    {
        if (*ai == target)
            continue;
        if (!feat_is_solid(env.grid(*ai)) && !feat_is_lava(env.grid(*ai)))
            other_open++;
    }
    if (other_open < 1)
    {
        mpr("Deploying a barricade there would box you in!");
        return false;
    }

    temp_change_terrain(target, DNGN_ROCK_WALL, 80, TERRAIN_CHANGE_GENERIC);
    you.props[FROG_BUNKER_CD_TURN_KEY] =
        you.num_turns + frog_bunker_cooldown_turns();
    mpr("You slam your bunker shield down, raising a stone barricade!");
    return true;
}

// ============================================================================
// 7. Elemental Immunity Shredding
// ============================================================================

void frog_apply_immunity_shred(monster &mon, int stacks)
{
    if (stacks <= 0)
        return;
    const int cur = frog_immunity_shred_stacks(mon);
    mon.props[FROG_SHRED_STACKS_KEY] = min(3, cur + stacks);
    mon.props[FROG_SHRED_TIMER_KEY] = 10;
}

int frog_immunity_shred_stacks(const monster &mon)
{
    if (!mon.props.exists(FROG_SHRED_STACKS_KEY))
        return 0;
    return min(3, max(0, mon.props[FROG_SHRED_STACKS_KEY].get_int()));
}

void frog_tick_immunity_shred(monster &mon)
{
    if (!mon.props.exists(FROG_SHRED_TIMER_KEY))
        return;
    int t = mon.props[FROG_SHRED_TIMER_KEY].get_int() - 1;
    if (t <= 0)
    {
        mon.props.erase(FROG_SHRED_TIMER_KEY);
        mon.props.erase(FROG_SHRED_STACKS_KEY);
    }
    else
        mon.props[FROG_SHRED_TIMER_KEY] = t;
}

int frog_shredded_res(const monster &mon, int base_res)
{
    const int stacks = frog_immunity_shred_stacks(mon);
    if (stacks <= 0)
        return base_res;
    // 1-2 stacks lower resistance by 1 tier (piercing immunity 3->2);
    // 3 stacks lower resistance by 2 tiers (clamped >= -1).
    const int drop = stacks >= 3 ? 2 : 1;
    return max(-1, base_res - drop);
}

// ============================================================================
// 8. Ice & Obsidian Terrain Bridges
// ============================================================================

bool frog_try_terrain_bridge(const coord_def &pos, beam_type flavour)
{
    if (!in_bounds(pos) || actor_at(pos))
        return false;

    static int last_bridge_msg_turn = -1;
    const dungeon_feature_type feat = env.grid(pos);
    if ((feat == DNGN_SHALLOW_WATER || feat == DNGN_DEEP_WATER)
        && (flavour == BEAM_COLD || flavour == BEAM_ICE))
    {
        temp_change_terrain(pos, DNGN_FLOOR, 120, TERRAIN_CHANGE_GENERIC);
        if (you.see_cell(pos) && last_bridge_msg_turn != you.num_turns)
        {
            last_bridge_msg_turn = you.num_turns;
            mpr("The water freezes into a solid ice bridge!");
        }
        return true;
    }

    if (feat == DNGN_LAVA
        && (flavour == BEAM_COLD || flavour == BEAM_ICE || flavour == BEAM_WATER
            || flavour == BEAM_PETRIFY || flavour == BEAM_FRAG))
    {
        temp_change_terrain(pos, DNGN_FLOOR, 120, TERRAIN_CHANGE_GENERIC);
        if (you.see_cell(pos) && last_bridge_msg_turn != you.num_turns)
        {
            last_bridge_msg_turn = you.num_turns;
            mpr("The lava cools into a walkable obsidian bridge!");
        }
        return true;
    }

    return false;
}

// ============================================================================
// 9. Trade-Off Curses
// ============================================================================

string frog_tradeoff_curse_name(frog_tradeoff_curse_type curse)
{
    switch (curse)
    {
    case FROG_CURSE_BLOODLUST:   return "bloodlust (+6 Slay, *Corrode)";
    case FROG_CURSE_ARCANE_PACT: return "arcane pact (+10% MP, -Scroll)";
    case FROG_CURSE_GLASS_STEP:  return "glass step (+4 EV, -10% HP)";
    default:                     return "";
    }
}

frog_tradeoff_curse_type frog_get_tradeoff_curse(const item_def &item)
{
    if (!item.props.exists(FROG_TRADEOFF_CURSE_KEY))
        return FROG_CURSE_NONE;
    const int raw = item.props[FROG_TRADEOFF_CURSE_KEY].get_int();
    if (raw <= FROG_CURSE_NONE || raw >= NUM_FROG_TRADEOFF_CURSES)
        return FROG_CURSE_NONE;
    return static_cast<frog_tradeoff_curse_type>(raw);
}

void frog_set_tradeoff_curse(item_def &item, frog_tradeoff_curse_type curse)
{
    if (curse <= FROG_CURSE_NONE || curse >= NUM_FROG_TRADEOFF_CURSES)
        item.props.erase(FROG_TRADEOFF_CURSE_KEY);
    else
        item.props[FROG_TRADEOFF_CURSE_KEY] = static_cast<int>(curse);
}

bool frog_player_has_tradeoff_curse(frog_tradeoff_curse_type curse)
{
    for (const item_def *item : you.equipment.get_slot_items(SLOT_ALL_EQUIPMENT))
        if (item && frog_get_tradeoff_curse(*item) == curse)
            return true;
    return false;
}

// ============================================================================
// 10. 4 Multi-Piece Artifact Sets
// ============================================================================

string frog_artifact_set_name(frog_artifact_set_type set)
{
    switch (set)
    {
    case FROG_SET_GOLEM:         return "Golem Mech-Panoply";
    case FROG_SET_ARCHMAGE:      return "Archmage's Regalia";
    case FROG_SET_OLYMPIAN:      return "Olympian Aegis";
    case FROG_SET_SHADOWSTALKER: return "Shadowstalker's Kit";
    default:                     return "";
    }
}

frog_artifact_set_type frog_item_artifact_set(const item_def &item)
{
    if (!is_unrandom_artefact(item))
        return FROG_SET_NONE;

    switch (item.unrand_idx)
    {
    case UNRAND_GOLEM_HELM:
    case UNRAND_GOLEM_PLATE:
    case UNRAND_GOLEM_GAUNTLETS:
        return FROG_SET_GOLEM;

    case UNRAND_ARCHMAGE_STAFF:
    case UNRAND_ARCHMAGE_ROBE:
    case UNRAND_ARCHMAGE_HAT:
        return FROG_SET_ARCHMAGE;

    case UNRAND_OLYMPIAN_SPEAR:
    case UNRAND_MIRROR_SHIELD_CAMELOT:
    case UNRAND_OLYMPIAN_CLOAK:
        return FROG_SET_OLYMPIAN;

    case UNRAND_SHADOWSTALKER_DAGGER:
    case UNRAND_SHADOWSTALKER_ARMOUR:
    case UNRAND_SHADOWSTALKER_BOOTS:
        return FROG_SET_SHADOWSTALKER;

    default:
        return FROG_SET_NONE;
    }
}

int frog_set_equipped_count(frog_artifact_set_type set)
{
    if (set <= FROG_SET_NONE || set >= NUM_FROG_ARTIFACT_SETS)
        return 0;

    int count = 0;
    for (const item_def *item : you.equipment.get_slot_items(SLOT_ALL_EQUIPMENT))
        if (item && frog_item_artifact_set(*item) == set)
            count++;
    return count;
}

int frog_set_ac_bonus()
{
    const int golem = frog_set_equipped_count(FROG_SET_GOLEM);
    if (golem >= 3)
        return 8;
    if (golem >= 2)
        return 4;
    return 0;
}

int frog_set_ev_bonus()
{
    int ev = 0;
    if (frog_set_equipped_count(FROG_SET_OLYMPIAN) >= 3)
        ev += 4;
    if (frog_set_equipped_count(FROG_SET_SHADOWSTALKER) >= 3)
        ev += 5;
    return ev;
}

int frog_set_hp_bonus()
{
    return frog_set_equipped_count(FROG_SET_GOLEM) >= 3 ? 20 : 0;
}

int frog_set_mp_pct_bonus()
{
    return frog_set_equipped_count(FROG_SET_ARCHMAGE) >= 2 ? 10 : 0;
}

int frog_set_int_bonus()
{
    return frog_set_equipped_count(FROG_SET_ARCHMAGE) >= 2 ? 3 : 0;
}

int frog_set_slay_bonus()
{
    return frog_set_equipped_count(FROG_SET_OLYMPIAN) >= 2 ? 4 : 0;
}

int frog_set_will_bonus()
{
    return frog_set_equipped_count(FROG_SET_ARCHMAGE) >= 3 ? WL_PIP : 0;
}

int frog_set_rf_bonus()
{
    return frog_set_equipped_count(FROG_SET_GOLEM) >= 2 ? 1 : 0;
}

int frog_set_rc_bonus()
{
    return frog_set_equipped_count(FROG_SET_OLYMPIAN) >= 3 ? 1 : 0;
}

int frog_set_relec_bonus()
{
    return frog_set_equipped_count(FROG_SET_OLYMPIAN) >= 2 ? 1 : 0;
}

bool frog_set_rcorr()
{
    return frog_set_equipped_count(FROG_SET_GOLEM) >= 2;
}

bool frog_set_clarity()
{
    return frog_set_equipped_count(FROG_SET_GOLEM) >= 3;
}

bool frog_set_see_invis()
{
    return frog_set_equipped_count(FROG_SET_SHADOWSTALKER) >= 2;
}

int frog_set_spellpower_pct()
{
    return frog_set_equipped_count(FROG_SET_ARCHMAGE) >= 3 ? 15 : 0;
}

int frog_set_stab_pct()
{
    return frog_set_equipped_count(FROG_SET_SHADOWSTALKER) >= 3 ? 20 : 0;
}

// ============================================================================
// 11. Reforge Anvils
// ============================================================================

static string _anvil_coord_key(const coord_def &pos)
{
    return make_stringf("%d,%d", pos.x, pos.y);
}

void frog_place_reforge_anvil(const coord_def &pos)
{
    if (!in_bounds(pos))
        return;
    CrawlHashTable &anvils = env.properties[FROG_ANVILS_KEY].get_table();
    anvils[_anvil_coord_key(pos)] = true;
}

bool frog_is_reforge_anvil(const coord_def &pos)
{
    if (!in_bounds(pos))
        return false;
    if (env.grid(pos) == DNGN_REFORGE_ANVIL)
        return true;
    if (!env.properties.exists(FROG_ANVILS_KEY))
        return false;
    const CrawlHashTable &anvils = env.properties[FROG_ANVILS_KEY].get_table();
    const string key = _anvil_coord_key(pos);
    return anvils.exists(key) && anvils[key].get_bool();
}

void frog_interact_reforge_anvil()
{
    item_def *target = you.weapon();
    if (!target || (target->props.exists(FROG_REFORGED_KEY)
                    && target->props[FROG_REFORGED_KEY].get_bool()))
    {
        target = you.body_armour();
    }
    if (!target)
    {
        mpr("Equip a weapon or body armour to reforge at the Reforge Anvil (500 gold).");
        return;
    }
    if (yesno(make_stringf("Reforge %s at the Reforge Anvil for 500 gold?",
                           target->name(DESC_YOUR).c_str()).c_str(),
              false, 'n'))
    {
        if (frog_reforge_item(*target, 500))
            you.turn_is_over = true;
    }
}

bool frog_reforge_item(item_def &item, int gold_cost, int new_brand)
{
    if (!item.defined() || (item.base_type != OBJ_WEAPONS
                            && item.base_type != OBJ_ARMOUR
                            && item.base_type != OBJ_STAVES))
    {
        return false;
    }

    if (item.props.exists(FROG_REFORGED_KEY)
        && item.props[FROG_REFORGED_KEY].get_bool())
    {
        mpr("That item has already been reforged at an anvil.");
        return false;
    }

    if (you.gold < gold_cost)
    {
        mprf("You need %d gold to reforge %s.",
             gold_cost, item.name(DESC_THE).c_str());
        return false;
    }

    you.del_gold(gold_cost);
    if (item.base_type == OBJ_WEAPONS || item.base_type == OBJ_ARMOUR)
        item.plus += 2;
    if (new_brand >= 0)
    {
        if (item.base_type == OBJ_STAVES)
        {
            frog_set_staff_brand(
                item, static_cast<frog_staff_brand_type>(new_brand));
        }
        else
            item.brand = new_brand;
    }
    item.props[FROG_REFORGED_KEY] = true;
    mprf("Sparks fly! %s emerges reforged and empowered.",
         item.name(DESC_THE).c_str());
    frog_emit_web_fx("reforge", you.pos(), 0, "REFORGED!");
    return true;
}

// ============================================================================
// 12. Wind-Up Telegraph & Slot-Suppression Primitives
// ============================================================================

void frog_start_windup(monster &mon, const coord_def &target)
{
    mon.props[FROG_WINDUP_TARGET_KEY] = target;
    frog_emit_web_fx("windup", mon.pos(), 0, "WIND-UP!");
}

bool frog_is_winding_up(const monster &mon)
{
    return mon.props.exists(FROG_WINDUP_TARGET_KEY);
}

coord_def frog_windup_target(const monster &mon)
{
    if (!mon.props.exists(FROG_WINDUP_TARGET_KEY))
        return coord_def(-1, -1);
    return mon.props[FROG_WINDUP_TARGET_KEY].get_coord();
}

void frog_clear_windup(monster &mon)
{
    mon.props.erase(FROG_WINDUP_TARGET_KEY);
}

void frog_suppress_jewellery(int turns)
{
    if (turns <= 0)
        return;
    const int cur = frog_jewellery_suppressed_turns();
    you.props[FROG_SLOT_SUPPRESS_KEY] = max(cur, turns);
    mprf(MSGCH_WARN, "A suppressing aura silences your jewellery for %d turns!",
         turns);
}

int frog_jewellery_suppressed_turns()
{
    if (!you.props.exists(FROG_SLOT_SUPPRESS_KEY))
        return 0;
    return max(0, you.props[FROG_SLOT_SUPPRESS_KEY].get_int());
}

void frog_tick_jewellery_suppression()
{
    const int cur = frog_jewellery_suppressed_turns();
    if (cur <= 0)
        return;
    if (cur == 1)
    {
        you.props.erase(FROG_SLOT_SUPPRESS_KEY);
        mpr("The suppressing aura around your jewellery fades.");
    }
    else
        you.props[FROG_SLOT_SUPPRESS_KEY] = cur - 1;
}

// ============================================================================
// 13. v0.3 Invariant-Safe Possessor (SP_POSSESSOR)
// ============================================================================

static bool _is_valid_possess_host(monster_type mtype)
{
    return mtype >= MONS_0 && mtype < NUM_MONSTERS
           && mtype != MONS_ARCANE_MIRROR
           && !mons_class_is_stationary(mtype);
}

monster_type frog_possessor_host()
{
    if (you.species != SP_POSSESSOR)
        return MONS_NO_MONSTER;
    if (!you.props.exists(FROG_POSSESS_HOST_KEY))
        return MONS_NO_MONSTER;
    const int raw = you.props[FROG_POSSESS_HOST_KEY].get_int();
    if (raw < 0 || raw >= NUM_MONSTERS)
        return MONS_NO_MONSTER;
    const monster_type mt = static_cast<monster_type>(raw);
    return _is_valid_possess_host(mt) ? mt : MONS_NO_MONSTER;
}

int frog_possessor_cooldown()
{
    if (!you.props.exists(FROG_POSSESS_COOLDOWN_KEY))
        return 0;
    return max(0, you.props[FROG_POSSESS_COOLDOWN_KEY].get_int());
}

void frog_tick_possessor_cooldown()
{
    const int cur = frog_possessor_cooldown();
    if (cur <= 0)
        return;
    if (cur == 1)
    {
        you.props.erase(FROG_POSSESS_COOLDOWN_KEY);
        if (you.species == SP_POSSESSOR)
            mpr("Your soul steadies; you can inhabit a vessel again.");
    }
    else
        you.props[FROG_POSSESS_COOLDOWN_KEY] = cur - 1;
}

void frog_record_possessable_corpse(const monster &mons)
{
    if (mons.is_summoned() || mons.is_firewood()
        || !in_bounds(mons.pos())
        || !_is_valid_possess_host(mons.type)
        || (mons.holiness() & MH_NONLIVING))
    {
        return;
    }

    CrawlVector &vec = env.properties[FROG_POSSESS_CORPSES_KEY].get_vector();
    const int now = you.elapsed_time;

    // Prune stale entries (>25 turns = 250 auts) and replace same-tile entry.
    for (int i = static_cast<int>(vec.size()) - 1; i >= 0; --i)
    {
        CrawlHashTable &e = vec[i].get_table();
        const int ts = e["t"].get_int();
        const coord_def p = e["p"].get_coord();
        if (now - ts > 250 || p == mons.pos())
            vec.erase(i);
    }

    // Keep bounded history size per level.
    while (vec.size() >= 64)
        vec.erase(0);

    CrawlHashTable entry;
    entry["p"] = mons.pos();
    entry["m"] = static_cast<int>(mons.type);
    entry["t"] = now;
    vec.push_back(entry);
}

monster_type frog_possessable_corpse_at(const coord_def &pos)
{
    if (!in_bounds(pos) || !env.properties.exists(FROG_POSSESS_CORPSES_KEY))
        return MONS_NO_MONSTER;

    const CrawlVector &vec = env.properties[FROG_POSSESS_CORPSES_KEY].get_vector();
    const int now = you.elapsed_time;
    for (int i = static_cast<int>(vec.size()) - 1; i >= 0; --i)
    {
        const CrawlHashTable &e = vec[i].get_table();
        if (e["p"].get_coord() != pos)
            continue;
        if (now - e["t"].get_int() > 250)
            continue;
        const int raw = e["m"].get_int();
        if (raw >= 0 && raw < NUM_MONSTERS)
            return static_cast<monster_type>(raw);
    }
    return MONS_NO_MONSTER;
}

int frog_possessor_ac_bonus()
{
    const monster_type host = frog_possessor_host();
    if (host == MONS_NO_MONSTER)
        return 0;
    const int host_ac = max(0, get_mons_class_ac(host));
    const int cap = 12 + you.experience_level / 3;
    return min(cap, max(0, host_ac / 2));
}

int frog_possessor_hp_bonus()
{
    const monster_type host = frog_possessor_host();
    if (host == MONS_NO_MONSTER)
        return 0;
    const int host_hd = max(1, mons_class_hit_dice(host));
    const int cap = max(5, you.experience_level * 5);
    return min(cap, max(0, host_hd * 4));
}

int frog_possessor_uc_bonus()
{
    const monster_type host = frog_possessor_host();
    if (host == MONS_NO_MONSTER)
        return 0;
    const int host_hd = max(1, mons_class_hit_dice(host));
    const int cap = 10 + you.skill(SK_SHAPESHIFTING) / 3;
    return min(cap, max(0, host_hd / 2));
}

size_type frog_possessor_size()
{
    const monster_type host = frog_possessor_host();
    if (host == MONS_NO_MONSTER)
        return SIZE_MEDIUM;
    return mons_class_body_size(host);
}

static int _possessor_primary_res(mon_resist_flags flag)
{
    const monster_type host = frog_possessor_host();
    if (host == MONS_NO_MONSTER)
        return 0;
    const resists_t res = get_mons_class_resists(host);
    // Inherit up to 1 pip of the host's primary resistance.
    const mon_resist_flags order[4] = {
        MR_RES_FIRE, MR_RES_COLD, MR_RES_ELEC, MR_RES_POISON
    };
    for (mon_resist_flags f : order)
    {
        if (get_resist(res, f) > 0)
            return (f == flag) ? 1 : 0;
    }
    return 0;
}

int frog_possessor_res_fire()
{
    return _possessor_primary_res(MR_RES_FIRE);
}

int frog_possessor_res_cold()
{
    return _possessor_primary_res(MR_RES_COLD);
}

int frog_possessor_res_elec()
{
    return _possessor_primary_res(MR_RES_ELEC);
}

int frog_possessor_res_poison()
{
    return _possessor_primary_res(MR_RES_POISON);
}

bool frog_possess_monster_type(monster_type mtype, bool quiet)
{
    if (you.species != SP_POSSESSOR)
    {
        if (!quiet)
            mpr("Only a disembodied Possessor can inhabit another vessel.");
        return false;
    }
    if (frog_possessor_cooldown() > 0)
    {
        if (!quiet)
        {
            mprf("Your soul is still recovering from ejection (%d turns left).",
                 frog_possessor_cooldown());
        }
        return false;
    }
    if (!_is_valid_possess_host(mtype))
    {
        if (!quiet)
            mpr("That vessel cannot be possessed.");
        return false;
    }

    const int old_max = max(1, you.hp_max);
    you.props[FROG_POSSESS_HOST_KEY] = static_cast<int>(mtype);
    calc_hp(true);
    const int hp_gain = max(0, you.hp_max - old_max);
    if (hp_gain > 0)
        you.hp = min(you.hp_max, you.hp + hp_gain);
    you.redraw_armour_class = true;
    you.redraw_hit_points = true;

    if (!quiet)
    {
        mprf("Your soul slips into the vessel of %s! (+%d AC, +%d max HP)",
             mons_type_name(mtype, DESC_A).c_str(),
             frog_possessor_ac_bonus(), frog_possessor_hp_bonus());
    }
    return true;
}

bool frog_possess_corpse(const coord_def &target)
{
    if (you.species != SP_POSSESSOR)
    {
        mpr("Only a Possessor can inhabit slain vessels.");
        return false;
    }
    if (grid_distance(you.pos(), target) > 1)
    {
        mpr("You must stand on or adjacent to a fresh vessel to possess it.");
        return false;
    }
    const monster_type mt = frog_possessable_corpse_at(target);
    if (mt == MONS_NO_MONSTER)
    {
        mpr("There is no fresh corporeal vessel there to possess.");
        return false;
    }
    return frog_possess_monster_type(mt, false);
}

bool frog_leave_possessed_body(bool quiet)
{
    const monster_type host = frog_possessor_host();
    if (host == MONS_NO_MONSTER)
    {
        if (!quiet)
            mpr("You are already in your disembodied soul form.");
        return false;
    }

    you.props[FROG_POSSESS_HOST_KEY] = static_cast<int>(MONS_NO_MONSTER);
    calc_hp(true);
    you.hp = min(you.hp, you.hp_max);
    you.redraw_armour_class = true;
    you.redraw_hit_points = true;

    if (!quiet)
    {
        mprf("You drift free from %s, returning to your disembodied soul form.",
             mons_type_name(host, DESC_THE).c_str());
    }
    return true;
}

bool frog_possessor_try_lethal_eject()
{
    if (you.species != SP_POSSESSOR)
        return false;
    const monster_type host = frog_possessor_host();
    if (host == MONS_NO_MONSTER)
        return false;

    you.props[FROG_POSSESS_HOST_KEY] = static_cast<int>(MONS_NO_MONSTER);
    you.props[FROG_POSSESS_COOLDOWN_KEY] = 12;
    calc_hp(true);
    you.hp = max(1, you.hp_max * 15 / 100);
    you.redraw_armour_class = true;
    you.redraw_hit_points = true;

    mpr("Your host vessel shatters! Your disembodied soul is violently ejected!");
    return true;
}

bool frog_possessor_host_special(const coord_def &target)
{
    const monster_type host = frog_possessor_host();
    if (host == MONS_NO_MONSTER)
    {
        mpr("You must inhabit a host vessel to channel its Host Special.");
        return false;
    }

    const int pow = you.experience_level * 3 + you.skill(SK_SHAPESHIFTING) * 5;
    const monster_type genus = mons_genus(host);

    bolt beam;
    beam.source = you.pos();
    beam.target = target;
    beam.set_agent(&you);
    beam.source_name = mons_type_name(host, DESC_PLAIN);
    beam.range = 6;
    beam.hit = 14 + pow / 10;
    beam.damage = dice_def(3, 5 + pow / 14);
    beam.thrower = KILL_YOU;

    if (genus == MONS_DRAGON || genus == MONS_DRAKE)
    {
        beam.name = "host breath";
        beam.flavour = frog_possessor_res_cold() ? BEAM_COLD : BEAM_FIRE;
        beam.colour = (beam.flavour == BEAM_COLD) ? LIGHTCYAN : LIGHTRED;
        beam.glyph = dchar_glyph(DCHAR_FIRED_ZAP);
        beam.pierce = true;
        mpr("You channel your draconic vessel's innate breath!");
        beam.fire();
        return true;
    }
    if (genus == MONS_GIANT || genus == MONS_OGRE || genus == MONS_TROLL
        || genus == MONS_ELEPHANT)
    {
        mpr("You slam the ground with your massive vessel's trample!");
        for (adjacent_iterator ai(you.pos()); ai; ++ai)
        {
            monster *mon = monster_at(*ai);
            if (!mon || !mon->alive() || mon->friendly())
                continue;
            const int dam = max(1, roll_dice(2, 6 + pow / 12));
            mon->hurt(&you, dam, BEAM_MMISSILE);
            if (mon->alive())
                mon->knockback(you, 2, 0, "trample");
        }
        noisy(10, you.pos());
        return true;
    }

    beam.name = "spectral gaze";
    beam.flavour = BEAM_MMISSILE;
    beam.colour = LIGHTMAGENTA;
    beam.glyph = dchar_glyph(DCHAR_FIRED_ZAP);
    mpr("You project a searing spectral gaze from your host vessel!");
    beam.fire();
    return true;
}

// ============================================================================
// 14. v0.3 4 Bespoke Mirror-Master Spells
// ============================================================================

static vector<monster*> _get_player_mirrors(bool visible_only)
{
    vector<monster*> mirrors;
    for (monster_iterator mi; mi; ++mi)
    {
        if (mi->type != MONS_ARCANE_MIRROR || !mi->alive() || !mi->friendly())
            continue;
        if (visible_only && !you.can_see(**mi))
            continue;
        mirrors.push_back(*mi);
    }
    return mirrors;
}

int frog_count_player_mirrors()
{
    return static_cast<int>(_get_player_mirrors(false).size());
}

int frog_mirror_shard_damage(int pow, int bounces)
{
    const int base = 2 * (4 + max(0, pow) / 14);
    int scaled = base;
    const int clamped_bounces = min(2, max(0, bounces));
    for (int i = 0; i < clamped_bounces; ++i)
        scaled = (scaled * 135 + 50) / 100;
    return max(1, scaled);
}

spret frog_cast_place_mirror(const coord_def &target, int pow, bool fail)
{
    UNUSED(pow);
    if (!in_bounds(target) || grid_distance(you.pos(), target) > 4
        || !you.see_cell(target) || target == you.pos())
    {
        mpr("Choose a visible open tile within range 4.");
        return spret::abort;
    }
    if (!feat_has_solid_floor(env.grid(target)) || actor_at(target))
    {
        mpr("You need an unoccupied floor tile to place an arcane mirror.");
        return spret::abort;
    }

    fail_check();

    // Enforce max 3 active friendly mirrors: evict oldest mirror first.
    vector<monster*> existing = _get_player_mirrors(false);
    while (existing.size() >= 3)
    {
        monster *oldest = existing[0];
        int oldest_seq = oldest->props.exists(FROG_MIRROR_SEQ_KEY)
                         ? oldest->props[FROG_MIRROR_SEQ_KEY].get_int() : 0;
        for (monster *m : existing)
        {
            const int seq = m->props.exists(FROG_MIRROR_SEQ_KEY)
                            ? m->props[FROG_MIRROR_SEQ_KEY].get_int() : 0;
            if (seq < oldest_seq)
            {
                oldest = m;
                oldest_seq = seq;
            }
        }
        monster_die(*oldest, KILL_RESET, NON_MONSTER, true);
        existing = _get_player_mirrors(false);
    }

    mgen_data mg(MONS_ARCANE_MIRROR, BEH_FRIENDLY, target, MHITNOT,
                 MG_FORCE_PLACE);
    mg.set_summoned(&you, SPELL_PLACE_MIRROR, summ_dur(3), false, false);
    monster *mirror = create_monster(mg);
    if (!mirror)
    {
        mpr("The arcane mirror fizzles out.");
        return spret::success;
    }

    mirror->add_ench(mon_enchant(ENCH_SUMMON_TIMER, &you, 350));
    const int next_seq = you.props.exists(FROG_MIRROR_SEQ_KEY)
                         ? you.props[FROG_MIRROR_SEQ_KEY].get_int() + 1 : 1;
    you.props[FROG_MIRROR_SEQ_KEY] = next_seq;
    mirror->props[FROG_MIRROR_SEQ_KEY] = next_seq;
    noisy(2, target);
    mpr("A shimmering arcane mirror crystallises in mid-air!");
    return spret::success;
}

spret frog_cast_mirror_shard(const coord_def &target, int pow, bool fail)
{
    if (!in_bounds(target) || target == you.pos())
    {
        mpr("Choose a target for Mirror Shard Beam.");
        return spret::abort;
    }

    fail_check();

    coord_def seg_src = you.pos();
    coord_def seg_dst = target;
    vector<coord_def> visited_bounces;

    for (int bounce = 0; bounce <= 2; ++bounce)
    {
        ray_def ray;
        if (!find_ray(seg_src, seg_dst, ray, opc_solid_see))
            break;

        const int base_die = 4 + max(0, pow) / 14;
        const int mult_pct = (bounce == 0) ? 100
                             : (bounce == 1 ? 135 : 182);
        coord_def bounce_tile(-1, -1);

        for (int step = 0; step < 6; ++step)
        {
            ray.advance();
            const coord_def p = ray.pos();
            if (!in_bounds(p))
                break;

            if (env.grid(p) == DNGN_CRYSTAL_WALL)
            {
                if (find(visited_bounces.begin(), visited_bounces.end(), p)
                    == visited_bounces.end())
                {
                    bounce_tile = p;
                }
                break;
            }
            if (cell_is_solid(p))
                break;

            monster *mon = monster_at(p);
            if (!mon || !mon->alive())
                continue;

            if (mon->type == MONS_ARCANE_MIRROR && mon->friendly())
            {
                if (find(visited_bounces.begin(), visited_bounces.end(), p)
                    == visited_bounces.end())
                {
                    bounce_tile = p;
                    break;
                }
                continue;
            }

            if (mon->friendly())
                continue;

            const int raw_dam = roll_dice(2, base_die) * mult_pct / 100;
            const int ac_half = mon->armour_class() / 2;
            const int final_dam = max(1, raw_dam - random2(ac_half + 1));
            mon->hurt(&you, final_dam, BEAM_MMISSILE);
            if (bounce > 0 && mon->alive())
            {
                mprf("The refracted shard pierces %s for +%d%% power!",
                     mon->name(DESC_THE).c_str(), mult_pct - 100);
            }
        }

        if (!in_bounds(bounce_tile) || bounce == 2)
            break;

        visited_bounces.push_back(bounce_tile);

        // Find nearest visible hostile within range 6 of bounce_tile.
        monster *best_foe = nullptr;
        int best_dist = 999;
        for (monster_iterator mi; mi; ++mi)
        {
            if (!mi->alive() || mi->friendly() || !you.can_see(**mi))
                continue;
            if (mi->pos() == bounce_tile)
                continue;
            const int d = grid_distance(bounce_tile, mi->pos());
            if (d <= 6 && d < best_dist && cell_see_cell(bounce_tile, mi->pos(), LOS_NO_TRANS))
            {
                best_dist = d;
                best_foe = *mi;
            }
        }
        if (!best_foe)
            break;

        mprf("Your Mirror Shard Beam refracts toward %s!",
             best_foe->name(DESC_THE).c_str());
        seg_src = bounce_tile;
        seg_dst = best_foe->pos();
    }

    return spret::success;
}

spret frog_cast_refracted_blink(const coord_def &target, int pow, bool fail)
{
    if (you.no_tele(true))
    {
        mpr("You cannot translocate right now!");
        return spret::abort;
    }
    monster *mirror = in_bounds(target) ? monster_at(target) : nullptr;
    if (!mirror || mirror->type != MONS_ARCANE_MIRROR || !mirror->friendly()
        || !you.can_see(*mirror))
    {
        mpr("You must target a visible friendly arcane mirror.");
        return spret::abort;
    }
    if (!you.is_habitable(target))
    {
        mpr("That mirror hovers over impassable terrain!");
        return spret::abort;
    }

    fail_check();

    const coord_def dest = mirror->pos();
    monster_die(*mirror, KILL_RESET, NON_MONSTER, true);
    you.move_to(dest, crawl_state.io_inited ? MV_TRANSLOCATION : MV_INTERNAL);
    mpr("You flash into the mirror and shatter it in a blinding burst!");

    const int blind_dur = (2 + random2(3)) * BASELINE_DELAY;
    for (adjacent_iterator ai(dest); ai; ++ai)
    {
        monster *foe = monster_at(*ai);
        if (!foe || !foe->alive() || foe->friendly())
            continue;
        if (!foe->check_willpower(&you, 40 + pow))
            foe->add_ench(mon_enchant(ENCH_BLIND, &you, blind_dur));
    }
    return spret::success;
}

spret frog_cast_shatter_mirrors(int pow, bool fail)
{
    vector<monster*> mirrors = _get_player_mirrors(true);
    if (mirrors.empty())
    {
        mpr("There are no visible arcane mirrors to shatter!");
        return spret::abort;
    }

    fail_check();

    vector<coord_def> centers;
    for (monster *m : mirrors)
    {
        centers.push_back(m->pos());
        monster_die(*m, KILL_RESET, NON_MONSTER, true);
    }

    mprf("You detonate %d arcane mirror%s in a storm of crystal shrapnel!",
         static_cast<int>(centers.size()), centers.size() == 1 ? "" : "s");

    map<mid_t, int> hit_counts;
    const int die_size = 6 + max(0, pow) / 12;

    for (const coord_def &c : centers)
    {
        noisy(10, c);
        for (adjacent_iterator ai(c, false); ai; ++ai)
        {
            monster *foe = monster_at(*ai);
            if (!foe || !foe->alive() || foe->friendly())
                continue;
            const int dam = max(1, roll_dice(3, die_size));
            hit_counts[foe->mid]++;
            foe->hurt(&you, dam, BEAM_MMISSILE);
            if (foe->alive() && hit_counts[foe->mid] >= 2)
                foe->add_ench(mon_enchant(ENCH_WEAK, &you, 5 * BASELINE_DELAY));
        }
    }

    return spret::success;
}

// ============================================================================
// 15. v0.3 Bahamut & Tiamat (GOD_BAHAMUT_TIAMAT)
// ============================================================================

bool frog_bt_is_draconic()
{
    return species::is_draconian(you.species)
           || you.species == SP_FROG_DRAGON;
}

frog_bt_aspect_type frog_bt_aspect()
{
    if (!you.props.exists(FROG_BT_ASPECT_KEY))
        return FROG_BT_PLATINUM;
    return you.props[FROG_BT_ASPECT_KEY].get_int() == FROG_BT_CHROMATIC
           ? FROG_BT_CHROMATIC : FROG_BT_PLATINUM;
}

int frog_bt_ac_bonus()
{
    if (!you_worship(GOD_BAHAMUT_TIAMAT) || you.piety() < piety_breakpoint(0))
        return 0;
    // +2 to +8 AC scaling linearly with piety.
    const int raw = 2 + min(6, (you.piety() - piety_breakpoint(0)) * 6
                               / max(1, MAX_PIETY - piety_breakpoint(0)));
    if (!frog_bt_is_draconic() && you.body_armour()
        && property(*you.body_armour(), PARM_EVASION) <= -50)
    {
        return max(1, raw / 2);
    }
    return raw;
}

int frog_bt_rf_bonus()
{
    if (!you_worship(GOD_BAHAMUT_TIAMAT))
        return 0;
    int bonus = 0;
    if (you.piety() >= piety_breakpoint(1)
        && frog_bt_aspect() == FROG_BT_CHROMATIC && frog_bt_is_draconic())
    {
        bonus += 1;
    }
    if (you.piety() >= piety_breakpoint(5)
        && frog_bt_aspect() == FROG_BT_CHROMATIC)
    {
        bonus += 1;
    }
    return min(1, bonus);
}

int frog_bt_rc_bonus()
{
    if (!you_worship(GOD_BAHAMUT_TIAMAT))
        return 0;
    int bonus = 0;
    if (you.piety() >= piety_breakpoint(1)
        && frog_bt_aspect() == FROG_BT_PLATINUM)
    {
        bonus += 1;
    }
    if (you.piety() >= piety_breakpoint(5)
        && frog_bt_aspect() == FROG_BT_PLATINUM)
    {
        bonus += 1;
    }
    return min(1, bonus);
}

int frog_bt_will_bonus()
{
    if (!you_worship(GOD_BAHAMUT_TIAMAT) || you.piety() < piety_breakpoint(1))
        return 0;
    return frog_bt_aspect() == FROG_BT_PLATINUM ? WL_PIP : 0;
}

int frog_bt_breath_mult_pct()
{
    int mult = frog_bt_is_draconic() ? 100 : 80;
    if (you_worship(GOD_BAHAMUT_TIAMAT) && you.piety() >= piety_breakpoint(1)
        && frog_bt_aspect() == FROG_BT_CHROMATIC)
    {
        mult = mult * 125 / 100;
    }
    return mult;
}

void frog_tick_bt_cooldowns()
{
    for (const char *key : { FROG_BT_ATTUNE_CD_KEY, FROG_BT_SURGE_CD_KEY })
    {
        if (!you.props.exists(key))
            continue;
        const int v = you.props[key].get_int();
        if (v <= 1)
            you.props.erase(key);
        else
            you.props[key] = v - 1;
    }
}

bool frog_bt_attune_breath()
{
    if (!you_worship(GOD_BAHAMUT_TIAMAT))
        return false;
    if (you.props.exists(FROG_BT_ATTUNE_CD_KEY)
        && you.props[FROG_BT_ATTUNE_CD_KEY].get_int() > 0)
    {
        mprf("Breath Attunement is recharging (%d turns left).",
             you.props[FROG_BT_ATTUNE_CD_KEY].get_int());
        return false;
    }

    const frog_bt_aspect_type next = (frog_bt_aspect() == FROG_BT_PLATINUM)
                                     ? FROG_BT_CHROMATIC : FROG_BT_PLATINUM;
    you.props[FROG_BT_ASPECT_KEY] = static_cast<int>(next);
    you.props[FROG_BT_ATTUNE_CD_KEY] = 15;
    you.redraw_armour_class = true;

    if (next == FROG_BT_PLATINUM)
        mpr("Bahamut's Platinum radiance suffuses you (rC+, Will+).");
    else
    {
        mprf("Tiamat's Chromatic fury ignites your breath (+25%% breath power%s)!",
             frog_bt_is_draconic() ? ", rF+" : " - Mortal Aspect");
    }
    return true;
}

bool frog_bt_summon_drake()
{
    if (!you_worship(GOD_BAHAMUT_TIAMAT))
        return false;

    int active = 0;
    for (monster_iterator mi; mi; ++mi)
    {
        if (mi->alive() && mi->friendly()
            && mi->props.exists("frog_bt_dragonkin"))
        {
            active++;
        }
    }
    if (active >= 2)
    {
        mpr("Bahamut & Tiamat already lend you two allied dragonkin.");
        return false;
    }

    const int invo = you.skill(SK_INVOCATIONS);
    monster_type kind = MONS_RIME_DRAKE;
    if (invo >= 16)
    {
        kind = one_chance_in(3) ? MONS_STORM_DRAGON
                                : (coinflip() ? MONS_FIRE_DRAGON : MONS_ICE_DRAGON);
    }
    else if (invo >= 9)
        kind = coinflip() ? MONS_LINDWURM : MONS_SWAMP_DRAKE;
    else
        kind = coinflip() ? MONS_RIME_DRAKE : MONS_SWAMP_DRAKE;

    const int to_spawn = min(2 - active, (invo >= 12 && coinflip()) ? 2 : 1);
    int spawned = 0;
    for (int i = 0; i < to_spawn; ++i)
    {
        coord_def spawn_pos(-1, -1);
        for (adjacent_iterator ai(you.pos()); ai; ++ai)
        {
            if (in_bounds(*ai) && feat_has_solid_floor(env.grid(*ai))
                && !actor_at(*ai))
            {
                spawn_pos = *ai;
                break;
            }
        }
        if (!in_bounds(spawn_pos))
            break;
        mgen_data mg(kind, BEH_FRIENDLY, spawn_pos, MHITYOU, MG_FORCE_PLACE);
        mg.set_summoned(&you, 0, summ_dur(4), false, false);
        mg.god = GOD_BAHAMUT_TIAMAT;
        if (monster *drake = create_monster(mg))
        {
            drake->props["frog_bt_dragonkin"] = true;
            spawned++;
        }
    }
    if (spawned == 0)
    {
        mpr("There is no room to call dragonkin here.");
        return false;
    }
    mprf("Twin dragon roars answer your call! (%d dragonkin summoned)", spawned);
    return true;
}

bool frog_bt_wing_surge(const coord_def &target)
{
    if (!you_worship(GOD_BAHAMUT_TIAMAT))
        return false;
    if (you.props.exists(FROG_BT_SURGE_CD_KEY)
        && you.props[FROG_BT_SURGE_CD_KEY].get_int() > 0)
    {
        mprf("Wing Surge is recharging (%d turns left).",
             you.props[FROG_BT_SURGE_CD_KEY].get_int());
        return false;
    }
    if (you.cannot_move())
    {
        mpr("You cannot move to surge on your wings right now!");
        return false;
    }
    if (you.is_constricted())
    {
        mpr("You cannot take wing while constricted!");
        return false;
    }
    if (!in_bounds(target) || grid_distance(you.pos(), target) > 3
        || grid_distance(you.pos(), target) < 1
        || !you.see_cell(target) || actor_at(target)
        || cell_is_solid(target))
    {
        mpr("Choose an open visible tile within 3 spaces for Wing Surge.");
        return false;
    }

    you.increase_duration(DUR_FLIGHT, 5);
    you.move_to(target, crawl_state.io_inited ? MV_TRANSLOCATION : MV_INTERNAL);
    you.props[FROG_BT_SURGE_CD_KEY] = 10;
    mpr("Spectral draconic wings propel you forward in a thunderous gust!");

    for (adjacent_iterator ai(target); ai; ++ai)
    {
        monster *foe = monster_at(*ai);
        if (!foe || !foe->alive() || foe->friendly())
            continue;
        foe->knockback(you, 2, 0, "wing surge");
    }
    return true;
}

bool frog_bt_twin_nova(const coord_def &target)
{
    if (!you_worship(GOD_BAHAMUT_TIAMAT))
        return false;
    if (!in_bounds(target) || target == you.pos())
    {
        mpr("Choose a direction for Twin Breath Nova.");
        return false;
    }

    const int pow = (you.skill(SK_INVOCATIONS) * 2 + you.experience_level)
                    * frog_bt_breath_mult_pct() / 100;

    bolt frost;
    frost.name = "platinum frost breath";
    frost.flavour = BEAM_COLD;
    frost.colour = LIGHTCYAN;
    frost.glyph = dchar_glyph(DCHAR_FIRED_ZAP);
    frost.source = you.pos();
    frost.target = target;
    frost.set_agent(&you);
    frost.range = 6;
    frost.hit = AUTOMATIC_HIT;
    frost.pierce = true;
    frost.damage = dice_def(3, max(4, 6 + pow / 4));
    frost.thrower = KILL_YOU;

    bolt fire = frost;
    fire.name = "chromatic fire-lightning breath";
    fire.flavour = BEAM_FIRE;
    fire.colour = LIGHTRED;

    mpr("Platinum frost and chromatic lightning erupt in a Twin Breath Nova!");
    frost.fire();
    fire.fire();

    // Freeze shallow water / cool lava along the ray.
    ray_def ray;
    if (find_ray(you.pos(), target, ray, opc_solid_see))
    {
        for (int step = 0; step < 6; ++step)
        {
            ray.advance();
            const coord_def p = ray.pos();
            if (!in_bounds(p) || cell_is_solid(p))
                break;
            if (env.grid(p) == DNGN_LAVA || env.grid(p) == DNGN_SHALLOW_WATER
                || env.grid(p) == DNGN_DEEP_WATER)
            {
                frog_try_terrain_bridge(p, BEAM_COLD);
            }
        }
    }
    return true;
}

void frog_bt_on_ancalagon_kill()
{
    if (!you_worship(GOD_BAHAMUT_TIAMAT) || you.piety() < piety_breakpoint(5))
        return;
    if (you.props.exists("frog_bt_ancalagon_gift"))
        return;

    you.props["frog_bt_ancalagon_gift"] = true;
    int item_slot = items(true, OBJ_SCROLLS, SCR_ACQUIREMENT, 0);
    if (item_slot != NON_ITEM)
        move_item_to_grid(&item_slot, you.pos(), true);
    simple_god_message(" roars in triumph over Ancalagon the Black and bestows "
                       "a Scroll of Acquirement!");
}

god_type frog_altar_god_at(const coord_def &pos)
{
    if (!in_bounds(pos))
        return GOD_NO_GOD;
    const dungeon_feature_type feat = env.grid(pos);
    if (feat == DNGN_ALTAR_ECUMENICAL)
    {
        const string tag = env.markers.property_at(pos, MAT_ANY,
                                                   FROG_ALTAR_GOD_KEY);
        if (tag == "bahamut_tiamat")
            return GOD_BAHAMUT_TIAMAT;
    }
    return feat_altar_god(feat);
}

// ============================================================================
// 16. v0.3 Ritual Kikubaaqudgha
// ============================================================================

bool frog_kiku_blood_sublimation()
{
    if (!you_worship(GOD_KIKUBAAQUDGHA))
        return false;
    if (you.hp <= 20)
    {
        mpr("Your vitality is too low (<= 20 HP) for Blood Sublimation!");
        return false;
    }
    if (you.magic_points >= you.max_magic_points)
    {
        mpr("Your magical reserves are already full.");
        return false;
    }

    const int hp_cost = random_range(12, 18);
    const int mp_gain = random_range(8, 14);
    you.hp = max(1, you.hp - hp_cost);
    inc_mp(mp_gain);
    you.redraw_hit_points = true;
    you.redraw_magic_points = true;
    mprf("You sublimate %d vitality into %d MP in Kikubaaqudgha's name!",
         hp_cost, mp_gain);
    return true;
}

bool frog_kiku_corpse_ritual_enabled()
{
    if (!you_worship(GOD_KIKUBAAQUDGHA))
        return false;
    return you.props.exists(FROG_KIKU_CORPSE_RITUAL_KEY)
           && you.props[FROG_KIKU_CORPSE_RITUAL_KEY].get_bool();
}

bool frog_kiku_toggle_corpse_ritual()
{
    if (!you_worship(GOD_KIKUBAAQUDGHA))
        return false;
    const bool next = !frog_kiku_corpse_ritual_enabled();
    you.props[FROG_KIKU_CORPSE_RITUAL_KEY] = next;
    mprf("Kikubaaqudgha's Corpse Ritual aura is now %s.",
         next ? "ACTIVE" : "inactive");
    return true;
}

void frog_kiku_on_necro_kill(const coord_def &pos)
{
    if (!frog_kiku_corpse_ritual_enabled() || !in_bounds(pos))
        return;
    if (you.piety() < 60)
        return;

    lose_piety(1);

    const int bonus = you.skill(SK_INVOCATIONS) / 2;
    for (adjacent_iterator ai(pos, false); ai; ++ai)
    {
        monster *foe = monster_at(*ai);
        if (!foe || !foe->alive() || foe->friendly())
            continue;
        foe->hurt(&you, max(1, roll_dice(2, 8) + bonus), BEAM_MMISSILE);
    }

    // Cap active ritual allies at 2.
    int active = 0;
    for (monster_iterator mi; mi; ++mi)
    {
        if (mi->alive() && mi->friendly()
            && mi->props.exists("frog_kiku_ritual_ally"))
        {
            active++;
        }
    }
    if (active < 2)
    {
        mgen_data mg(MONS_DRAUGR, BEH_FRIENDLY, pos, MHITYOU);
        mg.set_summoned(&you, 0, summ_dur(3), false, false);
        mg.god = GOD_KIKUBAAQUDGHA;
        if (monster *ally = create_monster(mg))
        {
            ally->props["frog_kiku_ritual_ally"] = true;
            mpr("Bone shrapnel erupts and raises a transient draugr!");
        }
    }
}

// ============================================================================
// 17. v0.3 Twisted Yredelemnul
// ============================================================================

monster *frog_yred_find_abomination()
{
    for (monster_iterator mi; mi; ++mi)
    {
        if (mi->alive() && mi->friendly()
            && mi->props.exists(FROG_YRED_TWISTED_PET_KEY))
        {
            return *mi;
        }
    }
    return nullptr;
}

int frog_yred_abomination_traits(const monster &mon)
{
    if (!mon.props.exists(FROG_YRED_TWISTED_TRAITS_KEY))
        return FROG_YRED_TRAIT_NONE;
    return mon.props[FROG_YRED_TWISTED_TRAITS_KEY].get_int();
}

static int _count_bits(int mask)
{
    int n = 0;
    while (mask)
    {
        n += (mask & 1);
        mask >>= 1;
    }
    return n;
}

bool frog_yred_twisted_abomination()
{
    if (!you_worship(GOD_YREDELEMNUL))
        return false;

    const int invo = you.skill(SK_INVOCATIONS);
    const int max_traits = you.piety() >= piety_breakpoint(4) ? 2 : 1;

    if (monster *existing = frog_yred_find_abomination())
    {
        int mask = frog_yred_abomination_traits(*existing);
        const int traits[4] = {
            FROG_YRED_TRAIT_VAMPIRIC,
            FROG_YRED_TRAIT_ACIDIC,
            FROG_YRED_TRAIT_REACHING,
            FROG_YRED_TRAIT_BONE_PLATE,
        };
        const char *names[4] = {
            "Vampiric Claws",
            "Acidic Hide",
            "Reaching Tentacles",
            "Bone Plating",
        };
        int chosen_idx = 0;
        for (int i = 0; i < 4; ++i)
        {
            if (!(mask & traits[i]))
            {
                chosen_idx = i;
                break;
            }
        }
        if (_count_bits(mask) >= max_traits)
            mask = traits[chosen_idx];
        else
            mask |= traits[chosen_idx];

        existing->props[FROG_YRED_TWISTED_TRAITS_KEY] = mask;
        if (traits[chosen_idx] == FROG_YRED_TRAIT_BONE_PLATE)
            existing->max_hit_points += 18 + invo;
        existing->hit_points = min(existing->max_hit_points,
                                   existing->hit_points + 25 + invo * 2);
        mprf("You graft %s onto your Twisted Abomination!", names[chosen_idx]);
        return true;
    }

    coord_def spawn_pos(-1, -1);
    for (adjacent_iterator ai(you.pos()); ai; ++ai)
    {
        if (in_bounds(*ai) && feat_has_solid_floor(env.grid(*ai))
            && !actor_at(*ai))
        {
            spawn_pos = *ai;
            break;
        }
    }
    if (!in_bounds(spawn_pos))
    {
        mpr("There is no space to stitch together a Twisted Abomination.");
        return false;
    }

    mgen_data mg(MONS_ABOMINATION_LARGE, BEH_FRIENDLY, spawn_pos, MHITYOU,
                 MG_FORCE_PLACE);
    mg.god = GOD_YREDELEMNUL;
    mg.hd = max(8, 8 + invo / 2 + you.piety() / 35);
    monster *pet = create_monster(mg);
    if (!pet)
    {
        mpr("There is no space to stitch together a Twisted Abomination.");
        return false;
    }

    pet->props[FROG_YRED_TWISTED_PET_KEY] = true;
    pet->props[FROG_YRED_TWISTED_TRAITS_KEY] = static_cast<int>(FROG_YRED_TRAIT_VAMPIRIC);
    pet->max_hit_points = max(pet->max_hit_points,
                              65 + invo * 5 + you.piety() / 3);
    pet->hit_points = pet->max_hit_points;
    add_companion(pet);
    mpr("Flesh and shadow knit together into your Twisted Abomination!");
    return true;
}
