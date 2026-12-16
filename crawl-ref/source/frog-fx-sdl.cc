/**
 * @file
 * @brief Native OpenGL Combat Juice & VFX Renderer for Offline SDL2 Tiles.
 **/

#include "AppHdr.h"

#ifdef USE_TILE_LOCAL

#include "frog-fx-sdl.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "coord.h"
#include "frog-audio-sdl.h"
#include "glwrapper.h"
#include "options.h"
#include "player.h"
#include "state.h"
#include "stringutil.h"
#include "tilebuf.h"
#include "tilefont.h"
#include "tilereg-dgn.h"
#include "tilesdl.h"
#include "tiletex.h"
#include "windowmanager.h"

using std::max;
using std::min;
using std::string;
using std::vector;

namespace
{

constexpr int MAX_POPUPS       = 16;
constexpr int MAX_PARTICLES    = 96;
constexpr int MAX_TILE_FLASHES = 24;
constexpr int MAX_TELEGRAPHS   = 12;

constexpr unsigned int POPUP_DUR_MS      = 540;
constexpr unsigned int TILE_FLASH_DUR_MS = 160;
constexpr unsigned int TELEGRAPH_DUR_MS  = 460;
constexpr unsigned int LOW_HP_PULSE_MS   = 2100; // Animate ~2 heartbeats, then hold steady (0% idle CPU)

enum FxKind : uint8_t
{
    FX_HIT = 0,
    FX_CRIT,
    FX_KILL,
    FX_SPELL,
    FX_WINDUP,
    FX_LEVELUP,
    FX_RUNE,
    FX_ALTAR_SMASH,
    FX_REFORGE,
    FX_PLAYER_HURT,
    FX_OTHER,
};

struct PopupFx
{
    bool         active = false;
    bool         large = false;
    coord_def    gc;
    string       text;
    VColour      col;
    float        jitter_x = 0.0f;
    float        jitter_y = 0.0f;
    unsigned int start_ms = 0;
    unsigned int dur_ms = POPUP_DUR_MS;
};

struct ParticleFx
{
    bool         active = false;
    float        gx = 0.0f; // Fractional dungeon grid coordinates
    float        gy = 0.0f;
    float        vx = 0.0f; // Tiles / second
    float        vy = 0.0f;
    float        gravity = 0.0f;
    float        size = 3.0f;
    VColour      col;
    unsigned int start_ms = 0;
    unsigned int dur_ms = 320;
};

struct TileFlashFx
{
    bool         active = false;
    coord_def    gc;
    VColour      col;
    unsigned int start_ms = 0;
    unsigned int dur_ms = TILE_FLASH_DUR_MS;
};

struct TelegraphFx
{
    bool         active = false;
    coord_def    gc;
    VColour      col;
    unsigned int start_ms = 0;
    unsigned int dur_ms = TELEGRAPH_DUR_MS;
};

struct EdgeFlashFx
{
    bool         active = false;
    VColour      col;
    unsigned int start_ms = 0;
    unsigned int dur_ms = 160;
};

struct ShakeFx
{
    bool         active = false;
    float        amp = 0.0f;
    float        dir_x = 1.0f;
    float        dir_y = 0.35f;
    unsigned int start_ms = 0;
    unsigned int dur_ms = 100;
};

struct FxState
{
    PopupFx     popups[MAX_POPUPS];
    ParticleFx  particles[MAX_PARTICLES];
    TileFlashFx flashes[MAX_TILE_FLASHES];
    TelegraphFx telegraphs[MAX_TELEGRAPHS];
    EdgeFlashFx edge_flash;
    ShakeFx     shake;

    bool         low_hp_active = false;
    unsigned int low_hp_pulse_until_ms = 0;

    uint32_t     rng = 0x243f6a88u;
    uint32_t     popup_seq = 0;

    GenericTexture *vignette_tex = nullptr;
    bool            vignette_ready = false;
};

FxState g_fx;

static inline bool _juice_enabled()
{
    return Options.frog_combat_juice && !Options.reduce_animations;
}

static inline bool _shake_enabled()
{
    return _juice_enabled() && Options.frog_screen_shake;
}

static inline unsigned int _now_ms()
{
    return wm ? wm->get_ticks() : 0;
}

static inline float _rand01()
{
    uint32_t &s = g_fx.rng;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return static_cast<float>(s & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

static inline float _rand_range(float lo, float hi)
{
    return lo + (hi - lo) * _rand01();
}

static inline uint8_t _scale_alpha(uint8_t base_a, float factor)
{
    const float v = static_cast<float>(base_a) * max(0.0f, min(1.0f, factor));
    return static_cast<uint8_t>(max(0, min(255, static_cast<int>(v + 0.5f))));
}

static FxKind _parse_kind(const string &k)
{
    if (k == "hit")         return FX_HIT;
    if (k == "crit")        return FX_CRIT;
    if (k == "kill")        return FX_KILL;
    if (k == "spell")       return FX_SPELL;
    if (k == "windup")      return FX_WINDUP;
    if (k == "levelup")     return FX_LEVELUP;
    if (k == "rune")        return FX_RUNE;
    if (k == "altar_smash") return FX_ALTAR_SMASH;
    if (k == "reforge")     return FX_REFORGE;
    if (k == "player_hurt") return FX_PLAYER_HURT;
    return FX_OTHER;
}

static VColour _spell_colour(const string &d)
{
    if (d.find("fire") != string::npos || d.find("flame") != string::npos)
        return VColour(255, 136, 77, 255);
    if (d.find("ice") != string::npos || d.find("cold") != string::npos
        || d.find("frost") != string::npos)
    {
        return VColour(140, 234, 255, 255);
    }
    if (d.find("elec") != string::npos || d.find("air") != string::npos
        || d.find("lightning") != string::npos)
    {
        return VColour(184, 198, 255, 255);
    }
    if (d.find("pois") != string::npos || d.find("acid") != string::npos
        || d.find("alch") != string::npos)
    {
        return VColour(158, 232, 120, 255);
    }
    if (d.find("necro") != string::npos || d.find("death") != string::npos
        || d.find("shadow") != string::npos)
    {
        return VColour(198, 146, 255, 255);
    }
    return VColour(124, 224, 255, 255);
}

static VColour _kind_colour(FxKind kind, const string &detail_lower)
{
    switch (kind)
    {
    case FX_HIT:         return VColour(245, 206, 122, 255);
    case FX_CRIT:        return VColour(255, 114, 114, 255);
    case FX_KILL:        return VColour(255, 170, 94,  255);
    case FX_SPELL:       return _spell_colour(detail_lower);
    case FX_WINDUP:      return VColour(255, 148, 77,  255);
    case FX_LEVELUP:     return VColour(121, 217, 154, 255);
    case FX_RUNE:        return VColour(208, 179, 255, 255);
    case FX_ALTAR_SMASH: return VColour(255, 110, 110, 255);
    case FX_REFORGE:     return VColour(245, 206, 122, 255);
    case FX_PLAYER_HURT: return VColour(255, 84,  84,  255);
    default:             return VColour(235, 235, 235, 255);
    }
}

static string _format_popup(FxKind kind, int val, const char *detail)
{
    const string d = detail ? string(detail) : "";
    switch (kind)
    {
    case FX_HIT:
        return val > 0 ? make_stringf("-%d", val) : "";
    case FX_CRIT:
        return val > 0 ? make_stringf("CRIT -%d!", val) : "CRIT!";
    case FX_KILL:
        return !d.empty() ? d : "SLAIN!";
    case FX_SPELL:
        return val > 0 ? make_stringf("-%d", val) : d;
    case FX_WINDUP:
        return !d.empty() ? d : "WIND-UP!";
    case FX_LEVELUP:
        return val > 0 ? make_stringf("XL %d!", val) : "LEVEL UP!";
    case FX_RUNE:
        return !d.empty() ? uppercase_string(d) : "RUNE!";
    case FX_ALTAR_SMASH:
        return !d.empty() ? d : "ALTAR SMASHED!";
    case FX_REFORGE:
        return !d.empty() ? d : "REFORGED!";
    case FX_PLAYER_HURT:
        if (val <= 0)
            return "";
        if (you.hp_max > 0 && val * 4 >= you.hp_max)
            return make_stringf("OUCH -%d!", val);
        return make_stringf("-%d", val);
    default:
        return d;
    }
}

static void _spawn_popup(FxKind kind, const coord_def &gc, const string &text,
                         const VColour &col, bool large)
{
    if (text.empty())
        return;

    const unsigned int now = _now_ms();
    PopupFx *slot = nullptr;
    unsigned int oldest_age = 0;
    for (int i = 0; i < MAX_POPUPS; ++i)
    {
        if (!g_fx.popups[i].active)
        {
            slot = &g_fx.popups[i];
            break;
        }
        const unsigned int age = now - g_fx.popups[i].start_ms;
        if (!slot || age > oldest_age)
        {
            oldest_age = age;
            slot = &g_fx.popups[i];
        }
    }
    if (!slot)
        return;

    g_fx.popup_seq++;
    const float jx = static_cast<float>((static_cast<int>(g_fx.popup_seq * 13) % 21) - 10);
    const float jy = static_cast<float>((static_cast<int>(g_fx.popup_seq * 7) % 13) - 6);

    slot->active   = true;
    slot->large    = large;
    slot->gc       = gc;
    slot->text     = text;
    slot->col      = col;
    slot->jitter_x = jx;
    slot->jitter_y = jy;
    slot->start_ms = now;
    slot->dur_ms   = (kind == FX_RUNE || kind == FX_LEVELUP || kind == FX_ALTAR_SMASH)
                         ? 680 : POPUP_DUR_MS;
}

static void _spawn_tile_flash(const coord_def &gc, const VColour &col,
                              unsigned int dur_ms = TILE_FLASH_DUR_MS)
{
    if (!in_bounds(gc))
        return;
    const unsigned int now = _now_ms();
    TileFlashFx *slot = &g_fx.flashes[0];
    unsigned int oldest = 0;
    for (int i = 0; i < MAX_TILE_FLASHES; ++i)
    {
        if (!g_fx.flashes[i].active)
        {
            slot = &g_fx.flashes[i];
            break;
        }
        const unsigned int age = now - g_fx.flashes[i].start_ms;
        if (age >= oldest)
        {
            oldest = age;
            slot = &g_fx.flashes[i];
        }
    }
    slot->active   = true;
    slot->gc       = gc;
    slot->col      = col;
    slot->start_ms = now;
    slot->dur_ms   = dur_ms;
}

static void _spawn_telegraph(const coord_def &gc, const VColour &col)
{
    if (!in_bounds(gc))
        return;
    const unsigned int now = _now_ms();
    TelegraphFx *slot = &g_fx.telegraphs[0];
    unsigned int oldest = 0;
    for (int i = 0; i < MAX_TELEGRAPHS; ++i)
    {
        if (!g_fx.telegraphs[i].active || g_fx.telegraphs[i].gc == gc)
        {
            slot = &g_fx.telegraphs[i];
            break;
        }
        const unsigned int age = now - g_fx.telegraphs[i].start_ms;
        if (age >= oldest)
        {
            oldest = age;
            slot = &g_fx.telegraphs[i];
        }
    }
    slot->active   = true;
    slot->gc       = gc;
    slot->col      = col;
    slot->start_ms = now;
    slot->dur_ms   = TELEGRAPH_DUR_MS;
}

static void _spawn_particles(const coord_def &gc, int count,
                             const VColour &col_a, const VColour &col_b,
                             float speed_min, float speed_max,
                             float gravity, float size_min, float size_max,
                             unsigned int dur_min, unsigned int dur_max,
                             bool bias_up = false)
{
    if (!in_bounds(gc) || count <= 0)
        return;

    const unsigned int now = _now_ms();
    for (int n = 0; n < count; ++n)
    {
        ParticleFx *slot = nullptr;
        unsigned int oldest = 0;
        for (int i = 0; i < MAX_PARTICLES; ++i)
        {
            if (!g_fx.particles[i].active)
            {
                slot = &g_fx.particles[i];
                break;
            }
            const unsigned int age = now - g_fx.particles[i].start_ms;
            if (!slot || age > oldest)
            {
                oldest = age;
                slot = &g_fx.particles[i];
            }
        }
        if (!slot)
            break;

        const float angle = _rand_range(0.0f, 6.2831853f);
        const float speed = _rand_range(speed_min, speed_max);
        slot->active   = true;
        slot->gx       = static_cast<float>(gc.x) + _rand_range(0.32f, 0.68f);
        slot->gy       = static_cast<float>(gc.y) + _rand_range(0.32f, 0.68f);
        slot->vx       = cosf(angle) * speed;
        slot->vy       = sinf(angle) * speed - (bias_up ? speed * 0.65f : 0.0f);
        slot->gravity  = gravity;
        slot->size     = _rand_range(size_min, size_max);
        slot->col      = (n % 2 == 0) ? col_a : col_b;
        slot->start_ms = now;
        slot->dur_ms   = dur_min + static_cast<unsigned int>(
            _rand01() * static_cast<float>(max(1u, dur_max - dur_min)));
    }
}

static void _trigger_edge_flash(const VColour &col, unsigned int dur_ms)
{
    const unsigned int now = _now_ms();
    // Don't let a weaker flash override a fresh stronger flash
    if (g_fx.edge_flash.active)
    {
        const unsigned int age = now - g_fx.edge_flash.start_ms;
        if (age < g_fx.edge_flash.dur_ms && g_fx.edge_flash.col.a > col.a + 20)
            return;
    }
    g_fx.edge_flash.active   = true;
    g_fx.edge_flash.col      = col;
    g_fx.edge_flash.start_ms = now;
    g_fx.edge_flash.dur_ms   = dur_ms;
}

static void _trigger_shake(float amp, unsigned int dur_ms)
{
    if (!_shake_enabled() || amp <= 0.0f)
        return;

    const unsigned int now = _now_ms();
    if (g_fx.shake.active)
    {
        const unsigned int age = now - g_fx.shake.start_ms;
        if (age < g_fx.shake.dur_ms)
        {
            const float rem = 1.0f - static_cast<float>(age)
                                   / static_cast<float>(g_fx.shake.dur_ms);
            if (g_fx.shake.amp * rem > amp)
                return;
        }
    }

    const float angle = _rand_range(0.0f, 6.2831853f);
    g_fx.shake.active   = true;
    g_fx.shake.amp      = amp;
    g_fx.shake.dir_x    = cosf(angle);
    g_fx.shake.dir_y    = sinf(angle);
    g_fx.shake.start_ms = now;
    g_fx.shake.dur_ms   = dur_ms;
}

static void _ensure_vignette_texture()
{
    if (g_fx.vignette_ready)
        return;

    constexpr unsigned int SZ = 64;
    unsigned char pixels[SZ * SZ * 4];
    for (unsigned int y = 0; y < SZ; ++y)
    {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(SZ) * 2.0f - 1.0f;
        for (unsigned int x = 0; x < SZ; ++x)
        {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(SZ) * 2.0f - 1.0f;
            const float r = sqrtf(u * u + v * v);
            // Smooth radial falloff: transparent center, opaque near borders/corners
            float t = (r - 0.50f) / 0.85f;
            t = max(0.0f, min(1.0f, t));
            const float smooth = t * t * (3.0f - 2.0f * t);

            const unsigned int idx = (y * SZ + x) * 4;
            pixels[idx + 0] = 255;
            pixels[idx + 1] = 255;
            pixels[idx + 2] = 255;
            pixels[idx + 3] = static_cast<unsigned char>(smooth * 255.0f + 0.5f);
        }
    }

    if (!g_fx.vignette_tex)
        g_fx.vignette_tex = new GenericTexture();
    g_fx.vignette_ready = g_fx.vignette_tex->load_texture(pixels, SZ, SZ, MIPMAP_NONE);
}

static void _draw_vignette_quad(int w, int h, const VColour &tint)
{
    if (w <= 0 || h <= 0 || tint.a == 0)
        return;
    _ensure_vignette_texture();
    if (!g_fx.vignette_ready || !g_fx.vignette_tex)
        return;

    VertBuffer buf(true, true, g_fx.vignette_tex);
    GLWPrim quad(0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h));
    quad.set_tex(0.0f, 0.0f, 1.0f, 1.0f);
    quad.set_col(tint);
    buf.add_primitive(quad);
    buf.draw();
}

} // anonymous namespace

void frog_fx_sdl_emit(const char *kind_cstr, const coord_def &pos,
                      int val, const char *detail)
{
    if (!kind_cstr || !*kind_cstr || crawl_state.tiles_disabled)
        return;

    // 1. Procedural stereo SDL2 audio (respects Options.frog_sfx internally)
    frog_audio_sdl_play(kind_cstr, pos, val, detail, false);

    // 2. Native OpenGL combat juice VFX
    if (!_juice_enabled())
        return;

    const string kind_lower = lowercase_string(kind_cstr);
    const string detail_lower = detail ? lowercase_string(detail) : "";
    const FxKind kind = _parse_kind(kind_lower);
    const coord_def gc = in_bounds(pos) ? pos : you.pos();
    const VColour col = _kind_colour(kind, detail_lower);
    const string label = _format_popup(kind, val, detail);

    const bool heavy_hurt = (kind == FX_PLAYER_HURT)
        && (val >= 25 || (you.hp_max > 0 && val * 4 >= you.hp_max));
    const bool large_popup = (kind == FX_CRIT || kind == FX_RUNE
                              || kind == FX_LEVELUP || kind == FX_ALTAR_SMASH
                              || heavy_hurt);

    if (!label.empty())
        _spawn_popup(kind, gc, label, col, large_popup);

    switch (kind)
    {
    case FX_HIT:
        _spawn_tile_flash(gc, VColour(245, 206, 122, 90), 120);
        _spawn_particles(gc, 5,
                         VColour(255, 224, 148, 220), VColour(235, 165, 80, 200),
                         1.4f, 3.4f, 4.5f, 2.5f, 4.0f, 190, 300);
        if (val >= 28)
            _trigger_shake(1.4f, 65);
        break;

    case FX_CRIT:
        _spawn_tile_flash(gc, VColour(255, 118, 108, 155), 180);
        _spawn_particles(gc, 13,
                         VColour(255, 92, 92, 245), VColour(255, 226, 130, 240),
                         2.2f, 5.4f, 5.5f, 3.0f, 5.2f, 240, 420);
        _trigger_edge_flash(VColour(255, 85, 85, 95), 150);
        _trigger_shake(3.4f, 110);
        break;

    case FX_KILL:
        _spawn_tile_flash(gc, VColour(255, 175, 95, 115), 160);
        _spawn_particles(gc, 14,
                         VColour(255, 175, 88, 235), VColour(255, 110, 68, 210),
                         1.5f, 4.0f, -2.5f, 2.5f, 4.8f, 280, 460, true);
        break;

    case FX_SPELL:
    {
        const VColour alt(static_cast<unsigned char>(min(255, col.r + 40)),
                          static_cast<unsigned char>(min(255, col.g + 40)),
                          static_cast<unsigned char>(min(255, col.b + 40)), 235);
        const bool rises = (detail_lower.find("fire") != string::npos
                            || detail_lower.find("flame") != string::npos);
        _spawn_tile_flash(gc, VColour(col.r, col.g, col.b, 115), 150);
        _spawn_particles(gc, 10, col, alt,
                         1.6f, 4.4f, rises ? -3.2f : 2.2f,
                         2.5f, 4.6f, 220, 400, rises);
        break;
    }

    case FX_WINDUP:
        _spawn_telegraph(gc, VColour(255, 138, 60, 230));
        _spawn_particles(gc, 8,
                         VColour(255, 148, 70, 225), VColour(255, 76, 60, 210),
                         1.2f, 2.8f, -2.0f, 2.4f, 4.0f, 260, 420, true);
        break;

    case FX_LEVELUP:
        _spawn_tile_flash(gc, VColour(120, 230, 155, 145), 240);
        _spawn_particles(gc, 18,
                         VColour(121, 225, 154, 245), VColour(255, 228, 128, 240),
                         1.4f, 3.8f, -3.5f, 2.8f, 5.0f, 340, 560, true);
        _trigger_edge_flash(VColour(105, 215, 145, 95), 220);
        break;

    case FX_RUNE:
        _spawn_tile_flash(gc, VColour(195, 155, 255, 170), 260);
        _spawn_particles(gc, 20,
                         VColour(208, 174, 255, 250), VColour(255, 226, 138, 245),
                         1.8f, 4.8f, -2.8f, 3.0f, 5.4f, 360, 620, true);
        _trigger_edge_flash(VColour(160, 120, 245, 120), 240);
        break;

    case FX_ALTAR_SMASH:
        _spawn_tile_flash(gc, VColour(255, 120, 70, 175), 220);
        _spawn_particles(gc, 20,
                         VColour(245, 118, 68, 245), VColour(170, 165, 160, 235),
                         2.4f, 5.8f, 8.0f, 3.2f, 5.8f, 280, 520, true);
        _trigger_edge_flash(VColour(240, 110, 60, 125), 200);
        _trigger_shake(5.0f, 165);
        break;

    case FX_REFORGE:
        _spawn_tile_flash(gc, VColour(255, 216, 122, 145), 210);
        _spawn_particles(gc, 14,
                         VColour(255, 226, 130, 245), VColour(255, 158, 70, 230),
                         2.0f, 4.6f, 6.0f, 2.5f, 4.5f, 240, 440, true);
        break;

    case FX_PLAYER_HURT:
        _spawn_tile_flash(gc, VColour(235, 42, 52, heavy_hurt ? 165 : 110),
                          heavy_hurt ? 190 : 140);
        _spawn_particles(gc, heavy_hurt ? 12 : 6,
                         VColour(235, 52, 62, 235), VColour(255, 132, 112, 210),
                         1.6f, heavy_hurt ? 4.8f : 3.2f, 5.5f,
                         2.6f, heavy_hurt ? 5.0f : 4.0f, 220, 380);
        _trigger_edge_flash(VColour(235, 38, 48, heavy_hurt ? 135 : 75),
                            heavy_hurt ? 190 : 130);
        _trigger_shake(heavy_hurt ? 5.0f : 2.1f, heavy_hurt ? 140 : 95);
        // Re-pulse low-HP heartbeat when taking damage while already low
        if (g_fx.low_hp_active)
            g_fx.low_hp_pulse_until_ms = _now_ms() + LOW_HP_PULSE_MS;
        break;

    default:
        break;
    }

    tiles.set_need_redraw();
}

void frog_fx_sdl_sync_player_hp()
{
    if (!crawl_state.game_started || crawl_state.tiles_disabled || you.hp_max <= 0)
    {
        g_fx.low_hp_active = false;
        return;
    }

    const bool is_low = (you.hp > 0) && (you.hp * 100 < you.hp_max * 30);
    if (is_low && !g_fx.low_hp_active)
    {
        frog_audio_sdl_play("low_hp", you.pos(), 0, nullptr, false);
        g_fx.low_hp_pulse_until_ms = _now_ms() + LOW_HP_PULSE_MS;
        tiles.set_need_redraw();
    }
    else if (!is_low && g_fx.low_hp_active)
    {
        tiles.set_need_redraw();
    }
    g_fx.low_hp_active = is_low;
}

bool frog_fx_sdl_needs_animation()
{
    if (!_juice_enabled() || crawl_state.tiles_disabled)
        return false;

    const unsigned int now = _now_ms();

    if (g_fx.shake.active)
    {
        if (now - g_fx.shake.start_ms < g_fx.shake.dur_ms)
            return true;
        g_fx.shake.active = false;
    }
    if (g_fx.edge_flash.active)
    {
        if (now - g_fx.edge_flash.start_ms < g_fx.edge_flash.dur_ms)
            return true;
        g_fx.edge_flash.active = false;
    }
    if (g_fx.low_hp_active && now < g_fx.low_hp_pulse_until_ms)
        return true;

    for (int i = 0; i < MAX_POPUPS; ++i)
    {
        if (!g_fx.popups[i].active)
            continue;
        if (now - g_fx.popups[i].start_ms < g_fx.popups[i].dur_ms)
            return true;
        g_fx.popups[i].active = false;
    }
    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        if (!g_fx.particles[i].active)
            continue;
        if (now - g_fx.particles[i].start_ms < g_fx.particles[i].dur_ms)
            return true;
        g_fx.particles[i].active = false;
    }
    for (int i = 0; i < MAX_TILE_FLASHES; ++i)
    {
        if (!g_fx.flashes[i].active)
            continue;
        if (now - g_fx.flashes[i].start_ms < g_fx.flashes[i].dur_ms)
            return true;
        g_fx.flashes[i].active = false;
    }
    for (int i = 0; i < MAX_TELEGRAPHS; ++i)
    {
        if (!g_fx.telegraphs[i].active)
            continue;
        if (now - g_fx.telegraphs[i].start_ms < g_fx.telegraphs[i].dur_ms)
            return true;
        g_fx.telegraphs[i].active = false;
    }

    return false;
}

void frog_fx_sdl_get_shake_offset(float *ox, float *oy)
{
    *ox = 0.0f;
    *oy = 0.0f;
    if (!_shake_enabled() || !g_fx.shake.active)
        return;

    const unsigned int now = _now_ms();
    const unsigned int age = now - g_fx.shake.start_ms;
    if (age >= g_fx.shake.dur_ms)
    {
        g_fx.shake.active = false;
        return;
    }

    const float t = static_cast<float>(age) / static_cast<float>(g_fx.shake.dur_ms);
    const float decay = (1.0f - t) * (1.0f - t);
    const float wave = sinf(t * 28.0f);
    const float mag = g_fx.shake.amp * decay * wave;
    *ox = g_fx.shake.dir_x * mag;
    *oy = g_fx.shake.dir_y * mag;
}

void frog_fx_sdl_render_dungeon(const DungeonRegion &dgn,
                                float shake_x, float shake_y)
{
    if (!_juice_enabled() || crawl_state.tiles_disabled)
        return;

    const unsigned int now = _now_ms();

    // Render all VFX in logical pixel coordinates clipped to the dungeon pane.
    glmanager->reset_transform();
    glmanager->set_scissor(0, 0, dgn.tile_iw, dgn.tile_ih);

    // 1. Tile hit-flashes, wind-up telegraph rings & elemental particles (single batched ShapeBuffer)
    ShapeBuffer shapes;

    for (int i = 0; i < MAX_TILE_FLASHES; ++i)
    {
        TileFlashFx &f = g_fx.flashes[i];
        if (!f.active)
            continue;
        const unsigned int age = now - f.start_ms;
        if (age >= f.dur_ms)
        {
            f.active = false;
            continue;
        }
        if (!dgn.on_screen(f.gc))
            continue;

        const float t = static_cast<float>(age) / static_cast<float>(f.dur_ms);
        const float fade = (1.0f - t) * (1.0f - t);

        coord_def pc;
        dgn.to_screen_coords(f.gc, &pc);
        const float x0 = static_cast<float>(pc.x) + shake_x;
        const float y0 = static_cast<float>(pc.y) + shake_y;
        const float x1 = x0 + static_cast<float>(dgn.dx);
        const float y1 = y0 + static_cast<float>(dgn.dy);

        VColour c = f.col;
        c.a = _scale_alpha(f.col.a, fade);
        shapes.add(x0, y0, x1, y1, c);
    }

    for (int i = 0; i < MAX_TELEGRAPHS; ++i)
    {
        TelegraphFx &tg = g_fx.telegraphs[i];
        if (!tg.active)
            continue;
        const unsigned int age = now - tg.start_ms;
        if (age >= tg.dur_ms)
        {
            tg.active = false;
            continue;
        }
        if (!dgn.on_screen(tg.gc))
            continue;

        const float t = static_cast<float>(age) / static_cast<float>(tg.dur_ms);
        const float pulse = 0.55f + 0.45f * sinf(t * 18.84955f); // ~3 pulses
        const float fade = (t > 0.75f) ? (1.0f - (t - 0.75f) / 0.25f) : 1.0f;
        const float expand = 2.0f * sinf(t * 9.42477f);

        coord_def pc;
        dgn.to_screen_coords(tg.gc, &pc);
        const float x0 = static_cast<float>(pc.x) + shake_x - expand;
        const float y0 = static_cast<float>(pc.y) + shake_y - expand;
        const float x1 = static_cast<float>(pc.x + dgn.dx) + shake_x + expand;
        const float y1 = static_cast<float>(pc.y + dgn.dy) + shake_y + expand;
        const float bw = 2.5f;

        VColour c = tg.col;
        c.a = _scale_alpha(tg.col.a, pulse * fade);
        // 4 border bars forming a glowing telegraph ring
        shapes.add(x0, y0, x1, y0 + bw, c);
        shapes.add(x0, y1 - bw, x1, y1, c);
        shapes.add(x0, y0 + bw, x0 + bw, y1 - bw, c);
        shapes.add(x1 - bw, y0 + bw, x1, y1 - bw, c);
    }

    for (int i = 0; i < MAX_PARTICLES; ++i)
    {
        ParticleFx &p = g_fx.particles[i];
        if (!p.active)
            continue;
        const unsigned int age = now - p.start_ms;
        if (age >= p.dur_ms)
        {
            p.active = false;
            continue;
        }

        const float dt = static_cast<float>(age) / 1000.0f;
        const float t = static_cast<float>(age) / static_cast<float>(p.dur_ms);
        // Smooth velocity damping
        const float damp_dt = dt * (1.0f - 0.35f * t);
        const float cur_gx = p.gx + p.vx * damp_dt;
        const float cur_gy = p.gy + p.vy * damp_dt + 0.5f * p.gravity * dt * dt;

        const coord_def base_cell(static_cast<int>(floorf(cur_gx)),
                                  static_cast<int>(floorf(cur_gy)));
        coord_def pc;
        dgn.to_screen_coords(base_cell, &pc);
        const float frac_x = cur_gx - static_cast<float>(base_cell.x);
        const float frac_y = cur_gy - static_cast<float>(base_cell.y);
        const float px = static_cast<float>(pc.x) + frac_x * static_cast<float>(dgn.dx) + shake_x;
        const float py = static_cast<float>(pc.y) + frac_y * static_cast<float>(dgn.dy) + shake_y;

        if (px < -12.0f || px > dgn.tile_iw + 12.0f
            || py < -12.0f || py > dgn.tile_ih + 12.0f)
        {
            continue;
        }

        const float fade = 1.0f - t * t;
        const float half = max(0.8f, p.size * (1.0f - 0.45f * t) * 0.5f);
        VColour c = p.col;
        c.a = _scale_alpha(p.col.a, fade);
        shapes.add(px - half, py - half, px + half, py + half, c);
    }

    if (shapes.size() > 0)
        shapes.draw();

    // 2. Smooth procedural radial vignette (low-HP + transient event edge flashes)
    if (g_fx.low_hp_active)
    {
        float pulse = 0.52f;
        if (now < g_fx.low_hp_pulse_until_ms)
        {
            const float phase = static_cast<float>(now % 900) / 900.0f * 6.2831853f;
            pulse = 0.46f + 0.16f * (0.5f + 0.5f * sinf(phase));
        }
        _draw_vignette_quad(dgn.tile_iw, dgn.tile_ih,
                            VColour(205, 28, 42, _scale_alpha(255, pulse)));
    }

    if (g_fx.edge_flash.active)
    {
        const unsigned int age = now - g_fx.edge_flash.start_ms;
        if (age >= g_fx.edge_flash.dur_ms)
            g_fx.edge_flash.active = false;
        else
        {
            const float t = static_cast<float>(age) / static_cast<float>(g_fx.edge_flash.dur_ms);
            const float fade = (1.0f - t) * (1.0f - t);
            VColour c = g_fx.edge_flash.col;
            c.a = _scale_alpha(g_fx.edge_flash.col.a, fade);
            _draw_vignette_quad(dgn.tile_iw, dgn.tile_ih, c);
        }
    }

    // 3. Floating combat text popups (crisp outlined monospace, HiDPI aware)
    FontWrapper *small_font = tiles.get_msg_font();
    FontWrapper *large_font = tiles.get_crt_font();
    if (!large_font)
        large_font = small_font;

    if (small_font)
    {
        FontBuffer fbuf_small(small_font);
        FontBuffer fbuf_large(large_font ? large_font : small_font);

        for (int i = 0; i < MAX_POPUPS; ++i)
        {
            PopupFx &pop = g_fx.popups[i];
            if (!pop.active)
                continue;
            const unsigned int age = now - pop.start_ms;
            if (age >= pop.dur_ms)
            {
                pop.active = false;
                continue;
            }

            FontWrapper *fw = (pop.large && large_font) ? large_font : small_font;
            FontBuffer &fb  = (pop.large && large_font) ? fbuf_large : fbuf_small;

            const float t = static_cast<float>(age) / static_cast<float>(pop.dur_ms);
            // Cubic ease-out vertical float
            const float ease = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
            float alpha = 1.0f;
            if (t < 0.14f)
                alpha = t / 0.14f;
            else if (t > 0.58f)
                alpha = 1.0f - (t - 0.58f) / 0.42f;
            alpha = max(0.0f, min(1.0f, alpha));

            coord_def pc;
            if (in_bounds(pop.gc) && dgn.on_screen(pop.gc))
            {
                dgn.to_screen_coords(pop.gc, &pc);
                pc.x += dgn.dx / 2;
                pc.y += dgn.dy / 4;
            }
            else
            {
                pc.x = dgn.tile_iw / 2;
                pc.y = dgn.tile_ih * 45 / 100;
            }

            const float text_w = static_cast<float>(fw->string_width(pop.text.c_str(), true));
            const float rise = (pop.large ? 36.0f : 28.0f) * ease;
            float x = static_cast<float>(pc.x) - text_w * 0.5f + pop.jitter_x;
            float y = static_cast<float>(pc.y) - 6.0f - rise + pop.jitter_y;

            // Clamp inside dungeon pane so edge-of-screen crits never clip off-screen
            x = max(4.0f, min(static_cast<float>(dgn.tile_iw) - text_w - 4.0f, x));
            y = max(4.0f, min(static_cast<float>(dgn.tile_ih) - 18.0f, y));

            const uint8_t fg_a = _scale_alpha(255, alpha);
            const uint8_t sh_a = _scale_alpha(235, alpha);
            const VColour shadow(9, 8, 12, sh_a);
            VColour fg = pop.col;
            fg.a = fg_a;

            // 4-way crisp outline + main text
            fb.add(pop.text, shadow, x - 1.0f, y);
            fb.add(pop.text, shadow, x + 1.0f, y);
            fb.add(pop.text, shadow, x, y - 1.0f);
            fb.add(pop.text, shadow, x, y + 1.0f);
            fb.add(pop.text, fg, x, y);
        }

        if (fbuf_small.size() > 0)
            fbuf_small.draw();
        if (fbuf_large.size() > 0)
            fbuf_large.draw();
    }

    glmanager->reset_scissor();
}

void frog_fx_sdl_clear()
{
    for (int i = 0; i < MAX_POPUPS; ++i)
        g_fx.popups[i].active = false;
    for (int i = 0; i < MAX_PARTICLES; ++i)
        g_fx.particles[i].active = false;
    for (int i = 0; i < MAX_TILE_FLASHES; ++i)
        g_fx.flashes[i].active = false;
    for (int i = 0; i < MAX_TELEGRAPHS; ++i)
        g_fx.telegraphs[i].active = false;
    g_fx.edge_flash.active = false;
    g_fx.shake.active = false;
}

void frog_fx_sdl_shutdown()
{
    frog_fx_sdl_clear();
    if (g_fx.vignette_tex)
    {
        delete g_fx.vignette_tex;
        g_fx.vignette_tex = nullptr;
    }
    g_fx.vignette_ready = false;
    g_fx.low_hp_active = false;
    g_fx.low_hp_pulse_until_ms = 0;
}

#endif // USE_TILE_LOCAL
