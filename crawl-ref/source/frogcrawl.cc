/**
 * @file
 * @brief FrogCrawl personalities, world presets, and birth/RC toggle hooks.
 **/

#include "AppHdr.h"

#include "frogcrawl.h"

#include "branch.h"
#include "files.h"
#include "frog-settings.h"
#include "hiscores.h"
#include "items.h"
#include "message.h"
#include "options.h"
#include "orb.h"
#include "player.h"
#include "scroller.h"
#include "skills.h"
#include "stringutil.h"
#include "syscalls.h"
#include "version.h"
#ifdef USE_TILE_WEB
#include "tileweb.h"
#elif defined(USE_TILE_LOCAL)
#include "frog-fx-sdl.h"
#endif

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
    int bonus = (frog_personality() == PERS_LUCKY) ? 15 : 0;
    const auto lq = frog_loot_quality();
    if (lq == FROG_LOOT_GENEROUS)
        bonus += 15;
    else if (lq == FROG_LOOT_BONANZA)
        bonus += 30;
    return bonus;
}

int frog_xp_scale_pct()
{
    int pct = 100;
    if (frog_personality() == PERS_FRAGILE)
        pct = pct * 110 / 100;
    if (frog_coffee_break())
        pct = pct * 150 / 100;
    const int mult = frog_xp_mult_pct();
    if (mult != 100)
        pct = max(10, pct * mult / 100);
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
    if (frog_no_portal_timers())
        line += " | PortalTimers=Off";
    if (frog_is_serpent_slayer())
        line += " | Chaos Ascended (Serpent Slayer)";
    if (pers == PERS_FRAGILE)
        line += " | [Fragile]";
    if (frog_world_preset() == FROG_WORLD_GRAND_ATLAS)
        line += " | [Grand Atlas]";
    const string mod_badge = frog_mod_summary_badge(true);
    if (!mod_badge.empty())
        line += " | " + mod_badge;
    return line;
}

// ============================================================================
// PR-3 FrogCrawl Species Mechanics Helpers
// ============================================================================

int frog_hydra_head_count(int xl)
{
    const int eff_xl = xl < 0 ? you.experience_level : xl;
    return min(10, 4 + max(0, eff_xl) / 4);
}

int frog_hydra_amulet_slots(int xl)
{
    const int eff_xl = xl < 0 ? you.experience_level : xl;
    if (eff_xl >= 18)
        return 3;
    if (eff_xl >= 9)
        return 2;
    return 1;
}

int frog_fairy_max_hp(int xl)
{
    const int eff_xl = xl < 0 ? you.experience_level : xl;
    return max(1, 5 + max(0, eff_xl) / 3);
}

int frog_fairy_gossamer_cap(int raw_dam)
{
    if (raw_dam <= 0)
        return 0;
    if (raw_dam <= 25)
        return 1;
    if (raw_dam <= 55)
        return 2;
    return 3;
}

size_type frog_dragon_size(int xl)
{
    const int eff_xl = xl < 0 ? you.experience_level : xl;
    if (eff_xl >= 22)
        return SIZE_GIANT;
    if (eff_xl >= 15)
        return SIZE_LARGE;
    if (eff_xl >= 7)
        return SIZE_MEDIUM;
    return SIZE_SMALL;
}

int frog_dragon_scale_ac(int xl)
{
    const int eff_xl = xl < 0 ? you.experience_level : xl;
    return max(0, eff_xl) / 2;
}

frog_dragon_aspect_type frog_dragon_aspect()
{
    if (!you.props.exists(FROG_DRAGON_ASPECT_KEY))
        return FROG_DRAGON_NONE;
    const int raw = you.props[FROG_DRAGON_ASPECT_KEY].get_int();
    if (raw < 0 || raw >= NUM_FROG_DRAGON_ASPECTS)
        return FROG_DRAGON_NONE;
    return static_cast<frog_dragon_aspect_type>(raw);
}

void set_frog_dragon_aspect(frog_dragon_aspect_type aspect)
{
    if (aspect < 0 || aspect >= NUM_FROG_DRAGON_ASPECTS)
        aspect = FROG_DRAGON_NONE;
    you.props[FROG_DRAGON_ASPECT_KEY] = static_cast<int>(aspect);
}

const char *frog_dragon_aspect_name(frog_dragon_aspect_type aspect)
{
    switch (aspect)
    {
    case FROG_DRAGON_FIRE:   return "Fire";
    case FROG_DRAGON_FROST:  return "Frost";
    case FROG_DRAGON_STORM:  return "Storm";
    case FROG_DRAGON_SHADOW: return "Shadow";
    default:                 return "Unawakened";
    }
}

skill_type frog_dragon_aspect_skill(frog_dragon_aspect_type aspect)
{
    switch (aspect)
    {
    case FROG_DRAGON_FIRE:   return SK_FIRE_MAGIC;
    case FROG_DRAGON_FROST:  return SK_ICE_MAGIC;
    case FROG_DRAGON_STORM:  return SK_AIR_MAGIC;
    case FROG_DRAGON_SHADOW: return SK_HEXES;
    default:                 return SK_NONE;
    }
}

// ============================================================================
// PR-3 FrogCrawl Branch Atlas & Anti-YASD Helpers
// ============================================================================

bool frog_is_frog_branch(branch_type br)
{
    switch (br)
    {
    case BRANCH_CAMELOT:
    case BRANCH_WITCH_WOOD:
    case BRANCH_CRYSTAL_CASTLE:
    case BRANCH_ICKY_CAVE:
    case BRANCH_TIDAL_CAVE:
    case BRANCH_TROLL_CAVE:
    case BRANCH_SNOW_CASTLE:
    case BRANCH_LONELY_MOUNTAIN:
    case BRANCH_ANTI_MAGIC_CAVE:
    case BRANCH_DARK_CAVE:
    case BRANCH_DRAGONS_LAIR:
    case BRANCH_NUMENOR:
    case BRANCH_RLYEH:
    case BRANCH_OLYMPUS:
    case BRANCH_ASGARD:
    case BRANCH_PYRAMIDAL_MOUND:
    case BRANCH_MOUNT_MERU:
    case BRANCH_THRONE_OF_CHAOS:
        return true;
    default:
        return false;
    }
}

int frog_branch_min_xl(branch_type br)
{
    switch (br)
    {
    case BRANCH_ICKY_CAVE:       return 7;
    case BRANCH_TIDAL_CAVE:      return 8;
    case BRANCH_CAMELOT:         return 11;
    case BRANCH_TROLL_CAVE:      return 11;
    case BRANCH_WITCH_WOOD:      return 13;
    case BRANCH_SNOW_CASTLE:     return 13;
    case BRANCH_LONELY_MOUNTAIN: return 14;
    case BRANCH_ANTI_MAGIC_CAVE: return 17;
    case BRANCH_CRYSTAL_CASTLE:  return 18;
    case BRANCH_DARK_CAVE:       return 19;
    case BRANCH_DRAGONS_LAIR:    return 21;
    case BRANCH_OLYMPUS:         return 24;
    case BRANCH_ASGARD:          return 24;
    case BRANCH_PYRAMIDAL_MOUND: return 24;
    case BRANCH_MOUNT_MERU:      return 24;
    case BRANCH_NUMENOR:         return 25;
    case BRANCH_RLYEH:           return 26;
    case BRANCH_THRONE_OF_CHAOS: return 27;
    default:                     return 0;
    }
}

const char *frog_branch_reward_hint(branch_type br)
{
    switch (br)
    {
    case BRANCH_ICKY_CAVE:       return "Alchemy Trove, rCorr Gear";
    case BRANCH_TIDAL_CAVE:      return "Curing/XP Potions, Jewellery";
    case BRANCH_CAMELOT:         return "Reforge Anvil, Set";
    case BRANCH_TROLL_CAVE:      return "Reforge Anvil, Armoury";
    case BRANCH_WITCH_WOOD:      return "Bramble Rune, Grimoires";
    case BRANCH_SNOW_CASTLE:     return "Frost Rune, Cold Unrand";
    case BRANCH_LONELY_MOUNTAIN: return "Hoard Rune, Arkenstone";
    case BRANCH_ANTI_MAGIC_CAVE: return "Reforge Anvil, Antimagic Forge";
    case BRANCH_CRYSTAL_CASTLE:  return "Crystal Rune, Diamond Edge";
    case BRANCH_DARK_CAVE:       return "Shadowstalker Trove, Shrunk LOS";
    case BRANCH_DRAGONS_LAIR:    return "Wyrm Rune, Multi-Hued Scales";
    case BRANCH_OLYMPUS:         return "Olympian Rune, Zeus Capstone";
    case BRANCH_ASGARD:          return "Aesir Rune, Odin Vault";
    case BRANCH_PYRAMIDAL_MOUND: return "Pharaonic Rune, Archmage Capstone";
    case BRANCH_MOUNT_MERU:      return "Devic Rune, Celestial Relics";
    case BRANCH_NUMENOR:         return "Sunken Rune, Jormungand Trove";
    case BRANCH_RLYEH:           return "Eldritch Rune, Purified Catalyst";
    case BRANCH_THRONE_OF_CHAOS: return "Oberon & Serpent of Chaos (Serpent Slayer)";
    default:                     return "";
    }
}

string frog_branch_entry_warning(branch_type br)
{
    if (!frog_branch_warnings_enabled())
        return "";

    const int min_xl = frog_branch_min_xl(br);
    if (min_xl <= 0 || you.experience_level >= min_xl)
        return "";

    const char *name = branches[br].longname;
    return make_stringf(
        "[FROG WARNING] %s is recommended for XL %d+ (you are XL %d; rewards: %s).",
        name, min_xl, you.experience_level, frog_branch_reward_hint(br));
}

bool frog_can_enter_throne_of_chaos()
{
    return player_has_orb() || runes_in_pack() >= 5;
}

bool frog_is_serpent_slayer()
{
    return you.props.exists(FROG_SERPENT_SLAYER_KEY)
           && you.props[FROG_SERPENT_SLAYER_KEY].get_bool();
}

void frog_mark_serpent_slayer()
{
    if (frog_is_serpent_slayer())
        return;
    you.props[FROG_SERPENT_SLAYER_KEY] = true;
    mprf(MSGCH_PROMPT,
         "You have slain The Serpent of Chaos! You are crowned Serpent Slayer!");
    mark_milestone("frog.serpent", "slew The Serpent of Chaos!");
}

void frog_emit_web_fx(const char *kind, const coord_def &pos,
                      int val, const char *detail)
{
#ifdef USE_TILE_WEB
    tiles.send_frog_fx(kind, pos, val, detail);
#elif defined(USE_TILE_LOCAL)
    frog_fx_sdl_emit(kind, pos, val, detail);
#else
    UNUSED(kind);
    UNUSED(pos);
    UNUSED(val);
    UNUSED(detail);
#endif
}

static string _load_frogcrawl_guide_text()
{
    const string path = datafile_path("descript/frogcrawl_guide.txt", false);
    if (!path.empty())
    {
        FILE *fp = fopen_u(path.c_str(), "r");
        if (fp)
        {
            string body;
            char buf[4096];
            while (size_t n = fread(buf, 1, sizeof(buf), fp))
                body.append(buf, n);
            fclose(fp);
            if (!body.empty())
                return body;
        }
    }

    return make_stringf(
        "<yellow>%s %s (based on DCSS %s)</yellow>\n\n"
        "FrogCrawl expands Dungeon Crawl Stone Soup %s with 19 Frog branches "
        "across 6 tiers, 8 new species (Dragon, Hydra, Fairy, Goblin, "
        "Beholder, Two-Headed Ogre, Silent Spectre, Possessor), 10 Birth "
        "Personalities, 4 new backgrounds (Noble, Mirror-Master, Priest, "
        "Magic-Eater), Pakellas, Bahamut & Tiamat, Ritual Kiku, Twisted "
        "Yredelemnul, Altar Smashing, Dual-Wielding, 4 Artifact Sets & "
        "Reforging, live equip_sim_diff, 16 Sprints, and Pre-Game & Live "
        "FrogCrawl Settings & Modifiers.\n\n"
        "See https://crawlband.org/frogcrawl for the full Compendium.",
        CRAWL, Version::Long, CRAWL_UPSTREAM_BASE, CRAWL_UPSTREAM_BASE);
}

void show_frogcrawl_guide()
{
    formatted_scroller fs(FS_PREWRAPPED_TEXT | FS_EASY_EXIT);
    fs.set_tag("frogcrawl_guide");
    fs.set_title(formatted_string::parse_string(
        make_stringf("<yellow>What's New in %s %s (DCSS %s Base)</yellow>",
                     CRAWL, Version::Long, CRAWL_UPSTREAM_BASE)));
    fs.add_formatted_string(
        formatted_string::parse_string(_load_frogcrawl_guide_text()));
    fs.show();
}
