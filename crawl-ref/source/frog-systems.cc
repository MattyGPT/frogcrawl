/**
 * @file
 * @brief FrogCrawl PR-2 tactical systems implementation.
 **/

#include "AppHdr.h"

#include "frog-systems.h"

#include "act-iter.h"
#include "art-enum.h"
#include "artefact.h"
#include "coordit.h"
#include "env.h"
#include "frogcrawl.h"
#include "item-prop.h"
#include "items.h"
#include "makeitem.h"
#include "message.h"
#include "monster.h"
#include "notes.h"
#include "player.h"
#include "player-equip.h"
#include "prompt.h"
#include "random.h"
#include "religion.h"
#include "shout.h"
#include "skills.h"
#include "stringutil.h"
#include "terrain.h"

// ============================================================================
// 1. Generalized Dual-Wielding & Retaliation Cap
// ============================================================================

bool frog_can_dual_wield()
{
    if (you.has_mutation(MUT_WIELD_OFFHAND))
        return true;
    return !you.has_mutation(MUT_NO_GRASPING)
           && !you.has_mutation(MUT_MISSING_HAND)
           && you.body_size(PSIZE_TORSO, true) >= SIZE_SMALL;
}

int frog_dual_wield_delay_penalty(const item_def *primary,
                                  const item_def *offhand)
{
    if (!primary || !offhand || you.has_mutation(MUT_WIELD_OFFHAND))
        return 0;

    const skill_type sk1 = item_attack_skill(*primary);
    const skill_type sk2 = item_attack_skill(*offhand);
    const int avg_skill = (you.skill(sk1) + you.skill(sk2)) / 2;
    // 0.7 aut penalty at 0 skill, scaling smoothly down to 0.2 aut at 20 skill.
    return max(2, 7 - avg_skill / 4);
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
    return true;
}

// ============================================================================
// 12. Wind-Up Telegraph & Slot-Suppression Primitives
// ============================================================================

void frog_start_windup(monster &mon, const coord_def &target)
{
    mon.props[FROG_WINDUP_TARGET_KEY] = target;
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
