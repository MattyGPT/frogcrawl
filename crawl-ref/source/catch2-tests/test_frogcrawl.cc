#include "catch_amalgamated.hpp"

#include "AppHdr.h"

#include "branch.h"
#include "frogcrawl.h"
#include "ng-init-branches.h"
#include "options.h"
#include "player.h"
#include "skills.h"
#include "store.h"
#include "tag-version.h"
#include "tags.h"
#include "zot.h"

#include "test_player_fixture.h"

TEST_CASE("FrogCrawl condensed vanilla spine depths and attachments",
          "[single-file]")
{
    REQUIRE(TAG_MAJOR_VERSION == 34);

    REQUIRE(branches[BRANCH_DUNGEON].numlevels == 12);
    REQUIRE(branches[BRANCH_LAIR].numlevels == 4);
    REQUIRE(branches[BRANCH_VAULTS].numlevels == 4);
    REQUIRE(branches[BRANCH_DEPTHS].numlevels == 4);

    REQUIRE(branches[BRANCH_LAIR].mindepth == 7);
    REQUIRE(branches[BRANCH_LAIR].maxdepth == 9);
    REQUIRE(branches[BRANCH_ORC].mindepth == 8);
    REQUIRE(branches[BRANCH_ORC].maxdepth == 10);
    REQUIRE(branches[BRANCH_SLIME].mindepth == 3);
    REQUIRE(branches[BRANCH_SLIME].maxdepth == 4);
    REQUIRE(branches[BRANCH_VAULTS].mindepth == 11);
    REQUIRE(branches[BRANCH_VAULTS].maxdepth == 12);
    REQUIRE(branches[BRANCH_DEPTHS].mindepth == 12);
    REQUIRE(branches[BRANCH_DEPTHS].maxdepth == 12);

    // Every generated branch entry must fit within its parent branch depth.
    for (int i = 0; i < 50; ++i)
    {
        auto entries = create_brentry();
        for (branch_iterator it; it; ++it)
        {
            const level_id &entry = entries[it->id];
            if (!entry.is_valid())
                continue;
            REQUIRE(entry.depth >= 1);
            REQUIRE(entry.depth <= branches[entry.branch].numlevels);
        }
    }
}

TEST_CASE("FrogCrawl 10 personalities catalog and parsing", "[single-file]")
{
    const auto all = all_frog_personalities();
    REQUIRE(all.size() == 10);
    REQUIRE(NUM_FROG_PERSONALITIES == 10);

    for (frog_personality_type p : all)
    {
        const auto &def = get_frog_personality_def(p);
        REQUIRE(def.id == p);
        REQUIRE(str_to_frog_personality(def.name) == p);
        REQUIRE(str_to_frog_personality(def.abbrev) == p);
        REQUIRE(string(def.tag).size() > 0);
        REQUIRE(string(def.summary).size() > 0);
    }

    REQUIRE(str_to_frog_personality("random") == PERS_RANDOM);
    REQUIRE(str_to_frog_personality("*") == PERS_RANDOM);
    REQUIRE(str_to_frog_personality("nonexistent") == PERS_UNKNOWN);

    // Ordinary has zero modifiers everywhere.
    const auto &ord = get_frog_personality_def(PERS_ORDINARY);
    REQUIRE(ord.str_mod == 0);
    REQUIRE(ord.int_mod == 0);
    REQUIRE(ord.dex_mod == 0);
    REQUIRE(ord.hp_pct == 0);
    REQUIRE(ord.mp_pct == 0);
    for (int s = SK_FIRST_SKILL; s < NUM_SKILLS; ++s)
        REQUIRE(frog_personality_skill_apt(PERS_ORDINARY, static_cast<skill_type>(s)) == 0);

    // Spot-check key personality aptitude deltas.
    REQUIRE(frog_personality_skill_apt(PERS_MIGHTY, SK_FIGHTING) == 1);
    REQUIRE(frog_personality_skill_apt(PERS_MIGHTY, SK_SPELLCASTING) == -2);
    REQUIRE(frog_personality_skill_apt(PERS_SHREWD, SK_EVOCATIONS) == 2);
    REQUIRE(frog_personality_skill_apt(PERS_SHREWD, SK_SPELLCASTING) == 2);
    REQUIRE(frog_personality_skill_apt(PERS_SNEAKY, SK_STEALTH) == 3);
    REQUIRE(frog_personality_skill_apt(PERS_PIOUS, SK_INVOCATIONS) == 3);
    REQUIRE(frog_personality_skill_apt(PERS_LUCKY, SK_DODGING) == 1);
    REQUIRE(frog_personality_skill_apt(PERS_FRAGILE, SK_CONJURATIONS) == 2);
    REQUIRE(frog_personality_skill_apt(PERS_FRAGILE, SK_DODGING) == 2);
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl personality gameplay modifiers", "[single-file]")
{
    you.species = SP_HUMAN;
    you.experience_level = 6;

    set_frog_personality(PERS_ORDINARY);
    const int base_hp = get_real_hp(false, false);
    const int base_mv = player_movement_speed(false, false, 100);
    const int base_ac = you.armour_class_scaled(100);
    const int base_will = player_willpower(false, false);
    const int base_regen = player_regen();
    const int base_stealth_apt = species_apt(SK_STEALTH, SP_HUMAN);

    // Mighty: +10% HP
    set_frog_personality(PERS_MIGHTY);
    REQUIRE(get_real_hp(false, false) > base_hp);

    // Fragile: -25% HP and +10% XP scale
    set_frog_personality(PERS_FRAGILE);
    REQUIRE(get_real_hp(false, false) < base_hp);
    REQUIRE(frog_xp_scale_pct() == 110);

    // Hasty: 0.9x move speed, -1 Will pip early (XL < 12)
    set_frog_personality(PERS_HASTY);
    REQUIRE(player_movement_speed(false, false, 100) < base_mv);
    REQUIRE(player_willpower(false, false) <= base_will);

    // Patient: 1.1x move speed, +2 AC, +1 Will pip, +20% HP regen
    set_frog_personality(PERS_PATIENT);
    REQUIRE(player_movement_speed(false, false, 100) > base_mv);
    REQUIRE(you.armour_class_scaled(100) == base_ac + 200);
    REQUIRE(player_willpower(false, false) == base_will + WL_PIP);
    REQUIRE(player_regen() >= base_regen);

    // Sneaky: +3 Stealth aptitude
    set_frog_personality(PERS_SNEAKY);
    REQUIRE(species_apt(SK_STEALTH, SP_HUMAN) == base_stealth_apt + 3);

    // Pious: cannot Altar Smash
    set_frog_personality(PERS_PIOUS);
    REQUIRE_FALSE(frog_can_smash_altar());
    set_frog_personality(PERS_ORDINARY);
    REQUIRE(frog_can_smash_altar());

    // Lucky: +15% loot bonus, never makes UNUSABLE_SKILL usable (e.g. Felid Armour)
    set_frog_personality(PERS_LUCKY);
    REQUIRE(frog_lucky_loot_bonus() == 15);
    you.species = SP_FELID;
    REQUIRE(species_apt(SK_ARMOUR, SP_FELID) == UNUSABLE_SKILL);
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl world presets, birth toggles, Zot clock, and props roundtrip",
                 "[single-file]")
{
    REQUIRE(str_to_frog_world_preset("curated") == FROG_WORLD_CURATED);
    REQUIRE(str_to_frog_world_preset("frog_forward") == FROG_WORLD_FROG_FORWARD);
    REQUIRE(str_to_frog_world_preset("grand_atlas") == FROG_WORLD_GRAND_ATLAS);

    REQUIRE(str_to_frog_zot_clock("standard") == FROG_ZOT_STANDARD);
    REQUIRE(str_to_frog_zot_clock("relaxed") == FROG_ZOT_RELAXED);
    REQUIRE(str_to_frog_zot_clock("off") == FROG_ZOT_OFF);

    REQUIRE(str_to_frog_flavor_mode("curated") == FROG_FLAVOR_CURATED);
    REQUIRE(str_to_frog_flavor_mode("parody") == FROG_FLAVOR_PARODY);

    // AoO toggle
    set_frog_aoo_enabled(false);
    REQUIRE_FALSE(frog_aoo_enabled());
    set_frog_aoo_enabled(true);
    REQUIRE(frog_aoo_enabled());

    // Zot clock modes
    you.where_are_you = BRANCH_DUNGEON;
    set_frog_personality(PERS_ORDINARY);
    set_frog_zot_clock(FROG_ZOT_STANDARD);
    REQUIRE(zot_clock_active());
    set_turns_until_zot(1000);
    const int std_turns = turns_until_zot_in(BRANCH_DUNGEON);

    set_frog_zot_clock(FROG_ZOT_RELAXED);
    REQUIRE(zot_clock_active());
    REQUIRE(turns_until_zot_in(BRANCH_DUNGEON) == std_turns * 2);

    set_frog_zot_clock(FROG_ZOT_OFF);
    REQUIRE_FALSE(zot_clock_active());

    // Coffee-break XP + condensed sub-branch depths
    set_frog_coffee_break(true);
    REQUIRE(frog_xp_scale_pct() == 150);
    create_brentry();
    REQUIRE(brdepth[BRANCH_SWAMP] == 2);
    REQUIRE(brdepth[BRANCH_ELF] == 2);
    REQUIRE(brdepth[BRANCH_ZOT] == 3);
    set_frog_coffee_break(false);
    create_brentry();
    REQUIRE(brdepth[BRANCH_SWAMP] == 4);
    REQUIRE(brdepth[BRANCH_ZOT] == 5);

    // Morgue settings summary line includes active badges
    set_frog_personality(PERS_FRAGILE);
    set_frog_world_preset(FROG_WORLD_GRAND_ATLAS);
    set_frog_coffee_break(true);
    const string line = frog_morgue_settings_line();
    REQUIRE(line.find("Personality=Fragile") != string::npos);
    REQUIRE(line.find("World=Grand Atlas") != string::npos);
    REQUIRE(line.find("[Fragile]") != string::npos);
    REQUIRE(line.find("[Grand Atlas]") != string::npos);
    REQUIRE(line.find("[Coffee-Break]") != string::npos);

    // Verify CrawlHashTable (you.props) binary save round-trip preserves all keys.
    vector<unsigned char> buf;
    auto w = writer(&buf);
    you.props.write(w);

    auto r = reader(buf);
    r.setMinorVersion(TAG_MINOR_VERSION);
    CrawlHashTable loaded;
    loaded.read(r);
    REQUIRE(loaded[FROG_PERSONALITY_KEY].get_int() == PERS_FRAGILE);
    REQUIRE(loaded[FROG_WORLD_PRESET_KEY].get_int() == FROG_WORLD_GRAND_ATLAS);
    REQUIRE(loaded[FROG_AOO_MODE_KEY].get_bool() == true);
    REQUIRE(loaded[FROG_ZOT_CLOCK_KEY].get_int() == FROG_ZOT_OFF);
    REQUIRE(loaded[FROG_COFFEE_BREAK_KEY].get_bool() == true);
}
