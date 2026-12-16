/**
 * @file
 * @brief Procedural CC0 Stereo SFX Synthesizer for Offline SDL2 Tiles.
 **/

#include "AppHdr.h"

#ifdef USE_TILE_LOCAL

#include "frog-audio-sdl.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>

#ifdef __ANDROID__
# include <SDL.h>
#elif defined(TARGET_COMPILER_VC)
# include <SDL.h>
#else
# include <SDL2/SDL.h>
#endif

#include "coord.h"
#include "files.h"
#include "options.h"
#include "player.h"
#include "state.h"
#include "stringutil.h"
#include "syscalls.h"

using std::max;
using std::min;
using std::string;

namespace
{

constexpr int   AUDIO_SAMPLE_RATE = 44100;
constexpr int   AUDIO_BUFFER_FRAMES = 512; // ~11.6 ms latency
constexpr int   MAX_VOICES = 32;
constexpr int   REVERB_BUF_FRAMES = 4096;
constexpr int   REVERB_DELAY_L = 3137; // ~71 ms (prime-ish lengths avoid ringing)
constexpr int   REVERB_DELAY_R = 3989; // ~90 ms
constexpr float TWO_PI = 6.28318530717958647692f;
constexpr uint32_t COALESCE_MS = 45;

enum VoiceWave : uint8_t
{
    WAVE_SINE = 0,
    WAVE_TRIANGLE,
    WAVE_SAWTOOTH,
    WAVE_SQUARE,
    WAVE_NOISE_LP,
    WAVE_NOISE_BP,
    WAVE_NOISE_HP,
};

struct SynthVoice
{
    bool      active = false;
    VoiceWave wave = WAVE_SINE;
    int       delay_samples = 0;
    int       elapsed = 0;
    int       duration = 0;
    int       attack_samples = 0;
    float     f0 = 440.0f;
    float     f1 = 440.0f;
    float     phase = 0.0f;
    float     gain = 0.0f;
    float     pan_l = 0.7071f;
    float     pan_r = 0.7071f;
    float     reverb_send = 0.0f;
    // Biquad filter coefficients & state (for filtered noise bursts)
    float     b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float     a1 = 0.0f, a2 = 0.0f;
    float     x1 = 0.0f, x2 = 0.0f;
    float     y1 = 0.0f, y2 = 0.0f;
};

struct AudioEngine
{
    SDL_AudioDeviceID dev = 0;
    bool              audio_subsys_inited = false;
    bool              init_failed = false;
    int               sample_rate = AUDIO_SAMPLE_RATE;
    uint32_t          rng_state = 0x51a7c3d1u;
    uint32_t          pitch_rng = 0x9e3779b9u;
    SynthVoice        voices[MAX_VOICES];

    // Subtle stereo feedback delay for dungeon shimmer on runes/spells/crits.
    float             rev_l[REVERB_BUF_FRAMES] = {};
    float             rev_r[REVERB_BUF_FRAMES] = {};
    int               rev_pos = 0;

    std::unordered_map<string, uint32_t> last_cue_ms;
};

AudioEngine g_audio;

static inline float _fast_noise(uint32_t &seed)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (static_cast<float>(seed) / 4294967295.0f) * 2.0f - 1.0f;
}

static inline float _pitch_jitter(float amount)
{
    const float r = _fast_noise(g_audio.pitch_rng); // [-1, 1]
    return 1.0f + r * amount;
}

static void _setup_biquad(SynthVoice &v, VoiceWave wave, float freq, float sr)
{
    const float clamped = max(40.0f, min(sr * 0.45f, freq));
    const float w0 = TWO_PI * clamped / sr;
    const float cs = cosf(w0);
    const float sn = sinf(w0);
    const float q = (wave == WAVE_NOISE_BP) ? 1.4f : 0.7071f;
    const float alpha = sn / (2.0f * q);

    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    const float a0 = 1.0f + alpha;
    const float a1 = -2.0f * cs;
    const float a2 = 1.0f - alpha;

    if (wave == WAVE_NOISE_LP)
    {
        b0 = (1.0f - cs) * 0.5f;
        b1 = 1.0f - cs;
        b2 = (1.0f - cs) * 0.5f;
    }
    else if (wave == WAVE_NOISE_HP)
    {
        b0 = (1.0f + cs) * 0.5f;
        b1 = -(1.0f + cs);
        b2 = (1.0f + cs) * 0.5f;
    }
    else // WAVE_NOISE_BP
    {
        b0 = alpha;
        b1 = 0.0f;
        b2 = -alpha;
    }

    const float inv_a0 = 1.0f / a0;
    v.b0 = b0 * inv_a0;
    v.b1 = b1 * inv_a0;
    v.b2 = b2 * inv_a0;
    v.a1 = a1 * inv_a0;
    v.a2 = a2 * inv_a0;
    v.x1 = v.x2 = v.y1 = v.y2 = 0.0f;
}

static void _audio_callback(void *userdata, Uint8 *stream, int len)
{
    auto *eng = static_cast<AudioEngine *>(userdata);
    float *out = reinterpret_cast<float *>(stream);
    const int frames = len / (2 * static_cast<int>(sizeof(float)));
    const float inv_sr = 1.0f / static_cast<float>(eng->sample_rate);

    for (int f = 0; f < frames; ++f)
    {
        float dry_l = 0.0f;
        float dry_r = 0.0f;
        float send_l = 0.0f;
        float send_r = 0.0f;

        for (int i = 0; i < MAX_VOICES; ++i)
        {
            SynthVoice &v = eng->voices[i];
            if (!v.active)
                continue;

            if (v.delay_samples > 0)
            {
                v.delay_samples--;
                continue;
            }

            if (v.elapsed >= v.duration)
            {
                v.active = false;
                continue;
            }

            const float t = static_cast<float>(v.elapsed)
                          / static_cast<float>(max(1, v.duration));

            // Smooth attack + exponential decay envelope (matches Web Audio feel)
            float env = 1.0f;
            if (v.elapsed < v.attack_samples)
            {
                env = static_cast<float>(v.elapsed)
                    / static_cast<float>(max(1, v.attack_samples));
            }
            else
            {
                const float dt = static_cast<float>(v.elapsed - v.attack_samples)
                               / static_cast<float>(max(1, v.duration - v.attack_samples));
                // Exponential decay down to ~0.002 at end
                env = expf(-6.2f * dt);
            }

            float sample = 0.0f;
            if (v.wave >= WAVE_NOISE_LP)
            {
                const float x0 = _fast_noise(eng->rng_state);
                const float y0 = v.b0 * x0 + v.b1 * v.x1 + v.b2 * v.x2
                               - v.a1 * v.y1 - v.a2 * v.y2;
                v.x2 = v.x1;
                v.x1 = x0;
                v.y2 = v.y1;
                v.y1 = y0;
                sample = y0;
            }
            else
            {
                const float freq = (v.f1 != v.f0)
                    ? v.f0 * powf(v.f1 / v.f0, t)
                    : v.f0;
                v.phase += freq * inv_sr;
                if (v.phase >= 1.0f)
                    v.phase -= floorf(v.phase);

                switch (v.wave)
                {
                case WAVE_SINE:
                    sample = sinf(TWO_PI * v.phase);
                    break;
                case WAVE_TRIANGLE:
                    sample = (v.phase < 0.25f) ? (4.0f * v.phase)
                           : (v.phase < 0.75f) ? (2.0f - 4.0f * v.phase)
                                               : (4.0f * v.phase - 4.0f);
                    break;
                case WAVE_SAWTOOTH:
                    sample = 2.0f * v.phase - 1.0f;
                    break;
                case WAVE_SQUARE:
                    sample = (v.phase < 0.5f) ? 0.85f : -0.85f;
                    break;
                default:
                    break;
                }
            }

            const float s = sample * env * v.gain;
            const float sl = s * v.pan_l;
            const float sr = s * v.pan_r;
            dry_l += sl;
            dry_r += sr;

            if (v.reverb_send > 0.0f)
            {
                send_l += sl * v.reverb_send;
                send_r += sr * v.reverb_send;
            }

            v.elapsed++;
        }

        // Cross-fed subtle stereo dungeon reflection tail
        const int idx_l = (eng->rev_pos - REVERB_DELAY_L + REVERB_BUF_FRAMES)
                          % REVERB_BUF_FRAMES;
        const int idx_r = (eng->rev_pos - REVERB_DELAY_R + REVERB_BUF_FRAMES)
                          % REVERB_BUF_FRAMES;
        const float tap_l = eng->rev_l[idx_l];
        const float tap_r = eng->rev_r[idx_r];

        eng->rev_l[eng->rev_pos] = send_l + tap_r * 0.26f;
        eng->rev_r[eng->rev_pos] = send_r + tap_l * 0.26f;
        eng->rev_pos = (eng->rev_pos + 1) % REVERB_BUF_FRAMES;

        // Soft limiter prevents clipping during intense AoE bursts
        out[2 * f]     = tanhf(dry_l + tap_l * 0.22f);
        out[2 * f + 1] = tanhf(dry_r + tap_r * 0.22f);
    }
}

static bool _ensure_audio_device()
{
    if (g_audio.dev != 0)
        return true;
    if (g_audio.init_failed || crawl_state.tiles_disabled)
        return false;

    if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO))
    {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
        {
            g_audio.init_failed = true;
            return false;
        }
        g_audio.audio_subsys_inited = true;
    }

    SDL_AudioSpec want = {};
    SDL_AudioSpec have = {};
    want.freq     = AUDIO_SAMPLE_RATE;
    want.format   = AUDIO_F32SYS;
    want.channels = 2;
    want.samples  = AUDIO_BUFFER_FRAMES;
    want.callback = _audio_callback;
    want.userdata = &g_audio;

    // Require exact format (float32 stereo) so our callback needs no conversion;
    // SDL handles resampling/format conversion to hardware internally.
    g_audio.dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (g_audio.dev == 0)
    {
        g_audio.init_failed = true;
        return false;
    }

    g_audio.sample_rate = have.freq > 0 ? have.freq : AUDIO_SAMPLE_RATE;
    SDL_PauseAudioDevice(g_audio.dev, 0);
    return true;
}

static float _master_gain()
{
    const int vol = max(0, min(100, Options.frog_sfx_volume));
    return (static_cast<float>(vol) / 100.0f) * 0.34f;
}

static float _compute_pan(const coord_def &pos)
{
    if (!crawl_state.game_started || !you.on_current_level || !in_bounds(pos))
        return 0.0f;
    const float dx = static_cast<float>(pos.x - you.pos().x);
    return max(-0.75f, min(0.75f, dx / 7.0f));
}

static SynthVoice *_alloc_voice_locked()
{
    SynthVoice *oldest = nullptr;
    int max_elapsed = -1;
    for (int i = 0; i < MAX_VOICES; ++i)
    {
        if (!g_audio.voices[i].active)
            return &g_audio.voices[i];
        if (g_audio.voices[i].elapsed > max_elapsed)
        {
            max_elapsed = g_audio.voices[i].elapsed;
            oldest = &g_audio.voices[i];
        }
    }
    return oldest;
}

static void _push_tone_locked(VoiceWave wave, float f0, float f1,
                              float offset_s, float dur_s,
                              float gain_scale, float pan,
                              float reverb_send = 0.0f)
{
    SynthVoice *v = _alloc_voice_locked();
    if (!v)
        return;

    const float sr = static_cast<float>(g_audio.sample_rate);
    const int dur = max(1, static_cast<int>(dur_s * sr));
    const float attack_s = min(0.008f, dur_s * 0.2f);
    const float angle = (pan + 1.0f) * 0.78539816339f; // [0, pi/2]

    v->active         = true;
    v->wave           = wave;
    v->delay_samples  = max(0, static_cast<int>(offset_s * sr));
    v->elapsed        = 0;
    v->duration       = dur;
    v->attack_samples = max(1, static_cast<int>(attack_s * sr));
    v->f0             = max(30.0f, f0);
    v->f1             = max(30.0f, f1 > 0.0f ? f1 : f0);
    v->phase          = 0.0f;
    v->gain           = max(0.001f, _master_gain() * gain_scale);
    v->pan_l          = cosf(angle);
    v->pan_r          = sinf(angle);
    v->reverb_send    = reverb_send;
}

static void _push_noise_locked(VoiceWave filter_wave, float freq,
                               float offset_s, float dur_s,
                               float gain_scale, float pan,
                               float reverb_send = 0.0f)
{
    SynthVoice *v = _alloc_voice_locked();
    if (!v)
        return;

    const float sr = static_cast<float>(g_audio.sample_rate);
    const int dur = max(1, static_cast<int>(dur_s * sr));
    const float angle = (pan + 1.0f) * 0.78539816339f;

    v->active         = true;
    v->wave           = filter_wave;
    v->delay_samples  = max(0, static_cast<int>(offset_s * sr));
    v->elapsed        = 0;
    v->duration       = dur;
    v->attack_samples = max(1, static_cast<int>(0.002f * sr));
    v->f0             = freq;
    v->f1             = freq;
    v->phase          = 0.0f;
    v->gain           = max(0.001f, _master_gain() * gain_scale);
    v->pan_l          = cosf(angle);
    v->pan_r          = sinf(angle);
    v->reverb_send    = reverb_send;
    _setup_biquad(*v, filter_wave, freq, sr);
}

static string _ui_prefs_path()
{
    if (Options.save_dir.empty())
        return "";
    return catpath(Options.save_dir, "frog_ui_prefs.cfg");
}

} // anonymous namespace

void frog_audio_sdl_play(const char *kind, const coord_def &pos,
                         int val, const char *detail, bool force)
{
    if (!kind || !*kind)
        return;
    if (!force && !Options.frog_sfx)
        return;
    if (Options.frog_sfx_volume <= 0)
        return;

    const string k = lowercase_string(kind);
    const uint32_t now = SDL_GetTicks();
    if (!force)
    {
        auto it = g_audio.last_cue_ms.find(k);
        if (it != g_audio.last_cue_ms.end() && (now - it->second) < COALESCE_MS)
            return;
    }
    g_audio.last_cue_ms[k] = now;

    if (!_ensure_audio_device())
        return;

    const float pan = _compute_pan(pos);
    const string d = detail ? lowercase_string(detail) : "";

    SDL_LockAudioDevice(g_audio.dev);

    if (k == "hit")
    {
        const float j = _pitch_jitter(0.045f);
        _push_tone_locked(WAVE_TRIANGLE, 190.0f * j, 74.0f * j, 0.0f, 0.075f, 0.85f, pan);
        _push_noise_locked(WAVE_NOISE_BP, 950.0f * j, 0.0f, 0.050f, 0.50f, pan);
    }
    else if (k == "crit")
    {
        const float j = _pitch_jitter(0.035f);
        _push_tone_locked(WAVE_SAWTOOTH, 330.0f * j, 96.0f * j, 0.0f, 0.115f, 0.95f, pan, 0.28f);
        _push_tone_locked(WAVE_SQUARE,   660.0f * j, 220.0f * j, 0.02f, 0.095f, 0.58f, pan, 0.35f);
        _push_noise_locked(WAVE_NOISE_HP, 1450.0f, 0.0f, 0.085f, 0.65f, pan, 0.20f);
    }
    else if (k == "kill")
    {
        const float j = _pitch_jitter(0.03f);
        _push_tone_locked(WAVE_TRIANGLE, 260.0f * j, 110.0f * j, 0.0f, 0.085f, 0.75f, pan, 0.18f);
        _push_tone_locked(WAVE_SINE,     520.0f * j, 780.0f * j, 0.04f, 0.110f, 0.55f, pan, 0.32f);
    }
    else if (k == "player_hurt")
    {
        const bool heavy = (val >= 25)
            || (you.hp_max > 0 && val * 4 >= you.hp_max);
        const float j = _pitch_jitter(0.04f);
        if (heavy)
        {
            _push_tone_locked(WAVE_SAWTOOTH, 150.0f * j, 46.0f, 0.0f, 0.16f, 1.0f, 0.0f, 0.20f);
            _push_tone_locked(WAVE_TRIANGLE, 95.0f,      40.0f, 0.01f, 0.18f, 0.85f, 0.0f);
            _push_noise_locked(WAVE_NOISE_LP, 580.0f, 0.0f, 0.12f, 0.78f, 0.0f);
        }
        else
        {
            _push_tone_locked(WAVE_TRIANGLE, 145.0f * j, 58.0f, 0.0f, 0.095f, 0.82f, 0.0f);
            _push_noise_locked(WAVE_NOISE_LP, 720.0f, 0.0f, 0.065f, 0.55f, 0.0f);
        }
    }
    else if (k == "spell")
    {
        const float j = _pitch_jitter(0.035f);
        if (d.find("fire") != string::npos || d.find("flame") != string::npos)
        {
            _push_noise_locked(WAVE_NOISE_LP, 780.0f * j, 0.0f, 0.16f, 0.80f, pan, 0.30f);
            _push_tone_locked(WAVE_SAWTOOTH, 165.0f * j, 68.0f, 0.0f, 0.135f, 0.45f, pan, 0.25f);
        }
        else if (d.find("ice") != string::npos || d.find("cold") != string::npos
                 || d.find("frost") != string::npos)
        {
            _push_tone_locked(WAVE_SINE, 1320.0f * j, 1760.0f * j, 0.0f, 0.095f, 0.52f, pan, 0.45f);
            _push_tone_locked(WAVE_TRIANGLE, 1980.0f * j, 1100.0f * j, 0.04f, 0.12f, 0.44f, pan, 0.45f);
        }
        else if (d.find("elec") != string::npos || d.find("air") != string::npos
                 || d.find("lightning") != string::npos)
        {
            _push_tone_locked(WAVE_SQUARE, 980.0f * j, 240.0f, 0.0f, 0.065f, 0.52f, pan, 0.30f);
            _push_noise_locked(WAVE_NOISE_HP, 2500.0f, 0.0f, 0.09f, 0.48f, pan, 0.25f);
        }
        else if (d.find("pois") != string::npos || d.find("acid") != string::npos
                 || d.find("alch") != string::npos)
        {
            _push_noise_locked(WAVE_NOISE_BP, 2100.0f * j, 0.0f, 0.13f, 0.55f, pan, 0.25f);
            _push_tone_locked(WAVE_SINE, 290.0f * j, 460.0f * j, 0.0f, 0.085f, 0.45f, pan, 0.20f);
        }
        else if (d.find("necro") != string::npos || d.find("death") != string::npos
                 || d.find("shadow") != string::npos)
        {
            _push_tone_locked(WAVE_SAWTOOTH, 240.0f * j, 118.0f, 0.0f, 0.16f, 0.48f, pan, 0.48f);
            _push_tone_locked(WAVE_SINE, 360.0f * j, 180.0f, 0.03f, 0.14f, 0.38f, pan, 0.48f);
        }
        else
        {
            _push_tone_locked(WAVE_SINE, 520.0f * j, 880.0f * j, 0.0f, 0.105f, 0.52f, pan, 0.40f);
            _push_tone_locked(WAVE_TRIANGLE, 780.0f * j, 1170.0f * j, 0.04f, 0.12f, 0.42f, pan, 0.40f);
        }
    }
    else if (k == "windup")
    {
        _push_tone_locked(WAVE_SAWTOOTH, 220.0f, 660.0f, 0.0f, 0.18f, 0.48f, pan, 0.30f);
        _push_tone_locked(WAVE_SINE,     440.0f, 880.0f, 0.03f, 0.15f, 0.35f, pan, 0.35f);
    }
    else if (k == "levelup")
    {
        _push_tone_locked(WAVE_SQUARE,   440.0f, 440.0f, 0.00f, 0.080f, 0.40f, -0.15f, 0.42f);
        _push_tone_locked(WAVE_SQUARE,   554.37f, 554.37f, 0.07f, 0.080f, 0.40f, 0.0f, 0.42f);
        _push_tone_locked(WAVE_SQUARE,   659.25f, 659.25f, 0.14f, 0.090f, 0.46f, 0.15f, 0.45f);
        _push_tone_locked(WAVE_TRIANGLE, 880.0f, 880.0f, 0.22f, 0.240f, 0.68f, 0.0f, 0.55f);
    }
    else if (k == "rune")
    {
        _push_tone_locked(WAVE_TRIANGLE, 523.25f, 523.25f, 0.00f, 0.11f, 0.62f, -0.2f, 0.55f);
        _push_tone_locked(WAVE_TRIANGLE, 659.25f, 659.25f, 0.09f, 0.11f, 0.62f, 0.0f,  0.55f);
        _push_tone_locked(WAVE_TRIANGLE, 783.99f, 783.99f, 0.18f, 0.12f, 0.70f, 0.2f,  0.60f);
        _push_tone_locked(WAVE_SINE,    1046.50f, 1046.50f, 0.27f, 0.32f, 0.78f, 0.0f, 0.68f);
    }
    else if (k == "altar_smash")
    {
        _push_tone_locked(WAVE_SAWTOOTH, 160.0f, 48.0f, 0.0f, 0.20f, 0.98f, pan, 0.45f);
        _push_noise_locked(WAVE_NOISE_LP, 640.0f, 0.02f, 0.17f, 0.85f, pan, 0.35f);
        _push_tone_locked(WAVE_SQUARE,   420.0f, 180.0f, 0.05f, 0.11f, 0.45f, pan, 0.30f);
    }
    else if (k == "reforge")
    {
        _push_tone_locked(WAVE_TRIANGLE, 1046.5f, 880.0f, 0.0f, 0.095f, 0.62f, pan, 0.48f);
        _push_tone_locked(WAVE_SINE,     1568.0f, 1318.5f, 0.04f, 0.20f, 0.58f, pan, 0.55f);
        _push_noise_locked(WAVE_NOISE_HP, 3000.0f, 0.0f, 0.045f, 0.35f, pan, 0.20f);
    }
    else if (k == "low_hp")
    {
        _push_tone_locked(WAVE_SINE, 110.0f, 82.0f, 0.00f, 0.10f, 0.62f, 0.0f);
        _push_tone_locked(WAVE_SINE, 110.0f, 76.0f, 0.14f, 0.11f, 0.52f, 0.0f);
    }
    else
    {
        _push_tone_locked(WAVE_SINE, 440.0f, 330.0f, 0.0f, 0.06f, 0.30f, pan);
    }

    SDL_UnlockAudioDevice(g_audio.dev);
}

void frog_audio_sdl_shutdown()
{
    if (g_audio.dev != 0)
    {
        SDL_CloseAudioDevice(g_audio.dev);
        g_audio.dev = 0;
    }
    if (g_audio.audio_subsys_inited)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        g_audio.audio_subsys_inited = false;
    }
    g_audio.init_failed = false;
    g_audio.last_cue_ms.clear();
}

void frog_ui_prefs_load()
{
    const string path = _ui_prefs_path();
    if (path.empty())
        return;

    FILE *fp = fopen_u(path.c_str(), "r");
    if (!fp)
        return;

    char line[128];
    while (fgets(line, sizeof(line), fp))
    {
        string s = trimmed_string(line);
        if (s.empty() || s[0] == '#')
            continue;
        const size_t eq = s.find('=');
        if (eq == string::npos)
            continue;
        const string key = lowercase_string(trimmed_string(s.substr(0, eq)));
        const string val = lowercase_string(trimmed_string(s.substr(eq + 1)));

        if (key == "frog_sfx")
            Options.frog_sfx = (val == "1" || val == "true" || val == "on");
        else if (key == "frog_sfx_volume")
            Options.frog_sfx_volume = max(0, min(100, atoi(val.c_str())));
        else if (key == "frog_combat_juice")
            Options.frog_combat_juice = (val == "1" || val == "true" || val == "on");
        else if (key == "frog_screen_shake")
            Options.frog_screen_shake = (val == "1" || val == "true" || val == "on");
    }
    fclose(fp);
}

void frog_ui_prefs_save()
{
    const string path = _ui_prefs_path();
    if (path.empty())
        return;

    FILE *fp = fopen_u(path.c_str(), "w");
    if (!fp)
        return;

    fprintf(fp, "# FrogCrawl local desktop audio & combat juice preferences\n");
    fprintf(fp, "frog_sfx = %s\n", Options.frog_sfx ? "true" : "false");
    fprintf(fp, "frog_sfx_volume = %d\n", max(0, min(100, Options.frog_sfx_volume)));
    fprintf(fp, "frog_combat_juice = %s\n", Options.frog_combat_juice ? "true" : "false");
    fprintf(fp, "frog_screen_shake = %s\n", Options.frog_screen_shake ? "true" : "false");
    fclose(fp);
}

#endif // USE_TILE_LOCAL
