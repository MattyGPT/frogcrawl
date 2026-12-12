/**
 * @file
 * @brief FrogCrawl personalities, world presets, and birth/RC toggle hooks.
 **/

#pragma once

#include <string>
#include <vector>

#include "branch-type.h"
#include "coord-def.h"
#include "size-type.h"
#include "skill-type.h"

using std::string;
using std::vector;

enum frog_personality_type
{
    PERS_ORDINARY = 0,
    PERS_MIGHTY,
    PERS_SHREWD,
    PERS_HASTY,
    PERS_PATIENT,
    PERS_SNEAKY,
    PERS_PIOUS,
    PERS_CHAOTIC,
    PERS_LUCKY,
    PERS_FRAGILE,
    NUM_FROG_PERSONALITIES,
    PERS_RANDOM = 100,
    PERS_UNKNOWN = 101,
};

enum frog_world_preset_type
{
    FROG_WORLD_CURATED = 0,
    FROG_WORLD_FROG_FORWARD,
    FROG_WORLD_GRAND_ATLAS,
    NUM_FROG_WORLD_PRESETS,
};

enum frog_zot_clock_mode
{
    FROG_ZOT_STANDARD = 0,
    FROG_ZOT_RELAXED,
    FROG_ZOT_OFF,
    NUM_FROG_ZOT_MODES,
};

enum frog_flavor_mode_type
{
    FROG_FLAVOR_CURATED = 0,
    FROG_FLAVOR_PARODY,
    NUM_FROG_FLAVOR_MODES,
};

enum frog_dragon_aspect_type
{
    FROG_DRAGON_NONE = 0,
    FROG_DRAGON_FIRE,
    FROG_DRAGON_FROST,
    FROG_DRAGON_STORM,
    FROG_DRAGON_SHADOW,
    NUM_FROG_DRAGON_ASPECTS,
};

struct frog_personality_def
{
    frog_personality_type id;
    const char *name;
    const char *abbrev;
    const char *tag;
    int str_mod;
    int int_mod;
    int dex_mod;
    int hp_pct;
    int mp_pct;
    const char *summary;
};

// Player props keys (stored in you.props so TAG_MAJOR_VERSION stays 34).
#define FROG_PERSONALITY_KEY  "frog_personality"
#define FROG_WORLD_PRESET_KEY "frog_world_preset"
#define FROG_AOO_MODE_KEY     "frog_aoo_mode"
#define FROG_ZOT_CLOCK_KEY    "frog_zot_clock"
#define FROG_FLAVOR_MODE_KEY  "frog_flavor_mode"
#define FROG_COFFEE_BREAK_KEY  "frog_coffee_break"
#define FROG_DRAGON_ASPECT_KEY "frog_dragon_aspect"
#define FROG_SERPENT_SLAYER_KEY "frog_serpent_slayer"

const frog_personality_def &get_frog_personality_def(frog_personality_type pers);
vector<frog_personality_type> all_frog_personalities();

string frog_personality_name(frog_personality_type pers);
string frog_personality_tag(frog_personality_type pers);
frog_personality_type str_to_frog_personality(const string &str);

int frog_personality_skill_apt(frog_personality_type pers, skill_type sk);
int frog_personality_hp_pct(frog_personality_type pers);
int frog_personality_mp_pct(frog_personality_type pers);

// World preset, Zot clock, and flavor string conversions (for RC & morgues).
string frog_world_preset_name(frog_world_preset_type preset);
frog_world_preset_type str_to_frog_world_preset(const string &str);

string frog_zot_clock_name(frog_zot_clock_mode mode);
frog_zot_clock_mode str_to_frog_zot_clock(const string &str);

string frog_flavor_mode_name(frog_flavor_mode_type mode);
frog_flavor_mode_type str_to_frog_flavor_mode(const string &str);

// Active game accessors (backed by you.props; safe defaults when unset).
frog_personality_type frog_personality();
void set_frog_personality(frog_personality_type pers);

frog_world_preset_type frog_world_preset();
void set_frog_world_preset(frog_world_preset_type preset);

bool frog_aoo_enabled();
void set_frog_aoo_enabled(bool enabled);

frog_zot_clock_mode frog_zot_clock();
void set_frog_zot_clock(frog_zot_clock_mode mode);

frog_flavor_mode_type frog_flavor_mode();
void set_frog_flavor_mode(frog_flavor_mode_type mode);

bool frog_coffee_break();
void set_frog_coffee_break(bool enabled);

// Behavioral helper hooks queried by engine subsystems.
bool frog_can_smash_altar();
int frog_lucky_loot_bonus();
int frog_xp_scale_pct();
string frog_morgue_settings_line();

// PR-3 FrogCrawl species mechanics helpers.
int frog_hydra_head_count(int xl = -1);
int frog_hydra_amulet_slots(int xl = -1);
int frog_fairy_max_hp(int xl = -1);
int frog_fairy_gossamer_cap(int raw_dam);
size_type frog_dragon_size(int xl = -1);
int frog_dragon_scale_ac(int xl = -1);
frog_dragon_aspect_type frog_dragon_aspect();
void set_frog_dragon_aspect(frog_dragon_aspect_type aspect);
const char *frog_dragon_aspect_name(frog_dragon_aspect_type aspect);
skill_type frog_dragon_aspect_skill(frog_dragon_aspect_type aspect);

// PR-3 FrogCrawl branch atlas & Anti-YASD metadata helpers.
bool frog_is_frog_branch(branch_type br);
int frog_branch_min_xl(branch_type br);
const char *frog_branch_reward_hint(branch_type br);
string frog_branch_entry_warning(branch_type br);

// v0.2 Wave 3 Post-Zot Chaos Gate & Serpent Slayer prestige crown.
bool frog_can_enter_throne_of_chaos();
bool frog_is_serpent_slayer();
void frog_mark_serpent_slayer();

// v0.3 Structured WebTiles combat juice & procedural SFX emitter.
void frog_emit_web_fx(const char *kind, const coord_def &pos,
                      int val = 0, const char *detail = nullptr);

// v1.4 In-game "What's New in FrogCrawl" overview scroller.
void show_frogcrawl_guide();
