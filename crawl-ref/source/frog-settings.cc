/**
 * @file
 * @brief FrogCrawl pre-game & live mid-game Settings & Modifiers system.
 **/

#include "AppHdr.h"

#include "frog-settings.h"

#include <algorithm>
#include <vector>

#include "env.h"
#include "files.h"
#include "frog-systems.h"
#include "hiscores.h"
#include "item-name.h"
#include "items.h"
#include "libutil.h"
#include "menu.h"
#include "message.h"
#include "notes.h"
#include "options.h"
#include "output.h"
#include "player-equip.h"
#include "player.h"
#include "prompt.h"
#include "state.h"
#include "stringutil.h"
#ifdef USE_TILE_LOCAL
#include "frog-audio-sdl.h"
#include "frog-fx-sdl.h"
#include "tilesdl.h"
#endif
#include "version.h"
#include "view.h"
#include "wizard.h"

using std::max;
using std::min;
using std::string;
using std::vector;

static int _clamp_int(int v, int lo, int hi)
{
    return max(lo, min(hi, v));
}

static bool _in_active_game()
{
    return crawl_state.game_started;
}

static int _get_prop_or_opt_int(const char *key, int opt_val, int lo, int hi)
{
    if (you.props.exists(key))
        return _clamp_int(you.props[key].get_int(), lo, hi);
    return _clamp_int(opt_val, lo, hi);
}

static bool _get_prop_or_opt_bool(const char *key, bool opt_val)
{
    if (you.props.exists(key))
        return you.props[key].get_bool();
    return opt_val;
}

static void _append_history_tag(const string &tag)
{
    if (tag.empty())
        return;
    string hist = you.props.exists(FROG_MOD_HISTORY_KEY)
                      ? you.props[FROG_MOD_HISTORY_KEY].get_string()
                      : "";
    // Avoid exact duplicate token entries.
    vector<string> parts = split_string(",", hist);
    for (const string &p : parts)
        if (p == tag)
            return;
    if (!hist.empty())
        hist += ",";
    hist += tag;
    you.props[FROG_MOD_HISTORY_KEY] = hist;
}

static void _record_active_mod_tags()
{
    const int runes = frog_zot_runes_required();
    if (runes != 3)
        _append_history_tag(make_stringf("Runes=%d", runes));
    if (frog_starting_gold_bonus() > 0)
        _append_history_tag(make_stringf("StartGold=%d", frog_starting_gold_bonus()));
    if (frog_atheist_vow())
        _append_history_tag("Atheist");
    if (frog_ironman_birth())
        _append_history_tag("Ironman");
    if (frog_extra_ring_slots() > 0)
        _append_history_tag(make_stringf("ExtraRings=+%d", frog_extra_ring_slots()));
    if (frog_extra_amulet_slots() > 0)
        _append_history_tag(make_stringf("ExtraAmulets=+%d", frog_extra_amulet_slots()));
    if (frog_universal_dual_wield())
        _append_history_tag("AllDualWield");
    if (frog_offhand_delay_setting() == FROG_OFFHAND_HALF)
        _append_history_tag("OffhandDelay=Half");
    else if (frog_offhand_delay_setting() == FROG_OFFHAND_ZERO)
        _append_history_tag("OffhandDelay=Zero");
    if (frog_xp_mult_pct() != 100)
        _append_history_tag(make_stringf("XP=%d%%", frog_xp_mult_pct()));
    if (frog_mon_hp_mult_pct() != 100)
        _append_history_tag(make_stringf("MonHP=%d%%", frog_mon_hp_mult_pct()));
    if (frog_mon_dmg_mult_pct() != 100)
        _append_history_tag(make_stringf("MonDmg=%d%%", frog_mon_dmg_mult_pct()));
    if (frog_player_dmg_mult_pct() != 100)
        _append_history_tag(make_stringf("PlayerDmg=%d%%", frog_player_dmg_mult_pct()));
    if (frog_regen_mult_pct() != 100)
        _append_history_tag(make_stringf("Regen=%d%%", frog_regen_mult_pct()));
    if (frog_loot_quality() == FROG_LOOT_GENEROUS)
        _append_history_tag("Loot=Generous");
    else if (frog_loot_quality() == FROG_LOOT_BONANZA)
        _append_history_tag("Loot=Bonanza");
    if (frog_piety_mult_pct() != 100)
        _append_history_tag(make_stringf("Piety=%d%%", frog_piety_mult_pct()));
    if (frog_gold_mult_pct() != 100)
        _append_history_tag(make_stringf("Gold=%d%%", frog_gold_mult_pct()));
    if (frog_no_malmutate())
        _append_history_tag("NoMalmut");
    if (frog_no_doom())
        _append_history_tag("NoDoom");
    if (frog_id_mode() == FROG_ID_AUTO_ALL)
        _append_history_tag("ID=AutoAll");
    else if (frog_id_mode() == FROG_ID_CLASSIC)
        _append_history_tag("ID=Classic");
    if (you.wizard || you.suppress_wizard)
        _append_history_tag("Wizard");
    else if (you.explore)
        _append_history_tag("Explore");
}

// ============================================================================
// Birth Initialization & Standard Reset
// ============================================================================

void frog_init_run_settings(const newgame_def &ng)
{
    UNUSED(ng);
    you.props[FROG_ZOT_RUNES_KEY]       = _clamp_int(Options.frog_zot_runes, 0, 15);
    you.props[FROG_START_GOLD_KEY]      = _clamp_int(Options.frog_start_gold, 0, 5000);
    you.props[FROG_ATHEIST_VOW_KEY]     = Options.frog_atheist_vow;
    you.props[FROG_IRONMAN_BIRTH_KEY]   = Options.frog_ironman_birth;
    you.props[FROG_EXTRA_RINGS_KEY]     = _clamp_int(Options.frog_extra_rings, 0, FROG_MAX_EXTRA_RINGS);
    you.props[FROG_EXTRA_AMULETS_KEY]   = _clamp_int(Options.frog_extra_amulets, 0, FROG_MAX_EXTRA_AMULETS);
    you.props[FROG_ALL_DUAL_WIELD_KEY]  = Options.frog_all_dual_wield;
    you.props[FROG_OFFHAND_DELAY_KEY]   = _clamp_int(Options.frog_offhand_delay, 0, NUM_FROG_OFFHAND_MODES - 1);
    you.props[FROG_XP_MULT_KEY]         = _clamp_int(Options.frog_xp_mult, 50, 300);
    you.props[FROG_MON_HP_MULT_KEY]     = _clamp_int(Options.frog_mon_hp_mult, 50, 200);
    you.props[FROG_MON_DMG_MULT_KEY]    = _clamp_int(Options.frog_mon_dmg_mult, 50, 200);
    you.props[FROG_PLAYER_DMG_KEY]      = _clamp_int(Options.frog_player_dmg_mult, 75, 200);
    you.props[FROG_REGEN_MULT_KEY]      = _clamp_int(Options.frog_regen_mult, 50, 300);
    you.props[FROG_LOOT_QUALITY_KEY]    = _clamp_int(Options.frog_loot_quality, 0, NUM_FROG_LOOT_MODES - 1);
    you.props[FROG_PIETY_MULT_KEY]      = _clamp_int(Options.frog_piety_mult, 50, 200);
    you.props[FROG_GOLD_MULT_KEY]       = _clamp_int(Options.frog_gold_mult, 50, 300);
    you.props[FROG_NO_MALMUT_KEY]       = Options.frog_no_malmut;
    you.props[FROG_NO_DOOM_KEY]         = Options.frog_no_doom;
    you.props[FROG_SHOW_EQUIP_DIFF_KEY]  = Options.frog_show_equip_diff;
    you.props[FROG_BRANCH_WARN_KEY]      = Options.frog_branch_warnings;
    you.props[FROG_NO_PORTAL_TIMERS_KEY] = Options.frog_no_portal_timers;
    const auto idm = str_to_frog_id_mode(Options.frog_id_mode);
    you.props[FROG_ID_MODE_KEY]          = static_cast<int>(idm);

    you.props[FROG_MOD_TIER_KEY]    = static_cast<int>(FROG_TIER_STANDARD);
    you.props[FROG_MOD_HISTORY_KEY] = string("");
    if (idm == FROG_ID_AUTO_ALL)
        frog_auto_identify_all_known();
    frog_update_mod_taint();
}

string frog_reset_settings_to_standard(bool in_game)
{
    if (!in_game)
    {
        Options.frog_world_preset    = "curated";
        Options.frog_coffee_break    = false;
        Options.frog_flavor_mode     = "curated";
        Options.frog_zot_runes       = 3;
        Options.frog_zot_clock       = "standard";
        Options.frog_aoo_mode        = true;
        Options.frog_start_gold      = 0;
        Options.frog_atheist_vow     = false;
        Options.frog_ironman_birth   = false;
        Options.frog_extra_rings     = 0;
        Options.frog_extra_amulets   = 0;
        Options.frog_all_dual_wield  = false;
        Options.frog_offhand_delay   = FROG_OFFHAND_STANDARD;
        Options.frog_xp_mult         = 100;
        Options.frog_mon_hp_mult     = 100;
        Options.frog_mon_dmg_mult    = 100;
        Options.frog_player_dmg_mult = 100;
        Options.frog_regen_mult      = 100;
        Options.frog_loot_quality    = FROG_LOOT_STANDARD;
        Options.frog_piety_mult      = 100;
        Options.frog_gold_mult       = 100;
        Options.frog_no_malmut       = false;
        Options.frog_no_doom         = false;
        Options.frog_show_equip_diff  = true;
        Options.frog_branch_warnings  = true;
        Options.frog_no_portal_timers = false;
        Options.frog_id_mode          = "standard";
        return "";
    }

    // Live reset: reset all live-safe settings (leaving birth-locked settings
    // and sticky taint intact; slot reductions respect worn-item guardrails).
    set_frog_zot_clock(FROG_ZOT_STANDARD);
    set_frog_aoo_enabled(true);
    set_frog_offhand_delay_setting(FROG_OFFHAND_STANDARD);
    set_frog_xp_mult_pct(100);
    set_frog_mon_hp_mult_pct(100);
    set_frog_mon_dmg_mult_pct(100);
    set_frog_player_dmg_mult_pct(100);
    set_frog_regen_mult_pct(100);
    set_frog_loot_quality(FROG_LOOT_STANDARD);
    set_frog_piety_mult_pct(100);
    set_frog_gold_mult_pct(100);
    set_frog_no_malmutate(false);
    set_frog_no_doom(false);
    set_frog_show_equip_diff(true);
    set_frog_branch_warnings_enabled(true);
    set_frog_no_portal_timers(false);
    set_frog_id_mode(FROG_ID_STANDARD);

    // Non-destructive slot resets: surface any worn-item blocks cleanly.
    vector<string> blocked;
    string err;
    if (!set_frog_extra_ring_slots(0, &err) && !err.empty())
        blocked.push_back(err);
    err.clear();
    if (!set_frog_extra_amulet_slots(0, &err) && !err.empty())
        blocked.push_back(err);
    err.clear();
    if (!set_frog_universal_dual_wield(false, &err) && !err.empty())
        blocked.push_back(err);

    string summary;
    for (size_t i = 0; i < blocked.size(); ++i)
    {
        if (i > 0)
            summary += " ";
        summary += blocked[i];
    }
    return summary;
}

// ============================================================================
// Birth-Locked Accessors
// ============================================================================

int frog_zot_runes_required()
{
    return _get_prop_or_opt_int(FROG_ZOT_RUNES_KEY, Options.frog_zot_runes, 0, 15);
}

void set_frog_zot_runes_required(int runes)
{
    runes = _clamp_int(runes, 0, 15);
    if (!_in_active_game())
    {
        Options.frog_zot_runes = runes;
        return;
    }
    you.props[FROG_ZOT_RUNES_KEY] = runes;
    frog_update_mod_taint();
}

int frog_starting_gold_bonus()
{
    return _get_prop_or_opt_int(FROG_START_GOLD_KEY, Options.frog_start_gold, 0, 5000);
}

void set_frog_starting_gold_bonus(int gold)
{
    gold = _clamp_int(gold, 0, 5000);
    if (!_in_active_game())
    {
        Options.frog_start_gold = gold;
        return;
    }
    you.props[FROG_START_GOLD_KEY] = gold;
    frog_update_mod_taint();
}

bool frog_atheist_vow()
{
    return _get_prop_or_opt_bool(FROG_ATHEIST_VOW_KEY, Options.frog_atheist_vow);
}

void set_frog_atheist_vow(bool enabled)
{
    if (!_in_active_game())
    {
        Options.frog_atheist_vow = enabled;
        return;
    }
    you.props[FROG_ATHEIST_VOW_KEY] = enabled;
    frog_update_mod_taint();
}

bool frog_ironman_birth()
{
    return _get_prop_or_opt_bool(FROG_IRONMAN_BIRTH_KEY, Options.frog_ironman_birth);
}

void set_frog_ironman_birth(bool enabled)
{
    if (!_in_active_game())
    {
        Options.frog_ironman_birth = enabled;
        return;
    }
    you.props[FROG_IRONMAN_BIRTH_KEY] = enabled;
    frog_update_mod_taint();
}

// ============================================================================
// Live Equipment Slot Accessors + Non-Destructive Shrink Guardrails
// ============================================================================

int frog_extra_ring_slots()
{
    return _get_prop_or_opt_int(FROG_EXTRA_RINGS_KEY, Options.frog_extra_rings,
                                0, FROG_MAX_EXTRA_RINGS);
}

bool frog_can_set_extra_rings(int new_extra, string *reason)
{
    new_extra = _clamp_int(new_extra, 0, FROG_MAX_EXTRA_RINGS);
    if (!_in_active_game())
        return true;

    const int cur_extra = frog_extra_ring_slots();
    if (new_extra >= cur_extra)
        return true;

    const int worn = static_cast<int>(you.equipment.get_slot_entries(SLOT_RING).size());
    const int cur_total = get_player_equip_slot_count(SLOT_RING);
    // Compute prospective total with new_extra cleanly.
    const int saved = you.props.exists(FROG_EXTRA_RINGS_KEY)
                          ? you.props[FROG_EXTRA_RINGS_KEY].get_int()
                          : Options.frog_extra_rings;
    you.props[FROG_EXTRA_RINGS_KEY] = new_extra;
    const int new_total = get_player_equip_slot_count(SLOT_RING);
    you.props[FROG_EXTRA_RINGS_KEY] = saved;

    if (worn > new_total)
    {
        if (reason)
        {
            const int need = worn - new_total;
            *reason = make_stringf(
                "Unequip %d ring%s before reducing ring slots (%d -> %d).",
                need, need == 1 ? "" : "s", cur_total, new_total);
        }
        return false;
    }
    return true;
}

bool set_frog_extra_ring_slots(int new_extra, string *reason)
{
    new_extra = _clamp_int(new_extra, 0, FROG_MAX_EXTRA_RINGS);
    if (!frog_can_set_extra_rings(new_extra, reason))
        return false;

    if (!_in_active_game())
    {
        Options.frog_extra_rings = new_extra;
        return true;
    }
    you.props[FROG_EXTRA_RINGS_KEY] = new_extra;
    you.equipment.update();
    you.redraw_armour_class = true;
    you.redraw_evasion = true;
    frog_update_mod_taint();
    return true;
}

int frog_extra_amulet_slots()
{
    return _get_prop_or_opt_int(FROG_EXTRA_AMULETS_KEY, Options.frog_extra_amulets,
                                0, FROG_MAX_EXTRA_AMULETS);
}

bool frog_can_set_extra_amulets(int new_extra, string *reason)
{
    new_extra = _clamp_int(new_extra, 0, FROG_MAX_EXTRA_AMULETS);
    if (!_in_active_game())
        return true;

    const int cur_extra = frog_extra_amulet_slots();
    if (new_extra >= cur_extra)
        return true;

    const int worn = static_cast<int>(you.equipment.get_slot_entries(SLOT_AMULET).size());
    const int cur_total = get_player_equip_slot_count(SLOT_AMULET);
    const int saved = you.props.exists(FROG_EXTRA_AMULETS_KEY)
                          ? you.props[FROG_EXTRA_AMULETS_KEY].get_int()
                          : Options.frog_extra_amulets;
    you.props[FROG_EXTRA_AMULETS_KEY] = new_extra;
    const int new_total = get_player_equip_slot_count(SLOT_AMULET);
    you.props[FROG_EXTRA_AMULETS_KEY] = saved;

    if (worn > new_total)
    {
        if (reason)
        {
            const int need = worn - new_total;
            *reason = make_stringf(
                "Unequip %d amulet%s before reducing amulet slots (%d -> %d).",
                need, need == 1 ? "" : "s", cur_total, new_total);
        }
        return false;
    }
    return true;
}

bool set_frog_extra_amulet_slots(int new_extra, string *reason)
{
    new_extra = _clamp_int(new_extra, 0, FROG_MAX_EXTRA_AMULETS);
    if (!frog_can_set_extra_amulets(new_extra, reason))
        return false;

    if (!_in_active_game())
    {
        Options.frog_extra_amulets = new_extra;
        return true;
    }
    you.props[FROG_EXTRA_AMULETS_KEY] = new_extra;
    you.equipment.update();
    frog_update_mod_taint();
    return true;
}

bool frog_universal_dual_wield()
{
    return _get_prop_or_opt_bool(FROG_ALL_DUAL_WIELD_KEY, Options.frog_all_dual_wield);
}

bool frog_can_set_universal_dual_wield(bool enabled, string *reason)
{
    if (!_in_active_game())
        return true;

    // On tiny species (e.g. Fairy/Spriggan), toggling Universal Dual-Wield
    // swaps SLOT_OFFHAND (1 <-> 0) and SLOT_WEAPON_OR_OFFHAND (0 <-> 1).
    // Refuse whenever toggling actually flips frog_can_dual_wield() while
    // either offhand slot holds a weapon or shield!
    const bool before_dw = frog_can_dual_wield();
    const bool saved = frog_universal_dual_wield();
    you.props[FROG_ALL_DUAL_WIELD_KEY] = enabled;
    const bool after_dw = frog_can_dual_wield();
    you.props[FROG_ALL_DUAL_WIELD_KEY] = saved;

    if (before_dw != after_dw)
    {
        const bool has_offhand =
            !you.equipment.get_slot_entries(SLOT_OFFHAND).empty()
            || !you.equipment.get_slot_entries(SLOT_WEAPON_OR_OFFHAND).empty();
        if (has_offhand)
        {
            if (reason)
            {
                *reason = "Unequip your offhand weapon/shield before toggling "
                          "Universal Dual-Wield.";
            }
            return false;
        }
    }
    return true;
}

bool set_frog_universal_dual_wield(bool enabled, string *reason)
{
    if (!frog_can_set_universal_dual_wield(enabled, reason))
        return false;

    if (!_in_active_game())
    {
        Options.frog_all_dual_wield = enabled;
        return true;
    }
    you.props[FROG_ALL_DUAL_WIELD_KEY] = enabled;
    you.equipment.update();
    frog_update_mod_taint();
    return true;
}

frog_offhand_delay_mode frog_offhand_delay_setting()
{
    return static_cast<frog_offhand_delay_mode>(
        _get_prop_or_opt_int(FROG_OFFHAND_DELAY_KEY, Options.frog_offhand_delay,
                             0, NUM_FROG_OFFHAND_MODES - 1));
}

void set_frog_offhand_delay_setting(frog_offhand_delay_mode mode)
{
    const int val = _clamp_int(static_cast<int>(mode), 0, NUM_FROG_OFFHAND_MODES - 1);
    if (!_in_active_game())
    {
        Options.frog_offhand_delay = val;
        return;
    }
    you.props[FROG_OFFHAND_DELAY_KEY] = val;
    frog_update_mod_taint();
}

// ============================================================================
// Live Numeric Scaling & Immunity Accessors
// ============================================================================

int frog_xp_mult_pct()
{
    return _get_prop_or_opt_int(FROG_XP_MULT_KEY, Options.frog_xp_mult, 50, 300);
}

void set_frog_xp_mult_pct(int pct)
{
    pct = _clamp_int(pct, 50, 300);
    if (!_in_active_game())
    {
        Options.frog_xp_mult = pct;
        return;
    }
    you.props[FROG_XP_MULT_KEY] = pct;
    frog_update_mod_taint();
}

int frog_mon_hp_mult_pct()
{
    return _get_prop_or_opt_int(FROG_MON_HP_MULT_KEY, Options.frog_mon_hp_mult, 50, 200);
}

void set_frog_mon_hp_mult_pct(int pct)
{
    pct = _clamp_int(pct, 50, 200);
    if (!_in_active_game())
    {
        Options.frog_mon_hp_mult = pct;
        return;
    }
    you.props[FROG_MON_HP_MULT_KEY] = pct;
    frog_update_mod_taint();
}

int frog_mon_dmg_mult_pct()
{
    return _get_prop_or_opt_int(FROG_MON_DMG_MULT_KEY, Options.frog_mon_dmg_mult, 50, 200);
}

void set_frog_mon_dmg_mult_pct(int pct)
{
    pct = _clamp_int(pct, 50, 200);
    if (!_in_active_game())
    {
        Options.frog_mon_dmg_mult = pct;
        return;
    }
    you.props[FROG_MON_DMG_MULT_KEY] = pct;
    frog_update_mod_taint();
}

int frog_player_dmg_mult_pct()
{
    return _get_prop_or_opt_int(FROG_PLAYER_DMG_KEY, Options.frog_player_dmg_mult, 75, 200);
}

void set_frog_player_dmg_mult_pct(int pct)
{
    pct = _clamp_int(pct, 75, 200);
    if (!_in_active_game())
    {
        Options.frog_player_dmg_mult = pct;
        return;
    }
    you.props[FROG_PLAYER_DMG_KEY] = pct;
    frog_update_mod_taint();
}

int frog_regen_mult_pct()
{
    return _get_prop_or_opt_int(FROG_REGEN_MULT_KEY, Options.frog_regen_mult, 50, 300);
}

void set_frog_regen_mult_pct(int pct)
{
    pct = _clamp_int(pct, 50, 300);
    if (!_in_active_game())
    {
        Options.frog_regen_mult = pct;
        return;
    }
    you.props[FROG_REGEN_MULT_KEY] = pct;
    frog_update_mod_taint();
}

frog_loot_quality_mode frog_loot_quality()
{
    return static_cast<frog_loot_quality_mode>(
        _get_prop_or_opt_int(FROG_LOOT_QUALITY_KEY, Options.frog_loot_quality,
                             0, NUM_FROG_LOOT_MODES - 1));
}

void set_frog_loot_quality(frog_loot_quality_mode mode)
{
    const int val = _clamp_int(static_cast<int>(mode), 0, NUM_FROG_LOOT_MODES - 1);
    if (!_in_active_game())
    {
        Options.frog_loot_quality = val;
        return;
    }
    you.props[FROG_LOOT_QUALITY_KEY] = val;
    frog_update_mod_taint();
}

int frog_piety_mult_pct()
{
    return _get_prop_or_opt_int(FROG_PIETY_MULT_KEY, Options.frog_piety_mult, 50, 200);
}

void set_frog_piety_mult_pct(int pct)
{
    pct = _clamp_int(pct, 50, 200);
    if (!_in_active_game())
    {
        Options.frog_piety_mult = pct;
        return;
    }
    you.props[FROG_PIETY_MULT_KEY] = pct;
    frog_update_mod_taint();
}

int frog_gold_mult_pct()
{
    return _get_prop_or_opt_int(FROG_GOLD_MULT_KEY, Options.frog_gold_mult, 50, 300);
}

void set_frog_gold_mult_pct(int pct)
{
    pct = _clamp_int(pct, 50, 300);
    if (!_in_active_game())
    {
        Options.frog_gold_mult = pct;
        return;
    }
    you.props[FROG_GOLD_MULT_KEY] = pct;
    frog_update_mod_taint();
}

bool frog_no_malmutate()
{
    return _get_prop_or_opt_bool(FROG_NO_MALMUT_KEY, Options.frog_no_malmut);
}

void set_frog_no_malmutate(bool enabled)
{
    if (!_in_active_game())
    {
        Options.frog_no_malmut = enabled;
        return;
    }
    you.props[FROG_NO_MALMUT_KEY] = enabled;
    frog_update_mod_taint();
}

bool frog_no_doom()
{
    return _get_prop_or_opt_bool(FROG_NO_DOOM_KEY, Options.frog_no_doom);
}

void set_frog_no_doom(bool enabled)
{
    if (!_in_active_game())
    {
        Options.frog_no_doom = enabled;
        return;
    }
    you.props[FROG_NO_DOOM_KEY] = enabled;
    frog_update_mod_taint();
}

// ============================================================================
// QoL Toggles (Always Scored / High-Score Eligible)
// ============================================================================

bool frog_show_equip_diff()
{
    return _get_prop_or_opt_bool(FROG_SHOW_EQUIP_DIFF_KEY, Options.frog_show_equip_diff);
}

void set_frog_show_equip_diff(bool enabled)
{
    if (!_in_active_game())
    {
        Options.frog_show_equip_diff = enabled;
        return;
    }
    you.props[FROG_SHOW_EQUIP_DIFF_KEY] = enabled;
}

bool frog_branch_warnings_enabled()
{
    return _get_prop_or_opt_bool(FROG_BRANCH_WARN_KEY, Options.frog_branch_warnings);
}

void set_frog_branch_warnings_enabled(bool enabled)
{
    if (!_in_active_game())
    {
        Options.frog_branch_warnings = enabled;
        return;
    }
    you.props[FROG_BRANCH_WARN_KEY] = enabled;
}

bool frog_no_portal_timers()
{
    return _get_prop_or_opt_bool(FROG_NO_PORTAL_TIMERS_KEY,
                                 Options.frog_no_portal_timers);
}

void set_frog_no_portal_timers(bool enabled)
{
    if (!_in_active_game())
    {
        Options.frog_no_portal_timers = enabled;
        return;
    }
    you.props[FROG_NO_PORTAL_TIMERS_KEY] = enabled;
}

frog_id_mode_type str_to_frog_id_mode(const string &str)
{
    const string norm = lowercase_string(trimmed_string(str));
    if (norm == "auto_all" || norm == "auto-all" || norm == "auto"
        || norm == "all")
    {
        return FROG_ID_AUTO_ALL;
    }
    if (norm == "classic" || norm == "manual" || norm == "old")
        return FROG_ID_CLASSIC;
    return FROG_ID_STANDARD;
}

string frog_id_mode_name(frog_id_mode_type mode)
{
    switch (mode)
    {
    case FROG_ID_AUTO_ALL: return "Auto-ID All";
    case FROG_ID_CLASSIC:  return "Classic (Manual ID)";
    case FROG_ID_STANDARD:
    default:               return "Standard";
    }
}

frog_id_mode_type frog_id_mode()
{
    if (you.props.exists(FROG_ID_MODE_KEY))
    {
        return static_cast<frog_id_mode_type>(
            _clamp_int(you.props[FROG_ID_MODE_KEY].get_int(),
                       0, NUM_FROG_ID_MODES - 1));
    }
    return str_to_frog_id_mode(Options.frog_id_mode);
}

void frog_auto_identify_all_known()
{
    static const object_class_type id_classes[] = {
        OBJ_POTIONS, OBJ_SCROLLS, OBJ_WANDS, OBJ_JEWELLERY, OBJ_STAVES
    };
    for (object_class_type cls : id_classes)
        for (int sub : all_item_subtypes(cls))
            identify_item_type(cls, sub);

    for (item_def &it : you.inv)
        if (it.defined() && !it.is_identified())
            identify_item(it);

    for (item_def &it : env.item)
        if (it.defined() && !it.is_identified())
            identify_item(it);
}

void set_frog_id_mode(frog_id_mode_type mode)
{
    const int val = _clamp_int(static_cast<int>(mode), 0, NUM_FROG_ID_MODES - 1);
    const auto clamped = static_cast<frog_id_mode_type>(val);
    if (!_in_active_game())
    {
        Options.frog_id_mode = (clamped == FROG_ID_AUTO_ALL) ? "auto_all"
                             : (clamped == FROG_ID_CLASSIC)  ? "classic"
                                                             : "standard";
        return;
    }
    you.props[FROG_ID_MODE_KEY] = val;
    if (clamped == FROG_ID_AUTO_ALL)
        frog_auto_identify_all_known();
    else if (clamped == FROG_ID_CLASSIC)
        check_if_everything_is_identified();
    frog_update_mod_taint();
}

// ============================================================================
// Sticky One-Way Taint Latch & Ladder Legality
// ============================================================================

frog_mod_tier_type frog_compute_current_tier(bool in_game)
{
    if (in_game && (you.wizard || you.suppress_wizard || you.explore))
        return FROG_TIER_SANDBOX;

    const int runes = in_game ? frog_zot_runes_required() : Options.frog_zot_runes;
    const int sgold = in_game ? frog_starting_gold_bonus() : Options.frog_start_gold;
    const bool ath  = in_game ? frog_atheist_vow() : Options.frog_atheist_vow;
    const bool iron = in_game ? frog_ironman_birth() : Options.frog_ironman_birth;
    const int rings = in_game ? frog_extra_ring_slots() : Options.frog_extra_rings;
    const int amus  = in_game ? frog_extra_amulet_slots() : Options.frog_extra_amulets;
    const bool dw   = in_game ? frog_universal_dual_wield() : Options.frog_all_dual_wield;
    const int ohd   = in_game ? static_cast<int>(frog_offhand_delay_setting())
                              : Options.frog_offhand_delay;
    const int xp    = in_game ? frog_xp_mult_pct() : Options.frog_xp_mult;
    const int mhp   = in_game ? frog_mon_hp_mult_pct() : Options.frog_mon_hp_mult;
    const int mdmg  = in_game ? frog_mon_dmg_mult_pct() : Options.frog_mon_dmg_mult;
    const int pdmg  = in_game ? frog_player_dmg_mult_pct() : Options.frog_player_dmg_mult;
    const int regen = in_game ? frog_regen_mult_pct() : Options.frog_regen_mult;
    const int loot  = in_game ? static_cast<int>(frog_loot_quality())
                              : Options.frog_loot_quality;
    const int piety = in_game ? frog_piety_mult_pct() : Options.frog_piety_mult;
    const int gmult = in_game ? frog_gold_mult_pct() : Options.frog_gold_mult;
    const bool nomm = in_game ? frog_no_malmutate() : Options.frog_no_malmut;
    const bool nodm = in_game ? frog_no_doom() : Options.frog_no_doom;
    const auto idm  = in_game ? frog_id_mode()
                              : str_to_frog_id_mode(Options.frog_id_mode);

    // Any easier / overpowered modifier immediately classifies as OVERPOWERED.
    if (runes < 3 || sgold > 0 || rings > 0 || amus > 0 || dw || ohd > 0
        || xp > 100 || mhp < 100 || mdmg < 100 || pdmg > 100 || regen > 100
        || loot > 0 || piety > 100 || gmult > 100 || nomm || nodm
        || idm == FROG_ID_AUTO_ALL)
    {
        return FROG_TIER_OVERPOWERED;
    }

    // Strictly harder modifiers classify as CHALLENGE (still scored!).
    if (runes > 3 || ath || iron || xp < 100 || mhp > 100 || mdmg > 100
        || pdmg < 100 || regen < 100 || piety < 100 || gmult < 100
        || idm == FROG_ID_CLASSIC)
    {
        return FROG_TIER_CHALLENGE;
    }

    return FROG_TIER_STANDARD;
}

void frog_update_mod_taint()
{
    const frog_mod_tier_type cur = frog_compute_current_tier(true);
    const int prev = you.props.exists(FROG_MOD_TIER_KEY)
                         ? you.props[FROG_MOD_TIER_KEY].get_int()
                         : 0;
    // Strictly monotonic: once a run enters OVERPOWERED or SANDBOX, resetting
    // sliders back to 100% never erases the taint.
    const int latched = max(prev, static_cast<int>(cur));
    you.props[FROG_MOD_TIER_KEY] = latched;
    _record_active_mod_tags();
}

frog_mod_tier_type frog_mod_tier()
{
    int latched = you.props.exists(FROG_MOD_TIER_KEY)
                      ? you.props[FROG_MOD_TIER_KEY].get_int()
                      : 0;
    const int cur = static_cast<int>(frog_compute_current_tier(_in_active_game()));
    latched = max(latched, cur);
    return static_cast<frog_mod_tier_type>(
        _clamp_int(latched, 0, static_cast<int>(FROG_TIER_SANDBOX)));
}

bool frog_run_is_unscored()
{
    return you.wizard || you.suppress_wizard || you.explore
           || frog_mod_tier() >= FROG_TIER_OVERPOWERED;
}

string frog_mod_history()
{
    if (you.props.exists(FROG_MOD_HISTORY_KEY))
        return you.props[FROG_MOD_HISTORY_KEY].get_string();
    return "";
}

string frog_tier_name(frog_mod_tier_type tier)
{
    switch (tier)
    {
    case FROG_TIER_STANDARD:    return "STANDARD (Scored)";
    case FROG_TIER_CHALLENGE:   return "CHALLENGE (Scored)";
    case FROG_TIER_OVERPOWERED: return "MODIFIED (Unscored)";
    case FROG_TIER_SANDBOX:     return "SANDBOX (Unscored)";
    default:                    return "STANDARD (Scored)";
    }
}

string frog_tier_description(frog_mod_tier_type tier, bool in_game)
{
    switch (tier)
    {
    case FROG_TIER_STANDARD:
        return "Standard - counts toward High Scores & Hall of Fame.";
    case FROG_TIER_CHALLENGE:
        return "Challenge - harder rules; still counts for High Scores.";
    case FROG_TIER_OVERPOWERED:
        return in_game
            ? "Modified - excluded from High Scores (*MOD*, stays this run)."
            : "Modified - easier/power mods; excluded from High Scores (*MOD*).";
    case FROG_TIER_SANDBOX:
        return in_game
            ? "Sandbox - Explore/Wizard active; excluded from High Scores."
            : "Sandbox - Explore/Wizard mode; excluded from High Scores.";
    default:
        return "Standard - counts toward High Scores & Hall of Fame.";
    }
}

string frog_mod_summary_badge(bool in_game)
{
    const frog_mod_tier_type tier = in_game ? frog_mod_tier()
                                            : frog_compute_current_tier(false);
    const string hist = in_game ? frog_mod_history() : "";
    if (tier == FROG_TIER_SANDBOX)
        return hist.empty() ? "[SANDBOX]" : make_stringf("[SANDBOX: %s]", hist.c_str());
    if (tier == FROG_TIER_OVERPOWERED)
        return hist.empty() ? "[MODIFIED]" : make_stringf("[MODIFIED: %s]", hist.c_str());
    if (tier == FROG_TIER_CHALLENGE)
        return hist.empty() ? "[CHALLENGE]" : make_stringf("[CHALLENGE: %s]", hist.c_str());
    return "";
}

// ============================================================================
// Sandbox Guardrail (Wizard Mode Strictly Offline Desktop Only)
// ============================================================================

bool frog_wizard_setting_allowed()
{
#if defined(WIZARD) && !defined(DGAMELAUNCH)
    return Options.wiz_mode != WIZ_NEVER;
#else
    return false;
#endif
}

bool frog_activate_wizard_from_settings(string *reason)
{
#if defined(WIZARD) && !defined(DGAMELAUNCH)
    if (Options.wiz_mode == WIZ_NEVER)
    {
        if (reason)
            *reason = "Wizard mode is disabled by wiz_mode = never in init.txt.";
        return false;
    }
    if (!you.wizard)
    {
        const bool was_unscored = frog_run_is_unscored();
        take_note(Note(NOTE_MESSAGE, 0, 0, "Entered wizard mode via FrogCrawl Settings."));
#ifndef SCORE_WIZARD_CHARACTERS
        if (!you.explore && !was_unscored)
        {
            scorefile_entry se(0, MID_NOBODY, KILLED_BY_WIZMODE, nullptr);
            logfile_new_entry(se);
        }
#endif
        you.wizard = true;
        you.suppress_wizard = false;
        frog_update_mod_taint();
        save_game(false);
#ifdef USE_TILE_LOCAL
        tiles.layout_statcol();
#endif
        redraw_screen();
        update_screen();
    }
    return true;
#else
    if (reason)
        *reason = "Offline Desktop only -- locked on public WebTiles for server safety.";
    return false;
#endif
}

// ============================================================================
// Native Cross-Frontend 5-Tab Settings Menu (Console / SDL2 / WebTiles)
// ============================================================================

namespace {

enum frog_tab_id
{
    TAB_WORLD = 0,
    TAB_DIFFICULTY,
    TAB_EQUIPMENT,
    TAB_SANDBOX,
    TAB_QOL,
    NUM_TABS,
};

enum frog_setting_action
{
    ACT_NONE = 0,
    ACT_TAB_0,
    ACT_TAB_1,
    ACT_TAB_2,
    ACT_TAB_3,
    ACT_TAB_4,
    // Tab 1: World & Pacing
    ACT_WORLD_PRESET,
    ACT_COFFEE_BREAK,
    ACT_FLAVOR_MODE,
    ACT_ZOT_RUNES,
    ACT_ZOT_CLOCK,
    ACT_NO_PORTAL_TIMERS,
    ACT_ID_MODE,
    // Tab 2: Difficulty & Rules
    ACT_AOO_MODE,
    ACT_XP_MULT,
    ACT_MON_HP_MULT,
    ACT_MON_DMG_MULT,
    ACT_PIETY_MULT,
    ACT_GOLD_MULT,
    ACT_NO_MALMUT,
    ACT_NO_DOOM,
    ACT_ATHEIST_VOW,
    ACT_IRONMAN_BIRTH,
    // Tab 3: Equipment & Power
    ACT_EXTRA_RINGS,
    ACT_EXTRA_AMULETS,
    ACT_ALL_DUAL_WIELD,
    ACT_OFFHAND_DELAY,
    ACT_PLAYER_DMG_MULT,
    ACT_REGEN_MULT,
    ACT_LOOT_QUALITY,
    ACT_START_GOLD,
    // Tab 4: Sandbox & Debug
    ACT_EXPLORE_MODE,
    ACT_WIZARD_MODE,
    // Tab 5: QoL & Help
    ACT_SHOW_EQUIP_DIFF,
    ACT_BRANCH_WARNINGS,
    ACT_COMBAT_JUICE,
    ACT_SCREEN_SHAKE,
    ACT_SFX_TOGGLE,
    ACT_SFX_VOLUME,
    ACT_OPEN_GUIDE,
    ACT_RESET_STANDARD,
};

struct SettingMenuEntry : public MenuEntry
{
    frog_setting_action action;
    bool locked;
    string label;
    string value;
    string badge;

    SettingMenuEntry(const string &txt, MenuEntryLevel lev, int hotkey,
                     frog_setting_action act, bool is_locked = false,
                     const string &lbl = "", const string &val = "",
                     const string &bdg = "")
        : MenuEntry(txt, lev, 1, hotkey), action(act), locked(is_locked),
          label(lbl), value(val), badge(bdg)
    {
    }
};

template <typename T>
static T _cycle_value(T cur, const vector<T> &vals)
{
    for (size_t i = 0; i < vals.size(); ++i)
        if (vals[i] == cur)
            return vals[(i + 1) % vals.size()];
    return vals[0];
}

static const char *_offhand_delay_label(frog_offhand_delay_mode m)
{
    switch (m)
    {
    case FROG_OFFHAND_STANDARD: return "Standard";
    case FROG_OFFHAND_HALF:     return "Half Penalty";
    case FROG_OFFHAND_ZERO:     return "Zero Penalty";
    default:                    return "Standard";
    }
}

static const char *_loot_quality_label(frog_loot_quality_mode m)
{
    switch (m)
    {
    case FROG_LOOT_STANDARD: return "Standard";
    case FROG_LOOT_GENEROUS: return "Generous (+6 lvl)";
    case FROG_LOOT_BONANZA:  return "Bonanza (+14 lvl, Good)";
    default:                 return "Standard";
    }
}

static string _badge_str(const char *tag, bool locked_birth)
{
    if (locked_birth)
        return "<darkgrey>[LOCKED AT BIRTH]</darkgrey>";
    if (!strcmp(tag, "OFFLINE"))
        return "<darkgrey>[OFFLINE ONLY]</darkgrey>";
    if (!strcmp(tag, "STANDARD"))
        return "<lightgrey>[STANDARD]</lightgrey>";
    if (!strcmp(tag, "QoL"))
        return "<cyan>[QoL]</cyan>";
    if (!strcmp(tag, "CHALLENGE"))
        return "<yellow>[CHALLENGE]</yellow>";
    if (!strcmp(tag, "OP"))
        return "<lightmagenta>[OVERPOWERED - Unscored]</lightmagenta>";
    return "<lightred>[SANDBOX - Unscored]</lightred>";
}

static string _badge_explain_str(const string &tag, bool locked_birth)
{
    if (locked_birth)
        return "<darkgrey>(Locked once a run starts)</darkgrey>";
    if (tag == "OFFLINE")
        return "<darkgrey>(Desktop only - off on WebTiles)</darkgrey>";
    if (tag == "STANDARD")
        return "<lightgreen>(Standard - High-Score Eligible)</lightgreen>";
    if (tag == "QoL")
        return "<cyan>(Quality of Life - Always Scored)</cyan>";
    if (tag == "CHALLENGE")
        return "<yellow>(Challenge - Harder; Still Scored)</yellow>";
    if (tag == "OP")
        return "<lightmagenta>(Power Mod - Unscored)</lightmagenta>";
    if (tag == "RESET")
        return "<lightgreen>(Restores default rules)</lightgreen>";
    return "<lightred>(Sandbox - Unscored)</lightred>";
}

static void _setting_explainer_lines(frog_setting_action act, bool in_game,
                                     string &line1, string &line2)
{
    switch (act)
    {
    // --- Tab 1: World & Pacing ---
    case ACT_WORLD_PRESET:
    {
        const auto wp = in_game ? frog_world_preset()
                                : str_to_frog_world_preset(Options.frog_world_preset);
        if (wp == FROG_WORLD_GRAND_ATLAS)
        {
            line1 = "Grand Atlas: Opens ALL vanilla and FrogCrawl branches in one giant run.";
            line2 = "Others: Curated Rotation (balanced mix) | Frog-Forward (all Frog + 1 Lair).";
        }
        else if (wp == FROG_WORLD_FROG_FORWARD)
        {
            line1 = "Frog-Forward: Guarantees ALL FrogCrawl branches, keeping 1 vanilla Lair.";
            line2 = "Others: Curated Rotation (balanced mix) | Grand Atlas (every branch open).";
        }
        else
        {
            line1 = "Curated Rotation (Default): Balanced mix of vanilla and FrogCrawl branches.";
            line2 = "Others: Frog-Forward (all Frog + 1 Lair) | Grand Atlas (every branch open).";
        }
        return;
    }
    case ACT_COFFEE_BREAK:
        line1 = "Faster-paced runs with 1.5x XP gain and shorter, condensed branch depths.";
        line2 = "Built for quicker sessions while still keeping standard scoring rules.";
        return;
    case ACT_FLAVOR_MODE:
    {
        const auto fl = in_game ? frog_flavor_mode()
                                : str_to_frog_flavor_mode(Options.frog_flavor_mode);
        if (fl == FROG_FLAVOR_PARODY)
        {
            line1 = "Classic Parody: Enables comedic FrogCrawl flavor text & parody portals.";
            line2 = "Curated Fantasy: Serious fantasy tone that hides parody/joke portals.";
        }
        else
        {
            line1 = "Curated Fantasy (Default): Serious fantasy tone; hides parody portals.";
            line2 = "Classic Parody: Enables classic comedic FrogCrawl flavor & joke portals.";
        }
        return;
    }
    case ACT_ZOT_RUNES:
        line1 = "How many Runes of Zot are required to enter the Realm of Zot (default 3).";
        line2 = "Above 3 = Challenge (still scored). Below 3 = Modified (unscored).";
        return;
    case ACT_ZOT_CLOCK:
    {
        const auto zc = in_game ? frog_zot_clock()
                                : str_to_frog_zot_clock(Options.frog_zot_clock);
        if (zc == FROG_ZOT_RELAXED)
        {
            line1 = "Anti-stalling timer that triggers lethal Zot power if you linger too long.";
            line2 = "Relaxed (2x): Twice as much time per floor before the clock catches up.";
        }
        else if (zc == FROG_ZOT_OFF)
        {
            line1 = "Anti-stalling timer that triggers lethal Zot power if you linger too long.";
            line2 = "Off: Completely disables the Zot clock so you can explore at your own pace.";
        }
        else
        {
            line1 = "Anti-stalling timer that triggers lethal Zot power if you linger too long.";
            line2 = "Standard: Normal DCSS 0.35 timer. Other options: Relaxed (2x) or Off.";
        }
        return;
    }
    case ACT_NO_PORTAL_TIMERS:
    {
        const bool npt = in_game ? frog_no_portal_timers()
                                 : Options.frog_no_portal_timers;
        if (npt)
        {
            line1 = "Timed portals (Sewer, Ossuary, Ice Cave, WizLab, Frog) never expire.";
            line2 = "Off (No Expiry): Explore at your own pace; every portal remains open.";
        }
        else
        {
            line1 = "Timed portals (Sewer, Ossuary, Ice Cave, WizLab, Frog) expire over time.";
            line2 = "Standard: Portals vanish if too slow. Off: Portals stay open indefinitely.";
        }
        return;
    }
    case ACT_ID_MODE:
    {
        const auto idm = in_game ? frog_id_mode()
                                 : str_to_frog_id_mode(Options.frog_id_mode);
        if (idm == FROG_ID_AUTO_ALL)
        {
            line1 = "Auto-ID All: Automatically identifies EVERY item on sight/pickup, including";
            line2 = "potions, scrolls, wands, jewellery, gear, and artefacts (Unscored).";
        }
        else if (idm == FROG_ID_CLASSIC)
        {
            line1 = "Classic (Manual ID): Old-school rules - NO auto-ID on floor or pickup!";
            line2 = "Try items (equip/zap/drink/read) or use Scroll of Identify (Challenge).";
        }
        else
        {
            line1 = "Standard (Default): Gear & wands auto-ID on pickup; potions & scrolls stay";
            line2 = "unknown until used or ID'd. Also: Auto-ID All | Classic (Manual ID).";
        }
        return;
    }

    // --- Tab 2: Difficulty & Rules ---
    case ACT_AOO_MODE:
    {
        const bool aoo = in_game ? frog_aoo_enabled() : Options.frog_aoo_mode;
        line1 = "Whether adjacent monsters get a free strike when you walk away in melee.";
        line2 = aoo
            ? "On (DCSS 0.35): Standard modern rule. Off: Classic DCSS (free retreats)."
            : "Off (Classic): Adjacent monsters never get free attacks when you retreat.";
        return;
    }
    case ACT_XP_MULT:
        line1 = "Scales all experience earned for leveling up and training skills.";
        line2 = "Below 100% = Challenge (scored). Above 100% = Modified (unscored).";
        return;
    case ACT_MON_HP_MULT:
        line1 = "Scales maximum hit points of newly generated monsters (default 100%).";
        line2 = "Above 100% = Challenge (scored). Below 100% = Modified (unscored).";
        return;
    case ACT_MON_DMG_MULT:
        line1 = "Scales incoming melee and spell damage dealt by monsters (default 100%).";
        line2 = "Above 100% = Challenge (scored). Below 100% = Modified (unscored).";
        return;
    case ACT_PIETY_MULT:
        line1 = "Scales how quickly you earn divine favor (piety) with your god.";
        line2 = "Below 100% = Challenge (scored). Above 100% = Modified (unscored).";
        return;
    case ACT_GOLD_MULT:
        line1 = "Scales how much gold you receive whenever you pick up coins.";
        line2 = "Below 100% = Challenge (scored). Above 100% = Modified (unscored).";
        return;
    case ACT_NO_MALMUT:
        line1 = "Blocks hostile malmutation attacks (e.g. orbs of fire & neqoxecs) so";
        line2 = "enemies cannot inflict bad mutations on you. Marks run Unscored when On.";
        return;
    case ACT_NO_DOOM:
        line1 = "Prevents enemies and hazards from building up the Doom status effect";
        line2 = "(which reduces max HP and eventually kills you). Unscored when On.";
        return;
    case ACT_ATHEIST_VOW:
        line1 = "Challenge vow: forbids worshipping any god for the entire run (altars";
        line2 = "refuse conversion). Counts as a scored Challenge run.";
        return;
    case ACT_IRONMAN_BIRTH:
        line1 = "Challenge rule: locks character creation to a fully random species,";
        line2 = "background, and personality. Counts as a scored Challenge run.";
        return;

    // --- Tab 3: Equipment & Power ---
    case ACT_EXTRA_RINGS:
        line1 = "Adds up to +6 bonus ring slots over your species base (cap 12 total).";
        line2 = "Changeable mid-run (unequip extra rings to lower). Unscored above +0.";
        return;
    case ACT_EXTRA_AMULETS:
        line1 = "Adds up to +2 bonus amulet slots over your species base (cap 4 total).";
        line2 = "Changeable mid-run (unequip extra amulets to lower). Unscored above +0.";
        return;
    case ACT_ALL_DUAL_WIELD:
        line1 = "Lets any species with grasping hands wield a second weapon in its offhand";
        line2 = "instead of a shield (even species that normally cannot). Unscored if On.";
        return;
    case ACT_OFFHAND_DELAY:
    {
        const auto ohd = in_game ? frog_offhand_delay_setting()
                                 : static_cast<frog_offhand_delay_mode>(Options.frog_offhand_delay);
        line1 = "Controls the attack-speed penalty when dual-wielding two weapons.";
        if (ohd == FROG_OFFHAND_HALF)
            line2 = "Half Penalty: Cuts the dual-wield swing delay penalty in half (Unscored).";
        else if (ohd == FROG_OFFHAND_ZERO)
            line2 = "Zero Penalty: Removes all dual-wield attack speed penalties (Unscored).";
        else
            line2 = "Standard: Normal offhand penalty. Also: Half Penalty | Zero Penalty.";
        return;
    }
    case ACT_PLAYER_DMG_MULT:
        line1 = "Scales outgoing weapon, unarmed, and spell damage you deal (default 100%).";
        line2 = "Below 100% = Challenge (scored). Above 100% = Modified (unscored).";
        return;
    case ACT_REGEN_MULT:
        line1 = "Scales your natural health and magic regeneration rate (default 100%).";
        line2 = "Below 100% = Challenge (scored). Above 100% = Modified (unscored).";
        return;
    case ACT_LOOT_QUALITY:
    {
        const auto loot = in_game ? frog_loot_quality()
                                  : static_cast<frog_loot_quality_mode>(Options.frog_loot_quality);
        line1 = "Boosts item enchantment levels and random artefact drop quality.";
        if (loot == FROG_LOOT_GENEROUS)
            line2 = "Generous: Drops roll as if 6 floors deeper for stronger gear (Unscored).";
        else if (loot == FROG_LOOT_BONANZA)
            line2 = "Bonanza: Drops roll +14 floors deeper with guaranteed good-item rolls.";
        else
            line2 = "Standard: Normal drops. Also: Generous (+6 lvl) | Bonanza (+14, Good).";
        return;
    }
    case ACT_START_GOLD:
        line1 = "Starts a new character with extra gold coins to spend in early shops.";
        line2 = "Set before starting a run. Any bonus above 0 marks the run Unscored.";
        return;

    // --- Tab 4: Sandbox & Debug ---
    case ACT_EXPLORE_MODE:
        line1 = "Survive lethal hits and keep exploring to practice branches and bosses.";
        line2 = "Activated mid-run only. Permanently marks the run Sandbox (Unscored).";
        return;
    case ACT_WIZARD_MODE:
        line1 = "Unlocks full debug commands (& key) to spawn items, test builds, or warp.";
        line2 = "Offline Desktop only (disabled on public WebTiles). Permanently Unscored.";
        return;

    // --- Tab 5: QoL & Help ---
    case ACT_SHOW_EQUIP_DIFF:
        line1 = "Shows a live AC/EV/SH and resistance preview before equipping new gear.";
        line2 = "Pure interface helper - never affects High-Score eligibility.";
        return;
    case ACT_BRANCH_WARNINGS:
        line1 = "Warns you before entering dangerous branches if your level or resistances";
        line2 = "look low (Anti-YASD safety prompt). Never affects High-Score eligibility.";
        return;
    case ACT_COMBAT_JUICE:
        line1 = "Floating damage popups, elemental sparks, hit-flashes, wind-up rings & low-HP";
        line2 = "radial vignette (Alt+J / Option+J). Never affects High-Score eligibility.";
        return;
    case ACT_SCREEN_SHAKE:
        line1 = "Subtle damped micro-camera shake on crits, heavy hits, and altar smashes.";
        line2 = "Only shakes the dungeon pane (HUD stays steady). Never affects scoring.";
        return;
    case ACT_SFX_TOGGLE:
        line1 = "Zero-asset CC0 stereo procedural SFX synth (Alt+A / Option+A, off by default).";
        line2 = "Spatialized hits, spells, crits, runes & level-ups. Never affects scoring.";
        return;
    case ACT_SFX_VOLUME:
        line1 = "Master volume for procedural desktop SFX (0% to 100%, saved automatically).";
        line2 = "Press Enter or f to cycle volume levels and hear a quick preview chime.";
        return;
    case ACT_OPEN_GUIDE:
        line1 = "Opens the in-game FrogCrawl manual covering new species, backgrounds,";
        line2 = "gods, dungeon branches, spells, and mechanics.";
        return;
    case ACT_RESET_STANDARD:
        line1 = "Restores all settings on every tab back to default Standard values.";
        line2 = "Mid-run: resets live sliders (Unscored status stays if already tainted).";
        return;
    default:
        line1 = "Use Up/Down arrows or mouse hover to inspect what each setting does.";
        line2 = "Press Enter or a setting's letter to cycle its value.";
        return;
    }
}

static string _fmt_row(const string &label, const string &value,
                       const char *badge, bool locked_birth)
{
    string left = make_stringf("%-26s : %-22s", label.c_str(), value.c_str());
    if (locked_birth)
        return "<darkgrey>" + left + "</darkgrey> " + _badge_str(badge, true);
    return "<w>" + left + "</w> " + _badge_str(badge, false);
}

class FrogSettingsMenu : public Menu
{
public:
    bool in_game;
    int active_tab;
    string status_note;

    explicit FrogSettingsMenu(bool live)
        : Menu(MF_SINGLESELECT | MF_ALLOW_FORMATTING | MF_ARROWS_SELECT
               | MF_WRAP | MF_INIT_HOVER),
          in_game(live), active_tab(TAB_WORLD)
    {
        set_tag("frog_settings");
        action_cycle = Menu::CYCLE_NONE;
        menu_action  = Menu::ACT_EXECUTE;

        on_single_selection = [this](const MenuEntry &item)
        {
            const auto *e = dynamic_cast<const SettingMenuEntry *>(&item);
            if (!e)
                return true;
            const frog_setting_action act = e->action;
            const bool was_locked = e->locked;
            _handle_action(act, was_locked);
            fill_entries();
            last_hovered = _find_action_index(act);
            update_menu(true);
            _refresh_explainer();
            return true;
        };
    }

    int _first_item_index() const
    {
        for (int i = 0; i < static_cast<int>(items.size()); ++i)
            if (items[i] && items[i]->level == MEL_ITEM)
                return i;
        return -1;
    }

    int _find_action_index(frog_setting_action act) const
    {
        if (act != ACT_NONE)
        {
            for (int i = 0; i < static_cast<int>(items.size()); ++i)
            {
                const auto *e = dynamic_cast<const SettingMenuEntry *>(items[i]);
                if (e && e->level == MEL_ITEM && e->action == act)
                    return i;
            }
        }
        return _first_item_index();
    }

    frog_setting_action _hovered_action() const
    {
        if (last_hovered >= 0 && last_hovered < static_cast<int>(items.size()))
        {
            const auto *e = dynamic_cast<const SettingMenuEntry *>(items[last_hovered]);
            if (e && e->level == MEL_ITEM)
                return e->action;
        }
        return ACT_NONE;
    }

    void _add_setting_row(int hotkey, frog_setting_action act,
                          const string &label, const string &value,
                          const char *badge, bool locked_birth = false)
    {
        add_entry(new SettingMenuEntry(
            _fmt_row(label, value, badge, locked_birth),
            MEL_ITEM, hotkey, act, locked_birth, label, value, badge));
    }

    void _refresh_explainer()
    {
        int idx = last_hovered;
        const SettingMenuEntry *cur = nullptr;
        if (idx >= 0 && idx < static_cast<int>(items.size()))
        {
            const auto *cand = dynamic_cast<const SettingMenuEntry *>(items[idx]);
            if (cand && cand->level == MEL_ITEM)
                cur = cand;
        }
        if (!cur)
        {
            const int first = _first_item_index();
            if (first >= 0)
                cur = dynamic_cast<const SettingMenuEntry *>(items[first]);
        }

        string header_line;
        string desc1, desc2;
        if (cur)
        {
            _setting_explainer_lines(cur->action, in_game, desc1, desc2);
            if (!cur->value.empty())
            {
                header_line = make_stringf("<cyan>%s</cyan>: <w>%s</w>  %s",
                    cur->label.c_str(), cur->value.c_str(),
                    _badge_explain_str(cur->badge, cur->locked).c_str());
            }
            else
            {
                header_line = make_stringf("<cyan>%s</cyan>  %s",
                    cur->label.c_str(),
                    _badge_explain_str(cur->badge, cur->locked).c_str());
            }
        }
        else
        {
            _setting_explainer_lines(ACT_NONE, in_game, desc1, desc2);
            header_line = "<cyan>Setting Details</cyan>";
        }

        const frog_mod_tier_type tier = in_game ? frog_mod_tier()
                                                : frog_compute_current_tier(false);
        const char *tier_col = (tier == FROG_TIER_STANDARD)    ? "lightgreen"
                             : (tier == FROG_TIER_CHALLENGE)   ? "yellow"
                             : (tier == FROG_TIER_OVERPOWERED) ? "lightmagenta"
                                                               : "lightred";

        string footer;
        footer += "<darkgrey>----------------------------------------------------------------------------</darkgrey>\n";
        footer += header_line + "\n";
        footer += "<lightgrey>" + desc1 + "</lightgrey>\n";
        footer += "<lightgrey>" + desc2 + "</lightgrey>\n";
        footer += make_stringf("<%s>Run Status:</%s> <lightgrey>%s</lightgrey>\n",
                               tier_col, tier_col,
                               frog_tier_description(tier, in_game).c_str());
        footer += "<darkgrey>[Enter/letter] Change  [Up/Down] Inspect  [1-5/Tab] Tab  [R] Reset  [Esc]</darkgrey>";

        set_more(formatted_string::parse_string(footer));
    }

    void set_hovered(int index, bool force = false) override
    {
        Menu::set_hovered(index, force);
        _refresh_explainer();
    }

    bool process_key(int keyin) override
    {
        if (keyin == '\t' || keyin == CK_RIGHT)
        {
            active_tab = (active_tab + 1) % NUM_TABS;
            status_note.clear();
            fill_entries();
            last_hovered = _first_item_index();
            update_menu(true);
            _refresh_explainer();
            return true;
        }
        if (keyin == CK_LEFT)
        {
            active_tab = (active_tab + NUM_TABS - 1) % NUM_TABS;
            status_note.clear();
            fill_entries();
            last_hovered = _first_item_index();
            update_menu(true);
            _refresh_explainer();
            return true;
        }
        if (keyin >= '1' && keyin <= '5')
        {
            active_tab = keyin - '1';
            status_note.clear();
            fill_entries();
            last_hovered = _first_item_index();
            update_menu(true);
            _refresh_explainer();
            return true;
        }
        if (keyin == 'R')
        {
            const frog_setting_action prev_act = _hovered_action();
            _handle_action(ACT_RESET_STANDARD, false);
            fill_entries();
            last_hovered = _find_action_index(prev_act);
            update_menu(true);
            _refresh_explainer();
            return true;
        }
        return Menu::process_key(keyin);
    }

    bool _confirm_unscored_taint(const string &setting_name)
    {
        if (!in_game)
            return true;
        if (frog_run_is_unscored())
            return true;
        const string prompt = make_stringf(
            "Enabling %s permanently marks this run MODIFIED / UNSCORED "
            "(excluded from the standard Hall of Fame). Continue?",
            setting_name.c_str());
        return yesno(prompt.c_str(), false, 'n');
    }

    void _handle_action(frog_setting_action act, bool locked)
    {
        status_note.clear();
        if (locked)
        {
            status_note = "<lightred>That setting is locked at birth and cannot be changed mid-run.</lightred>";
            return;
        }

        switch (act)
        {
        case ACT_TAB_0: active_tab = TAB_WORLD;      return;
        case ACT_TAB_1: active_tab = TAB_DIFFICULTY; return;
        case ACT_TAB_2: active_tab = TAB_EQUIPMENT;  return;
        case ACT_TAB_3: active_tab = TAB_SANDBOX;    return;
        case ACT_TAB_4: active_tab = TAB_QOL;        return;

        // --- Tab 1: World & Pacing ---
        case ACT_WORLD_PRESET:
        {
            const auto cur = str_to_frog_world_preset(Options.frog_world_preset);
            const auto nxt = static_cast<frog_world_preset_type>(
                (static_cast<int>(cur) + 1) % NUM_FROG_WORLD_PRESETS);
            Options.frog_world_preset = (nxt == FROG_WORLD_CURATED)      ? "curated"
                                      : (nxt == FROG_WORLD_FROG_FORWARD) ? "frog_forward"
                                                                         : "grand_atlas";
            break;
        }
        case ACT_COFFEE_BREAK:
            Options.frog_coffee_break = !Options.frog_coffee_break;
            break;
        case ACT_FLAVOR_MODE:
            Options.frog_flavor_mode =
                (str_to_frog_flavor_mode(Options.frog_flavor_mode) == FROG_FLAVOR_CURATED)
                    ? "parody" : "curated";
            break;
        case ACT_ZOT_RUNES:
        {
            const int nxt = _cycle_value(Options.frog_zot_runes, {3, 5, 10, 15, 0, 1});
            Options.frog_zot_runes = nxt;
            break;
        }
        case ACT_ZOT_CLOCK:
        {
            const auto cur = in_game ? frog_zot_clock()
                                     : str_to_frog_zot_clock(Options.frog_zot_clock);
            const auto nxt = static_cast<frog_zot_clock_mode>(
                (static_cast<int>(cur) + 1) % NUM_FROG_ZOT_MODES);
            if (in_game)
                set_frog_zot_clock(nxt);
            else
                Options.frog_zot_clock = (nxt == FROG_ZOT_STANDARD) ? "standard"
                                       : (nxt == FROG_ZOT_RELAXED)  ? "relaxed" : "off";
            break;
        }
        case ACT_NO_PORTAL_TIMERS:
            set_frog_no_portal_timers(!(in_game ? frog_no_portal_timers()
                                                : Options.frog_no_portal_timers));
            break;
        case ACT_ID_MODE:
        {
            const auto cur = in_game ? frog_id_mode()
                                     : str_to_frog_id_mode(Options.frog_id_mode);
            const auto nxt = static_cast<frog_id_mode_type>(
                (static_cast<int>(cur) + 1) % NUM_FROG_ID_MODES);
            if (nxt == FROG_ID_AUTO_ALL
                && !_confirm_unscored_taint("Item Identification (Auto-ID All)"))
            {
                return;
            }
            set_frog_id_mode(nxt);
            break;
        }

        // --- Tab 2: Difficulty & Rules ---
        case ACT_AOO_MODE:
            if (in_game)
                set_frog_aoo_enabled(!frog_aoo_enabled());
            else
                Options.frog_aoo_mode = !Options.frog_aoo_mode;
            break;
        case ACT_XP_MULT:
        {
            const int cur = in_game ? frog_xp_mult_pct() : Options.frog_xp_mult;
            const int nxt = _cycle_value(cur, {100, 150, 200, 300, 50, 75});
            if (nxt > 100 && !_confirm_unscored_taint(make_stringf("XP Multiplier (%d%%)", nxt)))
                return;
            set_frog_xp_mult_pct(nxt);
            break;
        }
        case ACT_MON_HP_MULT:
        {
            const int cur = in_game ? frog_mon_hp_mult_pct() : Options.frog_mon_hp_mult;
            const int nxt = _cycle_value(cur, {100, 150, 200, 50, 75});
            if (nxt < 100 && !_confirm_unscored_taint(make_stringf("Monster HP (%d%%)", nxt)))
                return;
            set_frog_mon_hp_mult_pct(nxt);
            break;
        }
        case ACT_MON_DMG_MULT:
        {
            const int cur = in_game ? frog_mon_dmg_mult_pct() : Options.frog_mon_dmg_mult;
            const int nxt = _cycle_value(cur, {100, 125, 150, 200, 50, 75});
            if (nxt < 100 && !_confirm_unscored_taint(make_stringf("Monster Damage (%d%%)", nxt)))
                return;
            set_frog_mon_dmg_mult_pct(nxt);
            break;
        }
        case ACT_PIETY_MULT:
        {
            const int cur = in_game ? frog_piety_mult_pct() : Options.frog_piety_mult;
            const int nxt = _cycle_value(cur, {100, 150, 200, 50});
            if (nxt > 100 && !_confirm_unscored_taint(make_stringf("Piety Gain (%d%%)", nxt)))
                return;
            set_frog_piety_mult_pct(nxt);
            break;
        }
        case ACT_GOLD_MULT:
        {
            const int cur = in_game ? frog_gold_mult_pct() : Options.frog_gold_mult;
            const int nxt = _cycle_value(cur, {100, 200, 300, 50});
            if (nxt > 100 && !_confirm_unscored_taint(make_stringf("Gold Pickup (%d%%)", nxt)))
                return;
            set_frog_gold_mult_pct(nxt);
            break;
        }
        case ACT_NO_MALMUT:
        {
            const bool nxt = !(in_game ? frog_no_malmutate() : Options.frog_no_malmut);
            if (nxt && !_confirm_unscored_taint("Malmutate Immunity"))
                return;
            set_frog_no_malmutate(nxt);
            break;
        }
        case ACT_NO_DOOM:
        {
            const bool nxt = !(in_game ? frog_no_doom() : Options.frog_no_doom);
            if (nxt && !_confirm_unscored_taint("No Doom Buildup"))
                return;
            set_frog_no_doom(nxt);
            break;
        }
        case ACT_ATHEIST_VOW:
            Options.frog_atheist_vow = !Options.frog_atheist_vow;
            break;
        case ACT_IRONMAN_BIRTH:
            Options.frog_ironman_birth = !Options.frog_ironman_birth;
            break;

        // --- Tab 3: Equipment & Power ---
        case ACT_EXTRA_RINGS:
        {
            const int cur = in_game ? frog_extra_ring_slots() : Options.frog_extra_rings;
            const int nxt = (cur + 1) % (FROG_MAX_EXTRA_RINGS + 1);
            if (nxt > 0 && !_confirm_unscored_taint(make_stringf("Extra Ring Slots (+%d)", nxt)))
                return;
            string err;
            if (!set_frog_extra_ring_slots(nxt, &err))
                status_note = "<lightred>" + err + "</lightred>";
            break;
        }
        case ACT_EXTRA_AMULETS:
        {
            const int cur = in_game ? frog_extra_amulet_slots() : Options.frog_extra_amulets;
            const int nxt = (cur + 1) % (FROG_MAX_EXTRA_AMULETS + 1);
            if (nxt > 0 && !_confirm_unscored_taint(make_stringf("Extra Amulet Slots (+%d)", nxt)))
                return;
            string err;
            if (!set_frog_extra_amulet_slots(nxt, &err))
                status_note = "<lightred>" + err + "</lightred>";
            break;
        }
        case ACT_ALL_DUAL_WIELD:
        {
            const bool nxt = !(in_game ? frog_universal_dual_wield() : Options.frog_all_dual_wield);
            if (nxt && !_confirm_unscored_taint("Universal Dual-Wielding"))
                return;
            string err;
            if (!set_frog_universal_dual_wield(nxt, &err))
                status_note = "<lightred>" + err + "</lightred>";
            break;
        }
        case ACT_OFFHAND_DELAY:
        {
            const auto cur = in_game ? frog_offhand_delay_setting()
                                     : static_cast<frog_offhand_delay_mode>(Options.frog_offhand_delay);
            const auto nxt = static_cast<frog_offhand_delay_mode>(
                (static_cast<int>(cur) + 1) % NUM_FROG_OFFHAND_MODES);
            if (nxt != FROG_OFFHAND_STANDARD
                && !_confirm_unscored_taint(make_stringf("Dual-Wield Delay (%s)", _offhand_delay_label(nxt))))
            {
                return;
            }
            set_frog_offhand_delay_setting(nxt);
            break;
        }
        case ACT_PLAYER_DMG_MULT:
        {
            const int cur = in_game ? frog_player_dmg_mult_pct() : Options.frog_player_dmg_mult;
            const int nxt = _cycle_value(cur, {100, 125, 150, 200, 75});
            if (nxt > 100 && !_confirm_unscored_taint(make_stringf("Player Damage (%d%%)", nxt)))
                return;
            set_frog_player_dmg_mult_pct(nxt);
            break;
        }
        case ACT_REGEN_MULT:
        {
            const int cur = in_game ? frog_regen_mult_pct() : Options.frog_regen_mult;
            const int nxt = _cycle_value(cur, {100, 150, 200, 300, 50});
            if (nxt > 100 && !_confirm_unscored_taint(make_stringf("HP/MP Regen (%d%%)", nxt)))
                return;
            set_frog_regen_mult_pct(nxt);
            break;
        }
        case ACT_LOOT_QUALITY:
        {
            const auto cur = in_game ? frog_loot_quality()
                                     : static_cast<frog_loot_quality_mode>(Options.frog_loot_quality);
            const auto nxt = static_cast<frog_loot_quality_mode>(
                (static_cast<int>(cur) + 1) % NUM_FROG_LOOT_MODES);
            if (nxt != FROG_LOOT_STANDARD
                && !_confirm_unscored_taint(make_stringf("Loot Quality (%s)", _loot_quality_label(nxt))))
            {
                return;
            }
            set_frog_loot_quality(nxt);
            break;
        }
        case ACT_START_GOLD:
            Options.frog_start_gold = _cycle_value(Options.frog_start_gold, {0, 250, 500, 1000, 5000});
            break;

        // --- Tab 4: Sandbox & Debug ---
        case ACT_EXPLORE_MODE:
            if (Options.explore_mode == WIZ_NEVER)
            {
                status_note = "<lightred>Explore Mode is disabled by explore_mode = never in init.txt.</lightred>";
                return;
            }
            if (!in_game)
            {
                status_note = "<yellow>Start a run first, then activate Explore Mode from the Esc menu.</yellow>";
                return;
            }
            if (you.explore)
            {
                status_note = "<yellow>Explore Mode is already active for this run.</yellow>";
                return;
            }
            if (!_confirm_unscored_taint("Explore Mode (optional death)"))
                return;
            {
                const bool was_unscored = frog_run_is_unscored();
                take_note(Note(NOTE_MESSAGE, 0, 0, "Entered explore mode via FrogCrawl Settings."));
#ifndef SCORE_WIZARD_CHARACTERS
                if (!was_unscored)
                {
                    scorefile_entry se(0, MID_NOBODY, KILLED_BY_EXPLORING, nullptr);
                    logfile_new_entry(se);
                }
#endif
                you.explore = true;
                frog_update_mod_taint();
                save_game(false);
                redraw_screen();
                update_screen();
            }
            status_note = "<lightgreen>Explore Mode activated (death is now optional; run unscored).</lightgreen>";
            break;

        case ACT_WIZARD_MODE:
        {
            if (!frog_wizard_setting_allowed())
            {
                status_note = "<lightred>Wizard Mode is Offline Desktop only (locked on public WebTiles for server safety).</lightred>";
                return;
            }
            if (!in_game)
            {
                status_note = "<yellow>Start a run first, then activate Wizard Mode (&) from the Esc menu.</yellow>";
                return;
            }
            if (you.wizard)
            {
                status_note = "<yellow>Wizard Mode is already active (press & in-game for wizard commands).</yellow>";
                return;
            }
            if (!_confirm_unscored_taint("Wizard Mode (& debug commands)"))
                return;
            string err;
            if (frog_activate_wizard_from_settings(&err))
                status_note = "<lightgreen>Wizard Mode activated! Press & in-game for wizard commands.</lightgreen>";
            else
                status_note = "<lightred>" + err + "</lightred>";
            break;
        }

        // --- Tab 5: QoL & Help ---
        case ACT_SHOW_EQUIP_DIFF:
            set_frog_show_equip_diff(!(in_game ? frog_show_equip_diff()
                                               : Options.frog_show_equip_diff));
            break;
        case ACT_BRANCH_WARNINGS:
            set_frog_branch_warnings_enabled(!(in_game ? frog_branch_warnings_enabled()
                                                       : Options.frog_branch_warnings));
            break;
#ifdef USE_TILE_LOCAL
        case ACT_COMBAT_JUICE:
            Options.frog_combat_juice = !Options.frog_combat_juice;
            if (!Options.frog_combat_juice)
                frog_fx_sdl_clear();
            frog_ui_prefs_save();
            break;
        case ACT_SCREEN_SHAKE:
            Options.frog_screen_shake = !Options.frog_screen_shake;
            frog_ui_prefs_save();
            break;
        case ACT_SFX_TOGGLE:
            Options.frog_sfx = !Options.frog_sfx;
            frog_ui_prefs_save();
            if (Options.frog_sfx)
                frog_audio_sdl_play("reforge", you.pos(), 0, nullptr, true);
            break;
        case ACT_SFX_VOLUME:
        {
            static const int vols[] = { 15, 25, 35, 50, 75, 100 };
            int next_v = vols[0];
            for (int v : vols)
            {
                if (v > Options.frog_sfx_volume)
                {
                    next_v = v;
                    break;
                }
            }
            Options.frog_sfx_volume = next_v;
            frog_ui_prefs_save();
            if (Options.frog_sfx)
                frog_audio_sdl_play("reforge", you.pos(), 0, nullptr, true);
            break;
        }
#endif
        case ACT_OPEN_GUIDE:
            show_frogcrawl_guide();
            break;
        case ACT_RESET_STANDARD:
        {
            const string blocked = frog_reset_settings_to_standard(in_game);
            if (!blocked.empty())
                status_note = "<lightred>Reset partial: " + blocked + "</lightred>";
            else if (in_game && frog_run_is_unscored())
                status_note = "<yellow>Live modifiers reset to Standard (note: Unscored taint remains permanent for this run).</yellow>";
            else
                status_note = "<lightgreen>All settings reset to Standard (High-Score Eligible).</lightgreen>";
            break;
        }
        default:
            break;
        }
    }

    void fill_entries()
    {
        clear();

        const frog_mod_tier_type tier = in_game ? frog_mod_tier()
                                                : frog_compute_current_tier(false);
        const char *tier_col = (tier == FROG_TIER_STANDARD)  ? "lightgreen"
                             : (tier == FROG_TIER_CHALLENGE) ? "yellow"
                             : (tier == FROG_TIER_OVERPOWERED) ? "lightmagenta"
                                                               : "lightred";
        set_title(new MenuEntry(
            make_stringf("<w>%s Settings & Modifiers</w>  <%s>[%s]</%s>",
                         CRAWL, tier_col, frog_tier_name(tier).c_str(), tier_col),
            MEL_TITLE));

        // Tab strip header
        const char *tab_names[NUM_TABS] = {
            "1:World", "2:Difficulty", "3:Equipment", "4:Sandbox", "5:QoL"
        };
        string tabs_line;
        for (int i = 0; i < NUM_TABS; ++i)
        {
            if (i > 0)
                tabs_line += "  ";
            if (i == active_tab)
                tabs_line += make_stringf("<yellow>[%s]</yellow>", tab_names[i]);
            else
                tabs_line += make_stringf("<darkgrey> %s </darkgrey>", tab_names[i]);
        }
        add_entry(new SettingMenuEntry(tabs_line, MEL_SUBTITLE, 0, ACT_NONE));
        if (!status_note.empty())
            add_entry(new SettingMenuEntry(status_note, MEL_SUBTITLE, 0, ACT_NONE));

        if (active_tab == TAB_WORLD)
        {
            const auto wp = in_game ? frog_world_preset()
                                    : str_to_frog_world_preset(Options.frog_world_preset);
            const bool cb = in_game ? frog_coffee_break() : Options.frog_coffee_break;
            const auto fl = in_game ? frog_flavor_mode()
                                    : str_to_frog_flavor_mode(Options.frog_flavor_mode);
            const int rn  = in_game ? frog_zot_runes_required() : Options.frog_zot_runes;
            const auto zc = in_game ? frog_zot_clock()
                                    : str_to_frog_zot_clock(Options.frog_zot_clock);
            const bool npt = in_game ? frog_no_portal_timers()
                                     : Options.frog_no_portal_timers;
            const auto idm = in_game ? frog_id_mode()
                                     : str_to_frog_id_mode(Options.frog_id_mode);

            _add_setting_row('a', ACT_WORLD_PRESET,
                "World Preset", frog_world_preset_name(wp), "STANDARD", in_game);
            _add_setting_row('b', ACT_COFFEE_BREAK,
                "Coffee-Break Mode", cb ? "On (1.5x XP, Condensed)" : "Off", "STANDARD", in_game);
            _add_setting_row('c', ACT_FLAVOR_MODE,
                "Flavor Mode", frog_flavor_mode_name(fl), "STANDARD", in_game);
            _add_setting_row('d', ACT_ZOT_RUNES,
                "Runes Required for Zot", make_stringf("%d", rn),
                rn == 3 ? "STANDARD" : (rn > 3 ? "CHALLENGE" : "OP"), in_game);
            _add_setting_row('e', ACT_ZOT_CLOCK,
                "Zot Clock", frog_zot_clock_name(zc),
                zc == FROG_ZOT_STANDARD ? "STANDARD" : "QoL", false);
            _add_setting_row('f', ACT_NO_PORTAL_TIMERS,
                "Portal Timers", npt ? "Off (No Expiry)" : "Standard",
                npt ? "QoL" : "STANDARD", false);
            _add_setting_row('g', ACT_ID_MODE,
                "Item Identification", frog_id_mode_name(idm),
                idm == FROG_ID_STANDARD ? "STANDARD"
                    : (idm == FROG_ID_CLASSIC ? "CHALLENGE" : "OP"), false);
        }
        else if (active_tab == TAB_DIFFICULTY)
        {
            const bool aoo  = in_game ? frog_aoo_enabled() : Options.frog_aoo_mode;
            const int xp    = in_game ? frog_xp_mult_pct() : Options.frog_xp_mult;
            const int mhp   = in_game ? frog_mon_hp_mult_pct() : Options.frog_mon_hp_mult;
            const int mdmg  = in_game ? frog_mon_dmg_mult_pct() : Options.frog_mon_dmg_mult;
            const int piety = in_game ? frog_piety_mult_pct() : Options.frog_piety_mult;
            const int gold  = in_game ? frog_gold_mult_pct() : Options.frog_gold_mult;
            const bool nomm = in_game ? frog_no_malmutate() : Options.frog_no_malmut;
            const bool nodm = in_game ? frog_no_doom() : Options.frog_no_doom;
            const bool ath  = in_game ? frog_atheist_vow() : Options.frog_atheist_vow;
            const bool iron = in_game ? frog_ironman_birth() : Options.frog_ironman_birth;

            _add_setting_row('a', ACT_AOO_MODE,
                "Attacks of Opportunity", aoo ? "On (DCSS 0.35)" : "Off (Classic)",
                aoo ? "STANDARD" : "QoL", false);
            _add_setting_row('b', ACT_XP_MULT,
                "XP & Skill Multiplier", make_stringf("%d%%", xp),
                xp == 100 ? "STANDARD" : (xp < 100 ? "CHALLENGE" : "OP"), false);
            _add_setting_row('c', ACT_MON_HP_MULT,
                "Monster HP Scaling", make_stringf("%d%%", mhp),
                mhp == 100 ? "STANDARD" : (mhp > 100 ? "CHALLENGE" : "OP"), false);
            _add_setting_row('d', ACT_MON_DMG_MULT,
                "Monster Damage Dealt", make_stringf("%d%%", mdmg),
                mdmg == 100 ? "STANDARD" : (mdmg > 100 ? "CHALLENGE" : "OP"), false);
            _add_setting_row('e', ACT_PIETY_MULT,
                "Piety Gain Multiplier", make_stringf("%d%%", piety),
                piety == 100 ? "STANDARD" : (piety < 100 ? "CHALLENGE" : "OP"), false);
            _add_setting_row('f', ACT_GOLD_MULT,
                "Gold Pickup Multiplier", make_stringf("%d%%", gold),
                gold == 100 ? "STANDARD" : (gold < 100 ? "CHALLENGE" : "OP"), false);
            _add_setting_row('g', ACT_NO_MALMUT,
                "Malmutate Immunity", nomm ? "On (No Bad Muts)" : "Off",
                nomm ? "OP" : "STANDARD", false);
            _add_setting_row('h', ACT_NO_DOOM,
                "No Doom Buildup", nodm ? "On (Immune)" : "Off",
                nodm ? "OP" : "STANDARD", false);
            _add_setting_row('i', ACT_ATHEIST_VOW,
                "Atheist / Godless Vow", ath ? "On (No Gods)" : "Off",
                ath ? "CHALLENGE" : "STANDARD", in_game);
            _add_setting_row('j', ACT_IRONMAN_BIRTH,
                "Forced Random / Ironman", iron ? "On (Random Build)" : "Off",
                iron ? "CHALLENGE" : "STANDARD", in_game);
        }
        else if (active_tab == TAB_EQUIPMENT)
        {
            const int rings = in_game ? frog_extra_ring_slots() : Options.frog_extra_rings;
            const int amus  = in_game ? frog_extra_amulet_slots() : Options.frog_extra_amulets;
            const bool dw   = in_game ? frog_universal_dual_wield() : Options.frog_all_dual_wield;
            const auto ohd  = in_game ? frog_offhand_delay_setting()
                                      : static_cast<frog_offhand_delay_mode>(Options.frog_offhand_delay);
            const int pdmg  = in_game ? frog_player_dmg_mult_pct() : Options.frog_player_dmg_mult;
            const int reg   = in_game ? frog_regen_mult_pct() : Options.frog_regen_mult;
            const auto loot = in_game ? frog_loot_quality()
                                      : static_cast<frog_loot_quality_mode>(Options.frog_loot_quality);
            const int sgold = in_game ? frog_starting_gold_bonus() : Options.frog_start_gold;

            _add_setting_row('a', ACT_EXTRA_RINGS,
                "Extra Ring Slots", make_stringf("+%d (cap %d)", rings, FROG_TOTAL_RINGS_CAP),
                rings > 0 ? "OP" : "STANDARD", false);
            _add_setting_row('b', ACT_EXTRA_AMULETS,
                "Extra Amulet Slots", make_stringf("+%d (cap %d)", amus, FROG_TOTAL_AMULETS_CAP),
                amus > 0 ? "OP" : "STANDARD", false);
            _add_setting_row('c', ACT_ALL_DUAL_WIELD,
                "Universal Dual-Wield", dw ? "On (Any Grasping)" : "Off",
                dw ? "OP" : "STANDARD", false);
            _add_setting_row('d', ACT_OFFHAND_DELAY,
                "Dual-Wield Offhand Delay", _offhand_delay_label(ohd),
                ohd != FROG_OFFHAND_STANDARD ? "OP" : "STANDARD", false);
            _add_setting_row('e', ACT_PLAYER_DMG_MULT,
                "Player Damage Dealt", make_stringf("%d%%", pdmg),
                pdmg == 100 ? "STANDARD" : (pdmg < 100 ? "CHALLENGE" : "OP"), false);
            _add_setting_row('f', ACT_REGEN_MULT,
                "HP / MP Regen Scaling", make_stringf("%d%%", reg),
                reg == 100 ? "STANDARD" : (reg < 100 ? "CHALLENGE" : "OP"), false);
            _add_setting_row('g', ACT_LOOT_QUALITY,
                "Loot & Randart Quality", _loot_quality_label(loot),
                loot != FROG_LOOT_STANDARD ? "OP" : "STANDARD", false);
            _add_setting_row('h', ACT_START_GOLD,
                "Starting Gold Bonus", make_stringf("+%d gp", sgold),
                sgold > 0 ? "OP" : "STANDARD", in_game);
        }
        else if (active_tab == TAB_SANDBOX)
        {
            const string exp_val = (in_game && you.explore) ? "ACTIVE" : "Off";
            _add_setting_row('a', ACT_EXPLORE_MODE,
                "Explore Mode (No Permadeath)", exp_val, "SANDBOX", false);

            const bool wiz_ok = frog_wizard_setting_allowed();
            const string wiz_val = !wiz_ok
                ? "Offline Desktop only"
                : ((in_game && you.wizard) ? "ACTIVE (&)" : "Off");
            _add_setting_row('b', ACT_WIZARD_MODE,
                "Wizard Mode (& Debug)", wiz_val,
                wiz_ok ? "SANDBOX" : "OFFLINE", false);
        }
        else
        {
            const bool ediff = in_game ? frog_show_equip_diff() : Options.frog_show_equip_diff;
            const bool bwarn = in_game ? frog_branch_warnings_enabled() : Options.frog_branch_warnings;
            _add_setting_row('a', ACT_SHOW_EQUIP_DIFF,
                "Live Equip Comparison", ediff ? "On" : "Off", "QoL", false);
            _add_setting_row('b', ACT_BRANCH_WARNINGS,
                "Branch Entry Warnings", bwarn ? "On" : "Off", "QoL", false);
#ifdef USE_TILE_LOCAL
            _add_setting_row('c', ACT_COMBAT_JUICE,
                "Combat Juice & VFX", Options.frog_combat_juice ? "On (Alt+J)" : "Off (Alt+J)",
                "QoL", false);
            _add_setting_row('d', ACT_SCREEN_SHAKE,
                "Screen Shake", Options.frog_screen_shake ? "On" : "Off",
                "QoL", false);
            _add_setting_row('e', ACT_SFX_TOGGLE,
                "Procedural SFX", Options.frog_sfx ? "On (Alt+A)" : "Off (Alt+A)",
                "QoL", false);
            _add_setting_row('f', ACT_SFX_VOLUME,
                "SFX Volume", make_stringf("%d%%", Options.frog_sfx_volume),
                "QoL", false);
#endif
            add_entry(new SettingMenuEntry(
                "<w>Open \"What's New in FrogCrawl\" Guide</w>               <cyan>[QoL]</cyan>",
                MEL_ITEM, 'w', ACT_OPEN_GUIDE, false,
                "What's New in FrogCrawl Guide", "", "QoL"));
            add_entry(new SettingMenuEntry(
                "<lightgreen>Reset All Settings to Standard (Scored)</lightgreen>",
                MEL_ITEM, 'R', ACT_RESET_STANDARD, false,
                "Reset All Settings to Standard", "", "RESET"));
        }

        _refresh_explainer();
    }

    vector<MenuEntry *> show(bool reuse_selections = false) override
    {
        fill_entries();
        set_hovered(_first_item_index());
        return Menu::show(reuse_selections);
    }
};

} // anonymous namespace

void show_frogcrawl_settings_menu(bool in_game)
{
    FrogSettingsMenu menu(in_game);
    menu.show();
}
