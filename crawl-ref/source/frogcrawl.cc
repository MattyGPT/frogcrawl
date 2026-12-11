/**
 * @file
 * @brief FrogCrawl personalities, world presets, and birth/RC toggle hooks.
 **/

#include "AppHdr.h"

#include "frogcrawl.h"

#include "options.h"
#include "player.h"
#include "skills.h"
#include "stringutil.h"

static const frog_personality_def personality_defs[NUM_FROG_PERSONALITIES] =
{
    {
        PERS_ORDINARY, "Ordinary", "Ord", "Standard",
        0, 0, 0, 0, 0,
        "Pure baseline DCSS 0.35 balance with zero modifiers.",
    },
    {
        PERS_MIGHTY, "Mighty", "Mig", "Martial",
        3, -2, -1, 10, -10,
        "+3 Str, -2 Int, -1 Dex, +10% HP, -10% MP, +1 Fighting/Armour/M&F/Axes, -2 Spellcasting/Hexes, -1 ER.",
    },
    {
        PERS_SHREWD, "Shrewd", "Shr", "Caster",
        -2, 3, 0, -10, 15,
        "-2 Str, +3 Int, -10% HP, +15% MP, +2 Evocations/Spellcasting, -1 Fighting/Armour, faster evokers.",
    },
    {
        PERS_HASTY, "Hasty", "Has", "Tempo",
        -1, -1, 2, -10, 0,
        "-1 Str/Int, +2 Dex, -10% HP, +1 Dodging/Short Blades/Ranged, -1 Armour, 0.9x move, +20% Zot clock, -1 Will early.",
    },
    {
        PERS_PATIENT, "Patient", "Pat", "Defense",
        1, 1, -2, 15, 10,
        "+1 Str/Int, -2 Dex, +15% HP, +10% MP, +1 Shields/Invoc/Stealth, -1 Dodging, 1.1x move, +2 AC, +1 Will, +20% regen.",
    },
    {
        PERS_SNEAKY, "Sneaky", "Snk", "Stealth",
        -1, 0, 2, -10, 0,
        "-1 Str, +2 Dex, -10% HP, +3 Stealth, +1 Short Blades/Hexes, -2 Armour/Shields, -20% noise, +15% stab damage.",
    },
    {
        PERS_PIOUS, "Pious", "Pio", "Divine",
        -1, 0, -1, 0, 10,
        "-1 Str/Dex, +10% MP, +3 Invocations, -1 Weapons/Conjurations, +25% piety gain, cannot Altar Smash.",
    },
    {
        PERS_CHAOTIC, "Chaotic", "Cha", "Wild",
        1, 1, 1, 0, 0,
        "+1 Str/Int/Dex, +1 Spellcasting/Evocations, -1 Shields, Wild Magic 1, chaotic twist affinity.",
    },
    {
        PERS_LUCKY, "Lucky", "Luk", "Gambler",
        -2, -2, -2, -5, -5,
        "-2 Str/Int/Dex, -5% HP/MP, +1 all trainable aptitudes, +5% EV edge, +15% loot quality weight.",
    },
    {
        PERS_FRAGILE, "Fragile", "Frg", "Challenge",
        0, 2, 2, -25, 15,
        "+2 Int/Dex, -25% HP, +15% MP, +2 All Magic/Dodging/Stealth, +10% XP gain, [Fragile] challenge badge.",
    },
};

const frog_personality_def &get_frog_personality_def(frog_personality_type pers)
{
    if (pers < 0 || pers >= NUM_FROG_PERSONALITIES)
        return personality_defs[PERS_ORDINARY];
    return personality_defs[pers];
}

vector<frog_personality_type> all_frog_personalities()
{
    vector<frog_personality_type> out;
    out.reserve(NUM_FROG_PERSONALITIES);
    for (int i = 0; i < NUM_FROG_PERSONALITIES; ++i)
        out.push_back(static_cast<frog_personality_type>(i));
    return out;
}

string frog_personality_name(frog_personality_type pers)
{
    if (pers == PERS_RANDOM)
        return "Random";
    if (pers == PERS_UNKNOWN)
        return "Unknown";
    return get_frog_personality_def(pers).name;
}

string frog_personality_tag(frog_personality_type pers)
{
    return get_frog_personality_def(pers).tag;
}

frog_personality_type str_to_frog_personality(const string &str)
{
    const string norm = lowercase_string(trimmed_string(str));
    if (norm.empty())
        return PERS_UNKNOWN;
    if (norm == "random" || norm == "*")
        return PERS_RANDOM;

    for (int i = 0; i < NUM_FROG_PERSONALITIES; ++i)
    {
        const auto &def = personality_defs[i];
        if (norm == lowercase_string(def.name)
            || norm == lowercase_string(def.abbrev))
        {
            return def.id;
        }
    }
    return PERS_UNKNOWN;
}

int frog_personality_skill_apt(frog_personality_type pers, skill_type sk)
{
    switch (pers)
    {
    case PERS_ORDINARY:
        return 0;

    case PERS_MIGHTY:
        switch (sk)
        {
        case SK_FIGHTING:
        case SK_ARMOUR:
        case SK_MACES_FLAILS:
        case SK_AXES:
            return 1;
        case SK_SPELLCASTING:
        case SK_HEXES:
            return -2;
        default:
            return 0;
        }

    case PERS_SHREWD:
        switch (sk)
        {
        case SK_EVOCATIONS:
        case SK_SPELLCASTING:
            return 2;
        case SK_FIGHTING:
        case SK_ARMOUR:
            return -1;
        default:
            return 0;
        }

    case PERS_HASTY:
        switch (sk)
        {
        case SK_DODGING:
        case SK_SHORT_BLADES:
        case SK_RANGED_WEAPONS:
            return 1;
        case SK_ARMOUR:
            return -1;
        default:
            return 0;
        }

    case PERS_PATIENT:
        switch (sk)
        {
        case SK_SHIELDS:
        case SK_INVOCATIONS:
        case SK_STEALTH:
            return 1;
        case SK_DODGING:
            return -1;
        default:
            return 0;
        }

    case PERS_SNEAKY:
        switch (sk)
        {
        case SK_STEALTH:
            return 3;
        case SK_SHORT_BLADES:
        case SK_HEXES:
            return 1;
        case SK_ARMOUR:
        case SK_SHIELDS:
            return -2;
        default:
            return 0;
        }

    case PERS_PIOUS:
        if (sk == SK_INVOCATIONS)
            return 3;
        if (sk == SK_CONJURATIONS
            || (sk >= SK_FIRST_WEAPON && sk <= SK_LAST_WEAPON)
            || sk == SK_UNARMED_COMBAT)
        {
            return -1;
        }
        return 0;

    case PERS_CHAOTIC:
        switch (sk)
        {
        case SK_SPELLCASTING:
        case SK_EVOCATIONS:
            return 1;
        case SK_SHIELDS:
            return -1;
        default:
            return 0;
        }

    case PERS_LUCKY:
        return 1;

    case PERS_FRAGILE:
        if (is_magic_skill(sk) || sk == SK_DODGING || sk == SK_STEALTH)
            return 2;
        return 0;

    default:
        return 0;
    }
}

int frog_personality_hp_pct(frog_personality_type pers)
{
    return get_frog_personality_def(pers).hp_pct;
}

int frog_personality_mp_pct(frog_personality_type pers)
{
    return get_frog_personality_def(pers).mp_pct;
}

string frog_world_preset_name(frog_world_preset_type preset)
{
    switch (preset)
    {
    case FROG_WORLD_CURATED:      return "Curated Rotation";
    case FROG_WORLD_FROG_FORWARD: return "Frog-Forward";
    case FROG_WORLD_GRAND_ATLAS:  return "Grand Atlas";
    default:                      return "Curated Rotation";
    }
}

frog_world_preset_type str_to_frog_world_preset(const string &str)
{
    const string norm = lowercase_string(trimmed_string(str));
    if (norm == "frog_forward" || norm == "frog-forward" || norm == "frog")
        return FROG_WORLD_FROG_FORWARD;
    if (norm == "grand_atlas" || norm == "grand-atlas" || norm == "atlas"
        || norm == "all")
    {
        return FROG_WORLD_GRAND_ATLAS;
    }
    return FROG_WORLD_CURATED;
}

string frog_zot_clock_name(frog_zot_clock_mode mode)
{
    switch (mode)
    {
    case FROG_ZOT_STANDARD: return "Standard";
    case FROG_ZOT_RELAXED:  return "Relaxed (2x)";
    case FROG_ZOT_OFF:      return "Off";
    default:                return "Standard";
    }
}

frog_zot_clock_mode str_to_frog_zot_clock(const string &str)
{
    const string norm = lowercase_string(trimmed_string(str));
    if (norm == "relaxed" || norm == "2x" || norm == "slow")
        return FROG_ZOT_RELAXED;
    if (norm == "off" || norm == "none" || norm == "disabled"
        || norm == "false")
    {
        return FROG_ZOT_OFF;
    }
    return FROG_ZOT_STANDARD;
}

string frog_flavor_mode_name(frog_flavor_mode_type mode)
{
    switch (mode)
    {
    case FROG_FLAVOR_CURATED: return "Curated Fantasy";
    case FROG_FLAVOR_PARODY:  return "Classic Parody";
    default:                  return "Curated Fantasy";
    }
}

frog_flavor_mode_type str_to_frog_flavor_mode(const string &str)
{
    const string norm = lowercase_string(trimmed_string(str));
    if (norm == "parody" || norm == "classic_parody" || norm == "classic")
        return FROG_FLAVOR_PARODY;
    return FROG_FLAVOR_CURATED;
}

frog_personality_type frog_personality()
{
    if (!you.props.exists(FROG_PERSONALITY_KEY))
        return PERS_ORDINARY;
    const int raw = you.props[FROG_PERSONALITY_KEY].get_int();
    if (raw < 0 || raw >= NUM_FROG_PERSONALITIES)
        return PERS_ORDINARY;
    return static_cast<frog_personality_type>(raw);
}

void set_frog_personality(frog_personality_type pers)
{
    if (pers < 0 || pers >= NUM_FROG_PERSONALITIES)
        pers = PERS_ORDINARY;
    you.props[FROG_PERSONALITY_KEY] = static_cast<int>(pers);
}

frog_world_preset_type frog_world_preset()
{
    if (!you.props.exists(FROG_WORLD_PRESET_KEY))
        return str_to_frog_world_preset(Options.frog_world_preset);
    const int raw = you.props[FROG_WORLD_PRESET_KEY].get_int();
    if (raw < 0 || raw >= NUM_FROG_WORLD_PRESETS)
        return FROG_WORLD_CURATED;
    return static_cast<frog_world_preset_type>(raw);
}

void set_frog_world_preset(frog_world_preset_type preset)
{
    if (preset < 0 || preset >= NUM_FROG_WORLD_PRESETS)
        preset = FROG_WORLD_CURATED;
    you.props[FROG_WORLD_PRESET_KEY] = static_cast<int>(preset);
}

bool frog_aoo_enabled()
{
    if (!you.props.exists(FROG_AOO_MODE_KEY))
        return Options.frog_aoo_mode;
    return you.props[FROG_AOO_MODE_KEY].get_bool();
}

void set_frog_aoo_enabled(bool enabled)
{
    you.props[FROG_AOO_MODE_KEY] = enabled;
}

frog_zot_clock_mode frog_zot_clock()
{
    if (!you.props.exists(FROG_ZOT_CLOCK_KEY))
        return str_to_frog_zot_clock(Options.frog_zot_clock);
    const int raw = you.props[FROG_ZOT_CLOCK_KEY].get_int();
    if (raw < 0 || raw >= NUM_FROG_ZOT_MODES)
        return FROG_ZOT_STANDARD;
    return static_cast<frog_zot_clock_mode>(raw);
}

void set_frog_zot_clock(frog_zot_clock_mode mode)
{
    if (mode < 0 || mode >= NUM_FROG_ZOT_MODES)
        mode = FROG_ZOT_STANDARD;
    you.props[FROG_ZOT_CLOCK_KEY] = static_cast<int>(mode);
}

frog_flavor_mode_type frog_flavor_mode()
{
    if (!you.props.exists(FROG_FLAVOR_MODE_KEY))
        return str_to_frog_flavor_mode(Options.frog_flavor_mode);
    const int raw = you.props[FROG_FLAVOR_MODE_KEY].get_int();
    if (raw < 0 || raw >= NUM_FROG_FLAVOR_MODES)
        return FROG_FLAVOR_CURATED;
    return static_cast<frog_flavor_mode_type>(raw);
}

void set_frog_flavor_mode(frog_flavor_mode_type mode)
{
    if (mode < 0 || mode >= NUM_FROG_FLAVOR_MODES)
        mode = FROG_FLAVOR_CURATED;
    you.props[FROG_FLAVOR_MODE_KEY] = static_cast<int>(mode);
}

bool frog_coffee_break()
{
    if (!you.props.exists(FROG_COFFEE_BREAK_KEY))
        return Options.frog_coffee_break;
    return you.props[FROG_COFFEE_BREAK_KEY].get_bool();
}

void set_frog_coffee_break(bool enabled)
{
    you.props[FROG_COFFEE_BREAK_KEY] = enabled;
}

bool frog_can_smash_altar()
{
    return frog_personality() != PERS_PIOUS;
}

int frog_lucky_loot_bonus()
{
    return frog_personality() == PERS_LUCKY ? 15 : 0;
}

int frog_xp_scale_pct()
{
    int pct = 100;
    if (frog_personality() == PERS_FRAGILE)
        pct = pct * 110 / 100;
    if (frog_coffee_break())
        pct = pct * 150 / 100;
    return pct;
}

string frog_morgue_settings_line()
{
    const frog_personality_type pers = frog_personality();
    string line = make_stringf(
        "FrogCrawl: Personality=%s [%s] | World=%s | AoO=%s | ZotClock=%s | Flavor=%s",
        frog_personality_name(pers).c_str(),
        frog_personality_tag(pers).c_str(),
        frog_world_preset_name(frog_world_preset()).c_str(),
        frog_aoo_enabled() ? "On" : "Off",
        frog_zot_clock_name(frog_zot_clock()).c_str(),
        frog_flavor_mode_name(frog_flavor_mode()).c_str());
    if (frog_coffee_break())
        line += " | [Coffee-Break]";
    if (pers == PERS_FRAGILE)
        line += " | [Fragile]";
    if (frog_world_preset() == FROG_WORLD_GRAND_ATLAS)
        line += " | [Grand Atlas]";
    return line;
}
