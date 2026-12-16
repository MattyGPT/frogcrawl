/* ==========================================================================
   FrogCrawl WebTiles Combat Juice & Procedural CC0 Web Audio SFX (v0.3)
   File: crawl-ref/source/webserver/static/scripts/frogcrawl-juice-audio.js

   - 100% original CC0 Web Audio API synthesizer (shared lineage with
     CrawlBand site/js/audio.js; zero external audio files, strict CSP-clean).
   - Listens for structured `msg: "frog_fx"` WebTiles JSON events emitted by
     `tileweb.cc` (`hit`, `crit`, `kill`, `spell`, `windup`, `levelup`,
     `rune`, `altar_smash`, `reforge`) plus `player` HP updates for low-HP
     vignette feedback.
   - Non-blocking (<120ms visual cues, 45ms per-cue audio coalescing) so fast
     keyboard/auto-fight play is never slowed down.
   - Adds `SFX: ON/OFF` (Alt+A) and `Juice: ON/OFF` (Alt+J) pills into
     `#fc-topbar .fc-bar-right`.
   ========================================================================== */

(function () {
  'use strict';

  const STORAGE_KEY = 'frogcrawl_juice_audio_v1';
  const REDUCED_MOTION =
    typeof window.matchMedia === 'function' &&
    window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  const prefs = {
    sfx: false,     // Opt-in in browser (matches CrawlBand UX)
    volume: 35,     // 0..100
    juice: !REDUCED_MOTION
  };

  try {
    const raw = window.localStorage.getItem(STORAGE_KEY);
    if (raw) {
      const p = JSON.parse(raw);
      if (typeof p.sfx === 'boolean') prefs.sfx = p.sfx;
      if (typeof p.juice === 'boolean') prefs.juice = p.juice;
      if (typeof p.volume === 'number' && Number.isFinite(p.volume)) {
        prefs.volume = Math.max(0, Math.min(100, Math.round(p.volume)));
      }
    }
  } catch (_) {}

  function savePrefs() {
    try { window.localStorage.setItem(STORAGE_KEY, JSON.stringify(prefs)); } catch (_) {}
  }

  /* ------------------------------------------------------------------------
     1. Procedural CC0 Web Audio Synthesizer (Zero External Assets)
     ------------------------------------------------------------------------ */
  let audioCtx = null;
  let noiseBuffer = null;
  const lastCueAt = new Map();

  function ensureAudioContext() {
    if (!audioCtx) {
      const Ctor = window.AudioContext || window.webkitAudioContext;
      if (!Ctor) return null;
      try { audioCtx = new Ctor(); } catch (_) { return null; }
    }
    if (audioCtx.state === 'suspended') {
      audioCtx.resume().catch (() => {});
    }
    return audioCtx;
  }

  function getNoiseBuffer(ctx) {
    if (noiseBuffer) return noiseBuffer;
    const len = Math.floor(ctx.sampleRate * 0.25);
    const buf = ctx.createBuffer(1, len, ctx.sampleRate);
    const ch = buf.getChannelData(0);
    let seed = 0x51a7c3d1;
    for (let i = 0; i < len; i += 1) {
      seed ^= seed << 13;
      seed ^= seed >>> 17;
      seed ^= seed << 5;
      ch[i] = ((seed >>> 0) / 0xFFFFFFFF) * 2 - 1;
    }
    noiseBuffer = buf;
    return buf;
  }

  function masterGain() {
    return Math.max(0, Math.min(1, prefs.volume / 100)) * 0.30;
  }

  function tone(ctx, type, f0, f1, offset, dur, gainScale) {
    const t0 = ctx.currentTime + offset;
    const osc = ctx.createOscillator();
    const g = ctx.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(Math.max(30, f0), t0);
    if (f1 && f1 !== f0) {
      osc.frequency.exponentialRampToValueAtTime(Math.max(30, f1), t0 + dur);
    }
    const peak = Math.max(0.001, masterGain() * (gainScale || 1));
    g.gain.setValueAtTime(0.0001, t0);
    g.gain.linearRampToValueAtTime(peak, t0 + Math.min(0.008, dur * 0.2));
    g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
    osc.connect(g);
    g.connect(ctx.destination);
    osc.start(t0);
    osc.stop(t0 + dur + 0.01);
  }

  function noiseBurst(ctx, filterType, freq, offset, dur, gainScale) {
    const t0 = ctx.currentTime + offset;
    const src = ctx.createBufferSource();
    src.buffer = getNoiseBuffer(ctx);
    const filter = ctx.createBiquadFilter();
    filter.type = filterType || 'bandpass';
    filter.frequency.setValueAtTime(freq || 1200, t0);
    const g = ctx.createGain();
    const peak = Math.max(0.001, masterGain() * (gainScale || 0.65));
    g.gain.setValueAtTime(peak, t0);
    g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
    src.connect(filter);
    filter.connect(g);
    g.connect(ctx.destination);
    src.start(t0);
    src.stop(t0 + dur + 0.01);
  }

  function playFxAudio(kind, detail, force) {
    if (!force && !prefs.sfx) return;
    if (prefs.volume <= 0) return;

    const now = performance.now();
    const prev = lastCueAt.get(kind) || 0;
    if (!force && now - prev < 45) return; // 45ms coalescing on rapid auto-fight
    lastCueAt.set(kind, now);

    const ctx = ensureAudioContext();
    if (!ctx) return;

    switch (kind) {
      case 'hit':
        tone(ctx, 'triangle', 190, 74, 0, 0.075, 0.85);
        noiseBurst(ctx, 'bandpass', 950, 0, 0.05, 0.5);
        break;
      case 'crit':
        tone(ctx, 'sawtooth', 330, 96, 0, 0.11, 0.95);
        tone(ctx, 'square', 660, 220, 0.02, 0.09, 0.6);
        noiseBurst(ctx, 'highpass', 1450, 0, 0.08, 0.65);
        break;
      case 'kill':
        tone(ctx, 'triangle', 260, 110, 0, 0.08, 0.75);
        tone(ctx, 'sine', 520, 780, 0.04, 0.1, 0.55);
        break;
      case 'spell': {
        const d = String(detail || '').toLowerCase();
        if (d.includes('fire') || d.includes('flame')) {
          noiseBurst(ctx, 'lowpass', 780, 0, 0.15, 0.8);
          tone(ctx, 'sawtooth', 165, 68, 0, 0.13, 0.45);
        } else if (d.includes('ice') || d.includes('cold') || d.includes('frost')) {
          tone(ctx, 'sine', 1320, 1760, 0, 0.09, 0.55);
          tone(ctx, 'triangle', 1980, 1100, 0.04, 0.11, 0.45);
        } else if (d.includes('elec') || d.includes('air') || d.includes('lightning')) {
          tone(ctx, 'square', 980, 240, 0, 0.06, 0.55);
          noiseBurst(ctx, 'highpass', 2500, 0, 0.085, 0.45);
        } else if (d.includes('pois') || d.includes('acid') || d.includes('alch')) {
          noiseBurst(ctx, 'bandpass', 2100, 0, 0.12, 0.55);
          tone(ctx, 'sine', 290, 460, 0, 0.08, 0.45);
        } else {
          tone(ctx, 'sine', 520, 880, 0, 0.10, 0.55);
          tone(ctx, 'triangle', 780, 1170, 0.04, 0.11, 0.45);
        }
        break;
      }
      case 'windup':
        tone(ctx, 'sawtooth', 220, 660, 0, 0.17, 0.5);
        tone(ctx, 'sine', 440, 880, 0.03, 0.14, 0.35);
        break;
      case 'levelup':
        tone(ctx, 'square', 440, 440, 0, 0.075, 0.42);
        tone(ctx, 'square', 554, 554, 0.07, 0.075, 0.42);
        tone(ctx, 'square', 659, 659, 0.14, 0.085, 0.48);
        tone(ctx, 'triangle', 880, 880, 0.22, 0.21, 0.68);
        break;
      case 'rune':
        tone(ctx, 'triangle', 523, 523, 0, 0.10, 0.65);
        tone(ctx, 'triangle', 659, 659, 0.09, 0.10, 0.65);
        tone(ctx, 'triangle', 784, 784, 0.18, 0.11, 0.72);
        tone(ctx, 'sine', 1046, 1046, 0.27, 0.28, 0.8);
        break;
      case 'altar_smash':
        tone(ctx, 'sawtooth', 160, 48, 0, 0.18, 1.0);
        noiseBurst(ctx, 'lowpass', 640, 0.02, 0.15, 0.85);
        tone(ctx, 'square', 420, 180, 0.05, 0.10, 0.45);
        break;
      case 'reforge':
        tone(ctx, 'triangle', 1046, 880, 0, 0.09, 0.65);
        tone(ctx, 'sine', 1568, 1318, 0.04, 0.18, 0.6);
        noiseBurst(ctx, 'highpass', 3000, 0, 0.04, 0.35);
        break;
      case 'low_hp':
        tone(ctx, 'sine', 110, 82, 0, 0.095, 0.6);
        tone(ctx, 'sine', 110, 76, 0.14, 0.10, 0.5);
        break;
      case 'player_hurt': {
        const isHeavy = String(detail || '').toLowerCase() === 'heavy';
        if (isHeavy) {
          tone(ctx, 'sawtooth', 150, 46, 0, 0.16, 1.0);
          tone(ctx, 'triangle', 95, 40, 0.01, 0.18, 0.82);
          noiseBurst(ctx, 'lowpass', 580, 0, 0.12, 0.78);
        } else {
          tone(ctx, 'triangle', 145, 58, 0, 0.095, 0.8);
          noiseBurst(ctx, 'lowpass', 720, 0, 0.065, 0.55);
        }
        break;
      }
      default:
        tone(ctx, 'sine', 440, 330, 0, 0.055, 0.3);
        break;
    }
  }

  /* ------------------------------------------------------------------------
     2. Non-Blocking DOM/Canvas Combat Juice Overlay (<120ms bursts)
     ------------------------------------------------------------------------ */
  let fxLayer = null;
  let vignetteEl = null;
  let flashEl = null;
  let rendererRef = null;
  let activePopups = 0;
  const MAX_POPUPS = 14;
  let lowHpActive = false;

  function ensureOverlayStyle() {
    if (document.getElementById('fc-juice-style')) return;
    const style = document.createElement('style');
    style.id = 'fc-juice-style';
    style.textContent = [
      '#fc-fx-layer{position:fixed;inset:40px 0 0 0;pointer-events:none;z-index:880;overflow:hidden;}',
      '.fc-fx-pop{position:absolute;transform:translate(-50%,-50%);font:700 13px/1 "Liberation Mono",monospace;',
      '  text-shadow:1px 1px 0 #09080c,-1px -1px 0 #09080c,1px -1px 0 #09080c,-1px 1px 0 #09080c;',
      '  letter-spacing:.02em;white-space:nowrap;will-change:transform,opacity;',
      '  animation:fc-fx-float 520ms cubic-bezier(.16,1,.3,1) forwards;}',
      '.fc-fx-pop.is-hit{color:#f5ce7a;}',
      '.fc-fx-pop.is-crit{color:#ff7272;font-size:15px;}',
      '.fc-fx-pop.is-kill{color:#ffaa5e;}',
      '.fc-fx-pop.is-spell{color:#7ce0ff;}',
      '.fc-fx-pop.is-windup{color:#ff944d;font-size:14px;}',
      '.fc-fx-pop.is-levelup{color:#79bf95;font-size:15px;}',
      '.fc-fx-pop.is-rune{color:#c9b0ff;font-size:16px;}',
      '.fc-fx-pop.is-altar_smash{color:#ff6e6e;font-size:15px;}',
      '.fc-fx-pop.is-reforge{color:#f5ce7a;font-size:15px;}',
      '.fc-fx-pop.is-player_hurt{color:#ff5454;font-size:14px;}',
      '@keyframes fc-fx-float{0%{opacity:0;transform:translate(-50%,-20%) scale(.88);}',
      '  18%{opacity:1;transform:translate(-50%,-55%) scale(1.06);}',
      '  100%{opacity:0;transform:translate(-50%,-155%) scale(.98);}}',
      '#fc-fx-flash{position:fixed;inset:40px 0 0 0;pointer-events:none;z-index:875;opacity:0;transition:opacity 110ms ease-out;}',
      '#fc-fx-flash.is-crit{background:radial-gradient(circle,transparent 55%,rgba(255,95,95,.24) 100%);opacity:1;}',
      '#fc-fx-flash.is-rune{background:radial-gradient(circle,transparent 50%,rgba(155,123,232,.28) 100%);opacity:1;}',
      '#fc-fx-flash.is-altar_smash{background:radial-gradient(circle,transparent 48%,rgba(235,112,68,.26) 100%);opacity:1;}',
      '#fc-fx-flash.is-player_hurt{background:radial-gradient(circle,transparent 52%,rgba(235,38,48,.28) 100%);opacity:1;}',
      '#fc-fx-vignette{position:fixed;inset:40px 0 0 0;pointer-events:none;z-index:870;opacity:0;',
      '  box-shadow:inset 0 0 72px rgba(205,34,46,.52);transition:opacity 160ms ease;}',
      '#fc-fx-vignette.is-low{opacity:1;}'
    ].join('\n');
    document.head.appendChild(style);
  }

  function ensureFxLayer() {
    ensureOverlayStyle();
    if (!fxLayer) {
      fxLayer = document.createElement('div');
      fxLayer.id = 'fc-fx-layer';
      fxLayer.setAttribute('aria-hidden', 'true');
      document.body.appendChild(fxLayer);
    }
    if (!flashEl) {
      flashEl = document.createElement('div');
      flashEl.id = 'fc-fx-flash';
      flashEl.setAttribute('aria-hidden', 'true');
      document.body.appendChild(flashEl);
    }
    if (!vignetteEl) {
      vignetteEl = document.createElement('div');
      vignetteEl.id = 'fc-fx-vignette';
      vignetteEl.setAttribute('aria-hidden', 'true');
      document.body.appendChild(vignetteEl);
    }
  }

  function gridToClientPoint(gx, gy) {
    const canvas = document.getElementById('dungeon');
    if (!canvas) return null;
    const rect = canvas.getBoundingClientRect();
    if (rect.width <= 0 || rect.height <= 0) return null;

    if (rendererRef && rendererRef.view && rendererRef.cell_width && rendererRef.cell_height &&
        typeof gx === 'number' && typeof gy === 'number') {
      const col = gx - rendererRef.view.x;
      const row = gy - rendererRef.view.y;
      const scaleX = rect.width / Math.max(1, canvas.width);
      const scaleY = rect.height / Math.max(1, canvas.height);
      const px = rect.left + (col + 0.5) * rendererRef.cell_width * scaleX;
      const py = rect.top + (row + 0.35) * rendererRef.cell_height * scaleY;
      if (px >= rect.left && px <= rect.right && py >= rect.top && py <= rect.bottom) {
        return { x: px, y: py };
      }
    }
    return { x: rect.left + rect.width * 0.5, y: rect.top + rect.height * 0.45 };
  }

  function spawnPopup(kind, text, gx, gy) {
    if (!prefs.juice || REDUCED_MOTION) return;
    if (!text || activePopups >= MAX_POPUPS) return;
    const pt = gridToClientPoint(gx, gy);
    if (!pt) return;

    ensureFxLayer();
    activePopups += 1;
    const el = document.createElement('div');
    el.className = 'fc-fx-pop is-' + kind;
    el.textContent = text;
    // Small deterministic jitter prevents stacked hits from obscuring each other
    const jx = ((activePopups * 13) % 21) - 10;
    const jy = ((activePopups * 7) % 13) - 6;
    el.style.left = Math.round(pt.x + jx) + 'px';
    el.style.top = Math.round(pt.y - 40 + jy) + 'px';
    fxLayer.appendChild(el);

    window.setTimeout(() => {
      if (el.parentNode) el.parentNode.removeChild(el);
      activePopups = Math.max(0, activePopups - 1);
    }, 540);
  }

  function triggerEdgeFlash(kind) {
    if (!prefs.juice || REDUCED_MOTION) return;
    ensureFxLayer();
    flashEl.className = 'is-' + kind;
    window.setTimeout(() => {
      if (flashEl) flashEl.className = '';
    }, 115);
  }

  function formatPopupLabel(data) {
    const kind = data.kind || 'hit';
    const val = typeof data.val === 'number' ? data.val : 0;
    const detail = data.detail ? String(data.detail) : '';
    switch (kind) {
      case 'hit': return val > 0 ? '-' + val : '';
      case 'crit': return val > 0 ? 'CRIT -' + val + '!' : 'CRIT!';
      case 'kill': return detail ? detail : 'SLAIN!';
      case 'spell': return val > 0 ? '-' + val : (detail || '');
      case 'windup': return detail || 'WIND-UP!';
      case 'levelup': return val > 0 ? 'XL ' + val + '!' : 'LEVEL UP!';
      case 'rune': return detail ? detail.toUpperCase() : 'RUNE!';
      case 'altar_smash': return detail || 'ALTAR SMASHED!';
      case 'reforge': return detail || 'REFORGED!';
      case 'player_hurt': return val > 0 ? (detail === 'heavy' ? 'OUCH -' + val + '!' : '-' + val) : '';
      default: return detail || '';
    }
  }

  function handleFrogFx(data) {
    if (!data || typeof data !== 'object') return;
    const kind = String(data.kind || '').toLowerCase();
    if (!kind) return;

    playFxAudio(kind, data.detail, false);
    const label = formatPopupLabel(data);
    if (label) spawnPopup(kind, label, data.x, data.y);
    if (kind === 'crit' || kind === 'rune' || kind === 'altar_smash' || kind === 'player_hurt') {
      triggerEdgeFlash(kind);
    }
  }

  function handlePlayerUpdate(data) {
    if (!data || typeof data.hp !== 'number' || typeof data.hp_max !== 'number') return;
    if (data.hp_max <= 0) return;
    const ratio = data.hp / data.hp_max;
    const isLow = data.hp > 0 && ratio < 0.30;
    ensureFxLayer();
    if (vignetteEl) {
      vignetteEl.classList.toggle('is-low', prefs.juice && isLow);
    }
    if (isLow && !lowHpActive) {
      playFxAudio('low_hp', '', false);
    }
    lowHpActive = isLow;
  }

  let hpObserver = null;
  function wireHpDomObserver() {
    if (hpObserver) return true;
    const hpEl = document.getElementById('stats_hp');
    const maxEl = document.getElementById('stats_hp_max');
    if (!hpEl || !maxEl || typeof MutationObserver !== 'function') return false;

    const syncFromHud = () => {
      const hp = parseInt(hpEl.textContent, 10);
      const hpMax = parseInt(maxEl.textContent, 10);
      if (Number.isFinite(hp) && Number.isFinite(hpMax) && hpMax > 0) {
        handlePlayerUpdate({ hp, hp_max: hpMax });
      }
    };

    hpObserver = new MutationObserver(syncFromHud);
    hpObserver.observe(hpEl, { childList: true, characterData: true, subtree: true });
    hpObserver.observe(maxEl, { childList: true, characterData: true, subtree: true });
    syncFromHud();
    return true;
  }

  /* ------------------------------------------------------------------------
     3. Wire into WebTiles `comm` & `dungeon_renderer` (Race-Safe Lazy Require)
     ------------------------------------------------------------------------ */
  let wired = false;
  function tryWireWebTiles() {
    wireHpDomObserver();
    if (wired) return true;
    if (typeof window.require !== 'function' || !window.jQuery || !window.jQuery.toJSON) {
      return false;
    }
    try {
      window.require(['comm'], function (comm) {
        if (!comm || typeof comm.register_handlers !== 'function' || wired) return;
        wired = true;
        // Register ONLY `frog_fx` — never override stock `player` HUD handler!
        comm.register_handlers({
          frog_fx: handleFrogFx
        });
      });
      // Optional hook into dungeon_renderer for exact tile-to-pixel projection
      window.require(['./dungeon_renderer'], function (dr) {
        if (dr) rendererRef = dr;
      }, function () {});
    } catch (_) {}
    return wired;
  }

  /* ------------------------------------------------------------------------
     4. Topbar Pills (`SFX: ON/OFF` Alt+A & `Juice: ON/OFF` Alt+J)
     ------------------------------------------------------------------------ */
  let btnSfx = null;
  let btnJuice = null;

  function syncButtons() {
    if (btnSfx) {
      btnSfx.textContent = prefs.sfx ? 'SFX: ON' : 'SFX: OFF';
      btnSfx.classList.toggle('fc-btn-emerald', prefs.sfx);
    }
    if (btnJuice) {
      btnJuice.textContent = prefs.juice ? 'Juice: ON' : 'Juice: OFF';
      btnJuice.classList.toggle('fc-btn-emerald', prefs.juice);
    }
    if (vignetteEl && !prefs.juice) {
      vignetteEl.classList.remove('is-low');
    }
  }

  function toggleSfx() {
    prefs.sfx = !prefs.sfx;
    savePrefs();
    syncButtons();
    if (prefs.sfx) {
      ensureAudioContext();
      playFxAudio('reforge', '', true);
    }
  }

  function toggleJuice() {
    prefs.juice = !prefs.juice;
    savePrefs();
    syncButtons();
  }

  function mountTopbarPills() {
    const right = document.querySelector('#fc-topbar .fc-bar-right');
    if (!right || document.getElementById('fc-btn-sfx')) return Boolean(document.getElementById('fc-btn-sfx'));

    btnSfx = document.createElement('button');
    btnSfx.type = 'button';
    btnSfx.id = 'fc-btn-sfx';
    btnSfx.className = 'fc-btn';
    btnSfx.title = 'Toggle CC0 Procedural Web Audio SFX (Alt+A)';
    btnSfx.addEventListener('click', toggleSfx);

    btnJuice = document.createElement('button');
    btnJuice.type = 'button';
    btnJuice.id = 'fc-btn-juice';
    btnJuice.className = 'fc-btn';
    btnJuice.title = 'Toggle Non-Blocking Combat VFX & Low-HP Vignette (Alt+J)';
    btnJuice.addEventListener('click', toggleJuice);

    right.insertBefore(btnJuice, right.firstChild);
    right.insertBefore(btnSfx, btnJuice);
    syncButtons();
    return true;
  }

  function init() {
    ensureFxLayer();
    mountTopbarPills();
    tryWireWebTiles();

    // Retry briefly while frogcrawl-controls.js mounts #fc-topbar & RequireJS loads comm
    let tries = 0;
    const timer = window.setInterval(() => {
      tries += 1;
      const gotBar = mountTopbarPills();
      const gotComm = tryWireWebTiles();
      const gotHud = wireHpDomObserver();
      if ((gotBar && gotComm && gotHud) || tries >= 40) {
        window.clearInterval(timer);
      }
    }, 250);

    document.addEventListener('keydown', (evt) => {
      if (!evt.altKey || evt.ctrlKey || evt.metaKey) return;
      const k = (evt.key || '').toLowerCase();
      if (k === 'a') {
        evt.preventDefault();
        toggleSfx();
      } else if (k === 'j') {
        evt.preventDefault();
        toggleJuice();
      }
    });
  }

  // Expose public debug/integration API
  window.FrogCrawlJuice = {
    emit: handleFrogFx,
    toggleSfx,
    toggleJuice,
    getPrefs: () => ({ ...prefs }),
    setVolume(v) {
      prefs.volume = Math.max(0, Math.min(100, Math.round(Number(v) || 0)));
      savePrefs();
    }
  };

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init);
  } else {
    init();
  }
})();
