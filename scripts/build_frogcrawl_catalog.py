#!/usr/bin/env python3
"""
FrogCrawl Compendium / Catalog JSON Exporter (`scripts/build_frogcrawl_catalog.py`).

Parses live FrogCrawl (DCSS 0.35.0 fork) source data directly from `crawl-ref/source/`:
  - `branch-data.h` (+ FrogCrawl branch metadata & `dat/descript/branches.txt`)
  - `dat/species/*.yaml` + `dat/jobs/*.yaml` + `dat/descript/{species,backgrounds}.txt`
    + FrogCrawl Personalities (`personality-data.h` when present, or canonical v0.1 table)
  - `art-data.txt` (+ FrogCrawl Artifact Sets & Branded Staves)
  - `dat/mons/*.yaml` (+ `dat/descript/monsters.txt`)
  - `spl-data.h` (+ `dat/descript/spells.txt`)
  - `god-type.h` / `dat/descript/gods.txt`
  - `dat/des/sprint/*.des`

Emits canonical JSON datasets matching `crawlband.org`'s shared Spoiler-Shielded
Compendium (`site/catalog.html`, `site/js/catalog.js`) and FrogCrawl portal
(`site/frogcrawl/index.html`, `site/js/frogcrawl.js`):
  summary.json, commentary.json, branches.json, builds.json, artifacts.json,
  monsters.json, spells.json, gods.json, sprints.json
"""

from __future__ import annotations

import argparse
import datetime
import json
import os
import re
import sys
from pathlib import Path

import yaml


# ---------------------------------------------------------------------------
# Verified CrawlBand CC0 Atlas Sprite Fallbacks (atlas_dngn/mon/item/player/custom)
# Used so every emitted entry renders a crisp 32x32 CC0 tile on crawlband.org
# immediately (until FrogCrawl ships its own merged portal atlas).
# ---------------------------------------------------------------------------

DEFAULT_FLOOR_WALL = {
    "BRANCH_DUNGEON": ({"a": 0, "c": 0, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 24, "r": 0, "tint": "FFFFFF"}),
    "BRANCH_TEMPLE": ({"a": 0, "c": 15, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 4, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_ORC": ({"a": 0, "c": 4, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 6, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_ELF": ({"a": 0, "c": 1, "r": 0, "tint": "E8F0FF"}, {"a": 0, "c": 28, "r": 0, "tint": "FFFFFF"}),
    "BRANCH_LAIR": ({"a": 0, "c": 4, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 5, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_SWAMP": ({"a": 0, "c": 7, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 16, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_SHOALS": ({"a": 0, "c": 14, "r": 0, "tint": "B8E4FF"}, {"a": 0, "c": 15, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_SNAKE": ({"a": 0, "c": 5, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 9, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_SPIDER": ({"a": 0, "c": 19, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 8, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_SLIME": ({"a": 0, "c": 16, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 7, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_VAULTS": ({"a": 0, "c": 1, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 25, "r": 0, "tint": "FFFFFF"}),
    "BRANCH_CRYPT": ({"a": 0, "c": 13, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 11, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_TOMB": ({"a": 0, "c": 13, "r": 0, "tint": "FFE4B5"}, {"a": 0, "c": 10, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_DEPTHS": ({"a": 0, "c": 2, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 26, "r": 0, "tint": "FFFFFF"}),
    "BRANCH_ZOT": ({"a": 0, "c": 21, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 8, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_ABYSS": ({"a": 0, "c": 20, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 14, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_PANDEMONIUM": ({"a": 0, "c": 20, "r": 0, "tint": "E0B8FF"}, {"a": 0, "c": 14, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_VESTIBULE": ({"a": 0, "c": 17, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 1, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_DIS": ({"a": 0, "c": 12, "r": 0, "tint": "D0D8E8"}, {"a": 0, "c": 29, "r": 0, "tint": "FFFFFF"}),
    "BRANCH_GEHENNA": ({"a": 0, "c": 17, "r": 0, "tint": "FF9880"}, {"a": 0, "c": 30, "r": 0, "tint": "FFFFFF"}),
    "BRANCH_COCYTUS": ({"a": 0, "c": 9, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 2, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_TARTARUS": ({"a": 0, "c": 19, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 26, "r": 0, "tint": "FFFFFF"}),
    "BRANCH_CAMELOT": ({"a": 0, "c": 1, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 28, "r": 0, "tint": "FFFFFF"}),
    "BRANCH_WITCH_WOOD": ({"a": 0, "c": 5, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 16, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_CRYSTAL_CASTLE": ({"a": 0, "c": 12, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 3, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_ICKY_CAVE": ({"a": 0, "c": 16, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 7, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_TIDAL_CAVE": ({"a": 0, "c": 14, "r": 0, "tint": "B8E4FF"}, {"a": 0, "c": 15, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_TROLL_CAVE": ({"a": 0, "c": 4, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 6, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_SNOW_CASTLE": ({"a": 0, "c": 9, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 2, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_LONELY_MOUNTAIN": ({"a": 0, "c": 13, "r": 0, "tint": "FFE4B5"}, {"a": 0, "c": 10, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_ANTI_MAGIC_CAVE": ({"a": 0, "c": 6, "r": 0, "tint": "C8D0D8"}, {"a": 0, "c": 11, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_DARK_CAVE": ({"a": 0, "c": 11, "r": 0, "tint": "9098B8"}, {"a": 0, "c": 12, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_DRAGONS_LAIR": ({"a": 0, "c": 17, "r": 0, "tint": "FF9880"}, {"a": 0, "c": 14, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_FROG_PORTAL": ({"a": 0, "c": 12, "r": 0, "tint": "A8FFC8"}, {"a": 0, "c": 3, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_NUMENOR": ({"a": 0, "c": 14, "r": 0, "tint": "A0E8FF"}, {"a": 0, "c": 15, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_RLYEH": ({"a": 0, "c": 16, "r": 0, "tint": "98FF98"}, {"a": 0, "c": 7, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_OLYMPUS": ({"a": 0, "c": 1, "r": 0, "tint": "FFF8E0"}, {"a": 0, "c": 10, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_ASGARD": ({"a": 0, "c": 9, "r": 0, "tint": "D8F0FF"}, {"a": 0, "c": 2, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_PYRAMIDAL_MOUND": ({"a": 0, "c": 13, "r": 0, "tint": "FFE8A0"}, {"a": 0, "c": 10, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_MOUNT_MERU": ({"a": 0, "c": 10, "r": 0, "tint": "FFE0FF"}, {"a": 0, "c": 4, "r": 1, "tint": "FFFFFF"}),
    "BRANCH_THRONE_OF_CHAOS": ({"a": 0, "c": 12, "r": 0, "tint": "E090FF"}, {"a": 0, "c": 3, "r": 1, "tint": "FFFFFF"}),
}

FROG_BRANCH_META = {
    "BRANCH_ICKY_CAVE": {
        "guardian": "The Icky Queen",
        "rewards": ["Alchemy Trove", "rCorr Gear"],
        "rec_xl": "XL 7-10",
    },
    "BRANCH_TIDAL_CAVE": {
        "guardian": "Grendel",
        "rewards": ["Curing & XP Potions", "Jewellery Cache"],
        "rec_xl": "XL 8-12",
    },
    "BRANCH_CAMELOT": {
        "guardian": "Arthur Pendragon",
        "rewards": ["Reforge Anvil", "Mirror Shield of Camelot", "Set Pieces"],
        "rec_xl": "XL 11-16",
    },
    "BRANCH_TROLL_CAVE": {
        "guardian": "Spulga",
        "rewards": ["Reforge Anvil", "Armourer Shops"],
        "rec_xl": "XL 11-16",
    },
    "BRANCH_WITCH_WOOD": {
        "guardian": "Gertrude & Shelob",
        "rewards": ["Bramble Rune", "Coven Grimoires", "Branded Staves"],
        "rec_xl": "XL 13-18",
    },
    "BRANCH_SNOW_CASTLE": {
        "guardian": "Utgard-Loke",
        "rewards": ["Frost Rune", "Cold Unrandarts"],
        "rec_xl": "XL 13-19",
    },
    "BRANCH_LONELY_MOUNTAIN": {
        "guardian": "Smaug the Golden",
        "rewards": ["Hoard Rune", "Arkenstone of Thrain", "Gold Hoard"],
        "rec_xl": "XL 14-20",
    },
    "BRANCH_CRYSTAL_CASTLE": {
        "guardian": "The Diamond Dragon",
        "rewards": ["Crystal Rune", "Diamond Edge", "Archmage Set"],
        "rec_xl": "XL 18-25",
    },
    "BRANCH_ANTI_MAGIC_CAVE": {
        "guardian": "Golem Forgemaster",
        "rewards": ["Reforge Anvil", "Antimagic Forge"],
        "rec_xl": "XL 17-23",
    },
    "BRANCH_DARK_CAVE": {
        "guardian": "Null the Living Void",
        "rewards": ["Shadowstalker Trove", "Shrunk 4-Tile LOS"],
        "rec_xl": "XL 19-25",
    },
    "BRANCH_DRAGONS_LAIR": {
        "guardian": "Ancalagon the Black",
        "rewards": ["Wyrm Rune", "Multi-Hued Dragon Scales"],
        "rec_xl": "XL 21-27",
    },
    "BRANCH_FROG_PORTAL": {
        "guardian": "7 Timed Portal Bosses",
        "rewards": ["Warrens / Hideout / Chameleon / Eyrie / Old Castle / Battlefield / Disaster Area"],
        "rec_xl": "XL 5-25",
    },
    "BRANCH_NUMENOR": {
        "guardian": "Jormungand",
        "rewards": ["Sunken Rune", "Drowned Relics"],
        "rec_xl": "XL 25-27",
    },
    "BRANCH_RLYEH": {
        "guardian": "Great Cthulhu",
        "rewards": ["Eldritch Rune", "Purified Mutation Catalyst"],
        "rec_xl": "XL 26-27",
    },
    "BRANCH_OLYMPUS": {
        "guardian": "Zeus",
        "rewards": ["Olympian Rune", "Olympian Set Capstone"],
        "rec_xl": "XL 24-27",
    },
    "BRANCH_ASGARD": {
        "guardian": "Odin",
        "rewards": ["Aesir Rune", "Asgardian Armaments"],
        "rec_xl": "XL 24-27",
    },
    "BRANCH_PYRAMIDAL_MOUND": {
        "guardian": "Amun",
        "rewards": ["Pharaonic Rune", "Archmage Set Capstone"],
        "rec_xl": "XL 24-27",
    },
    "BRANCH_MOUNT_MERU": {
        "guardian": "Indra",
        "rewards": ["Devic Rune", "Celestial Relics"],
        "rec_xl": "XL 24-27",
    },
    "BRANCH_THRONE_OF_CHAOS": {
        "guardian": "Oberon & The Serpent of Chaos",
        "rewards": ["Serpent Slayer Crown (Chaos Ascended)"],
        "rec_xl": "XL 27 (Orb or 5+ Runes)",
    },
}

ARTIFACT_SET_DEFS = [
    {
        "id": "golem_mech",
        "name": "Golem Mech-Panoply",
        "bonus_2pc": "+4 AC, rCorr, rF+",
        "bonus_3pc": "+8 AC, +20 Max HP, Clarity, halved Bunker cooldown",
        "pieces": ["UNRAND_GOLEM_PLATE", "UNRAND_GOLEM_HELM", "UNRAND_GOLEM_GAUNTLETS"],
    },
    {
        "id": "archmage_regalia",
        "name": "Archmage's Regalia",
        "bonus_2pc": "+15% Spellpower, +10 Max MP",
        "bonus_3pc": "+25% Spellpower, +18 Max MP, Wiz++",
        "pieces": ["UNRAND_ARCHMAGE_STAFF", "UNRAND_ARCHMAGE_ROBE", "UNRAND_ARCHMAGE_HAT"],
    },
    {
        "id": "olympian_aegis",
        "name": "Olympian Aegis",
        "bonus_2pc": "+4 Slay, rElec, Reflect",
        "bonus_3pc": "+4 EV, rC+, Lightning Retaliation",
        "pieces": ["UNRAND_OLYMPIAN_SPEAR", "UNRAND_MIRROR_SHIELD_CAMELOT", "UNRAND_OLYMPIAN_CLOAK"],
    },
    {
        "id": "shadowstalker_kit",
        "name": "Shadowstalker's Kit",
        "bonus_2pc": "Stealth++, See Invis",
        "bonus_3pc": "+5 EV, +20% stab damage, Shadow Step",
        "pieces": ["UNRAND_SHADOWSTALKER_DAGGER", "UNRAND_SHADOWSTALKER_ARMOUR", "UNRAND_SHADOWSTALKER_BOOTS"],
    },
]

CANONICAL_FROG_PERSONALITIES = [
    ("Ordinary", "Standard", "Pure baseline DCSS 0.35 balance with zero modifiers."),
    ("Mighty", "Martial", "+3 Str, -2 Int, -1 Dex, +10% HP, -10% MP, +1 Fighting/Armour/M&F/Axes, -2 Spellcasting/Hexes, -1 ER."),
    ("Shrewd", "Caster", "-2 Str, +3 Int, -10% HP, +15% MP, +2 Evocations/Spellcasting, -1 Fighting/Armour, faster evokers."),
    ("Hasty", "Tempo", "-1 Str/Int, +2 Dex, -10% HP, +1 Dodging/Short Blades/Ranged, -1 Armour, 0.9x move, +20% Zot clock, -1 Will early."),
    ("Patient", "Defense", "+1 Str/Int, -2 Dex, +15% HP, +10% MP, +1 Shields/Invoc/Stealth, -1 Dodging, 1.1x move, +2 AC, +1 Will, +20% regen."),
    ("Sneaky", "Stealth", "-1 Str, +2 Dex, -10% HP, +3 Stealth, +1 Short Blades/Hexes, -2 Armour/Shields, -20% noise, +15% stab damage."),
    ("Pious", "Divine", "-1 Str/Dex, +10% MP, +3 Invocations, -1 Weapons/Conjurations, +25% piety gain, cannot Altar Smash."),
    ("Chaotic", "Wild", "+1 Str/Int/Dex, +1 Spellcasting/Evocations, -1 Shields, Wild Magic 1, chaotic twist affinity."),
    ("Lucky", "Gambler", "-2 Str/Int/Dex, -5% HP/MP, +1 all trainable aptitudes, +5% EV edge, +15% loot quality weight."),
    ("Fragile", "Challenge", "+2 Int/Dex, -25% HP, +15% MP, +2 All Magic/Dodging/Stealth, +10% XP gain, [Fragile] challenge badge."),
]


def parse_descript_db(path: Path) -> dict[str, str]:
    """Parse DCSS `dat/descript/*.txt` key/value text databases (%%%% delimited)."""
    entries: dict[str, str] = {}
    if not path.is_file():
        return entries
    text = path.read_text(encoding="utf-8", errors="replace")
    for block in text.split("%%%%"):
        lines = [ln for ln in block.splitlines() if not ln.lstrip().startswith("#")]
        while lines and not lines[0].strip():
            lines.pop(0)
        if not lines:
            continue
        key = lines[0].strip()
        body = " ".join(ln.strip() for ln in lines[1:] if ln.strip())
        if key:
            entries[key.lower()] = body
    return entries


def strip_c_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def detect_version(source_dir: Path) -> str:
    """Read FrogCrawl version tag from util/release_ver or default to 1.4.1."""
    for candidate in [source_dir / "util" / "release_ver", source_dir.parent.parent / "VERSION"]:
        if candidate.is_file():
            val = candidate.read_text(encoding="utf-8", errors="replace").strip()
            if val:
                return val
    return "1.4.1"


def parse_branches(source_dir: Path) -> list[dict]:
    """Parse `branch-data.h` structs cleanly into FrogCrawl portal `branches.json`."""
    header = source_dir / "branch-data.h"
    descs = parse_descript_db(source_dir / "dat" / "descript" / "branches.txt")
    if not header.is_file():
        return []

    raw = strip_c_comments(header.read_text(encoding="utf-8", errors="replace"))
    # Strip #if TAG_MAJOR_VERSION == 34 deprecated single-branch stubs only if depth == 0
    pattern = re.compile(
        r"\{\s*(BRANCH_[A-Z0-9_]+)\s*,\s*(BRANCH_[A-Z0-9_]+|NUM_BRANCHES)\s*,\s*"
        r"(-?\d+)\s*,\s*(-?\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,.*?"
        r'"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,'
        r".*?\{\s*([^}]*)\}",
        re.S,
    )

    out: list[dict] = []
    seen_br: set[str] = set()
    idx = 0
    for m in pattern.finditer(raw):
        br_id, parent_id, min_d, max_d, depth, abs_d, short_name, long_name, abbrev, runes_raw = m.groups()
        floors = int(depth)
        abs_depth = int(abs_d)
        if floors <= 0 or br_id in seen_br or br_id in ("BRANCH_BLADE", "BRANCH_FOREST", "BRANCH_LABYRINTH", "BRANCH_DWARF"):
            continue
        seen_br.add(br_id)
        idx += 1
        is_frog = br_id in FROG_BRANCH_META or br_id.startswith("BRANCH_FROG_")
        frog_meta = FROG_BRANCH_META.get(br_id, {})
        runes = [r.strip() for r in runes_raw.split(",") if r.strip().startswith("RUNE_")]
        rune_label = runes[0].replace("RUNE_", "").replace("_", " ").title() + " Rune" if runes else None

        if abs_depth <= 5:
            tier, tier_key, rec_xl = "Tier 1 · Core Spine", "spine", "XL 1-14"
        elif abs_depth <= 12:
            tier, tier_key, rec_xl = "Tier 2 · Mid Dungeon", "mid", "XL 10-15"
        elif abs_depth <= 17:
            tier, tier_key, rec_xl = "Tier 3 · Lair & S-Branches", "lair", "XL 13-18"
        elif abs_depth <= 25:
            tier, tier_key, rec_xl = "Tier 4 · Vaults & Depths", "depths", "XL 18-25"
        else:
            tier, tier_key, rec_xl = "Tier 5 · Extended", "extended", "XL 25-27"
        if frog_meta.get("rec_xl"):
            rec_xl = frog_meta["rec_xl"]

        parent_clean = (
            "Start"
            if parent_id == "NUM_BRANCHES"
            else parent_id.replace("BRANCH_FROG_", "").replace("BRANCH_", "").replace("_", " ").title()
        )
        if int(min_d) > 0:
            parent_str = f"{parent_clean}:{min_d}-{max_d}" if min_d != max_d else f"{parent_clean}:{min_d}"
        else:
            parent_str = parent_clean

        floor_sp, wall_sp = DEFAULT_FLOOR_WALL.get(
            br_id,
            ({"a": 0, "c": 0, "r": 0, "tint": "FFFFFF"}, {"a": 0, "c": 24, "r": 0, "tint": "FFFFFF"}),
        )
        desc = descs.get(long_name.lower()) or descs.get(short_name.lower()) or ""
        rewards = [rune_label] if rune_label else []
        if br_id == "BRANCH_ZOT":
            rewards.append("Orb of Zot")
        elif br_id == "BRANCH_ORC":
            rewards.append("Shops")
        elif br_id == "BRANCH_TEMPLE":
            rewards.append("Altars")
        for r_item in frog_meta.get("rewards", []):
            if r_item not in rewards:
                rewards.append(r_item)

        out.append(
            {
                "id": idx,
                "slug": br_id.replace("BRANCH_", "").lower(),
                "enum": br_id,
                "name": short_name,
                "long_name": long_name,
                "abbrev": abbrev,
                "origin": "FROG" if is_frog else "DCSS",
                "release": "v0.1",
                "tier": tier,
                "tier_key": tier_key,
                "parent": parent_str,
                "floors": floors,
                "min_depth": max(1, abs_depth),
                "max_depth": max(1, abs_depth + floors - 1),
                "rec_xl": rec_xl,
                "rune": rune_label,
                "rewards": rewards,
                "guardian_name": frog_meta.get("guardian"),
                "artifact_name": rune_label,
                "hint": desc[:260] if desc else f"{long_name} ({floors} floor{'s' if floors != 1 else ''}, attached at {parent_str}).",
                "reward": ", ".join(rewards) if rewards else f"{floors}-floor branch exploration & loot",
                "spoiler": abs_depth >= 21 or br_id in ("BRANCH_ZOT", "BRANCH_PANDEMONIUM", "BRANCH_TOMB"),
                "floor_sprite": floor_sp,
                "wall_sprite": wall_sp,
            }
        )
    return out


def parse_builds(source_dir: Path) -> dict:
    """Parse `dat/species/*.yaml`, `dat/jobs/*.yaml`, and FrogCrawl Personalities."""
    sp_descs = parse_descript_db(source_dir / "dat" / "descript" / "species.txt")
    job_descs = parse_descript_db(source_dir / "dat" / "descript" / "backgrounds.txt")

    races: list[dict] = []
    sp_dir = source_dir / "dat" / "species"
    if sp_dir.is_dir():
        idx = 0
        for p in sorted(sp_dir.glob("*.yaml")):
            if p.name.startswith("deprecated-"):
                continue
            data = yaml.safe_load(p.read_text(encoding="utf-8"))
            if not isinstance(data, dict) or not data.get("name"):
                continue
            if data.get("difficulty") is False:
                continue
            idx += 1
            name = str(data["name"])
            diff = str(data.get("difficulty") or "Intermediate")
            badge = "Starter" if diff == "Simple" else ("Challenge" if diff == "Advanced" else "Exotic")
            apts = data.get("aptitudes") or {}
            hp_mod = apts.get("hp", 0)
            mp_mod = apts.get("mp_mod", 0)
            xp_mod = apts.get("xp", 0)
            summary = f"Str {data.get('str', '?')} / Int {data.get('int', '?')} / Dex {data.get('dex', '?')} · HP {hp_mod:+d} · MP {mp_mod:+d} · XP {xp_mod:+d}."
            flavor = sp_descs.get(name.lower(), "")
            races.append(
                {
                    "id": idx,
                    "enum": data.get("enum", ""),
                    "short_name": data.get("short_name", ""),
                    "name": name,
                    "group": f"{diff} Species",
                    "badge": badge,
                    "size": data.get("size", "medium"),
                    "aptitudes": apts,
                    "desc": f"{summary} {flavor}".strip()[:420],
                    "sprite": {"a": 3, "c": 20, "r": 0, "tint": "FFFFFF"},
                }
            )

    # Append FrogCrawl 3rd-Axis Personalities (parsed live from frogcrawl.cc!)
    frog_cc = source_dir / "frogcrawl.cc"
    pers_list: list[tuple[str, str, str]] = []
    if frog_cc.is_file():
        raw_cc = strip_c_comments(frog_cc.read_text(encoding="utf-8", errors="replace"))
        p_pat = re.compile(
            r'PERS_[A-Z_]+\s*,\s*"([^"]+)"\s*,\s*"[^"]+"\s*,\s*"([^"]+)"\s*,'
            r'[^"]*"([^"]+)"',
            re.S,
        )
        for pm in p_pat.finditer(raw_cc):
            pers_list.append((pm.group(1), pm.group(2), pm.group(3)))
    if not pers_list:
        pers_list = CANONICAL_FROG_PERSONALITIES

    for offset, (pname, pbadge, pdesc) in enumerate(pers_list, start=101):
        races.append(
            {
                "id": offset,
                "name": f"{pname} (Personality)",
                "group": "Frog Personality (3rd Axis)",
                "badge": pbadge,
                "desc": pdesc,
                "sprite": {"a": 2, "c": 16, "r": 2, "tint": "79BF95"},
            }
        )

    classes: list[dict] = []
    job_dir = source_dir / "dat" / "jobs"
    if job_dir.is_dir():
        idx = 0
        for p in sorted(job_dir.glob("*.yaml")):
            if p.name.startswith("deprecated-"):
                continue
            data = yaml.safe_load(p.read_text(encoding="utf-8"))
            if not isinstance(data, dict) or not data.get("name"):
                continue
            idx += 1
            name = str(data["name"])
            cat = str(data.get("category") or "Adventurer")
            badge = "Starter" if cat in ("Warrior", "Zealot") else "Exotic"
            flavor = job_descs.get(name.lower(), "")
            spells = [s.replace("SPELL_", "").replace("_", " ").title() for s in (data.get("spells") or [])]
            spell_note = f" Starts with: {', '.join(spells[:4])}." if spells else ""
            classes.append(
                {
                    "id": idx,
                    "enum": data.get("enum", ""),
                    "short_name": data.get("short_name", ""),
                    "name": name,
                    "category": cat,
                    "badge": badge,
                    "skills": data.get("skills") or {},
                    "desc": f"{cat} background (Str {data.get('str', 0):+d} / Int {data.get('int', 0):+d} / Dex {data.get('dex', 0):+d}).{spell_note} {flavor}".strip()[:420],
                    "sprite": {"a": 2, "c": 22, "r": 24, "tint": "FFFFFF"},
                }
            )

    return {"races": races, "classes": classes}


def parse_artifacts(source_dir: Path) -> dict:
    """Parse `art-data.txt` unrandarts and PR-2 FrogCrawl Artifact Sets into `artifacts.json`."""
    art_file = source_dir / "art-data.txt"
    piece_to_set: dict[str, tuple[str, str]] = {}
    for sdef in ARTIFACT_SET_DEFS:
        for enum_name in sdef["pieces"]:
            piece_to_set[enum_name] = (sdef["id"], sdef["name"])

    items: list[dict] = []
    if art_file.is_file():
        text = art_file.read_text(encoding="utf-8", errors="replace")
        blocks = re.split(r"\n\s*\n", text)
        idx = 0
        for blk in blocks:
            fields: dict[str, str] = {}
            cur_key = None
            for line in blk.splitlines():
                if not line.strip() or line.lstrip().startswith("#"):
                    continue
                if line[0].isspace() or line.startswith("+"):
                    if cur_key:
                        fields[cur_key] += " " + line.lstrip("+ ").strip()
                    continue
                if ":" in line:
                    k, v = line.split(":", 1)
                    cur_key = k.strip().upper()
                    fields[cur_key] = v.strip()
            name = fields.get("NAME", "")
            if not name or name.startswith("DUMMY") or "deleted" in fields.get("BOOL", "").lower():
                continue
            idx += 1
            enum_val = "UNRAND_" + fields.get("ENUM", "").strip().upper() if fields.get("ENUM") else ""
            set_id, set_name = piece_to_set.get(enum_val, (None, None))
            obj = fields.get("OBJ", "OBJ_MISCELLANY/0")
            base_cls = obj.split("/", 1)[0].replace("OBJ_", "").title()
            flags: list[str] = []
            if fields.get("BRAND"):
                flags.append(fields["BRAND"])
            if fields.get("BOOL"):
                flags.extend(f.strip().upper() for f in fields["BOOL"].split(",") if f.strip())
            if fields.get("INSCRIP"):
                flags.append(fields["INSCRIP"])
            desc = fields.get("DESCRIP") or fields.get("DBRAND") or ""
            plus_val = fields.get("PLUS", "0")
            items.append(
                {
                    "id": idx,
                    "enum": enum_val,
                    "name": name,
                    "slot": base_cls,
                    "depth": 15,
                    "rarity": 1,
                    "ac": 0,
                    "damage": plus_val,
                    "to_h": 0,
                    "to_d": 0,
                    "to_a": 0,
                    "weight": 0,
                    "flags": flags[:10],
                    "desc": desc[:380],
                    "tier": "deep",
                    "set_id": set_id,
                    "set_name": set_name,
                    "spoiler": True,
                    "sprite": {"a": 2, "c": 18, "r": 22, "tint": "FFFFFF"},
                }
            )

    return {"sets": ARTIFACT_SET_DEFS, "items": items}


def parse_monsters(source_dir: Path) -> list[dict]:
    """Parse `dat/mons/*.yaml` directly (clean DCSS 0.35.0 source of truth!)."""
    mon_dir = source_dir / "dat" / "mons"
    descs = parse_descript_db(source_dir / "dat" / "descript" / "monsters.txt")
    out: list[dict] = []
    if not mon_dir.is_dir():
        return out

    idx = 0
    for p in sorted(mon_dir.glob("*.yaml")):
        data = yaml.safe_load(p.read_text(encoding="utf-8"))
        if not isinstance(data, dict) or not data.get("name"):
            continue
        flags = [str(f) for f in (data.get("flags") or [])]
        if "cant_spawn" in flags or "unfinished" in flags:
            continue
        name = str(data["name"])
        hd = int(data.get("hd") or 1)
        lname = name.lower()
        if hd > 50 or lname.startswith("test ") or lname in ("training dummy", "god wrath avatar", "program bug"):
            continue
        idx += 1
        glyph = data.get("glyph") or {}
        hp = max(1, int(data.get("hp_10x") or 10) // 10)
        is_unique = "unique" in flags
        holiness = data.get("holiness") or ["natural"]
        family = str(holiness[0]).replace("_", " ").title() if isinstance(holiness, list) and holiness else "Monster"
        band = "Early (HD 1-8)" if hd <= 8 else ("Mid (HD 9-16)" if hd <= 16 else "Deep (HD 17+)")
        out.append(
            {
                "id": idx,
                "name": name,
                "char": str(glyph.get("char") or "?"),
                "level": hd,
                "depth_band": band,
                "hp": str(hp),
                "ac": int(data.get("ac") or 0),
                "ev": int(data.get("ev") or 0),
                "speed": f"{data.get('speed', 10)} aut",
                "xp": int(data.get("exp") or 0),
                "unique": is_unique,
                "crawlband_new": "frog_custom" in flags,
                "family": family,
                "spoiler": is_unique or hd >= 18,
                "traits": [t for t in flags if t in ("flies", "see_invis", "invis", "speaks", "fighter", "archer", "warm_blood")][:6],
                "blows": [],
                "spells": [str(data["spells"])] if data.get("spells") else [],
                "flags": flags[:10],
                "desc": descs.get(name.lower(), "")[:320],
                "sprite": {"a": 1, "c": 11, "r": 8, "tint": "FFFFFF"},
            }
        )
    return out


def parse_spells(source_dir: Path) -> list[dict]:
    """Parse `spl-data.h` player/monster spell entries."""
    spl_file = source_dir / "spl-data.h"
    descs = parse_descript_db(source_dir / "dat" / "descript" / "spells.txt")
    if not spl_file.is_file():
        return []

    raw = strip_c_comments(spl_file.read_text(encoding="utf-8", errors="replace"))
    pat = re.compile(
        r'\{\s*(SPELL_[A-Z0-9_]+)\s*,\s*"([^"]+)"\s*,\s*([^,]+),\s*([^,]+),\s*(\d+)\s*,\s*(\d+)\s*,',
        re.S,
    )
    out: list[dict] = []
    idx = 0
    for m in pat.finditer(raw):
        enum_id, name, schools_raw, flags_raw, level_s, cap_s = m.groups()
        if "spflag::monster" in flags_raw or "spflag::testing" in flags_raw:
            continue
        idx += 1
        schools = [s.strip().replace("spschool::", "").title() for s in schools_raw.split("|") if "spschool::" in s]
        out.append(
            {
                "id": idx,
                "enum": enum_id,
                "name": name,
                "level": int(level_s),
                "power_cap": int(cap_s),
                "schools": schools,
                "desc": descs.get(name.lower() + " spell", descs.get(name.lower(), ""))[:340],
            }
        )
    return out


def parse_gods(source_dir: Path) -> list[dict]:
    """Parse `god-type.h` + `dat/descript/gods.txt` into `gods.json`."""
    god_h = source_dir / "god-type.h"
    descs = parse_descript_db(source_dir / "dat" / "descript" / "gods.txt")
    if not god_h.is_file():
        return []
    raw = strip_c_comments(god_h.read_text(encoding="utf-8", errors="replace"))
    enums = re.findall(r"\b(GOD_[A-Z0-9_]+)\b", raw)
    seen: set[str] = set()
    out: list[dict] = []
    idx = 0
    for ge in enums:
        if ge in seen or ge in ("GOD_NO_GOD", "GOD_RANDOM", "GOD_NAMELESS", "GOD_ECUMENICAL", "NUM_GODS"):
            continue
        seen.add(ge)
        idx += 1
        pretty = (
            "Bahamut & Tiamat"
            if ge == "GOD_BAHAMUT_TIAMAT"
            else ge.replace("GOD_", "").replace("_", " ").title()
        )
        desc = descs.get(pretty.lower(), "")
        gflags = ["ZERO_PIETY_DECAY"]
        if ge == "GOD_BAHAMUT_TIAMAT":
            gflags.append("BCADREN_V03")
        elif ge == "GOD_KIKUBAAQUDGHA":
            gflags.append("RITUAL_KIKU_V03")
        elif ge == "GOD_YREDELEMNUL":
            gflags.append("TWISTED_YRED_V03")
        elif ge == "GOD_PAKELLAS":
            gflags.append("FROGCRAWL_PAKELLAS")
        out.append(
            {
                "id": idx,
                "enum": ge,
                "name": pretty,
                "category": "BCadren / FrogCrawl v0.3 God" if ge == "GOD_BAHAMUT_TIAMAT" else "DCSS 0.35 / FrogCrawl God",
                "depth": 1,
                "notes": desc[:360] if desc else f"Deity {pretty} (zero piety decay in DCSS 0.35).",
                "flags": gflags,
                "sprite": {"a": 2, "c": 22, "r": 0, "tint": "79BF95"},
            }
        )
    return out


def parse_sprints(source_dir: Path) -> list[dict]:
    """Parse `dat/des/sprint/*.des` map headers into `sprints.json`."""
    sp_dir = source_dir / "dat" / "des" / "sprint"
    out: list[dict] = []
    if not sp_dir.is_dir():
        return out
    for p in sorted(sp_dir.glob("*.des")):
        txt = p.read_text(encoding="utf-8", errors="replace")
        m_name = re.search(r"^NAME:\s*(\S+)", txt, re.M)
        m_desc = re.search(r"^DESC:\s*(.+)$", txt, re.M)
        slug = m_name.group(1).strip() if m_name else p.stem
        title = m_desc.group(1).strip() if m_desc else p.stem.replace("_", " ").title()
        is_frog_sprint = any(
            k in slug
            for k in ("frog", "camelot", "serpent", "apex", "crucible", "rlyeh", "forge_of_sets", "ziggurat_blitz")
        )
        out.append(
            {
                "slug": slug,
                "name": title,
                "category": "FrogCrawl Sprint" if is_frog_sprint else "Classic Sprint",
                "duration": "15-30 min",
                "difficulty": "Standard",
                "tagline": f"Self-contained FrogCrawl Sprint ({p.name}).",
                "win_summary": "Claim the Orb and escape",
                "play_url": "https://frogcrawl.crawlband.org/",
                "sprite": {"a": 1, "c": 13, "r": 6, "tint": "79BF95"},
            }
        )
    return out


def write_json(path: Path, payload: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(payload, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8")


def main() -> int:
    ap = argparse.ArgumentParser(description="Export FrogCrawl (DCSS 0.35) sources to crawlband.org catalog JSON.")
    ap.add_argument("--source", required=True, help="Path to frogcrawl repo root or crawl-ref/source")
    ap.add_argument("--out", required=True, help="Output directory (e.g. site/data/frogcrawl)")
    args = ap.parse_args()

    src = Path(args.source).resolve()
    if (src / "crawl-ref" / "source").is_dir():
        src = src / "crawl-ref" / "source"
    if not (src / "branch-data.h").is_file():
        print(f"ERROR: could not find branch-data.h under {src}", file=sys.stderr)
        return 2

    out_dir = Path(args.out).resolve()
    version = detect_version(src)

    branches = parse_branches(src)
    builds = parse_builds(src)
    artifacts = parse_artifacts(src)
    monsters = parse_monsters(src)
    spells = parse_spells(src)
    gods = parse_gods(src)
    sprints = parse_sprints(src)

    commentary = {
        "branches": {
            "title": "FrogCrawl Multi-Branch World",
            "summary": f"Auto-exported directly from FrogCrawl ({version}) branch-data.h with Spoiler Shield and live F10 Tiles/ASCII parity.",
        },
        "builds": {
            "title": "Species, Backgrounds & 3rd-Axis Personalities",
            "summary": "Parsed directly from dat/species/*.yaml, dat/jobs/*.yaml, and FrogCrawl Personalities.",
        },
        "artifacts": {
            "title": "Unrandarts, Artifact Sets & Branded Staves",
            "summary": "Parsed directly from art-data.txt; endgame unrandarts are masked by the Spoiler Shield by default.",
        },
        "monsters": {
            "title": "Bestiary & Uniques",
            "summary": "Parsed directly from DCSS 0.35 dat/mons/*.yaml (HD 18+ and Uniques protected by Spoiler Shield).",
        },
        "gods": {
            "title": "Deities & Zero-Decay Piety",
            "summary": "All deities inherit DCSS 0.35 zero piety decay, plus FrogCrawl additions (Pakellas & Altar Smashing).",
        },
    }

    summary = {
        "game": "frogcrawl",
        "version": version,
        "upstream_base": "0.35.0",
        "generated_utc": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "counts": {
            "branches": len(branches),
            "v01_frog_branches": sum(1 for b in branches if b["origin"] == "FROG"),
            "species": sum(1 for r in builds["races"] if "Personality" not in r["group"]),
            "personalities": sum(1 for r in builds["races"] if "Personality" in r["group"]),
            "backgrounds": len(builds["classes"]),
            "builds": len(builds["races"]) + len(builds["classes"]),
            "artifacts": len(artifacts["items"]),
            "artifact_sets": len(artifacts["sets"]),
            "monsters": len(monsters),
            "spells": len(spells),
            "gods": len(gods),
            "sprints": len(sprints),
        },
    }

    write_json(out_dir / "summary.json", summary)
    write_json(out_dir / "commentary.json", commentary)
    write_json(out_dir / "branches.json", branches)
    write_json(out_dir / "builds.json", builds)
    write_json(out_dir / "artifacts.json", artifacts)
    write_json(out_dir / "monsters.json", monsters)
    write_json(out_dir / "spells.json", spells)
    write_json(out_dir / "gods.json", gods)
    write_json(out_dir / "sprints.json", sprints)

    print(f"FrogCrawl catalog exported to {out_dir}:")
    for k, v in summary["counts"].items():
        print(f"  {k:20s}: {v}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
