#pragma once

#include "colour.h"
#include "tag-version.h"

// The order of these entries must match the order of the branch-type enum.
const Branch branches[NUM_BRANCHES] =
{
    // Branch struct:
    //  branch id, parent branch, mindepth, maxdepth, depth, absdepth,
    //  branch flags
    //  entry stairs, exit stairs, escape feature,
    //  short name, long name, abbrev name
    //  entry message
    //  floor colour, rock colour
    //  travel shortcut, runes, ambient noise level, mon_die_size
    //  descent mode parent branches

    { BRANCH_DUNGEON, NUM_BRANCHES, 0, 0, 12, 0,
      brflag::none,
      NUM_FEATURES, DNGN_EXIT_DUNGEON, NUM_FEATURES,
      "Dungeon", "the Dungeon", "D",
      nullptr,
      LIGHTGREY, BROWN,
      'D', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE, /*unused*/
      {} },

    { BRANCH_TEMPLE, BRANCH_DUNGEON, 4, 7, 1, 5,
      brflag::no_items | brflag::fully_map,
      DNGN_ENTER_TEMPLE, DNGN_EXIT_TEMPLE, NUM_FEATURES,
      "Temple", "the Ecumenical Temple", "Temple",
      nullptr,
      LIGHTGREY, BROWN,
      'T', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },

    { BRANCH_ORC, BRANCH_DUNGEON, 8, 10, 2, 10,
      brflag::spotty,
      DNGN_ENTER_ORC, DNGN_EXIT_ORC, NUM_FEATURES,
      "Orcish Mines", "the Orcish Mines", "Orc",
      nullptr,
      BROWN, BROWN,
      'O', {}, branch_noise::normal, 6,
      {BRANCH_LAIR} },

    { BRANCH_ELF, BRANCH_ORC, 2, 2, 3, 15,
      brflag::dangerous_end,
      DNGN_ENTER_ELF, DNGN_EXIT_ELF, NUM_FEATURES,
      "Elven Halls", "the Elven Halls", "Elf",
      nullptr,
      WHITE, ETC_ELVEN_BRICK,
      'E', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {BRANCH_SWAMP, BRANCH_SNAKE, BRANCH_SHOALS, BRANCH_SPIDER } },
#if TAG_MAJOR_VERSION == 34

    { BRANCH_DWARF, BRANCH_ELF, -1, -1, 0, 17,
      brflag::none,
      DNGN_ENTER_DWARF, DNGN_EXIT_DWARF, NUM_FEATURES,
      "Dwarven Hall", "the Dwarven Hall", "Dwarf",
      nullptr,
      BROWN, BROWN,
      'K', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {}},
#endif

    { BRANCH_LAIR, BRANCH_DUNGEON, 7, 9, 4, 10,
      brflag::none,
      DNGN_ENTER_LAIR, DNGN_EXIT_LAIR, NUM_FEATURES,
      "Lair", "the Lair of Beasts", "Lair",
      nullptr,
      GREEN, BROWN,
      'L', {}, branch_noise::normal, 8,
      {BRANCH_DUNGEON} },

    { BRANCH_SWAMP, BRANCH_LAIR, 2, 3, 4, 15,
      brflag::dangerous_end | brflag::spotty,
      DNGN_ENTER_SWAMP, DNGN_EXIT_SWAMP, NUM_FEATURES,
      "Swamp", "the Swamp", "Swamp",
      nullptr,
      BROWN, BROWN,
      'S', { RUNE_SWAMP }, branch_noise::loud, 8,
      {BRANCH_ORC} },

    { BRANCH_SHOALS, BRANCH_LAIR, 2, 3, 4, 15,
      brflag::dangerous_end,
      DNGN_ENTER_SHOALS, DNGN_EXIT_SHOALS, NUM_FEATURES,
      "Shoals", "the Shoals", "Shoals",
      nullptr,
      BROWN, BROWN,
      'A', { RUNE_SHOALS }, branch_noise::loud, DEFAULT_MON_DIE_SIZE,
      {BRANCH_ORC} },

    { BRANCH_SNAKE, BRANCH_LAIR, 2, 3, 4, 15,
      brflag::dangerous_end,
      DNGN_ENTER_SNAKE, DNGN_EXIT_SNAKE, NUM_FEATURES,
      "Snake Pit", "the Snake Pit", "Snake",
      nullptr,
      LIGHTGREEN, YELLOW,
      'P', { RUNE_SNAKE }, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {BRANCH_ORC} },

    { BRANCH_SPIDER, BRANCH_LAIR, 2, 3, 4, 15,
      brflag::dangerous_end,
      DNGN_ENTER_SPIDER, DNGN_EXIT_SPIDER, NUM_FEATURES,
      "Spider Nest", "the Spider Nest", "Spider",
      nullptr,
      BROWN, YELLOW,
      'N', { RUNE_SPIDER }, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {BRANCH_ORC} },

    { BRANCH_SLIME, BRANCH_LAIR, 3, 4, 5, 17,
      brflag::no_items | brflag::dangerous_end | brflag::spotty | brflag::no_shafts,
      DNGN_ENTER_SLIME, DNGN_EXIT_SLIME, NUM_FEATURES,
      "Slime Pits", "the Pits of Slime", "Slime",
      nullptr,
      BROWN, BROWN,
      'M', { RUNE_SLIME }, branch_noise::quiet, 7,
      {BRANCH_LAIR, BRANCH_VAULTS } },

    { BRANCH_VAULTS, BRANCH_DUNGEON, 11, 12, 4, 19,
      brflag::dangerous_end,
      DNGN_ENTER_VAULTS, DNGN_EXIT_VAULTS, NUM_FEATURES,
      "Vaults", "the Vaults", "Vaults",
      nullptr,
      LIGHTGREY, BROWN,
      'V', { RUNE_VAULTS }, branch_noise::normal, 9,
      {BRANCH_ELF, BRANCH_CRYPT } },
#if TAG_MAJOR_VERSION == 34

    { BRANCH_BLADE, BRANCH_VAULTS, 3, 4, 1, 21,
      brflag::no_items,
      DNGN_ENTER_BLADE, DNGN_EXIT_BLADE, NUM_FEATURES,
      "Hall of Blades", "the Hall of Blades", "Blade",
      nullptr,
      LIGHTGREY, BROWN,
      'B', {}, branch_noise::quiet, DEFAULT_MON_DIE_SIZE,
      {}},
#endif

    { BRANCH_CRYPT, BRANCH_VAULTS, 2, 3, 3, 19,
      brflag::dangerous_end,
      DNGN_ENTER_CRYPT, DNGN_EXIT_CRYPT, NUM_FEATURES,
      "Crypt", "the Crypt", "Crypt",
      nullptr,
      LIGHTGREY, BROWN,
      'C', {}, branch_noise::quiet, 10,
      {BRANCH_SWAMP, BRANCH_SNAKE, BRANCH_SHOALS, BRANCH_SPIDER }},

    { BRANCH_TOMB, BRANCH_CRYPT, 3, 3, 3, 21,
      brflag::islanded | brflag::dangerous_end | brflag::no_shafts,
      DNGN_ENTER_TOMB, DNGN_EXIT_TOMB, NUM_FEATURES,
      "Tomb", "the Tomb of the Ancients", "Tomb",
      nullptr,
      BROWN, BROWN,
      'W', { RUNE_TOMB }, branch_noise::quiet, DEFAULT_MON_DIE_SIZE,
      {} },
#if TAG_MAJOR_VERSION > 34

    { BRANCH_DEPTHS, BRANCH_DUNGEON, 12, 12, 4, 22,
      brflag::none,
      DNGN_ENTER_DEPTHS, DNGN_EXIT_DEPTHS, NUM_FEATURES,
      "Depths", "the Depths", "Depths",
      nullptr,
      LIGHTGREY, BROWN,
      'U', {}, branch_noise::normal, 10,
      {BRANCH_DUNGEON, BRANCH_VAULTS, BRANCH_SLIME } },
#endif

    { BRANCH_VESTIBULE, NUM_BRANCHES, 27, 27, 1, 27,
      brflag::no_items,
      DNGN_ENTER_HELL, DNGN_EXIT_HELL, NUM_FEATURES,
      "Hell", "the Vestibule of Hell", "Hell",
      "Welcome to Hell!\nPlease enjoy your stay.",
      LIGHTGREY, LIGHTRED,
      'H', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },

    { BRANCH_DIS, BRANCH_VESTIBULE, 1, 1, 7, 28,
      brflag::no_items | brflag::dangerous_end,
      DNGN_ENTER_DIS, DNGN_EXIT_DIS, DNGN_EXIT_DIS,
      "Dis", "the Iron City of Dis", "Dis",
      "An ancient malice corrodes your equipment.",
      CYAN, BROWN,
      'I', { RUNE_DIS }, branch_noise::normal, HELL_MON_DIE_SIZE,
      {BRANCH_VESTIBULE} },

    { BRANCH_GEHENNA, BRANCH_VESTIBULE, 1, 1, 7, 28,
      brflag::no_items | brflag::dangerous_end,
      DNGN_ENTER_GEHENNA, DNGN_EXIT_GEHENNA, DNGN_EXIT_GEHENNA,
      "Gehenna", "Gehenna", "Geh",
      "Your scrolls appear blurry in the acrid smoke.",
      BROWN, RED,
      'G', { RUNE_GEHENNA }, branch_noise::normal, HELL_MON_DIE_SIZE,
      {BRANCH_VESTIBULE} },

    { BRANCH_COCYTUS, BRANCH_VESTIBULE, 1, 1, 7, 28,
      brflag::no_items | brflag::dangerous_end,
      DNGN_ENTER_COCYTUS, DNGN_EXIT_COCYTUS, DNGN_EXIT_COCYTUS,
      "Cocytus", "Cocytus", "Coc",
      "Your potions freeze solid in the terrible cold.",
      LIGHTBLUE, LIGHTCYAN,
      'X', { RUNE_COCYTUS }, branch_noise::normal, HELL_MON_DIE_SIZE,
      {BRANCH_VESTIBULE}},

    { BRANCH_TARTARUS, BRANCH_VESTIBULE, 1, 1, 7, 28,
      brflag::no_items | brflag::dangerous_end,
      DNGN_ENTER_TARTARUS, DNGN_EXIT_TARTARUS, DNGN_EXIT_TARTARUS,
      "Tartarus", "Tartarus", "Tar",
      "This decaying realm drains your will.",
      MAGENTA, MAGENTA,
      'Y', { RUNE_TARTARUS }, branch_noise::normal, HELL_MON_DIE_SIZE,
      {BRANCH_VESTIBULE} },

    { BRANCH_ZOT, BRANCH_DEPTHS, 4, 4, 5, 27,
      brflag::dangerous_end,
      DNGN_ENTER_ZOT, DNGN_EXIT_ZOT, NUM_FEATURES,
      "Zot", "the Realm of Zot", "Zot",
      "Welcome to the Realm of Zot!\n"
      "You feel the power of the Orb interfering with translocations here.",
      BLACK, BLACK, // set per-map
      'Z', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {BRANCH_DEPTHS} },
#if TAG_MAJOR_VERSION == 34

    { BRANCH_FOREST, BRANCH_VAULTS, 2, 3, 5, 19,
      brflag::spotty,
      DNGN_ENTER_FOREST, DNGN_EXIT_FOREST, NUM_FEATURES,
      "Forest", "the Enchanted Forest", "Forest",
      nullptr,
      BROWN, BROWN,
      'F', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif

    { BRANCH_ABYSS, NUM_BRANCHES, -1, -1, 7, 24,
      brflag::no_x_level_travel | brflag::no_map | brflag::no_items,
      DNGN_ENTER_ABYSS, DNGN_EXIT_ABYSS, DNGN_FLOOR, // can't get trapped in abyss
      "Abyss", "the Abyss", "Abyss",
      nullptr,
      BLACK, BLACK, // set specially
      'J', { RUNE_ABYSSAL }, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },

    { BRANCH_PANDEMONIUM, NUM_BRANCHES, -1, -1, 1, 24,
      brflag::no_x_level_travel,
      DNGN_ENTER_PANDEMONIUM, DNGN_EXIT_PANDEMONIUM, DNGN_TRANSIT_PANDEMONIUM,
      "Pandemonium", "Pandemonium", "Pan",
      "You enter the halls of Pandemonium!\n"
      "To return, you must find a gate leading back.",
      BLACK, BLACK, // set specially
      'R', { RUNE_DEMONIC, RUNE_MNOLEG, RUNE_LOM_LOBON, RUNE_CEREBOV,
             RUNE_GLOORX_VLOQ }, branch_noise::normal, 8,
      {} },

    { BRANCH_ZIGGURAT, BRANCH_DEPTHS, 1, 4, 27, 27,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_ZIGGURAT, DNGN_EXIT_ZIGGURAT, DNGN_FLOOR,
      "Ziggurat", "a ziggurat", "Zig",
      "You land on top of a ziggurat so tall you cannot make out the ground.",
      BLACK, BLACK,
      'Q', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#if TAG_MAJOR_VERSION == 34

    { BRANCH_LABYRINTH, NUM_BRANCHES, -1, -1, 1, 15,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_LABYRINTH, DNGN_EXIT_LABYRINTH, DNGN_EXIT_THROUGH_ABYSS,
      "Labyrinth", "a Labyrinth", "Lab",
      "You enter a labyrinth!",
      BLACK, BLACK,
      '0', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif

    { BRANCH_BAZAAR, NUM_BRANCHES, -1, -1, 1, 18,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_BAZAAR, DNGN_EXIT_BAZAAR, NUM_FEATURES,
      "Bazaar", "a bazaar", "Bazaar",
      "You enter an inter-dimensional bazaar!",
      BLUE, YELLOW,
      '1', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },

    { BRANCH_TROVE, NUM_BRANCHES, -1, -1, 1, 18,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_TROVE, DNGN_EXIT_TROVE, NUM_FEATURES,
      "Trove", "a treasure trove", "Trove",
      "You enter a treasure trove!",
      DARKGREY, BLUE,
      '2', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },

    { BRANCH_SEWER, NUM_BRANCHES, -1, -1, 1, 4,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_SEWER, DNGN_EXIT_SEWER, NUM_FEATURES,
      "Sewer", "a sewer", "Sewer",
      "You enter a sewer!",
      LIGHTGREY, BLUE,
      '3', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },

    { BRANCH_OSSUARY, NUM_BRANCHES, -1, -1, 1, 6,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_OSSUARY, DNGN_EXIT_OSSUARY, NUM_FEATURES,
      "Ossuary", "an ossuary", "Ossuary",
      "You enter an ossuary!",
      WHITE, YELLOW,
      '4', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },

    { BRANCH_BAILEY, NUM_BRANCHES, -1, -1, 1, 11,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_BAILEY, DNGN_EXIT_BAILEY, NUM_FEATURES,
      "Bailey", "a bailey", "Bailey",
      "You enter a bailey!",
      WHITE, LIGHTRED,
      '5', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#if TAG_MAJOR_VERSION > 34

    { BRANCH_GAUNTLET, NUM_BRANCHES, -1, -1, 1, 15,
      brflag::no_x_level_travel | brflag::no_items | brflag::fully_map,
      DNGN_ENTER_GAUNTLET, DNGN_EXIT_GAUNTLET, DNGN_EXIT_THROUGH_ABYSS,
      "Gauntlet", "a Gauntlet", "Gauntlet",
      "You enter a gauntlet!",
      BLACK, BLACK,
      '6', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif

    { BRANCH_ICE_CAVE, NUM_BRANCHES, -1, -1, 1, 15,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_ICE_CAVE, DNGN_EXIT_ICE_CAVE, NUM_FEATURES,
      "Ice Cave", "an ice cave", "IceCv",
      "You enter an ice cave!",
      BLUE, WHITE,
#if TAG_MAJOR_VERSION == 34
      '6', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif
#if TAG_MAJOR_VERSION > 34
      '7', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif

    { BRANCH_VOLCANO, NUM_BRANCHES, -1, -1, 1, 14,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_VOLCANO, DNGN_EXIT_VOLCANO, NUM_FEATURES,
      "Volcano", "a volcano", "Volcano",
      "You enter a volcano!",
      RED, RED,
#if TAG_MAJOR_VERSION == 34
      '7', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif
#if TAG_MAJOR_VERSION > 34
      '8', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif

    { BRANCH_WIZLAB, NUM_BRANCHES, -1, -1, 1, 24,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_WIZLAB, DNGN_EXIT_WIZLAB, NUM_FEATURES,
      "Wizlab", "a wizard's laboratory", "WizLab",
      "You enter a wizard's laboratory!",
      LIGHTGREY, BROWN, // set per-map
#if TAG_MAJOR_VERSION == 34
      '8', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif
#if TAG_MAJOR_VERSION > 34
      '9', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif
#if TAG_MAJOR_VERSION == 34

    { BRANCH_DEPTHS, BRANCH_DUNGEON, 12, 12, 4, 22,
      brflag::none,
      DNGN_ENTER_DEPTHS, DNGN_EXIT_DEPTHS, NUM_FEATURES,
      "Depths", "the Depths", "Depths",
      nullptr,
      LIGHTGREY, BROWN,
      'U', {}, branch_noise::normal, 10,
      {BRANCH_VAULTS, BRANCH_SLIME} },
#endif

    { BRANCH_DESOLATION, NUM_BRANCHES, -1, -1, 1, 20,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_DESOLATION, DNGN_EXIT_DESOLATION, NUM_FEATURES, // TODO
      "Desolation", "the Desolation of Salt", "Desolation",
      "You enter a great desolation of salt!",
      LIGHTGREY, BROWN, // TODO
#if TAG_MAJOR_VERSION == 34
      '9', {}, branch_noise::loud, DEFAULT_MON_DIE_SIZE,
      {} },
#endif
#if TAG_MAJOR_VERSION > 34
      '0', {}, branch_noise::loud, DEFAULT_MON_DIE_SIZE,
      {} },
#endif
#if TAG_MAJOR_VERSION == 34

    { BRANCH_GAUNTLET, NUM_BRANCHES, -1, -1, 1, 15,
      brflag::no_x_level_travel | brflag::no_items | brflag::fully_map,
      DNGN_ENTER_GAUNTLET, DNGN_EXIT_GAUNTLET, DNGN_EXIT_THROUGH_ABYSS,
      "Gauntlet", "a Gauntlet", "Gauntlet",
      "You enter a gauntlet!",
      BLACK, BLACK,
      '!', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif

    { BRANCH_ARENA, NUM_BRANCHES, -1, -1, 1, 0,
      brflag::no_x_level_travel | brflag::no_items | brflag::fully_map,
      DNGN_ENTER_ARENA, DNGN_EXIT_ARENA, NUM_FEATURES,
      "Arena", "the Arena", "Arena",
      "You enter Okawaru's Arena!",
      BLACK, BLACK,
#if TAG_MAJOR_VERSION == 34
      '"', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#else
      '!', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {} },
#endif

    { BRANCH_CRUCIBLE, NUM_BRANCHES, -1, -1, 1, 0,
      brflag::no_x_level_travel | brflag::no_items | brflag::fully_map,
      DNGN_ENTER_CRUCIBLE, DNGN_EXIT_CRUCIBLE, NUM_FEATURES,
      "Crucible", "the Crucible of Flesh", "Crucible",
      "You are dragged down into the Crucible of Flesh!",
      BLACK, BLACK,
      '@', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {}
    },

    { BRANCH_NECROPOLIS, NUM_BRANCHES, -1, -1, 1, 0,
      brflag::no_x_level_travel | brflag::no_items | brflag::fully_map,
      DNGN_ENTER_NECROPOLIS, DNGN_EXIT_NECROPOLIS, NUM_FEATURES,
      "Necropolis", "the Necropolis", "Necropolis",
      "You enter an ornate necropolis!",
      MAGENTA, LIGHTGREY,
      '%', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {}
    },

    { BRANCH_GULCH, NUM_BRANCHES, -1, -1, 1, 20,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_GULCH, DNGN_EXIT_GULCH, NUM_FEATURES,
      "Gulch", "a gutter gulch", "Gulch",
      "You enter the Vaults' gutter gulch!",
      GREEN, LIGHTBLUE,
      '^', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {}
    },

    { BRANCH_XOM_ARENA, NUM_BRANCHES, -1, -1, 1, 0,
      brflag::no_x_level_travel | brflag::no_items | brflag::fully_map,
      DNGN_ENTER_XOM_ARENA, DNGN_EXIT_XOM_ARENA, NUM_FEATURES,
      "Arena?", "Xom's Arena of Wonders", "Arena?",
      "You are whisked away to a strange place.",
      BLACK, BLACK,
      '?', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {}
    },

    { BRANCH_CAMELOT, BRANCH_DUNGEON, 10, 12, 3, 12,
      brflag::none,
      DNGN_ENTER_CAMELOT, DNGN_EXIT_CAMELOT, NUM_FEATURES,
      "Camelot", "Camelot", "Camelot",
      "You pass beneath the chivalric banners of Camelot.",
      YELLOW, LIGHTGREY,
      'K', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DUNGEON }
    },

    { BRANCH_WITCH_WOOD, BRANCH_LAIR, 2, 4, 4, 15,
      brflag::none,
      DNGN_ENTER_WITCH_WOOD, DNGN_EXIT_WITCH_WOOD, NUM_FEATURES,
      "Witch-Wood", "the Witch-Wood", "WitchWood",
      "You step into the tangled, whispering canopy of the Witch-Wood.",
      GREEN, BROWN,
      'F', { RUNE_BRAMBLE }, branch_noise::quiet, DEFAULT_MON_DIE_SIZE,
      { BRANCH_LAIR }
    },

    { BRANCH_CRYSTAL_CASTLE, BRANCH_DEPTHS, 1, 2, 3, 21,
      brflag::none,
      DNGN_ENTER_CRYSTAL_CASTLE, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Crystal Castle", "the Crystal Castle", "CrystalCastle",
      "Prismatic light refracts across translucent walls as you enter the Crystal Castle.",
      LIGHTCYAN, WHITE,
      'B', { RUNE_CRYSTAL }, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DEPTHS }
    },

    { BRANCH_ICKY_CAVE, BRANCH_DUNGEON, 5, 8, 2, 7,
      brflag::none,
      DNGN_ENTER_ICKY_CAVE, DNGN_EXIT_CAMELOT, NUM_FEATURES,
      "Icky Cave", "the Icky Cave", "IckyCave",
      "A pungent wave of acid and ooze greets you as you descend into the Icky Cave.",
      LIGHTGREEN, GREEN,
      '1', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DUNGEON }
    },

    { BRANCH_TIDAL_CAVE, BRANCH_DUNGEON, 5, 8, 3, 8,
      brflag::none,
      DNGN_ENTER_TIDAL_CAVE, DNGN_EXIT_CAMELOT, NUM_FEATURES,
      "Tidal Cave", "the Tidal Cave", "TidalCave",
      "Cold salt spray echoes through the flooded grottoes of the Tidal Cave.",
      LIGHTBLUE, CYAN,
      '2', {}, branch_noise::loud, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DUNGEON }
    },

    { BRANCH_TROLL_CAVE, BRANCH_DUNGEON, 9, 12, 3, 12,
      brflag::none,
      DNGN_ENTER_TROLL_CAVE, DNGN_EXIT_CAMELOT, NUM_FEATURES,
      "Troll Cave", "the Troll Cave", "TrollCave",
      "Deep guttural bellows rumble through the boulder-strewn halls of the Troll Cave.",
      BROWN, LIGHTGREY,
      '3', {}, branch_noise::loud, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DUNGEON }
    },

    { BRANCH_SNOW_CASTLE, BRANCH_LAIR, 2, 4, 4, 15,
      brflag::none,
      DNGN_ENTER_SNOW_CASTLE, DNGN_EXIT_WITCH_WOOD, NUM_FEATURES,
      "Snow Castle", "the Snow Castle", "SnowCastle",
      "Biting polar gales howl across the glacial ramparts of the Snow Castle.",
      WHITE, LIGHTCYAN,
      '4', { RUNE_FROST }, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      { BRANCH_LAIR }
    },

    { BRANCH_LONELY_MOUNTAIN, BRANCH_LAIR, 2, 4, 4, 15,
      brflag::none,
      DNGN_ENTER_LONELY_MOUNTAIN, DNGN_EXIT_WITCH_WOOD, NUM_FEATURES,
      "Lonely Mountain", "the Lonely Mountain", "LonelyMountain",
      "Glittering veins of gold and ancient smoke linger inside the Lonely Mountain.",
      YELLOW, LIGHTRED,
      '5', { RUNE_HOARD }, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      { BRANCH_LAIR }
    },

    { BRANCH_ANTI_MAGIC_CAVE, BRANCH_VAULTS, 2, 3, 3, 20,
      brflag::none,
      DNGN_ENTER_ANTI_MAGIC_CAVE, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Anti-Magic Cave", "the Anti-Magic Cave", "AntiMagicCave",
      "A heavy, leaden hush dampens the arcane weave as you enter the Anti-Magic Cave.",
      LIGHTGREY, DARKGREY,
      '6', {}, branch_noise::quiet, DEFAULT_MON_DIE_SIZE,
      { BRANCH_VAULTS }
    },

    { BRANCH_DARK_CAVE, BRANCH_DEPTHS, 2, 3, 3, 23,
      brflag::none,
      DNGN_ENTER_DARK_CAVE, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Dark Cave", "the Dark Cave", "DarkCave",
      "Pitch-black gloom swallows your light as you step into the Dark Cave.",
      DARKGREY, MAGENTA,
      '7', {}, branch_noise::quiet, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DEPTHS }
    },

    { BRANCH_DRAGONS_LAIR, BRANCH_DEPTHS, 3, 4, 4, 25,
      brflag::none,
      DNGN_ENTER_DRAGONS_LAIR, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Dragon's Lair", "the Dragon's Lair", "DragonsLair",
      "Waves of volcanic heat and the thunderous roar of ancient wyrms shake the cavern!",
      LIGHTRED, RED,
      '8', { RUNE_WYRM }, branch_noise::loud, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DEPTHS }
    },

    { BRANCH_FROG_PORTAL, NUM_BRANCHES, -1, -1, 1, 15,
      brflag::no_x_level_travel | brflag::no_items,
      DNGN_ENTER_PORTAL_VAULT, DNGN_EXIT_PORTAL_VAULT, NUM_FEATURES,
      "Frog Portal", "a strange pocket realm", "FrogPortal",
      "You step through the shimmering rift into a pocket realm!",
      LIGHTGREEN, LIGHTCYAN,
      '+', {}, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      {}
    },

    { BRANCH_NUMENOR, BRANCH_ZOT, 1, 1, 3, 28,
      brflag::none,
      DNGN_ENTER_NUMENOR, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Numenor", "sunken Numenor", "Numenor",
      "Ancient marble colonnades rise from abyssal surf as you enter sunken Numenor.",
      LIGHTCYAN, BLUE,
      '9', { RUNE_SUNKEN }, branch_noise::loud, DEFAULT_MON_DIE_SIZE,
      { BRANCH_ZOT }
    },

    { BRANCH_RLYEH, BRANCH_ZOT, 2, 3, 4, 30,
      brflag::none,
      DNGN_ENTER_RLYEH, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "R'lyeh", "R'lyeh", "Rlyeh",
      "Impossible angles warp the horizon as cyclopean R'lyeh closes around you!",
      GREEN, LIGHTGREEN,
      '0', { RUNE_ELDRITCH }, branch_noise::quiet, DEFAULT_MON_DIE_SIZE,
      { BRANCH_ZOT }
    },

    { BRANCH_OLYMPUS, BRANCH_DEPTHS, 4, 4, 3, 28,
      brflag::none,
      DNGN_ENTER_OLYMPUS, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Mount Olympus", "Mount Olympus", "Olympus",
      "Thunder crackles along gleaming marble pillars atop Mount Olympus.",
      WHITE, YELLOW,
      '=', { RUNE_OLYMPIAN }, branch_noise::loud, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DEPTHS }
    },

    { BRANCH_ASGARD, BRANCH_DEPTHS, 4, 4, 3, 28,
      brflag::none,
      DNGN_ENTER_ASGARD, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Asgard", "Asgard", "Asgard",
      "Hoarfrost and war-horns greet you across the frosted halls of Asgard.",
      LIGHTBLUE, WHITE,
      '#', { RUNE_AESIR }, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DEPTHS }
    },

    { BRANCH_PYRAMIDAL_MOUND, BRANCH_DEPTHS, 4, 4, 3, 29,
      brflag::none,
      DNGN_ENTER_PYRAMIDAL_MOUND, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Pyramidal Mound", "the Pyramidal Mound", "PyramidalMound",
      "Blazing solar hieroglyphs seal the sandstone vaults of the Pyramidal Mound.",
      YELLOW, BROWN,
      '@', { RUNE_PHARAONIC }, branch_noise::quiet, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DEPTHS }
    },

    { BRANCH_MOUNT_MERU, BRANCH_DEPTHS, 4, 4, 3, 29,
      brflag::none,
      DNGN_ENTER_MOUNT_MERU, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Mount Meru", "Mount Meru", "MountMeru",
      "Radiant tempest clouds swirl around the golden terraces of Mount Meru.",
      LIGHTMAGENTA, YELLOW,
      '/', { RUNE_DEVIC }, branch_noise::normal, DEFAULT_MON_DIE_SIZE,
      { BRANCH_DEPTHS }
    },

    { BRANCH_THRONE_OF_CHAOS, BRANCH_ZOT, 5, 5, 2, 32,
      brflag::none,
      DNGN_ENTER_THRONE_OF_CHAOS, DNGN_EXIT_CRYSTAL_CASTLE, NUM_FEATURES,
      "Throne of Chaos", "the Throne of Chaos", "ThroneOfChaos",
      "Reality fractures in prismatic fire as you cross into the Throne of Chaos!",
      MAGENTA, LIGHTMAGENTA,
      ':', {}, branch_noise::loud, DEFAULT_MON_DIE_SIZE,
      { BRANCH_ZOT }
    },

};

/*
 * There's a few more constant data structures related to branches in
 * the early parts of branch.cc (Example: danger_branch_order)
 */
