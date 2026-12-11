# FrogCrawl Desktop & Container Packaging Guide

This directory holds FrogCrawl's desktop packaging assets paired with `.github/workflows/frogcrawl-release.yml`.

## Release Artifacts Produced on Every `v*` Tag

| Platform | Asset Filename | Contents | Save Directory |
|---|---|---|---|
| **Linux x86_64 (Portable)** | `frogcrawl-vX.Y.Z-linux-x86_64.tar.xz` | `frogcrawl-tiles` (SDL2), `frogcrawl-console` (ncursesw), `dat/`, `settings/`, `docs/`, DejaVu fonts, launcher scripts, `.desktop` + SVG icon (built on Debian Bookworm glibc 2.36) | `~/.frogcrawl` |
| **Arch / Omarchy Linux** | `frogcrawl-bin-X.Y.Z-1-x86_64.pkg.tar.zst` | System-installed `/usr/bin/frogcrawl-tiles`, `/usr/bin/frogcrawl`, `/usr/share/frogcrawl/`, app launcher entry & hicolor icons | `~/.frogcrawl` |
| **macOS Universal (Tiles)** | `frogcrawl-vX.Y.Z-macos-universal-tiles.zip` | Signed universal (`arm64` + `x86_64`) `FrogCrawl.app` statically linked against official DCSS `contrib/` libs (zero Homebrew dylibs) | `~/.frogcrawl` |
| **macOS Universal (Console)** | `frogcrawl-vX.Y.Z-macos-universal-console.tar.gz` | Signed universal (`arm64` + `x86_64`) terminal `frogcrawl` binary + `.command` launcher + `dat/`/`settings/` | `~/.frogcrawl` |
| **Windows x86_64 (Portable)** | `frogcrawl-vX.Y.Z-windows-x86_64.zip` | Static 64-bit `frogcrawl-tiles.exe` & `frogcrawl-console.exe` (MinGW-w64 + `contrib/`, zero external DLLs) + `dat/`/`settings/`/`saves/` | Portable `./saves/` |
| **WebTiles Container** | `ghcr.io/mattygpt/frogcrawl-webtiles:vX.Y.Z` (+ `:latest`) | Pinned Debian Bookworm + Python 3.11 + Tornado WebTiles server (`docker/Dockerfile.webtiles`) | `/var/lib/frogcrawl` volume |
| **Verification & Portal Feed** | `SHA256SUMS.txt` + `releases.json` | SHA-256 checksums for every archive + machine-readable metadata for `crawlband.org/frogcrawl` | — |

## Testing a Release Before Tagging (Dry-Run)

Trigger a full cross-platform dry-run via GitHub Actions without publishing a release or pushing to GHCR:

```sh
gh workflow run frogcrawl-release.yml \
  --repo MattyGPT/frogcrawl \
  -f release_tag=v0.2.0 \
  -f publish_release=false \
  -f push_ghcr=false
```

Inspect the uploaded `frogcrawl-release-bundle-v0.2.0` workflow artifact (including `SHA256SUMS.txt` and `releases.json`), then tag and push when ready:

```sh
git tag -a v0.2.0 -m "FrogCrawl v0.2.0"
git push origin v0.2.0
```

## Installing on Arch / Omarchy

Download `frogcrawl-bin-*.pkg.tar.zst` from GitHub Releases and install with `pacman`:

```sh
sudo pacman -U frogcrawl-bin-*.pkg.tar.zst
```

Launch **FrogCrawl** directly from the Omarchy app launcher (`Super + Space`) or run `frogcrawl-tiles` / `frogcrawl` from a terminal.
