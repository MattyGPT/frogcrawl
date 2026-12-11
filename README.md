# FrogCrawl

**FrogCrawl** is a GPLv2+ fork of **Dungeon Crawl Stone Soup `0.35.0` ("Winds of Chaos")** that expands DCSS's tight tactical loop with multi-floor **FrogComposband** dungeon branches across every game tier, **10 balanced Frog Personalities**, iconic **Frog / Kimchi / BCadren** species & backgrounds, and the sharpest mechanical highs of **Kimchi Crawl** and **BCadrenCrawl**.

FrogCrawl is the sibling game to **[CrawlBand](https://crawlband.org)** ([`MattyGPT/crawlband`](https://github.com/MattyGPT/crawlband)):
- **CrawlBand** (`crawlband.org`) starts from Frog/FroxComposband and brings in DCSS `0.35` anti-tedium ergonomics, CC0 tiles, and Sprints in a client-side WASM PWA.
- **FrogCrawl** (`frogcrawl.crawlband.org`) starts from DCSS `0.35.0` and brings in multi-floor FrogComposband branches, personalities, and Kimchi/BCadren tactical depth on live WebTiles + native desktop builds.

---

## Attribution & License

- **Engine & Source Code (`GPL-2.0-or-later`):** Forked from **[Dungeon Crawl Stone Soup](https://github.com/crawl/crawl)** (`stone_soup-0.35` / `0.35.0`). See [`LICENSE`](LICENSE) and [`crawl-ref/CREDITS.txt`](crawl-ref/CREDITS.txt) for upstream copyright and contributor credits.
- **Artwork & Custom Tiles (`CC0-1.0`):** Uses DCSS's CC0 tile library (`rltiles/`) and original `CC0-1.0` FrogCrawl sprites shared cleanly with CrawlBand.
- **Design Inspirations (Clean-Room Implementation):**
  - **[FrogComposband](https://github.com/sulkasormi/frogcomposband)** & **[FroxComposband](https://github.com/Gliktch/froxcomposband)** — multi-floor dungeon world, personalities, iconic species & bosses (re-authored clean-room in DCSS C++/YAML/Lua; **zero** 1997 Angband C files enter this repository — see [`docs/CROSS_GAME_SYNC.md`](docs/CROSS_GAME_SYNC.md)).
  - **[Kimchi Crawl](https://github.com/kimchi-crawl/crawl)** — Altar Smashing, non-destructive slot-pressure pressure mechanics, streamlined combat hooks.
  - **[BCadrenCrawl](https://github.com/Bcadren/crawl)** — Dual-wielding extensions, branded caster staves, ranged sweet-spot & ricochet mechanics, Pakellas & elemental terrain interactions.

---

## Building Locally (Linux)

### Prerequisites

**Debian / Ubuntu (recommended / CI parity):**
```sh
sudo apt-get update && sudo apt-get install -y \
  build-essential bison flex pkg-config perl python3 python3-yaml \
  liblua5.4-dev libsqlite3-dev libncursesw5-dev libpng-dev zlib1g-dev ccache
# Optional (native SDL2 desktop TILES=1):
sudo apt-get install -y libsdl2-dev libsdl2-image-dev libsdl2-mixer-dev libfreetype6-dev fonts-dejavu
```

**Arch Linux / Omarchy (rolling release):**
DCSS `0.35.0` targets **Lua 5.4**. On rolling distros where system `lua` has moved to Lua 5.5, initialize the vendored `contrib/lua` submodule before building:
```sh
git submodule update --init crawl-ref/source/contrib/lua
```
When compiling with **GCC 16+**, pass `NOWERROR=y` (GCC 16 emits one new `-Wmaybe-uninitialized` warning in `tileweb.cc`).

### Compile & Test Gates

All commands run from `crawl-ref/source/`:

```sh
cd crawl-ref/source

# 1. Production WebTiles binary
make -j$(nproc) WEBTILES=1 NOWERROR=y
# (For dgamelaunch / Docker WebTiles servers, add USE_DGAMELAUNCH=1)

# 2. Static lint checks
util/checkwhite -n
util/unbrace -n
util/db_lint
util/tiledef_lint   # run after codegen/build

# 3. C++ Catch2 unit tests (67 test cases / 9,303 assertions at baseline)
make -j$(nproc) FULLDEBUG=1 NOWERROR=y catch2-tests

# 4. FULLDEBUG WebTiles binary & Lua integration smoke tests
make -j$(nproc) WEBTILES=1 FULLDEBUG=1 NOWERROR=y
TERM=dumb ./crawl -builddb
TERM=dumb ./crawl -test rune-gen
TERM=dumb ./crawl -test bstair-gen
TERM=dumb ./crawl -test mut_species
```

---

## Docker WebTiles Container

A pinned **Debian Bookworm + Python 3.11 + Tornado 6.4.2** WebTiles image builds and runs FrogCrawl cleanly without host Python or compiler drift:

```sh
docker build -f docker/Dockerfile.webtiles -t frogcrawl-webtiles:dev .
docker run --rm -p 8080:8080 frogcrawl-webtiles:dev
```

Game slots are configured in [`crawl-ref/source/webserver/games.d/frogcrawl.yaml`](crawl-ref/source/webserver/games.d/frogcrawl.yaml) (`frogcrawl-0.1`, `frogcrawl-sprint`, `frogcrawl-dev`).

---

## Governance & Cross-Game Sync

See [`docs/CROSS_GAME_SYNC.md`](docs/CROSS_GAME_SYNC.md) for the **GPLv2+ / CC0-1.0 vs. 1997 Angband license firewall**, `TAG_MAJOR_VERSION 34` save-compatibility rules, and the portal JSON catalog sync contract with [`MattyGPT/crawlband`](https://github.com/MattyGPT/crawlband).
