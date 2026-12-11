# FrogCrawl ↔ CrawlBand Cross-Game Sync & License Firewall

FrogCrawl (`MattyGPT/frogcrawl`) and CrawlBand (`MattyGPT/crawlband`, `https://crawlband.org`) are sibling roguelikes governed by a shared architectural decision record and cross-game sync protocol maintained in the CrawlBand repository:

- **Authoritative Governance Guide:** [`MattyGPT/crawlband/docs/design/cross_game_sync_and_repo_guide.md`](https://github.com/MattyGPT/crawlband/blob/main/docs/design/cross_game_sync_and_repo_guide.md)
- **Master Blueprint & Roadmap:** [`MattyGPT/crawlband/docs/design/frogcrawl_blueprint.md`](https://github.com/MattyGPT/crawlband/blob/main/docs/design/frogcrawl_blueprint.md)

---

## 1. Hard License Firewall (GPLv2+ / CC0-1.0 vs. 1997 Angband)

This repository is strictly **`GPL-2.0-or-later`** (forked from DCSS `0.35.0`), with original custom artwork dedicated **`CC0-1.0`**. CrawlBand retains ~70 legacy 1997 non-commercial Angband C source files. Therefore:

| Asset / Code | `CrawlBand` → `FrogCrawl` | `FrogCrawl` → `CrawlBand` |
|---|---|---|
| **Original `CC0-1.0` 32×32 Sprites** | Allowed (tracked in CC0 manifest) | Allowed (tracked in CC0 manifest) |
| **DCSS `0.35.0` CC0 `rltiles/`** *(excluding `TILES_UNDER_UNKNOWN_LICENSE.md`)* | Native to FrogCrawl | Allowed via CrawlBand's license-checked ingest |
| **Original Web Chrome / Procedural Audio (`crawlband.css`, `audio.js`)** | Allowed | Allowed |
| **Design Docs, Balance Specs, Public JSON Catalogs** | Allowed | Allowed |
| **DCSS / Kimchi / BCadren C++, Lua, YAML, `.des` Vaults (GPLv2+)** | Native to FrogCrawl | **FORBIDDEN** — never copy into CrawlBand |
| **Frog/FroxComposband Legacy C Files (`src/*.c`, 1997 Angband license)** | **FORBIDDEN** — never copy into FrogCrawl | Native to CrawlBand |

All FrogComposband-inspired branches, species, personalities, and uniques in FrogCrawl must be authored **clean-room** in DCSS C++/YAML/Lua.

---

## 2. Save-Compatibility Discipline (`TAG_MAJOR_VERSION 34`)

- Keep `TAG_MAJOR_VERSION` frozen at **`34`** across every `0.1.x` release in `crawl-ref/source/tag-version.h`; guard all additive fields with `TAG_MINOR_*` checks.
- Versioned WebTiles lobby slots live in [`crawl-ref/source/webserver/games.d/frogcrawl.yaml`](../crawl-ref/source/webserver/games.d/frogcrawl.yaml) (`frogcrawl-0.1`, `frogcrawl-sprint`, `frogcrawl-dev`). Never break active `frogcrawl-0.1` saves on patch updates.

---

## 3. Portal & Compendium Sync (`frogcrawl` → `crawlband.org`)

- Static portal & shared Compendium live on `crawlband.org` (Cloudflare Workers Static Assets).
- Releases export flat JSON snapshots via `scripts/build_frogcrawl_catalog.py` into `MattyGPT/crawlband`'s `site/data/frogcrawl/` (`summary.json`, `branches.json`, `builds.json`, `gods.json`, `spells.json`, `artifacts.json`, `monsters.json`, `sprints.json`, `releases.json`) via PR — never by direct push.
- Live WebTiles status is exposed at `https://frogcrawl.crawlband.org/api/live-games.json` and edge-cached by `crawlband.org`'s Worker at `/api/frogcrawl/live` so `crawlband.org` keeps `connect-src 'self'` locked down.
