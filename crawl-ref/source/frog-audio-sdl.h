/**
 * @file
 * @brief Procedural CC0 Stereo SFX Synthesizer for Offline SDL2 Tiles.
 *
 * Uses built-in SDL2 Audio (SDL_OpenAudioDevice, AUDIO_F32SYS) with zero
 * external audio files or SDL2_mixer dependency. Audio device initialization
 * is strictly lazy — nothing is opened while Options.frog_sfx is false.
 **/

#pragma once

#ifdef USE_TILE_LOCAL

#include "coord-def.h"

// Play a procedural SFX cue for a FrogCrawl FX event.
// `pos` is used for subtle stereo panning relative to `you.pos()`.
// `force` bypasses Options.frog_sfx (used for UI confirmation chimes).
void frog_audio_sdl_play(const char *kind, const coord_def &pos,
                         int val = 0, const char *detail = nullptr,
                         bool force = false);

// Close the SDL2 audio device if open (safe to call even if never opened).
void frog_audio_sdl_shutdown();

// Persist / restore local desktop UI/Audio/Juice preferences across runs.
void frog_ui_prefs_load();
void frog_ui_prefs_save();

#endif // USE_TILE_LOCAL
