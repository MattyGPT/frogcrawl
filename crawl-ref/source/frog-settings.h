/**
 * @file
 * @brief FrogCrawl pre-game & live mid-game Settings & Modifiers system.
 **/

#pragma once

#include <string>

#include "frogcrawl.h"
#include "newgame-def.h"

using std::string;

enum frog_mod_tier_type
{
    FROG_TIER_STANDARD    = 0, // Pure ladder-legal standard rules
    FROG_TIER_CHALLENGE   = 1, // Harder than standard; ladder-legal + tagged
    FROG_TIER_OVERPOWERED = 2, // Easier / expanded slots / power mods; unscored
    FROG_TIER_SANDBOX     = 3, // Explore / Wizard mode; unscored
};

enum frog_offhand_delay_mode
{
    FROG_OFFHAND_STANDARD = 0,
    FROG_OFFHAND_HALF     = 1,
    FROG_OFFHAND_ZERO     = 2,
    NUM_FROG_OFFHAND_MODES,
};

enum frog_loot_quality_mode
{
    FROG_LOOT_STANDARD = 0,
    FROG_LOOT_GENEROUS = 1,
    FROG_LOOT_BONANZA  = 2,
    NUM_FROG_LOOT_MODES,
};

enum frog_id_mode_type
{
    FROG_ID_STANDARD = 0, // DCSS 0.35 default: gear/wands auto-ID, consumables manual
    FROG_ID_AUTO_ALL = 1, // Auto-identify everything (incl. potions & scrolls)
    FROG_ID_CLASSIC  = 2, // Classic roguelike: all gear & consumables need use-ID or ID scroll
    NUM_FROG_ID_MODES,
};

// Player props keys (stored in you.props; TAG_MAJOR_VERSION stays 34).
#define FROG_ZOT_RUNES_KEY      "frog_zot_runes"
#define FROG_START_GOLD_KEY     "frog_start_gold"
#define FROG_ATHEIST_VOW_KEY    "frog_atheist_vow"
#define FROG_IRONMAN_BIRTH_KEY  "frog_ironman_birth"
#define FROG_EXTRA_RINGS_KEY    "frog_extra_rings"
#define FROG_EXTRA_AMULETS_KEY  "frog_extra_amulets"
#define FROG_ALL_DUAL_WIELD_KEY "frog_all_dual_wield"
#define FROG_OFFHAND_DELAY_KEY  "frog_offhand_delay"
#define FROG_XP_MULT_KEY        "frog_xp_mult"
#define FROG_MON_HP_MULT_KEY    "frog_mon_hp_mult"
#define FROG_MON_DMG_MULT_KEY   "frog_mon_dmg_mult"
#define FROG_PLAYER_DMG_KEY     "frog_player_dmg_mult"
#define FROG_REGEN_MULT_KEY     "frog_regen_mult"
#define FROG_LOOT_QUALITY_KEY   "frog_loot_quality"
#define FROG_PIETY_MULT_KEY     "frog_piety_mult"
#define FROG_GOLD_MULT_KEY      "frog_gold_mult"
#define FROG_NO_MALMUT_KEY      "frog_no_malmut"
#define FROG_NO_DOOM_KEY        "frog_no_doom"
#define FROG_SHOW_EQUIP_DIFF_KEY "frog_show_equip_diff"
#define FROG_BRANCH_WARN_KEY     "frog_branch_warnings"
#define FROG_NO_PORTAL_TIMERS_KEY "frog_no_portal_timers"
#define FROG_ID_MODE_KEY          "frog_id_mode"
#define FROG_MOD_TIER_KEY       "frog_mod_tier"
#define FROG_MOD_HISTORY_KEY    "frog_mod_history"

// Hard safety caps on dynamic equipment slot expansion (well within inventory &
// byte-serialization bounds).
constexpr int FROG_MAX_EXTRA_RINGS    = 6;
constexpr int FROG_TOTAL_RINGS_CAP    = 12;
constexpr int FROG_MAX_EXTRA_AMULETS  = 2;
constexpr int FROG_TOTAL_AMULETS_CAP  = 4;

// Initialization at character birth (copies Options -> you.props & latches tier).
void frog_init_run_settings(const newgame_def &ng);

// Reset all pre-game Options (and live you.props if in-game) to Standard.
// Returns an empty string if everything reset cleanly, or a human-readable
// summary of any equipment-slot reductions blocked by currently worn gear.
string frog_reset_settings_to_standard(bool in_game);

// --- Birth-locked accessors ---
int  frog_zot_runes_required();
void set_frog_zot_runes_required(int runes);

int  frog_starting_gold_bonus();
void set_frog_starting_gold_bonus(int gold);

bool frog_atheist_vow();
void set_frog_atheist_vow(bool enabled);

bool frog_ironman_birth();
void set_frog_ironman_birth(bool enabled);

// --- Live mid-game accessors (safe pre-game & mid-game) ---
int  frog_extra_ring_slots();
bool frog_can_set_extra_rings(int new_extra, string *reason = nullptr);
bool set_frog_extra_ring_slots(int new_extra, string *reason = nullptr);

int  frog_extra_amulet_slots();
bool frog_can_set_extra_amulets(int new_extra, string *reason = nullptr);
bool set_frog_extra_amulet_slots(int new_extra, string *reason = nullptr);

bool frog_universal_dual_wield();
bool frog_can_set_universal_dual_wield(bool enabled, string *reason = nullptr);
bool set_frog_universal_dual_wield(bool enabled, string *reason = nullptr);

frog_offhand_delay_mode frog_offhand_delay_setting();
void set_frog_offhand_delay_setting(frog_offhand_delay_mode mode);

int  frog_xp_mult_pct();
void set_frog_xp_mult_pct(int pct);

int  frog_mon_hp_mult_pct();
void set_frog_mon_hp_mult_pct(int pct);

int  frog_mon_dmg_mult_pct();
void set_frog_mon_dmg_mult_pct(int pct);

int  frog_player_dmg_mult_pct();
void set_frog_player_dmg_mult_pct(int pct);

int  frog_regen_mult_pct();
void set_frog_regen_mult_pct(int pct);

frog_loot_quality_mode frog_loot_quality();
void set_frog_loot_quality(frog_loot_quality_mode mode);

int  frog_piety_mult_pct();
void set_frog_piety_mult_pct(int pct);

int  frog_gold_mult_pct();
void set_frog_gold_mult_pct(int pct);

bool frog_no_malmutate();
void set_frog_no_malmutate(bool enabled);

bool frog_no_doom();
void set_frog_no_doom(bool enabled);

// --- QoL toggles (always Scored / High-Score eligible) ---
bool frog_show_equip_diff();
void set_frog_show_equip_diff(bool enabled);

bool frog_branch_warnings_enabled();
void set_frog_branch_warnings_enabled(bool enabled);

bool frog_no_portal_timers();
void set_frog_no_portal_timers(bool enabled);

// --- Item Identification mode (Standard / Auto-ID All / Classic Manual ID) ---
frog_id_mode_type str_to_frog_id_mode(const string &str);
string            frog_id_mode_name(frog_id_mode_type mode);
frog_id_mode_type frog_id_mode();
void              set_frog_id_mode(frog_id_mode_type mode);
void              frog_auto_identify_all_known();

// --- Sticky taint & ladder legality helpers ---
frog_mod_tier_type frog_compute_current_tier(bool in_game);
frog_mod_tier_type frog_mod_tier();
void               frog_update_mod_taint();
bool               frog_run_is_unscored();
string             frog_mod_history();
string             frog_mod_summary_badge(bool in_game);
string             frog_tier_name(frog_mod_tier_type tier);
string             frog_tier_description(frog_mod_tier_type tier, bool in_game = false);

// Sandbox availability query (false under DGAMELAUNCH public WebTiles).
bool frog_wizard_setting_allowed();
bool frog_activate_wizard_from_settings(string *reason = nullptr);

// Native cross-frontend (Console / SDL2 / WebTiles) 5-tab Settings menu.
void show_frogcrawl_settings_menu(bool in_game);
