#include "catch_amalgamated.hpp"

#include "AppHdr.h"

#include "act-iter.h"
#include "art-enum.h"
#include "artefact.h"
#include "branch.h"
#include "dungeon.h"
#include "env.h"
#include "feature.h"
#include "frog-equip-diff.h"
#include "frog-settings.h"
#include "frog-systems.h"
#include "frogcrawl.h"
#include "god-companions.h"
#include "god-prayer.h"
#include "hiscores.h"
#include "item-name.h"
#include "item-prop.h"
#include "items.h"
#include "jobs.h"
#include "los.h"
#include "mgen-data.h"
#include "mon-death.h"
#include "mon-pick.h"
#include "mon-place.h"
#include "mon-util.h"
#include "monster.h"
#include "ng-init-branches.h"
#include "options.h"
#include "orb.h"
#include "player.h"
#include "player-equip.h"
#include "religion.h"
#include "skills.h"
#include "species.h"
#include "spl-util.h"
#include "state.h"
#include "store.h"
#include "tag-version.h"
#include "tags.h"
#include "terrain.h"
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

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl PR-2 dual-wielding, retaliation cap, and altar smashing",
                 "[single-file]")
{
    you.species = SP_HUMAN;
    REQUIRE(frog_can_dual_wield());

    item_def w1, w2;
    w1.base_type = OBJ_WEAPONS;
    w1.sub_type = WPN_SHORT_SWORD;
    w2.base_type = OBJ_WEAPONS;
    w2.sub_type = WPN_DAGGER;

    // Non-Coglin dual-wield penalty scales down with skill (7 -> 2).
    you.skills[SK_SHORT_BLADES] = 0;
    you.skill_points[SK_SHORT_BLADES] = 0;
    const int low_pen = frog_dual_wield_delay_penalty(&w1, &w2);
    REQUIRE(low_pen == 7);
    you.skills[SK_SHORT_BLADES] = 20;
    you.skill_points[SK_SHORT_BLADES] =
        skill_exp_needed(20, SK_SHORT_BLADES, SP_HUMAN);
    const int high_pen = frog_dual_wield_delay_penalty(&w1, &w2);
    REQUIRE(high_pen == 2);

    // Coglin mutation keeps 0 dual-wield penalty.
    you.mutation[MUT_WIELD_OFFHAND] = 1;
    REQUIRE(frog_dual_wield_delay_penalty(&w1, &w2) == 0);
    you.mutation[MUT_WIELD_OFFHAND] = 0;

    // Once-per-turn retaliation cap.
    you.num_turns = 42;
    frog_reset_retaliation_cap();
    REQUIRE(frog_retaliation_allowed());
    REQUIRE_FALSE(frog_retaliation_allowed());
    you.num_turns = 43;
    REQUIRE(frog_retaliation_allowed());

    // Kimchi Altar Smashing: scaling up to +7 total stats and +1 Will, forfeited on worship.
    you.religion = GOD_NO_GOD;
    set_frog_personality(PERS_ORDINARY);
    you.props[FROG_ALTARS_SMASHED_KEY] = 12;
    REQUIRE(frog_altars_smashed() == 12);
    REQUIRE(frog_altar_smash_stat_bonus(STAT_STR)
            + frog_altar_smash_stat_bonus(STAT_INT)
            + frog_altar_smash_stat_bonus(STAT_DEX) == 7);
    REQUIRE(frog_altar_smash_will_bonus() == WL_PIP);

    frog_forfeit_altar_smash_bonuses();
    REQUIRE(frog_altars_smashed() == 0);
    REQUIRE(frog_altar_smash_stat_bonus(STAT_STR) == 0);
    REQUIRE(frog_altar_smash_will_bonus() == 0);
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl PR-2 Pakellas, branded staves, ranged, curses, shred, bridges",
                 "[single-file]")
{
    // Zero-decay Pakellas enabled & active.
    REQUIRE_FALSE(is_unavailable_god(GOD_PAKELLAS));
    you.religion = GOD_PAKELLAS;
    you.raw_piety = piety_breakpoint(1);
    you.max_magic_points = 20;
    you.magic_points = 10;
    REQUIRE(player_mp_regen() == 0);
    frog_pakellas_on_kill(10);
    REQUIRE(you.magic_points > 10);
    REQUIRE(frog_pakellas_evoke_power_mult() == 125);
    REQUIRE(frog_pakellas_device_surge());
    REQUIRE(frog_pakellas_evoke_power_mult() == 150);
    REQUIRE(frog_pakellas_consume_surge());
    REQUIRE(frog_pakellas_evoke_power_mult() == 125);

    you.inv[0].clear();
    you.inv[0].base_type = OBJ_WANDS;
    you.inv[0].sub_type = WAND_FLAME;
    you.inv[0].quantity = 1;
    you.inv[0].charges = 4;
    REQUIRE(frog_pakellas_supercharge());
    REQUIRE(you.inv[0].charges == 7);

    // 6 Branded Caster Staves.
    for (int b = FROG_STAFF_WARPED; b < NUM_FROG_STAFF_BRANDS; ++b)
    {
        const auto brand = static_cast<frog_staff_brand_type>(b);
        REQUIRE(frog_staff_brand_name(brand).size() > 0);
    }
    item_def &staff = you.inv[1];
    staff.clear();
    staff.base_type = OBJ_STAVES;
    staff.sub_type = STAFF_FIRE;
    staff.quantity = 1;
    staff.pos = ITEM_IN_INVENTORY;
    staff.link = 1;
    frog_set_staff_brand(staff, FROG_STAFF_SCOPED);
    REQUIRE(frog_get_staff_brand(staff) == FROG_STAFF_SCOPED);
    you.equipment.add(staff, SLOT_WEAPON);
    REQUIRE(frog_player_has_staff_brand(FROG_STAFF_SCOPED));

    frog_set_staff_brand(staff, FROG_STAFF_SHIELDED);
    REQUIRE(frog_shielded_staff_sh() >= 6);

    init_spell_descs();
    frog_set_staff_brand(staff, FROG_STAFF_ENERGETIC);
    const int base_l5 = spell_mana(SPELL_FIREBALL, false);
    REQUIRE(spell_mana(SPELL_FIREBALL, true) == max(1, base_l5 - 1));

    frog_set_staff_brand(staff, FROG_STAFF_WARPED);
    REQUIRE(spell_mana(SPELL_FIREBALL, true) == base_l5 + 1);

    // Ranged Sweet-Spot & Piercing Crossbows.
    REQUIRE(frog_ranged_sweet_spot_mult(1) == 85);
    REQUIRE(frog_ranged_sweet_spot_mult(2) == 100);
    REQUIRE(frog_ranged_sweet_spot_mult(3) == 115);
    REQUIRE(frog_ranged_sweet_spot_mult(5) == 115);
    REQUIRE(frog_ranged_sweet_spot_mult(6) == 100);

    item_def xbow;
    xbow.base_type = OBJ_WEAPONS;
    xbow.sub_type = WPN_ARBALEST;
    REQUIRE(frog_is_piercing_crossbow(&xbow));

    // Trade-Off Curses.
    frog_set_tradeoff_curse(staff, FROG_CURSE_BLOODLUST);
    REQUIRE(frog_get_tradeoff_curse(staff) == FROG_CURSE_BLOODLUST);
    REQUIRE(frog_player_has_tradeoff_curse(FROG_CURSE_BLOODLUST));
    REQUIRE(you.slaying(false, false) >= 6);
    frog_set_tradeoff_curse(staff, FROG_CURSE_NONE);

    // Elemental Immunity Shredding.
    monster mon;
    mon.type = MONS_FIRE_ELEMENTAL;
    REQUIRE(frog_shredded_res(mon, 3) == 3);
    frog_apply_immunity_shred(mon, 1);
    REQUIRE(frog_immunity_shred_stacks(mon) == 1);
    REQUIRE(frog_shredded_res(mon, 3) == 2);
    frog_apply_immunity_shred(mon, 5);
    REQUIRE(frog_immunity_shred_stacks(mon) == 3);
    REQUIRE(frog_shredded_res(mon, 3) == 1);

    // Wind-Up & Slot-Suppression primitives.
    frog_start_windup(mon, coord_def(10, 10));
    REQUIRE(frog_is_winding_up(mon));
    REQUIRE(frog_windup_target(mon) == coord_def(10, 10));
    frog_clear_windup(mon);
    REQUIRE_FALSE(frog_is_winding_up(mon));

    frog_suppress_jewellery(8);
    REQUIRE(frog_jewellery_suppressed_turns() == 8);
    frog_tick_jewellery_suppression();
    REQUIRE(frog_jewellery_suppressed_turns() == 7);
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl PR-2 Multi-Piece Artifact Sets, Bunker Shield, Bridges & Reforge",
                 "[single-file]")
{
    you.species = SP_HUMAN;
    you.religion = GOD_NO_GOD;
    set_frog_personality(PERS_ORDINARY);

    // Equip 3pc Golem Mech-Panoply and verify 2pc & 3pc bonuses.
    const int base_ac = you.armour_class_scaled(100);
    item_def &helm = you.inv[2];
    helm.clear();
    make_item_unrandart(helm, UNRAND_GOLEM_HELM);
    helm.pos = ITEM_IN_INVENTORY;
    helm.link = 2;
    item_def &plate = you.inv[3];
    plate.clear();
    make_item_unrandart(plate, UNRAND_GOLEM_PLATE);
    plate.pos = ITEM_IN_INVENTORY;
    plate.link = 3;
    item_def &gloves = you.inv[4];
    gloves.clear();
    make_item_unrandart(gloves, UNRAND_GOLEM_GAUNTLETS);
    gloves.pos = ITEM_IN_INVENTORY;
    gloves.link = 4;

    REQUIRE(frog_item_artifact_set(helm) == FROG_SET_GOLEM);
    you.equipment.add(helm, SLOT_HELMET);
    you.equipment.add(plate, SLOT_BODY_ARMOUR);
    REQUIRE(frog_set_equipped_count(FROG_SET_GOLEM) == 2);
    REQUIRE(frog_set_ac_bonus() == 4);
    REQUIRE(frog_set_rf_bonus() == 1);
    REQUIRE(frog_set_rcorr());
    REQUIRE_FALSE(frog_set_clarity());
    REQUIRE(frog_bunker_cooldown_turns() == 15);

    you.equipment.add(gloves, SLOT_GLOVES);
    REQUIRE(frog_set_equipped_count(FROG_SET_GOLEM) == 3);
    REQUIRE(frog_set_ac_bonus() == 8);
    REQUIRE(frog_set_hp_bonus() == 20);
    REQUIRE(frog_set_clarity());
    REQUIRE(frog_bunker_cooldown_turns() == 7);
    REQUIRE(you.armour_class_scaled(100) > base_ac);

    // Reforge Anvil: gold deduction, +2 enchant, single-reforge guard.
    you.gold = 1000;
    item_def sword;
    sword.base_type = OBJ_WEAPONS;
    sword.sub_type = WPN_LONG_SWORD;
    sword.quantity = 1;
    sword.plus = 2;
    sword.brand = SPWPN_NORMAL;
    REQUIRE(frog_reforge_item(sword, 500, SPWPN_FLAMING));
    REQUIRE(you.gold == 500);
    REQUIRE(sword.plus == 4);
    REQUIRE(sword.brand == SPWPN_FLAMING);
    REQUIRE_FALSE(frog_reforge_item(sword, 500, SPWPN_FREEZING));
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl PR-3 five new species and two new backgrounds",
                 "[single-file]")
{
    init_spell_descs();

    // All 5 species registered with valid names and short names.
    REQUIRE(species::name(SP_HYDRA) == "Hydra");
    REQUIRE(species::name(SP_GOBLIN) == "Goblin");
    REQUIRE(species::name(SP_FAIRY) == "Fairy");
    REQUIRE(species::name(SP_BEHOLDER) == "Beholder");
    REQUIRE(species::name(SP_FROG_DRAGON) == "Dragon");

    // Both new backgrounds registered.
    REQUIRE(string(get_job_name(JOB_MIRROR_MASTER)) == "Mirror-Master");
    REQUIRE(string(get_job_name(JOB_NOBLE)) == "Noble");

    // Hydra: 4 -> 10 heads, 1 -> 2 -> 3 amulet slots, cloak allowed.
    you.species = SP_HYDRA;
    you.experience_level = 1;
    REQUIRE(frog_hydra_head_count() == 4);
    REQUIRE(frog_hydra_amulet_slots() == 1);
    REQUIRE(get_player_equip_slot_count(SLOT_AMULET) == 1);
    REQUIRE(get_player_equip_slot_count(SLOT_CLOAK) == 1);
    you.experience_level = 9;
    REQUIRE(frog_hydra_amulet_slots() == 2);
    REQUIRE(get_player_equip_slot_count(SLOT_AMULET) == 2);
    you.experience_level = 18;
    REQUIRE(frog_hydra_amulet_slots() == 3);
    REQUIRE(get_player_equip_slot_count(SLOT_AMULET) == 3);
    REQUIRE(frog_hydra_head_count(24) == 10);

    // Fairy: compact HP (5 + xl/3), Gossamer Ward cap (1/2/3), L1-4 -1 MP discount.
    you.species = SP_FAIRY;
    you.experience_level = 1;
    REQUIRE(get_real_hp(false, false) == 5);
    you.experience_level = 15;
    REQUIRE(get_real_hp(false, false) == 10);
    REQUIRE(frog_fairy_gossamer_cap(10) == 1);
    REQUIRE(frog_fairy_gossamer_cap(25) == 1);
    REQUIRE(frog_fairy_gossamer_cap(40) == 2);
    REQUIRE(frog_fairy_gossamer_cap(55) == 2);
    REQUIRE(frog_fairy_gossamer_cap(90) == 3);
    REQUIRE(spell_mana(SPELL_SEARING_RAY, true) == 1);
    REQUIRE(spell_mana(SPELL_FULMINANT_PRISM, true) == 3);
    REQUIRE(spell_mana(SPELL_FIREBALL, true) == 5);

    // Beholder: 6 rings + 1 amulet.
    you.species = SP_BEHOLDER;
    REQUIRE(get_player_equip_slot_count(SLOT_RING) == 6);
    REQUIRE(get_player_equip_slot_count(SLOT_AMULET) == 1);

    // Dragon: dynamic size scaling, +1 scale AC per 2 XL, XL 7 barding gate,
    // and XL 5 Aspect Evolution +3 aptitude.
    you.species = SP_FROG_DRAGON;
    you.experience_level = 1;
    REQUIRE(you.body_size(PSIZE_BODY, true) == SIZE_SMALL);
    REQUIRE(get_player_equip_slot_count(SLOT_BARDING) == 0);
    you.experience_level = 7;
    REQUIRE(you.body_size(PSIZE_BODY, true) == SIZE_MEDIUM);
    REQUIRE(get_player_equip_slot_count(SLOT_BARDING) == 1);
    REQUIRE(you.racial_ac(false) == 300);
    you.experience_level = 15;
    REQUIRE(you.body_size(PSIZE_BODY, true) == SIZE_LARGE);
    you.experience_level = 22;
    REQUIRE(you.body_size(PSIZE_BODY, true) == SIZE_GIANT);
    REQUIRE(you.racial_ac(false) == 1100);

    set_frog_dragon_aspect(FROG_DRAGON_NONE);
    const int base_fire_apt = species_apt(SK_FIRE_MAGIC, SP_FROG_DRAGON);
    set_frog_dragon_aspect(FROG_DRAGON_FIRE);
    REQUIRE(species_apt(SK_FIRE_MAGIC, SP_FROG_DRAGON) == base_fire_apt + 3);
    set_frog_dragon_aspect(FROG_DRAGON_NONE);
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl PR-3 three branches, runes, world presets, bosses, and warnings",
                 "[single-file]")
{
    // Branch definitions & depths.
    REQUIRE(branches[BRANCH_CAMELOT].parent_branch == BRANCH_DUNGEON);
    REQUIRE(branches[BRANCH_CAMELOT].numlevels == 3);
    REQUIRE(branches[BRANCH_CAMELOT].mindepth == 10);
    REQUIRE(branches[BRANCH_CAMELOT].maxdepth == 12);
    REQUIRE(branches[BRANCH_CAMELOT].entry_stairs == DNGN_ENTER_CAMELOT);

    REQUIRE(branches[BRANCH_WITCH_WOOD].parent_branch == BRANCH_LAIR);
    REQUIRE(branches[BRANCH_WITCH_WOOD].numlevels == 4);
    REQUIRE(branches[BRANCH_WITCH_WOOD].runes.size() == 1);
    REQUIRE(branches[BRANCH_WITCH_WOOD].runes[0] == RUNE_BRAMBLE);

    REQUIRE(branches[BRANCH_CRYSTAL_CASTLE].parent_branch == BRANCH_DEPTHS);
    REQUIRE(branches[BRANCH_CRYSTAL_CASTLE].numlevels == 3);
    REQUIRE(branches[BRANCH_CRYSTAL_CASTLE].runes.size() == 1);
    REQUIRE(branches[BRANCH_CRYSTAL_CASTLE].runes[0] == RUNE_CRYSTAL);

    // Runes resolve cleanly by name and location.
    REQUIRE(string(rune_type_name(RUNE_BRAMBLE)) == "bramble");
    REQUIRE(string(rune_type_name(RUNE_CRYSTAL)) == "crystal");
    REQUIRE(rune_location(RUNE_BRAMBLE) == BRANCH_WITCH_WOOD);
    REQUIRE(rune_location(RUNE_CRYSTAL) == BRANCH_CRYSTAL_CASTLE);

    // Bosses & Diamond Edge / Arkenstone unrands registered.
    init_monsters();
    init_mon_name_cache();
    REQUIRE(get_monster_by_name("Arthur Pendragon") == MONS_ARTHUR_PENDRAGON);
    REQUIRE(get_monster_by_name("Gertrude") == MONS_GERTRUDE);
    REQUIRE(get_monster_by_name("Shelob") == MONS_SHELOB);
    REQUIRE(get_monster_by_name("The Diamond Dragon") == MONS_DIAMOND_DRAGON);
    REQUIRE(get_monster_by_name("Oberon") == MONS_OBERON);
    REQUIRE(get_monster_by_name("The Serpent of Chaos") == MONS_SERPENT_OF_CHAOS);
    REQUIRE(get_monster_by_name("The Icky Queen") == MONS_ICKY_QUEEN);
    REQUIRE(get_monster_by_name("Grendel") == MONS_GRENDEL);
    REQUIRE(get_monster_by_name("Spulga") == MONS_SPULGA);
    REQUIRE(get_monster_by_name("Utgard-Loke") == MONS_UTGARD_LOKE);
    REQUIRE(get_monster_by_name("Smaug the Golden") == MONS_SMAUG);
    REQUIRE(get_unrand_entry(UNRAND_DIAMOND_EDGE) != nullptr);
    REQUIRE(get_unrand_entry(UNRAND_ARKENSTONE) != nullptr);

    // Wave 1 branches & runes.
    REQUIRE(branches[BRANCH_ICKY_CAVE].numlevels == 2);
    REQUIRE(branches[BRANCH_TIDAL_CAVE].numlevels == 3);
    REQUIRE(branches[BRANCH_TROLL_CAVE].numlevels == 3);
    REQUIRE(branches[BRANCH_SNOW_CASTLE].numlevels == 4);
    REQUIRE(branches[BRANCH_LONELY_MOUNTAIN].numlevels == 4);
    REQUIRE(string(rune_type_name(RUNE_FROST)) == "frost");
    REQUIRE(string(rune_type_name(RUNE_HOARD)) == "hoard");
    REQUIRE(rune_location(RUNE_FROST) == BRANCH_SNOW_CASTLE);
    REQUIRE(rune_location(RUNE_HOARD) == BRANCH_LONELY_MOUNTAIN);

    // World Presets:
    // - Curated Rotation: 1/2 Tier 1, 1/2 Tier 2, 2/4 Vanilla Lair + 1/3 Frog Lair,
    //   Vaults Anti-Magic Cave, and 2/3 Depths Frog (Crystal Castle / Dark Cave / Dragon's Lair)
    set_frog_world_preset(FROG_WORLD_CURATED);
    auto br_curated = create_brentry();
    REQUIRE(br_curated[BRANCH_ANTI_MAGIC_CAVE].is_valid());
    int t1_curated = (br_curated[BRANCH_ICKY_CAVE].is_valid() ? 1 : 0)
                   + (br_curated[BRANCH_TIDAL_CAVE].is_valid() ? 1 : 0);
    int t2_curated = (br_curated[BRANCH_CAMELOT].is_valid() ? 1 : 0)
                   + (br_curated[BRANCH_TROLL_CAVE].is_valid() ? 1 : 0);
    int lair_van_curated = (br_curated[BRANCH_SWAMP].is_valid() ? 1 : 0)
                         + (br_curated[BRANCH_SHOALS].is_valid() ? 1 : 0)
                         + (br_curated[BRANCH_SNAKE].is_valid() ? 1 : 0)
                         + (br_curated[BRANCH_SPIDER].is_valid() ? 1 : 0);
    int lair_frog_curated = (br_curated[BRANCH_WITCH_WOOD].is_valid() ? 1 : 0)
                          + (br_curated[BRANCH_SNOW_CASTLE].is_valid() ? 1 : 0)
                          + (br_curated[BRANCH_LONELY_MOUNTAIN].is_valid() ? 1 : 0);
    int t4_depths_curated = (br_curated[BRANCH_CRYSTAL_CASTLE].is_valid() ? 1 : 0)
                          + (br_curated[BRANCH_DARK_CAVE].is_valid() ? 1 : 0)
                          + (br_curated[BRANCH_DRAGONS_LAIR].is_valid() ? 1 : 0);
    REQUIRE(t1_curated == 1);
    REQUIRE(t2_curated == 1);
    REQUIRE(lair_van_curated == 2);
    REQUIRE(lair_frog_curated == 1);
    REQUIRE(t4_depths_curated == 2);

    // - Frog-Forward: ALL Frog branches active, 1/4 Vanilla Lair
    set_frog_world_preset(FROG_WORLD_FROG_FORWARD);
    auto br_frog = create_brentry();
    REQUIRE(br_frog[BRANCH_ICKY_CAVE].is_valid());
    REQUIRE(br_frog[BRANCH_TIDAL_CAVE].is_valid());
    REQUIRE(br_frog[BRANCH_CAMELOT].is_valid());
    REQUIRE(br_frog[BRANCH_TROLL_CAVE].is_valid());
    REQUIRE(br_frog[BRANCH_WITCH_WOOD].is_valid());
    REQUIRE(br_frog[BRANCH_SNOW_CASTLE].is_valid());
    REQUIRE(br_frog[BRANCH_LONELY_MOUNTAIN].is_valid());
    REQUIRE(br_frog[BRANCH_ANTI_MAGIC_CAVE].is_valid());
    REQUIRE(br_frog[BRANCH_CRYSTAL_CASTLE].is_valid());
    REQUIRE(br_frog[BRANCH_DARK_CAVE].is_valid());
    REQUIRE(br_frog[BRANCH_DRAGONS_LAIR].is_valid());
    int lair_frog = (br_frog[BRANCH_SWAMP].is_valid() ? 1 : 0)
                  + (br_frog[BRANCH_SHOALS].is_valid() ? 1 : 0)
                  + (br_frog[BRANCH_SNAKE].is_valid() ? 1 : 0)
                  + (br_frog[BRANCH_SPIDER].is_valid() ? 1 : 0);
    REQUIRE(lair_frog == 1);

    // - Grand Atlas: ALL Vanilla & ALL Frog branches active simultaneously
    set_frog_world_preset(FROG_WORLD_GRAND_ATLAS);
    auto br_atlas = create_brentry();
    REQUIRE(br_atlas[BRANCH_ICKY_CAVE].is_valid());
    REQUIRE(br_atlas[BRANCH_TIDAL_CAVE].is_valid());
    REQUIRE(br_atlas[BRANCH_CAMELOT].is_valid());
    REQUIRE(br_atlas[BRANCH_TROLL_CAVE].is_valid());
    REQUIRE(br_atlas[BRANCH_WITCH_WOOD].is_valid());
    REQUIRE(br_atlas[BRANCH_SNOW_CASTLE].is_valid());
    REQUIRE(br_atlas[BRANCH_LONELY_MOUNTAIN].is_valid());
    REQUIRE(br_atlas[BRANCH_ANTI_MAGIC_CAVE].is_valid());
    REQUIRE(br_atlas[BRANCH_CRYSTAL_CASTLE].is_valid());
    REQUIRE(br_atlas[BRANCH_DARK_CAVE].is_valid());
    REQUIRE(br_atlas[BRANCH_DRAGONS_LAIR].is_valid());
    int lair_atlas = (br_atlas[BRANCH_SWAMP].is_valid() ? 1 : 0)
                   + (br_atlas[BRANCH_SHOALS].is_valid() ? 1 : 0)
                   + (br_atlas[BRANCH_SNAKE].is_valid() ? 1 : 0)
                   + (br_atlas[BRANCH_SPIDER].is_valid() ? 1 : 0);
    REQUIRE(lair_atlas == 4);

    // Anti-YASD entry warnings fire when under recommended XL and clear when ready.
    you.experience_level = 6;
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_ICKY_CAVE).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_TIDAL_CAVE).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_CAMELOT).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_TROLL_CAVE).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_WITCH_WOOD).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_SNOW_CASTLE).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_LONELY_MOUNTAIN).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_ANTI_MAGIC_CAVE).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_CRYSTAL_CASTLE).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_DARK_CAVE).empty());
    REQUIRE_FALSE(frog_branch_entry_warning(BRANCH_DRAGONS_LAIR).empty());
    you.experience_level = 22;
    REQUIRE(frog_branch_entry_warning(BRANCH_ICKY_CAVE).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_TIDAL_CAVE).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_CAMELOT).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_TROLL_CAVE).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_WITCH_WOOD).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_SNOW_CASTLE).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_LONELY_MOUNTAIN).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_ANTI_MAGIC_CAVE).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_CRYSTAL_CASTLE).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_DARK_CAVE).empty());
    REQUIRE(frog_branch_entry_warning(BRANCH_DRAGONS_LAIR).empty());

    // DNGN_REFORGE_ANVIL recognized by frog_is_reforge_anvil().
    const coord_def pos(25, 25);
    env.grid(pos) = DNGN_REFORGE_ANVIL;
    REQUIRE(frog_is_reforge_anvil(pos));

    // All active connected branches have collision-free G travel hotkeys.
    REQUIRE(branches[BRANCH_CAMELOT].travel_shortcut == 'K');
    REQUIRE(branches[BRANCH_WITCH_WOOD].travel_shortcut == 'F');
    REQUIRE(branches[BRANCH_CRYSTAL_CASTLE].travel_shortcut == 'B');
    REQUIRE(branches[BRANCH_ICKY_CAVE].travel_shortcut == '1');
    REQUIRE(branches[BRANCH_TIDAL_CAVE].travel_shortcut == '2');
    REQUIRE(branches[BRANCH_TROLL_CAVE].travel_shortcut == '3');
    REQUIRE(branches[BRANCH_SNOW_CASTLE].travel_shortcut == '4');
    REQUIRE(branches[BRANCH_LONELY_MOUNTAIN].travel_shortcut == '5');
    REQUIRE(branches[BRANCH_ANTI_MAGIC_CAVE].travel_shortcut == '6');
    REQUIRE(branches[BRANCH_DARK_CAVE].travel_shortcut == '7');
    REQUIRE(branches[BRANCH_DRAGONS_LAIR].travel_shortcut == '8');
    REQUIRE_FALSE(is_connected_branch(BRANCH_FROG_PORTAL));
    set<char> seen_shortcuts;
    for (branch_iterator it; it; ++it)
    {
        if (branch_is_unfinished(it->id) || !is_connected_branch(it->id))
            continue;
        REQUIRE(seen_shortcuts.insert(it->travel_shortcut).second);
    }
}
TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl v0.2 Wave 2 branches, portals, bosses, species & jobs",
                 "[single-file]")
{
    // 1. Wave 2 Tier-4 branches, Wyrm Rune & 9 bosses.
    REQUIRE(branches[BRANCH_ANTI_MAGIC_CAVE].numlevels == 3);
    REQUIRE(branches[BRANCH_DARK_CAVE].numlevels == 3);
    REQUIRE(branches[BRANCH_DRAGONS_LAIR].numlevels == 4);
    REQUIRE(branches[BRANCH_FROG_PORTAL].numlevels == 1);
    REQUIRE(string(rune_type_name(RUNE_WYRM)) == "wyrm");
    REQUIRE(rune_location(RUNE_WYRM) == BRANCH_DRAGONS_LAIR);

    init_monsters();
    init_mon_name_cache();
    REQUIRE(get_monster_by_name("Golem Forgemaster") == MONS_GOLEM_FORGEMASTER);
    REQUIRE(get_monster_by_name("Null the Living Void") == MONS_NULL_LIVING_VOID);
    REQUIRE(get_monster_by_name("Ancalagon the Black") == MONS_ANCALAGON);
    REQUIRE(get_monster_by_name("Mughash the Kobold Lord") == MONS_MUGHASH);
    REQUIRE(get_monster_by_name("Meng Huo") == MONS_MENG_HUO);
    REQUIRE(get_monster_by_name("The Chameleon Lord") == MONS_CHAMELEON_LORD);
    REQUIRE(get_monster_by_name("Thorondor") == MONS_THORONDOR);
    REQUIRE(get_monster_by_name("Khamul the Black Easterling") == MONS_KHAMUL);
    REQUIRE(get_monster_by_name("Godzilla") == MONS_GODZILLA);

    // 2. Anti-Magic Cave doubles spell MP cost; Dark Cave caps LOS to 4 tiles.
    you.where_are_you = BRANCH_DUNGEON;
    const int base_mp = spell_mana(SPELL_MAGIC_DART);
    you.where_are_you = BRANCH_ANTI_MAGIC_CAVE;
    REQUIRE(spell_mana(SPELL_MAGIC_DART) == base_mp * 2);

    you.where_are_you = BRANCH_DARK_CAVE;
    update_vision_range();
    REQUIRE(you.current_vision <= 4);
    you.where_are_you = BRANCH_DUNGEON;
    update_vision_range();

    // 3. Wave 2 species & jobs.
    REQUIRE(species::name(SP_TWO_HEADED_OGRE) == "Two-Headed Ogre");
    REQUIRE(species::name(SP_SILENT_SPECTRE) == "Silent Spectre");
    REQUIRE(string(get_job_name(JOB_FROG_PRIEST)) == "Priest");
    REQUIRE(string(get_job_name(JOB_MAGIC_EATER)) == "Magic-Eater");

    you.species = SP_TWO_HEADED_OGRE;
    REQUIRE(get_player_equip_slot_count(SLOT_AMULET) == 2);

    you.species = SP_SILENT_SPECTRE;
    REQUIRE(you.silence_radius() == 3);
    REQUIRE_FALSE(cannot_read_item_reason().empty());
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl v0.2 Wave 3 extended, pantheons, chaos gate & serpent slayer",
                 "[single-file]")
{
    // 1. All 7 Wave 3 branches & 6 new runes registered under NUM_FEATURES <= 256.
    REQUIRE(NUM_FEATURES <= 256);
    REQUIRE(branches[BRANCH_NUMENOR].numlevels == 3);
    REQUIRE(branches[BRANCH_RLYEH].numlevels == 4);
    REQUIRE(branches[BRANCH_OLYMPUS].numlevels == 3);
    REQUIRE(branches[BRANCH_ASGARD].numlevels == 3);
    REQUIRE(branches[BRANCH_PYRAMIDAL_MOUND].numlevels == 3);
    REQUIRE(branches[BRANCH_MOUNT_MERU].numlevels == 3);
    REQUIRE(branches[BRANCH_THRONE_OF_CHAOS].numlevels == 2);

    REQUIRE(string(rune_type_name(RUNE_SUNKEN)) == "sunken");
    REQUIRE(string(rune_type_name(RUNE_ELDRITCH)) == "eldritch");
    REQUIRE(string(rune_type_name(RUNE_OLYMPIAN)) == "olympian");
    REQUIRE(string(rune_type_name(RUNE_AESIR)) == "aesir");
    REQUIRE(string(rune_type_name(RUNE_PHARAONIC)) == "pharaonic");
    REQUIRE(string(rune_type_name(RUNE_DEVIC)) == "devic");
    REQUIRE(rune_location(RUNE_SUNKEN) == BRANCH_NUMENOR);
    REQUIRE(rune_location(RUNE_ELDRITCH) == BRANCH_RLYEH);
    REQUIRE(rune_location(RUNE_OLYMPIAN) == BRANCH_OLYMPUS);
    REQUIRE(rune_location(RUNE_AESIR) == BRANCH_ASGARD);
    REQUIRE(rune_location(RUNE_PHARAONIC) == BRANCH_PYRAMIDAL_MOUND);
    REQUIRE(rune_location(RUNE_DEVIC) == BRANCH_MOUNT_MERU);

    // 2. All 6 Wave 3 bosses registered.
    init_monsters();
    init_mon_name_cache();
    REQUIRE(get_monster_by_name("Jormungand") == MONS_JORMUNGAND);
    REQUIRE(get_monster_by_name("Great Cthulhu") == MONS_GREAT_CTHULHU);
    REQUIRE(get_monster_by_name("Zeus") == MONS_ZEUS);
    REQUIRE(get_monster_by_name("Odin") == MONS_ODIN);
    REQUIRE(get_monster_by_name("Amun") == MONS_AMUN);
    REQUIRE(get_monster_by_name("Indra") == MONS_INDRA);

    // 3. Pantheon rotation across World Presets (2-of-4 Curated, 4-of-4 Frog-Forward & Grand Atlas).
    set_frog_world_preset(FROG_WORLD_CURATED);
    auto br_cur = create_brentry();
    int pan_cur = (br_cur[BRANCH_OLYMPUS].is_valid() ? 1 : 0)
                + (br_cur[BRANCH_ASGARD].is_valid() ? 1 : 0)
                + (br_cur[BRANCH_PYRAMIDAL_MOUND].is_valid() ? 1 : 0)
                + (br_cur[BRANCH_MOUNT_MERU].is_valid() ? 1 : 0);
    REQUIRE(pan_cur == 2);
    REQUIRE(br_cur[BRANCH_NUMENOR].is_valid());
    REQUIRE(br_cur[BRANCH_RLYEH].is_valid());
    REQUIRE(br_cur[BRANCH_THRONE_OF_CHAOS].is_valid());

    set_frog_world_preset(FROG_WORLD_FROG_FORWARD);
    auto br_ff = create_brentry();
    REQUIRE(br_ff[BRANCH_OLYMPUS].is_valid());
    REQUIRE(br_ff[BRANCH_ASGARD].is_valid());
    REQUIRE(br_ff[BRANCH_PYRAMIDAL_MOUND].is_valid());
    REQUIRE(br_ff[BRANCH_MOUNT_MERU].is_valid());
    REQUIRE(br_ff[BRANCH_NUMENOR].is_valid());
    REQUIRE(br_ff[BRANCH_RLYEH].is_valid());
    REQUIRE(br_ff[BRANCH_THRONE_OF_CHAOS].is_valid());

    // 4. Chaos Gate Orb/5-Rune lock & Serpent Slayer crown.
    you.runes.reset();
    you.chapter = CHAPTER_ORB_HUNTING;
    REQUIRE_FALSE(frog_can_enter_throne_of_chaos());
    you.runes.set(RUNE_BRAMBLE);
    you.runes.set(RUNE_CRYSTAL);
    you.runes.set(RUNE_FROST);
    you.runes.set(RUNE_HOARD);
    REQUIRE_FALSE(frog_can_enter_throne_of_chaos());
    you.runes.set(RUNE_WYRM);
    REQUIRE(frog_can_enter_throne_of_chaos());
    you.runes.reset();
    you.chapter = CHAPTER_ESCAPING;
    REQUIRE(frog_can_enter_throne_of_chaos());
    you.chapter = CHAPTER_ORB_HUNTING;

    REQUIRE_FALSE(frog_is_serpent_slayer());
    frog_mark_serpent_slayer();
    REQUIRE(frog_is_serpent_slayer());
    REQUIRE(frog_morgue_settings_line().find("Serpent Slayer") != string::npos);

    // Persisted scorefile_entry tracks frog_serpent_slayer independently of live you.props.
    you.props.erase(FROG_SERPENT_SLAYER_KEY);
    REQUIRE_FALSE(frog_is_serpent_slayer());

    scorefile_entry se_slayer;
    REQUIRE(se_slayer.parse("v=0.35.0:name=Hero:ktyp=winning:frog_serpent_slayer=1"));
    REQUIRE(se_slayer.death_description(scorefile_entry::DDV_NORMAL)
            .find("Chaos Ascended (Serpent Slayer)") != string::npos);
    scorefile_entry se_copy = se_slayer;
    REQUIRE(se_copy.raw_string().find("frog_serpent_slayer=1") != string::npos);

    frog_mark_serpent_slayer();
    scorefile_entry se_normal;
    REQUIRE(se_normal.parse("v=0.35.0:name=OldWin:ktyp=winning"));
    REQUIRE(se_normal.death_description(scorefile_entry::DDV_NORMAL)
            .find("Chaos Ascended") == string::npos);
    REQUIRE(se_normal.raw_string().find("frog_serpent_slayer") == string::npos);

    // 5. All 7 Wave 3 G travel hotkeys collision-free across ALL connected branches.
    REQUIRE(branches[BRANCH_NUMENOR].travel_shortcut == '9');
    REQUIRE(branches[BRANCH_RLYEH].travel_shortcut == '0');
    REQUIRE(branches[BRANCH_OLYMPUS].travel_shortcut == '=');
    REQUIRE(branches[BRANCH_ASGARD].travel_shortcut == '#');
    REQUIRE(branches[BRANCH_PYRAMIDAL_MOUND].travel_shortcut == '@');
    REQUIRE(branches[BRANCH_MOUNT_MERU].travel_shortcut == '/');
    REQUIRE(branches[BRANCH_THRONE_OF_CHAOS].travel_shortcut == ':');
    set<char> seen_shortcuts;
    for (branch_iterator it; it; ++it)
    {
        if (branch_is_unfinished(it->id) || !is_connected_branch(it->id))
            continue;
        REQUIRE(seen_shortcuts.insert(it->travel_shortcut).second);
    }
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl v0.3 Invariant-Safe Possessor (SP_POSSESSOR)",
                 "[single-file]")
{
    REQUIRE(TAG_MAJOR_VERSION == 34);
    REQUIRE(NUM_FEATURES <= 255);

    you.species = SP_POSSESSOR;
    you.experience_level = 6;
    you.skills[SK_SHAPESHIFTING] = 6;
    you.props.erase(FROG_POSSESS_HOST_KEY);
    you.props.erase(FROG_POSSESS_COOLDOWN_KEY);
    calc_hp(true);
    you.hp = you.hp_max;

    const int base_hp_max = you.hp_max;
    const int base_ac = you.armour_class();
    REQUIRE(frog_possessor_host() == MONS_NO_MONSTER);
    REQUIRE(frog_possessor_ac_bonus() == 0);
    REQUIRE(frog_possessor_hp_bonus() == 0);

    // Possessing an OOD Fire Dragon at XL 6 stays strictly bounded and never
    // mutates you.species.
    REQUIRE(frog_possess_monster_type(MONS_FIRE_DRAGON, true));
    REQUIRE(you.species == SP_POSSESSOR);
    REQUIRE(frog_possessor_host() == MONS_FIRE_DRAGON);
    REQUIRE(frog_possessor_hp_bonus() <= you.experience_level * 5);
    REQUIRE(frog_possessor_ac_bonus() <= 12 + you.experience_level / 3);
    REQUIRE(frog_possessor_hp_bonus() > 0);
    REQUIRE(frog_possessor_ac_bonus() > 0);
    REQUIRE(frog_possessor_uc_bonus() > 0);
    REQUIRE(frog_possessor_res_fire() == 1);
    REQUIRE(you.hp_max > base_hp_max);
    REQUIRE(you.armour_class() > base_ac);

    // Voluntary Leave Body cleanly restores disembodied soul state.
    REQUIRE(frog_leave_possessed_body(true));
    REQUIRE(you.species == SP_POSSESSOR);
    REQUIRE(frog_possessor_host() == MONS_NO_MONSTER);
    REQUIRE(you.hp_max == base_hp_max);

    // Lethal ejection safety shatters host, rescues at 15% HP, sets 12-turn CD.
    REQUIRE(frog_possess_monster_type(MONS_OGRE, true));
    you.hp = 0;
    REQUIRE(frog_possessor_try_lethal_eject());
    REQUIRE(you.species == SP_POSSESSOR);
    REQUIRE(frog_possessor_host() == MONS_NO_MONSTER);
    REQUIRE(you.hp == max(1, you.hp_max * 15 / 100));
    REQUIRE(frog_possessor_cooldown() == 12);
    REQUIRE_FALSE(frog_possess_monster_type(MONS_OGRE, true));

    // Cooldown ticks cleanly down to 0.
    for (int i = 0; i < 12; ++i)
        frog_tick_possessor_cooldown();
    REQUIRE(frog_possessor_cooldown() == 0);
    REQUIRE(frog_possess_monster_type(MONS_OGRE, true));
    REQUIRE(frog_leave_possessed_body(true));
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl v0.3 Bahamut & Tiamat, Ritual Kiku, Twisted Yred",
                 "[single-file]")
{
    // 1. Bahamut & Tiamat
    REQUIRE(god_name(GOD_BAHAMUT_TIAMAT) == "Bahamut & Tiamat");
    you.species = SP_FROG_DRAGON;
    you.experience_level = 15;
    you.religion = GOD_BAHAMUT_TIAMAT;
    you.raw_piety = piety_breakpoint(4);
    you.props.erase(FROG_BT_ASPECT_KEY);
    you.props.erase(FROG_BT_ATTUNE_CD_KEY);

    REQUIRE(frog_bt_is_draconic());
    REQUIRE(frog_bt_ac_bonus() >= 5);
    REQUIRE(frog_bt_aspect() == FROG_BT_PLATINUM);
    REQUIRE(frog_bt_rc_bonus() == 1);
    REQUIRE(frog_bt_will_bonus() == WL_PIP);
    REQUIRE(frog_bt_breath_mult_pct() == 100);

    // Breath Attunement shifts to Chromatic (+25% breath mult, rF+) with 15t CD.
    REQUIRE(frog_bt_attune_breath());
    REQUIRE(frog_bt_aspect() == FROG_BT_CHROMATIC);
    REQUIRE(frog_bt_breath_mult_pct() == 125);
    REQUIRE(frog_bt_rf_bonus() == 1);
    REQUIRE_FALSE(frog_bt_attune_breath()); // On cooldown!

    // Mortal Aspect scales breath down by -20%.
    you.species = SP_HUMAN;
    REQUIRE_FALSE(frog_bt_is_draconic());
    REQUIRE(frog_bt_breath_mult_pct() == 100); // 80% * 125% = 100%

    // 2. Ritual Kikubaaqudgha Blood Sublimation HP safety floor & toggle
    you.religion = GOD_KIKUBAAQUDGHA;
    you.raw_piety = piety_breakpoint(3);
    you.hp_max = 80;
    you.hp = 20;
    you.max_magic_points = 30;
    you.magic_points = 5;
    REQUIRE_FALSE(frog_kiku_blood_sublimation()); // Blocked at <= 20 HP!
    REQUIRE(you.hp == 20);

    you.hp = 60;
    REQUIRE(frog_kiku_blood_sublimation());
    REQUIRE(you.hp >= 42);
    REQUIRE(you.hp <= 48);
    REQUIRE(you.magic_points >= 13);
    REQUIRE(you.magic_points <= 19);

    REQUIRE_FALSE(frog_kiku_corpse_ritual_enabled());
    REQUIRE(frog_kiku_toggle_corpse_ritual());
    REQUIRE(frog_kiku_corpse_ritual_enabled());
    REQUIRE(frog_kiku_toggle_corpse_ritual());
    REQUIRE_FALSE(frog_kiku_corpse_ritual_enabled());

    // 3. Twisted Yredelemnul companion cap <= 1 & mutation grafting
    init_monsters();
    init_show_table();
    you.religion = GOD_YREDELEMNUL;
    you.raw_piety = piety_breakpoint(4);
    you.skills[SK_INVOCATIONS] = 12;
    env.grid.init(DNGN_ROCK_WALL);
    env.pgrid.init(FPROP_NONE);
    env.mgrid.init(NON_MONSTER);
    env.igrid.init(NON_ITEM);
    env.level_map_ids.init(INVALID_MAP_INDEX);
    env.level_map_mask.init(0);
    for (int x = 15; x <= 25; ++x)
        for (int y = 15; y <= 25; ++y)
            env.grid(coord_def(x, y)) = DNGN_FLOOR;
    you.on_current_level = true;
    you.normal_vision = LOS_RADIUS;
    you.current_vision = LOS_RADIUS;
    you.set_position(coord_def(20, 20));
    los_changed();
    for (int i = 0; i < MAX_MONSTERS; ++i)
        env.mons[i].reset();

    REQUIRE(frog_yred_twisted_abomination());
    monster *abom = frog_yred_find_abomination();
    REQUIRE(abom != nullptr);
    REQUIRE(abom->type == MONS_ABOMINATION_LARGE);
    const int initial_traits = frog_yred_abomination_traits(*abom);
    REQUIRE(initial_traits == FROG_YRED_TRAIT_VAMPIRIC);

    // Recasting grafts a fresh trait instead of spawning a second abomination.
    REQUIRE(frog_yred_twisted_abomination());
    int abom_count = 0;
    for (monster_iterator mi; mi; ++mi)
    {
        if (mi->alive() && mi->props.exists(FROG_YRED_TWISTED_PET_KEY))
            abom_count++;
    }
    REQUIRE(abom_count == 1);
    REQUIRE(frog_yred_abomination_traits(*abom) != initial_traits);
    // Verify REACHING trait actually grants reach_range() == 2 in combat!
    REQUIRE(abom->reach_range() == 1);
    abom->props[FROG_YRED_TWISTED_TRAITS_KEY] =
        static_cast<int>(FROG_YRED_TRAIT_REACHING);
    REQUIRE(abom->reach_range() == 2);
    monster_die(*abom, KILL_RESET, NON_MONSTER, true);
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl v0.3 Mirror-Master 4 Spells & Prestige Bosses",
                 "[single-file]")
{
    // Prestige monsters & Mirror construct exist cleanly in mon-data.
    init_monsters();
    init_mon_name_cache();
    init_show_table();
    REQUIRE(get_monster_by_name("Lucifer the Father of Lies") == MONS_LUCIFER);
    REQUIRE(get_monster_by_name("Metatron the Voice of Heaven") == MONS_METATRON);
    REQUIRE(get_monster_by_name("arcane mirror") == MONS_ARCANE_MIRROR);

    // Mirror-Master starting spellbook uses all 4 bespoke spells.
    const vector<spell_type> mm_spells = get_job_spells(JOB_MIRROR_MASTER);
    REQUIRE(mm_spells.size() == 4);
    REQUIRE(mm_spells[0] == SPELL_PLACE_MIRROR);
    REQUIRE(mm_spells[1] == SPELL_MIRROR_SHARD);
    REQUIRE(mm_spells[2] == SPELL_REFRACTED_BLINK);
    REQUIRE(mm_spells[3] == SPELL_SHATTER_MIRRORS);

    // Mirror Shard ricochet math: +35% per bounce, hard-capped at 2 bounces.
    const int d0 = frog_mirror_shard_damage(56, 0);
    const int d1 = frog_mirror_shard_damage(56, 1);
    const int d2 = frog_mirror_shard_damage(56, 2);
    const int d5 = frog_mirror_shard_damage(56, 5);
    REQUIRE(d1 > d0);
    REQUIRE(d2 > d1);
    REQUIRE(d5 == d2);

    // Set up an open floor arena for live mirror placement, blink, and shatter.
    init_show_table();
    env.grid.init(DNGN_ROCK_WALL);
    env.pgrid.init(FPROP_NONE);
    env.mgrid.init(NON_MONSTER);
    env.igrid.init(NON_ITEM);
    env.level_map_ids.init(INVALID_MAP_INDEX);
    env.level_map_mask.init(0);
    for (int x = 15; x <= 25; ++x)
        for (int y = 15; y <= 25; ++y)
            env.grid(coord_def(x, y)) = DNGN_FLOOR;
    you.on_current_level = true;
    you.normal_vision = LOS_RADIUS;
    you.current_vision = LOS_RADIUS;
    you.set_position(coord_def(20, 20));
    los_changed();
    for (int i = 0; i < MAX_MONSTERS; ++i)
        env.mons[i].reset();

    // Place 4 mirrors -> enforces max 3 active cap by evicting the oldest.
    REQUIRE(frog_cast_place_mirror(coord_def(21, 20), 40, false) == spret::success);
    REQUIRE(frog_cast_place_mirror(coord_def(22, 20), 40, false) == spret::success);
    REQUIRE(frog_cast_place_mirror(coord_def(20, 21), 40, false) == spret::success);
    REQUIRE(frog_count_player_mirrors() == 3);
    REQUIRE(frog_cast_place_mirror(coord_def(19, 20), 40, false) == spret::success);
    REQUIRE(frog_count_player_mirrors() == 3);
    REQUIRE(monster_at(coord_def(21, 20)) == nullptr); // Oldest evicted!

    // Refracted Blink respects -Tele (DUR_DIMENSION_ANCHOR) and terrain habitability.
    you.duration[DUR_DIMENSION_ANCHOR] = 50;
    REQUIRE(frog_cast_refracted_blink(coord_def(22, 20), 60, false) == spret::abort);
    you.duration[DUR_DIMENSION_ANCHOR] = 0;

    env.grid(coord_def(22, 20)) = DNGN_LAVA;
    REQUIRE(frog_cast_refracted_blink(coord_def(22, 20), 60, false) == spret::abort);
    env.grid(coord_def(22, 20)) = DNGN_FLOOR;

    // Refracted Blink requires a valid friendly mirror and shatters it cleanly.
    REQUIRE(frog_cast_refracted_blink(coord_def(21, 20), 60, false) == spret::abort);
    REQUIRE(frog_cast_refracted_blink(coord_def(22, 20), 60, false) == spret::success);
    REQUIRE(you.pos() == coord_def(22, 20));
    REQUIRE(frog_count_player_mirrors() == 2);

    // Shatter Mirrors destroys all remaining visible mirrors & damages hostiles.
    mgen_data foe_mg(MONS_ORC, BEH_HOSTILE, coord_def(20, 22), MHITYOU,
                     MG_FORCE_PLACE);
    monster *foe = create_monster(foe_mg);
    REQUIRE(foe != nullptr);
    const int hp_before = foe->hit_points;
    REQUIRE(frog_cast_shatter_mirrors(80, false) == spret::success);
    REQUIRE(frog_count_player_mirrors() == 0);
    REQUIRE((!foe->alive() || foe->hit_points < hp_before));
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl v0.3 Live Equipment Simulation Diff (equip_sim_diff)",
                 "[single-file]")
{
    you.species = SP_HUMAN;
    you.experience_level = 10;
    you.base_stats[STAT_STR] = 14;
    you.base_stats[STAT_INT] = 10;
    you.base_stats[STAT_DEX] = 12;
    for (int i = 0; i < ENDOFPACK; ++i)
        you.inv[i].clear();

    // Equip a Robe of Fire Resistance in inv[0].
    item_def &robe = you.inv[0];
    robe.clear();
    robe.base_type = OBJ_ARMOUR;
    robe.sub_type = ARM_ROBE;
    robe.brand = SPARM_FIRE_RESISTANCE;
    robe.quantity = 1;
    robe.link = 0;
    robe.pos = ITEM_IN_INVENTORY;
    robe.flags |= ISFLAG_IDENTIFIED;
    you.equipment.add(robe, SLOT_BODY_ARMOUR);
    you.equipment.update();

    // Unidentified plate armour returns "" (zero spoiler leakage).
    item_def plate;
    plate.clear();
    plate.base_type = OBJ_ARMOUR;
    plate.sub_type = ARM_PLATE_ARMOUR;
    plate.plus = 2;
    plate.quantity = 1;
    plate.link = NON_ITEM;
    plate.pos = coord_def(20, 20);
    REQUIRE(frog_describe_equip_diff(plate).empty());

    // Identified floor plate armour reports AC+, EV-, and [LOSES COVERAGE!]
    // for dropping sole rF+ without mutating you.equipment or you.inv!
    plate.flags |= ISFLAG_IDENTIFIED;
    const size_t eq_count_before = you.equipment.items.size();
    const bool inv1_defined_before = you.inv[1].defined();

    const string diff = frog_describe_equip_diff(plate);
    REQUIRE_FALSE(diff.empty());
    REQUIRE(diff.find("AC +") != string::npos);
    REQUIRE(diff.find("EV -") != string::npos);
    REQUIRE(diff.find("[LOSES COVERAGE!]") != string::npos);

    // Zero side-effect / state leak verification.
    REQUIRE(you.equipment.items.size() == eq_count_before);
    REQUIRE(you.inv[1].defined() == inv1_defined_before);
    REQUIRE(you.body_armour() == &you.inv[0]);
    REQUIRE(player_res_fire(false, true) == 1);

    // Full 52/52 inventory inspection with you.inv[51] equipped must NOT
    // clobber you.inv[51] (must pick an unequipped scratch slot instead!).
    item_def &helmet51 = you.inv[ENDOFPACK - 1];
    helmet51.clear();
    helmet51.base_type = OBJ_ARMOUR;
    helmet51.sub_type = ARM_HELMET;
    helmet51.plus = 2;
    helmet51.quantity = 1;
    helmet51.link = ENDOFPACK - 1;
    helmet51.pos = ITEM_IN_INVENTORY;
    helmet51.flags |= ISFLAG_IDENTIFIED;
    you.equipment.add(helmet51, SLOT_HELMET);
    you.equipment.update();

    for (int i = 1; i < ENDOFPACK - 1; ++i)
    {
        you.inv[i].clear();
        you.inv[i].base_type = OBJ_POTIONS;
        you.inv[i].sub_type = POT_CURING;
        you.inv[i].quantity = 1;
        you.inv[i].link = i;
        you.inv[i].pos = ITEM_IN_INVENTORY;
    }

    const string full_diff = frog_describe_equip_diff(plate);
    REQUIRE_FALSE(full_diff.empty());
    REQUIRE(full_diff.find("AC +") != string::npos);
    REQUIRE(you.inv[ENDOFPACK - 1].sub_type == ARM_HELMET);
    REQUIRE(you.inv[ENDOFPACK - 1].plus == 2);
    REQUIRE(item_is_equipped(you.inv[ENDOFPACK - 1]));
}

TEST_CASE_METHOD(MockPlayerYouTestsFixture,
                 "FrogCrawl v1.4.0 Settings & Modifiers: slots, shrink guardrail, taint, hooks & Wizard lock",
                 "[single-file]")
{
    crawl_state.game_started = true;
    you.wizard = false;
    you.suppress_wizard = false;
    you.explore = false;
    frog_reset_settings_to_standard(false);
    newgame_def ng;
    frog_init_run_settings(ng);

    // 1. Clean default Standard state (ladder-legal, scored).
    REQUIRE(frog_mod_tier() == FROG_TIER_STANDARD);
    REQUIRE_FALSE(frog_run_is_unscored());
    REQUIRE(frog_zot_runes_required() == 3);
    REQUIRE(frog_extra_ring_slots() == 0);
    REQUIRE(frog_extra_amulet_slots() == 0);
    REQUIRE(frog_xp_mult_pct() == 100);
    REQUIRE(frog_mon_hp_mult_pct() == 100);
    REQUIRE(frog_mon_dmg_mult_pct() == 100);
    REQUIRE(frog_player_dmg_mult_pct() == 100);
    REQUIRE(frog_regen_mult_pct() == 100);
    REQUIRE(frog_piety_mult_pct() == 100);
    REQUIRE(frog_gold_mult_pct() == 100);
    REQUIRE(frog_show_equip_diff());
    REQUIRE(frog_branch_warnings_enabled());
    REQUIRE(frog_mod_summary_badge(true).empty());

    // 2. Challenge-only modifiers stay Ladder-Legal (FROG_TIER_CHALLENGE).
    set_frog_zot_runes_required(5);
    set_frog_atheist_vow(true);
    set_frog_ironman_birth(true);
    REQUIRE(frog_zot_runes_required() == 5);
    REQUIRE(frog_atheist_vow());
    REQUIRE(frog_ironman_birth());
    REQUIRE(frog_mod_tier() == FROG_TIER_CHALLENGE);
    REQUIRE_FALSE(frog_run_is_unscored());
    REQUIRE(frog_mod_summary_badge(true).find("[CHALLENGE:") != string::npos);
    REQUIRE(frog_morgue_settings_line().find("[CHALLENGE:") != string::npos);

    // Atheist Vow refuses god conversion.
    you.religion = GOD_NO_GOD;
    try_god_conversion(GOD_OKAWARU);
    REQUIRE(you_worship(GOD_NO_GOD));

    // 3. Extra Ring & Amulet slots backed by you.props + total caps + shrink guardrail.
    you.species = SP_HUMAN;
    you.equipment.update();
    REQUIRE(get_player_equip_slot_count(SLOT_RING) == 2);
    REQUIRE(get_player_equip_slot_count(SLOT_AMULET) == 1);

    string err;
    REQUIRE(set_frog_extra_ring_slots(4, &err));
    REQUIRE(get_player_equip_slot_count(SLOT_RING) == 6);
    // Persisted in you.props so tags.cc reload computes exact expanded slots!
    REQUIRE(you.props[FROG_EXTRA_RINGS_KEY].get_int() == 4);

    // Octopode (8 base) + +6 extra respects FROG_TOTAL_RINGS_CAP == 12.
    you.species = SP_OCTOPODE;
    REQUIRE(set_frog_extra_ring_slots(6, &err));
    REQUIRE(get_player_equip_slot_count(SLOT_RING) == FROG_TOTAL_RINGS_CAP);

    // Non-destructive shrink guardrail: wearing 4 rings on Human refuses shrinking
    // extra rings to 0 (2 slots < 4 worn), and succeeds once unequipped!
    you.species = SP_HUMAN;
    REQUIRE(set_frog_extra_ring_slots(4, &err));
    for (int i = 0; i < 4; ++i)
    {
        you.inv[i].clear();
        you.inv[i].base_type = OBJ_JEWELLERY;
        you.inv[i].sub_type = RING_PROTECTION;
        you.inv[i].plus = 2;
        you.inv[i].quantity = 1;
        you.inv[i].link = i;
        you.inv[i].pos = ITEM_IN_INVENTORY;
        you.inv[i].flags |= ISFLAG_IDENTIFIED;
        you.equipment.add(you.inv[i], SLOT_RING);
    }
    you.equipment.update();
    REQUIRE(you.equipment.get_slot_entries(SLOT_RING).size() == 4);

    err.clear();
    REQUIRE_FALSE(set_frog_extra_ring_slots(0, &err));
    REQUIRE(err.find("Unequip 2 rings") != string::npos);
    REQUIRE(frog_extra_ring_slots() == 4);

    // Unequip 2 rings -> shrinking extra rings to 0 (total 2) now succeeds cleanly.
    you.equipment.remove(you.inv[3]);
    you.equipment.remove(you.inv[2]);
    you.equipment.update();
    REQUIRE(set_frog_extra_ring_slots(0, &err));
    REQUIRE(get_player_equip_slot_count(SLOT_RING) == 2);

    // Extra Amulets (+2 -> total 3 on Human, capped at 4 on Hydra XL 18).
    REQUIRE(set_frog_extra_amulet_slots(2, &err));
    REQUIRE(get_player_equip_slot_count(SLOT_AMULET) == 3);
    you.species = SP_HYDRA;
    you.experience_level = 18;
    REQUIRE(get_player_equip_slot_count(SLOT_AMULET) == FROG_TOTAL_AMULETS_CAP);
    you.species = SP_HUMAN;
    REQUIRE(set_frog_extra_amulet_slots(0, &err));

    // 4. Universal Dual-Wield (incl. Fairy/tiny shield guardrail in both directions) & Offhand Delay.
    you.species = SP_FAIRY;
    you.equipment.update();
    REQUIRE_FALSE(frog_can_dual_wield());

    item_def &buckler = you.inv[10];
    buckler.clear();
    buckler.base_type = OBJ_ARMOUR;
    buckler.sub_type = ARM_BUCKLER;
    buckler.quantity = 1;
    buckler.link = 10;
    buckler.pos = ITEM_IN_INVENTORY;
    buckler.flags |= ISFLAG_IDENTIFIED;
    you.equipment.add(buckler, SLOT_OFFHAND);
    you.equipment.update();

    // Toggling Universal Dual-Wield ON while holding a shield in SLOT_OFFHAND must be refused!
    err.clear();
    REQUIRE_FALSE(set_frog_universal_dual_wield(true, &err));
    REQUIRE(err.find("Unequip your offhand weapon/shield") != string::npos);

    // Unequip shield -> toggling ON succeeds cleanly.
    you.equipment.remove(buckler);
    you.equipment.update();
    REQUIRE(set_frog_universal_dual_wield(true, &err));
    REQUIRE(frog_can_dual_wield());

    // Equip buckler in SLOT_WEAPON_OR_OFFHAND -> toggling OFF must also be refused!
    you.equipment.add(buckler, SLOT_WEAPON_OR_OFFHAND);
    you.equipment.update();
    err.clear();
    REQUIRE_FALSE(set_frog_universal_dual_wield(false, &err));
    REQUIRE(err.find("Unequip your offhand weapon/shield") != string::npos);
    // Mid-game reset surfaces blocked-slot warning instead of silently swallowing it!
    REQUIRE(frog_reset_settings_to_standard(true).find("Unequip your offhand weapon/shield") != string::npos);

    you.equipment.remove(buckler);
    you.equipment.update();
    you.species = SP_HUMAN;
    you.equipment.update();
    REQUIRE(set_frog_universal_dual_wield(true, &err));
    REQUIRE(frog_can_dual_wield());

    item_def w1, w2;
    w1.clear();
    w1.base_type = OBJ_WEAPONS;
    w1.sub_type = WPN_LONG_SWORD;
    w1.quantity = 1;
    w2 = w1;
    set_frog_offhand_delay_setting(FROG_OFFHAND_STANDARD);
    const int std_pen = frog_dual_wield_delay_penalty(&w1, &w2);
    REQUIRE(std_pen >= 2);
    set_frog_offhand_delay_setting(FROG_OFFHAND_HALF);
    REQUIRE(frog_dual_wield_delay_penalty(&w1, &w2) == std_pen / 2);
    set_frog_offhand_delay_setting(FROG_OFFHAND_ZERO);
    REQUIRE(frog_dual_wield_delay_penalty(&w1, &w2) == 0);

    // Pre-game setters must NOT pollute you.props or latch taint when !game_started.
    crawl_state.game_started = false;
    you.props.clear();
    set_frog_ironman_birth(true);
    REQUIRE(Options.frog_ironman_birth);
    REQUIRE_FALSE(you.props.exists(FROG_IRONMAN_BIRTH_KEY));
    REQUIRE_FALSE(you.props.exists(FROG_MOD_TIER_KEY));
    frog_reset_settings_to_standard(false);
    REQUIRE_FALSE(Options.frog_ironman_birth);
    crawl_state.game_started = true;
    frog_init_run_settings(ng);
    REQUIRE(set_frog_extra_ring_slots(4, &err));

    // 5. Numeric scaling & immunities: XP, Gold, Regen, Mon HP, No Malmut, No Doom, Loot.
    set_frog_xp_mult_pct(200);
    REQUIRE(frog_xp_scale_pct() == 200);

    set_frog_gold_mult_pct(200);
    you.gold = 10;
    you.add_gold(25);
    REQUIRE(you.gold == 60);

    set_frog_regen_mult_pct(100);
    you.hp = you.hp_max = 60;
    const int base_rr = player_regen();
    set_frog_regen_mult_pct(200);
    REQUIRE(player_regen() >= base_rr * 2 - 2);

    set_frog_mon_hp_mult_pct(200);
    REQUIRE(hit_points(1000, 10) >= 130);
    set_frog_mon_hp_mult_pct(50);
    REQUIRE(hit_points(1000, 10) <= 70);

    set_frog_loot_quality(FROG_LOOT_BONANZA);
    REQUIRE(frog_lucky_loot_bonus() >= 30);

    set_frog_no_malmutate(true);
    REQUIRE_FALSE(you.malmutate(nullptr, "test"));

    set_frog_no_doom(true);
    you.attribute[ATTR_DOOM] = 0;
    REQUIRE_FALSE(you.doom(150));
    REQUIRE(you.attribute[ATTR_DOOM] == 0);

    // 6. Sticky one-way taint latch: resetting live modifiers NEVER clears unscored taint!
    REQUIRE(frog_mod_tier() == FROG_TIER_OVERPOWERED);
    REQUIRE(frog_run_is_unscored());
    frog_reset_settings_to_standard(true);
    REQUIRE(frog_xp_mult_pct() == 100);
    REQUIRE(frog_mod_tier() == FROG_TIER_OVERPOWERED);
    REQUIRE(frog_run_is_unscored());
    REQUIRE(frog_morgue_settings_line().find("[MODIFIED:") != string::npos);

    // 7. scorefile_entry xlog round-trip for *MOD* / frog_mod_tier / frog_mods.
    {
        scorefile_entry se;
        se.parse("v=1.4.0:points=50000:name=Tester:race=Human:cls=Fighter:"
                 "xl=27:ktyp=winning:frog_mod_tier=2:frog_mods=ExtraRings=+4,XP=200%");
        REQUIRE(se.raw_string().find("frog_mod_tier=2") != string::npos);
        REQUIRE(se.raw_string().find("frog_mods=ExtraRings=+4,XP=200%") != string::npos);
        REQUIRE(se.hiscore_line(scorefile_entry::DDV_NORMAL).find("*MOD*") != string::npos);
    }

    // 8. DGAMELAUNCH vs Offline Desktop Wizard Mode availability invariant.
#ifdef DGAMELAUNCH
    REQUIRE_FALSE(frog_wizard_setting_allowed());
    err.clear();
    REQUIRE_FALSE(frog_activate_wizard_from_settings(&err));
    REQUIRE_FALSE(err.empty());
#else
    Options.wiz_mode = WIZ_NEVER;
    REQUIRE_FALSE(frog_wizard_setting_allowed());
    Options.wiz_mode = WIZ_NO;
    REQUIRE(frog_wizard_setting_allowed());
#endif

    // 9. Plain-English scoring tier labels & descriptions (no cryptic jargon).
    REQUIRE(frog_tier_name(FROG_TIER_STANDARD) == "STANDARD (Scored)");
    REQUIRE(frog_tier_name(FROG_TIER_CHALLENGE) == "CHALLENGE (Scored)");
    REQUIRE(frog_tier_name(FROG_TIER_OVERPOWERED) == "MODIFIED (Unscored)");
    REQUIRE(frog_tier_name(FROG_TIER_SANDBOX) == "SANDBOX (Unscored)");
    REQUIRE(frog_tier_description(FROG_TIER_STANDARD, false).find("High Scores") != string::npos);
    REQUIRE(frog_tier_description(FROG_TIER_CHALLENGE, false).find("High Scores") != string::npos);
    REQUIRE(frog_tier_description(FROG_TIER_OVERPOWERED, true).find("excluded") != string::npos);
    REQUIRE(frog_tier_description(FROG_TIER_SANDBOX, true).find("excluded") != string::npos);

    // 10. Portal Timers QoL toggle (stays Scored, appears in morgue, resets cleanly,
    //     and targets only real portal entrances so Sprint timed walls stay intact).
    crawl_state.game_started = false;
    you.props.clear();
    frog_reset_settings_to_standard(false);
    REQUIRE_FALSE(frog_no_portal_timers());
    set_frog_no_portal_timers(true);
    REQUIRE(Options.frog_no_portal_timers);
    REQUIRE(frog_no_portal_timers());
    REQUIRE(frog_compute_current_tier(false) == FROG_TIER_STANDARD);

    crawl_state.game_started = true;
    frog_init_run_settings(ng);
    REQUIRE(frog_no_portal_timers());
    REQUIRE(frog_mod_tier() == FROG_TIER_STANDARD);
    REQUIRE_FALSE(frog_run_is_unscored());
    REQUIRE(frog_morgue_settings_line().find("PortalTimers=Off") != string::npos);

    frog_reset_settings_to_standard(true);
    REQUIRE_FALSE(frog_no_portal_timers());
    REQUIRE(frog_morgue_settings_line().find("PortalTimers=Off") == string::npos);

    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_SEWER));
    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_OSSUARY));
    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_BAZAAR));
    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_ICE_CAVE));
    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_VOLCANO));
    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_WIZLAB));
    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_DESOLATION));
    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_GAUNTLET));
    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_NECROPOLIS));
    REQUIRE(feat_is_portal_entrance(DNGN_ENTER_PORTAL_VAULT));
    REQUIRE_FALSE(feat_is_portal_entrance(DNGN_STONE_WALL));
    REQUIRE_FALSE(feat_is_portal_entrance(DNGN_FLOOR));

    // 11. Item Identification modes: Standard, Classic (Challenge / Manual ID),
    //     and Auto-ID All (Overpowered / Unscored).
    REQUIRE(str_to_frog_id_mode("standard") == FROG_ID_STANDARD);
    REQUIRE(str_to_frog_id_mode("auto_all") == FROG_ID_AUTO_ALL);
    REQUIRE(str_to_frog_id_mode("classic") == FROG_ID_CLASSIC);
    REQUIRE(frog_id_mode_name(FROG_ID_STANDARD) == "Standard");
    REQUIRE(frog_id_mode_name(FROG_ID_AUTO_ALL) == "Auto-ID All");
    REQUIRE(frog_id_mode_name(FROG_ID_CLASSIC) == "Classic (Manual ID)");

    // Classic mode: Challenge (Scored), suppresses floor auto-ID & IDENTIFIED_ALL_KEY.
    crawl_state.game_started = false;
    you.props.clear();
    frog_reset_settings_to_standard(false);
    set_frog_id_mode(FROG_ID_CLASSIC);
    REQUIRE(Options.frog_id_mode == "classic");
    REQUIRE(frog_compute_current_tier(false) == FROG_TIER_CHALLENGE);

    crawl_state.game_started = true;
    frog_init_run_settings(ng);
    REQUIRE(frog_id_mode() == FROG_ID_CLASSIC);
    REQUIRE(frog_mod_tier() == FROG_TIER_CHALLENGE);
    REQUIRE_FALSE(frog_run_is_unscored());
    REQUIRE(frog_morgue_settings_line().find("ID=Classic") != string::npos);

    // Place an unidentified weapon on player's tile and verify id_floor_items()
    // does NOT auto-identify it in Classic mode.
    you.set_position(coord_def(20, 20));
    env.igrid(you.pos()) = NON_ITEM;
    {
        item_def &fl_wpn = env.item[0];
        fl_wpn.clear();
        fl_wpn.base_type = OBJ_WEAPONS;
        fl_wpn.sub_type = WPN_LONG_SWORD;
        fl_wpn.plus = 3;
        fl_wpn.quantity = 1;
        fl_wpn.pos = you.pos();
        fl_wpn.link = NON_ITEM;
        env.igrid(you.pos()) = 0;

        id_floor_items();
        REQUIRE_FALSE(fl_wpn.is_identified());

        // Switching to Standard auto-IDs equipment on floor step.
        set_frog_id_mode(FROG_ID_STANDARD);
        id_floor_items();
        REQUIRE(fl_wpn.is_identified());
        env.igrid(you.pos()) = NON_ITEM;
        fl_wpn.clear();
    }

    // Classic mode never marks IDENTIFIED_ALL_KEY even if scrolls/potions are known.
    set_frog_id_mode(FROG_ID_CLASSIC);
    you.props[IDENTIFIED_ALL_KEY] = true;
    check_if_everything_is_identified();
    REQUIRE_FALSE(you.props.exists(IDENTIFIED_ALL_KEY));

    // Auto-ID All: Overpowered (Unscored), identifies all potions/scrolls & gear.
    you.type_ids[OBJ_POTIONS][POT_CURING] = false;
    you.type_ids[OBJ_SCROLLS][SCR_BLINKING] = false;
    set_frog_id_mode(FROG_ID_AUTO_ALL);
    REQUIRE(frog_id_mode() == FROG_ID_AUTO_ALL);
    REQUIRE(frog_mod_tier() == FROG_TIER_OVERPOWERED);
    REQUIRE(frog_run_is_unscored());
    REQUIRE(item_type_known(OBJ_POTIONS, POT_CURING));
    REQUIRE(item_type_known(OBJ_SCROLLS, SCR_BLINKING));
    REQUIRE(frog_morgue_settings_line().find("ID=AutoAll") != string::npos);

    frog_reset_settings_to_standard(true);
    REQUIRE(frog_id_mode() == FROG_ID_STANDARD);

    // Clean up test fixture state.
    crawl_state.game_started = false;
    frog_reset_settings_to_standard(false);
}

TEST_CASE("FrogCrawl desktop SFX & Combat Juice option defaults", "[single-file]")
{
    game_options defaults;
    defaults.reset_options();

    REQUIRE_FALSE(defaults.frog_sfx);
    REQUIRE(defaults.frog_sfx_volume == 35);
    REQUIRE(defaults.frog_combat_juice);
    REQUIRE(defaults.frog_screen_shake);

    // Emitting FX events (including player_hurt) must be safe in headless tests.
    frog_emit_web_fx("hit", coord_def(20, 20), 12);
    frog_emit_web_fx("crit", coord_def(20, 20), 42);
    frog_emit_web_fx("player_hurt", coord_def(20, 20), 18, "heavy");
    frog_emit_web_fx("rune", coord_def(20, 20), 1, "serpentine rune");
}

TEST_CASE("Icky Cave Tier 1 monster balance guardrails", "[single-file]")
{
    // Icky Cave is a Tier 1 branch (D:5-8, XL 7-9): must not spawn merging
    // slime creatures or Slime:5 acid blobs.
    for (int depth = 1; depth <= 2; ++depth)
    {
        const level_id lid(BRANCH_ICKY_CAVE, depth);
        REQUIRE(monster_probability(lid, MONS_SLIME_CREATURE) <= 0);
        REQUIRE(monster_probability(lid, MONS_ACID_BLOB) <= 0);
        REQUIRE(monster_probability(lid, MONS_JELLY) > 0);
        REQUIRE(monster_probability(lid, MONS_ENDOPLASM) > 0);
    }

    // Acid dragons are Floor 2 apex threats only.
    REQUIRE(monster_probability(level_id(BRANCH_ICKY_CAVE, 1), MONS_ACID_DRAGON) <= 0);
    REQUIRE(monster_probability(level_id(BRANCH_ICKY_CAVE, 2), MONS_ACID_DRAGON) > 0);

    // The Icky Queen should be tuned for Tier 1 (HD <= 8).
    REQUIRE(mons_class_hit_dice(MONS_ICKY_QUEEN) <= 8);
}
