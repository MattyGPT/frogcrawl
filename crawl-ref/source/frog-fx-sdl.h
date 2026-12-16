/**
 * @file
 * @brief Native OpenGL Combat Juice & VFX Renderer for Offline SDL2 Tiles.
 *
 * Provides non-blocking 60 FPS visual feedback:
 *  - Floating damage / crit / kill / spell / rune / level-up popups
 *  - Procedural 64x64 radial vignette (low-HP heartbeat + event edge flashes)
 *  - Damped micro-camera shake (clipped to dungeon viewport)
 *  - Elemental & impact particle bursts
 *  - Tile hit-flashes & boss/enemy wind-up telegraph rings
 **/

#pragma once

#ifdef USE_TILE_LOCAL

#include "coord-def.h"

class DungeonRegion;

// Emit a native SDL2 visual + audio FX event.
void frog_fx_sdl_emit(const char *kind, const coord_def &pos,
                      int val = 0, const char *detail = nullptr);

// Sync low-HP vignette & heartbeat cue with current player HP.
void frog_fx_sdl_sync_player_hp();

// Returns true when any active animation requires ~60 FPS tick redraws.
// Automatically returns false once effects settle so idle CPU usage is 0%.
bool frog_fx_sdl_needs_animation();

// Returns the current damped dungeon micro-shake offset in logical pixels.
void frog_fx_sdl_get_shake_offset(float *ox, float *oy);

// Render dungeon-space VFX (hit-flashes, wind-up rings, particles, radial
// vignette/edge flashes, and floating combat popups) inside the dungeon
// viewport scissor.
void frog_fx_sdl_render_dungeon(const DungeonRegion &dgn,
                                float shake_x, float shake_y);

// Clear all active transient effects (e.g. on level change / shutdown).
void frog_fx_sdl_clear();

// Release OpenGL textures owned by the FX renderer before GL shutdown.
void frog_fx_sdl_shutdown();

#endif // USE_TILE_LOCAL
