/**
 * @file
 * @brief Live zero-side-effect equipment comparison diff (`equip_sim_diff`)
 *        for FrogCrawl v0.3.
 **/

#include "AppHdr.h"

#include "frog-equip-diff.h"
#include "frog-settings.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "fight.h"
#include "frog-systems.h"
#include "invent.h"
#include "item-name.h"
#include "item-prop.h"
#include "items.h"
#include "player.h"
#include "player-equip.h"
#include "spl-cast.h"
#include "stringutil.h"
#include "unwind.h"

struct frog_equip_snapshot_t
{
    int ac;
    int ev;
    int sh;
    int str;
    int intl;
    int dex;
    int rf;
    int rc;
    int relec;
    int rpois;
    int rn;
    int rcorr;
    int will;
    int sinv;
    int avg_spell_fail;
    int worst_spell_fail;
    int wpn_delay;
    int wpn_min_delay;
    int set_counts[NUM_FROG_ARTIFACT_SETS];
};

static frog_equip_snapshot_t _capture_snapshot(const item_def *focus_wpn)
{
    frog_equip_snapshot_t s{};
    s.ac    = you.armour_class();
    s.ev    = you.evasion();
    s.sh    = player_displayed_shield_class();
    s.str   = you.strength();
    s.intl  = you.intel();
    s.dex   = you.dex();
    s.rf    = player_res_fire(false, true);
    s.rc    = player_res_cold(false, true);
    s.relec = player_res_electricity(false, true);
    s.rpois = player_res_poison(false, true);
    s.rn    = player_prot_life(false, true);
    s.rcorr = player_res_corrosion(false, true);
    s.will  = you.willpower() / WL_PIP;
    s.sinv  = you.can_see_invisible() ? 1 : 0;

    int fail_sum = 0;
    int fail_cnt = 0;
    int fail_max = -1;
    for (spell_type sp : you.spells)
    {
        if (sp == SPELL_NO_SPELL)
            continue;
        const int f = failure_rate_to_int(raw_spell_fail(sp));
        fail_sum += f;
        fail_cnt++;
        fail_max = max(fail_max, f);
    }
    s.avg_spell_fail   = fail_cnt > 0 ? (fail_sum / fail_cnt) : -1;
    s.worst_spell_fail = fail_max;

    if (focus_wpn && (focus_wpn->base_type == OBJ_WEAPONS
                      || focus_wpn->base_type == OBJ_STAVES))
    {
        s.wpn_delay     = static_cast<int>(round(you.attack_delay_with(focus_wpn).expected()));
        s.wpn_min_delay = weapon_min_delay(*focus_wpn);
    }
    else
    {
        s.wpn_delay     = -1;
        s.wpn_min_delay = -1;
    }

    for (int i = 0; i < NUM_FROG_ARTIFACT_SETS; ++i)
    {
        s.set_counts[i] = frog_set_equipped_count(
            static_cast<frog_artifact_set_type>(i));
    }
    return s;
}

static string _fmt_signed(int delta)
{
    return make_stringf("%s%d", delta >= 0 ? "+" : "", delta);
}

static string _fmt_pips(const char *tag, int val)
{
    if (val == 0)
        return make_stringf("%s0", tag);
    string s = tag;
    if (val > 0)
        s.append(min(3, val), '+');
    else
        s.append(min(3, -val), '-');
    return s;
}

static void _append_resist_delta(vector<string> &parts, const char *tag,
                                 int before, int after, bool binary = false)
{
    if (before == after)
        return;

    const int d = after - before;
    string entry;
    if (binary)
    {
        entry = make_stringf("%s%s", d > 0 ? "+" : "-", tag);
        if (before > 0 && after <= 0)
            entry += " [LOSES COVERAGE!]";
    }
    else
    {
        entry = make_stringf("%s%s (%s -> %s)",
                             d > 0 ? "+" : "-", tag,
                             _fmt_pips(tag, before).c_str(),
                             _fmt_pips(tag, after).c_str());
        if (before > 0 && after <= 0)
            entry += " [LOSES COVERAGE!]";
    }
    parts.push_back(entry);
}

static string _format_equip_diff(const frog_equip_snapshot_t &before,
                                 const frog_equip_snapshot_t &after,
                                 const vector<item_def*> &replaced)
{
    string out = "\n\nComparison if equipped";
    if (!replaced.empty())
    {
        out += " (replacing ";
        for (size_t i = 0; i < replaced.size(); ++i)
        {
            if (i > 0)
                out += " + ";
            out += replaced[i]->name(DESC_PLAIN, false, false, false);
        }
        out += ")";
    }
    out += ":";

    out += make_stringf("\n  Defenses:  AC %s (%d -> %d)   EV %s (%d -> %d)   SH %s (%d -> %d)",
                        _fmt_signed(after.ac - before.ac).c_str(), before.ac, after.ac,
                        _fmt_signed(after.ev - before.ev).c_str(), before.ev, after.ev,
                        _fmt_signed(after.sh - before.sh).c_str(), before.sh, after.sh);

    if (after.str != before.str || after.intl != before.intl
        || after.dex != before.dex)
    {
        out += make_stringf("\n  Stats:     Str %s   Int %s   Dex %s",
                            _fmt_signed(after.str - before.str).c_str(),
                            _fmt_signed(after.intl - before.intl).c_str(),
                            _fmt_signed(after.dex - before.dex).c_str());
    }

    if (after.wpn_delay > 0)
    {
        if (before.wpn_delay > 0)
        {
            out += make_stringf("\n  Speed:     Delay %.1f -> %.1f aut (min-delay %.1f aut)",
                                before.wpn_delay / 10.0,
                                after.wpn_delay / 10.0,
                                after.wpn_min_delay / 10.0);
        }
        else
        {
            out += make_stringf("\n  Speed:     Delay %.1f aut (min-delay %.1f aut)",
                                after.wpn_delay / 10.0,
                                after.wpn_min_delay / 10.0);
        }
    }

    if (before.avg_spell_fail >= 0 && after.avg_spell_fail >= 0
        && (before.avg_spell_fail != after.avg_spell_fail
            || before.worst_spell_fail != after.worst_spell_fail))
    {
        out += make_stringf("\n  Spells:    Avg fail %d%% -> %d%% (%s%%)   Worst fail %d%% -> %d%%",
                            before.avg_spell_fail, after.avg_spell_fail,
                            _fmt_signed(after.avg_spell_fail - before.avg_spell_fail).c_str(),
                            before.worst_spell_fail, after.worst_spell_fail);
    }

    vector<string> res_parts;
    _append_resist_delta(res_parts, "rF", before.rf, after.rf);
    _append_resist_delta(res_parts, "rC", before.rc, after.rc);
    _append_resist_delta(res_parts, "rElec", before.relec, after.relec, true);
    _append_resist_delta(res_parts, "rPois", before.rpois, after.rpois, true);
    _append_resist_delta(res_parts, "rN", before.rn, after.rn);
    _append_resist_delta(res_parts, "rCorr", before.rcorr, after.rcorr, true);
    _append_resist_delta(res_parts, "Will", before.will, after.will);
    _append_resist_delta(res_parts, "SInv", before.sinv, after.sinv, true);

    if (!res_parts.empty())
    {
        out += "\n  Resists:   ";
        for (size_t i = 0; i < res_parts.size(); ++i)
        {
            if (i > 0)
                out += "   ";
            out += res_parts[i];
        }
    }

    for (int i = FROG_SET_NONE + 1; i < NUM_FROG_ARTIFACT_SETS; ++i)
    {
        if (after.set_counts[i] != before.set_counts[i])
        {
            const auto st = static_cast<frog_artifact_set_type>(i);
            out += make_stringf("\n  Set:       %s (%d -> %d/3 pcs)",
                                frog_artifact_set_name(st).c_str(),
                                before.set_counts[i], after.set_counts[i]);
        }
    }

    return out;
}

string frog_describe_equip_diff(const item_def &item)
{
    if (!frog_show_equip_diff())
        return "";
    if (!item.is_identified() || item_is_equipped(item))
        return "";
    if (item.base_type != OBJ_WEAPONS && item.base_type != OBJ_ARMOUR
        && item.base_type != OBJ_JEWELLERY && item.base_type != OBJ_STAVES)
    {
        return "";
    }
    if (!can_equip_item(item, false, nullptr, nullptr))
        return "";

    const item_def *cur_wpn = you.weapon();
    const frog_equip_snapshot_t before = _capture_snapshot(cur_wpn);

    // Zero-side-effect RAII snapshot of you.equipment.
    unwind_var<player_equip_set> saved_eq(you.equipment);

    int tmp_idx = item.link;
    int scratch_slot = -1;
    if (!in_inventory(item) || tmp_idx < 0 || tmp_idx >= ENDOFPACK)
    {
        for (int i = 0; i < ENDOFPACK; ++i)
        {
            if (!you.inv[i].defined())
            {
                scratch_slot = i;
                break;
            }
        }
        if (scratch_slot < 0)
        {
            for (int i = 0; i < ENDOFPACK; ++i)
            {
                if (!item_is_equipped(you.inv[i]))
                {
                    scratch_slot = i;
                    break;
                }
            }
        }
        if (scratch_slot < 0)
            return "";
        tmp_idx = scratch_slot;
    }

    unwind_var<item_def> saved_slot(you.inv[tmp_idx]);
    if (scratch_slot >= 0)
    {
        you.inv[tmp_idx] = item;
        you.inv[tmp_idx].link = tmp_idx;
        you.inv[tmp_idx].pos = ITEM_IN_INVENTORY;
    }
    item_def &sim_item = you.inv[tmp_idx];

    bool requires_replace = false;
    equipment_slot slot = you.equipment.find_slot_to_equip_item(
        sim_item, requires_replace, /*ignore_curses=*/true);

    vector<item_def*> replaced;
    if (slot == SLOT_UNUSED)
    {
        if (!requires_replace)
            return "";
        const vector<equipment_slot> base_slots = get_all_item_slots(sim_item);
        if (base_slots.empty())
            return "";
        const equipment_slot base_slot = base_slots[0];
        you.equipment.find_removable_items_for_slot(
            base_slot, replaced, /*ignore_curses=*/true, /*quiet=*/true);
        if (replaced.empty())
            return "";
        // For multi-slot jewellery (e.g. rings), only simulate replacing one.
        if (replaced.size() > 1)
            replaced.resize(1);
        you.equipment.remove(*replaced[0]);
        slot = you.equipment.find_free_compatible_slot(base_slot);
        if (slot == SLOT_UNUSED)
            return "";
    }

    // Handle 2H weapon displacing offhand shield/weapon cleanly.
    if ((sim_item.base_type == OBJ_WEAPONS || sim_item.base_type == OBJ_STAVES)
        && you.hands_reqd(sim_item) == HANDS_TWO)
    {
        vector<item_def*> offhand = you.equipment.get_slot_items(SLOT_OFFHAND, true);
        for (item_def *oh : offhand)
        {
            if (find(replaced.begin(), replaced.end(), oh) == replaced.end())
            {
                replaced.push_back(oh);
                you.equipment.remove(*oh);
            }
        }
    }

    you.equipment.add(sim_item, slot);
    you.equipment.update();

    const item_def *after_wpn = (sim_item.base_type == OBJ_WEAPONS
                                 || sim_item.base_type == OBJ_STAVES)
                                ? &sim_item : you.weapon();
    const frog_equip_snapshot_t after = _capture_snapshot(after_wpn);

    return _format_equip_diff(before, after, replaced);
}
