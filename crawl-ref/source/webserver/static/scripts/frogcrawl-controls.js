/* ==========================================================================
   FrogCrawl WebTiles Controls, Guest UX, Touch HUD & Steam Deck Poller
   (frogcrawl-controls.js)
   Dispatches directly into DCSS 0.35.0 WebTiles's `comm.send_message("key", ...)`
   wire API (with window.socket fallback).
   Drop into: crawl-ref/source/webserver/static/scripts/frogcrawl-controls.js
   ========================================================================== */

(function () {
  'use strict';

  const PREFS_KEY = 'frogcrawl_webtiles_prefs_v1';
  const prefs = {
    touchMode: 'auto',   // 'auto' | 'on' | 'off'
    touchPreset: 'melee' // 'melee' | 'caster' | 'ranged'
  };

  try {
    const raw = window.localStorage.getItem(PREFS_KEY);
    if (raw) {
      const p = JSON.parse(raw);
      if (p.touchMode === 'auto' || p.touchMode === 'on' || p.touchMode === 'off') prefs.touchMode = p.touchMode;
      if (p.touchPreset === 'melee' || p.touchPreset === 'caster' || p.touchPreset === 'ranged') prefs.touchPreset = p.touchPreset;
    }
  } catch (_) {}

  function savePrefs() {
    try { window.localStorage.setItem(PREFS_KEY, JSON.stringify(prefs)); } catch (_) {}
  }

  /* ------------------------------------------------------------------------
     1. DCSS 0.35.0 WebTiles Wire Key Dispatcher (`comm.send_message`)
     ------------------------------------------------------------------------ */
  let commRef = null;
  function resolveComm(cb) {
    if (commRef && typeof commRef.send_message === 'function') {
      if (cb) cb(commRef);
      return commRef;
    }
    // Wait until RequireJS has loaded `client` + `jQuery` so we never trigger
    // `comm` -> `contrib/jquery.json` before `window.jQuery` is defined.
    if (typeof window.require === 'function' && window.jQuery && window.jQuery.toJSON) {
      try {
        window.require(['comm'], function (c) {
          if (c && typeof c.send_message === 'function') {
            commRef = c;
            if (cb) cb(commRef);
          }
        });
      } catch (_) {}
    }
    return commRef;
  }

  function sendKeycode(keycode) {
    if (!keycode) return;
    if (commRef && typeof commRef.send_message === 'function') {
      commRef.send_message('key', { keycode: keycode });
      return;
    }
    if (window.socket && window.socket.readyState === 1) {
      window.socket.send(JSON.stringify({ msg: 'key', keycode: keycode }));
      resolveComm();
      return;
    }
    resolveComm((c) => c.send_message('key', { keycode: keycode }));
  }

  function sendText(text) {
    if (!text) return;
    if (commRef && typeof commRef.send_message === 'function') {
      commRef.send_message('input', { text: text });
      return;
    }
    if (window.socket && window.socket.readyState === 1) {
      window.socket.send(JSON.stringify({ msg: 'input', text: text }));
      resolveComm();
      return;
    }
    resolveComm((c) => c.send_message('input', { text: text }));
  }

  function isInActiveGame() {
    const lobby = document.getElementById('lobby');
    const game = document.getElementById('game');
    if (!game) return false;
    return !lobby || lobby.style.display === 'none';
  }

  /* ------------------------------------------------------------------------
     2. 40px Top Workstation Bar + "Coming from CrawlBand?" Controls Modal
     ------------------------------------------------------------------------ */
  function el(tag, cls, text) {
    const n = document.createElement(tag);
    if (cls) n.className = cls;
    if (text !== undefined && text !== null) n.textContent = String(text);
    return n;
  }

  function mountTopbarAndModals() {
    if (document.getElementById('fc-topbar')) return;
    document.body.classList.add('fc-has-topbar');

    const bar = el('header', '');
    bar.id = 'fc-topbar';

    const left = el('div', 'fc-bar-left');
    const brand = el('a', 'fc-brand-link');
    brand.href = 'https://crawlband.org/frogcrawl';
    brand.appendChild(el('span', 'fc-brand-sigil', 'f'));
    brand.appendChild(el('span', '', 'FrogCrawl'));
    left.appendChild(brand);

    const portalBack = el('a', 'fc-btn fc-hide-sm', '← crawlband.org');
    portalBack.href = 'https://crawlband.org/';
    left.appendChild(portalBack);

    const right = el('div', 'fc-bar-right');
    const btnTouch = el('button', 'fc-btn', 'Touch: Auto');
    btnTouch.type = 'button';
    btnTouch.id = 'fc-btn-touch';
    btnTouch.addEventListener('click', () => {
      prefs.touchMode = prefs.touchMode === 'auto' ? 'on' : (prefs.touchMode === 'on' ? 'off' : 'auto');
      savePrefs();
      btnTouch.textContent = 'Touch: ' + prefs.touchMode.toUpperCase();
      updateTouchVisibility();
    });
    right.appendChild(btnTouch);

    const btnControls = el('button', 'fc-btn fc-btn-zot', 'Controls');
    btnControls.type = 'button';
    right.appendChild(btnControls);

    const btnFull = el('button', 'fc-btn fc-hide-sm', 'Fullscreen');
    btnFull.type = 'button';
    btnFull.addEventListener('click', () => {
      if (!document.fullscreenElement && document.documentElement.requestFullscreen) {
        document.documentElement.requestFullscreen().catch (() => {});
      } else if (document.exitFullscreen) {
        document.exitFullscreen().catch (() => {});
      }
    });
    right.appendChild(btnFull);

    bar.appendChild(left);
    bar.appendChild(right);
    document.body.insertBefore(bar, document.body.firstChild);

    // Controls Cheatsheet Modal (CrawlBand <-> FrogCrawl side-by-side)
    const modal = el('div', 'fc-modal-backdrop fc-hidden');
    modal.id = 'fc-controls-modal';
    const card = el('div', 'fc-modal-card');
    const head = el('div', 'fc-modal-head');
    head.appendChild(el('strong', '', 'FrogCrawl Controls (DCSS 0.35 + CrawlBand Bridge)'));
    const closeBtn = el('button', 'fc-btn', 'Close (Esc)');
    closeBtn.type = 'button';
    closeBtn.addEventListener('click', () => modal.classList.add('fc-hidden'));
    head.appendChild(closeBtn);
    card.appendChild(head);

    const table = el('table', 'fc-key-table');
    const rows = [
      ['Action', 'FrogCrawl (DCSS)', 'CrawlBand', 'Gamepad'],
      ['Auto-Explore', 'o', '^O', 'X'],
      ['Rest (HP/MP)', '5', 'R&', 'LB+X'],
      ['Auto-Fight', 'Tab', 'Bump', 'A'],
      ['Interlevel Travel', 'G', '| (Atlas)', 'RB+X'],
      ['Branch Atlas', '^O', '|', 'Select'],
      ['Global Stash Search', '^F', '^F', 'RB+Y'],
      ['Evoke / Cast / Ability', 'V / z / a', 'h / m', 'Y'],
      ['Skills / Resist Sheet', 'm / %', 'Auto / C', 'Start']
    ];
    rows.forEach((r, idx) => {
      const tr = el('tr');
      r.forEach((cell) => tr.appendChild(el(idx === 0 ? 'th' : 'td', '', cell)));
      table.appendChild(tr);
    });
    card.appendChild(table);
    modal.appendChild(card);
    modal.addEventListener('click', (e) => { if (e.target === modal) modal.classList.add('fc-hidden'); });
    document.body.appendChild(modal);

    btnControls.addEventListener('click', () => modal.classList.toggle('fc-hidden'));
    document.addEventListener('keydown', (e) => {
      if (e.key === 'Escape' && !modal.classList.contains('fc-hidden')) modal.classList.add('fc-hidden');
    });
  }

  /* ------------------------------------------------------------------------
     3. 1-Click Guest Play Banner inside #lobby
     ------------------------------------------------------------------------ */
  function mountGuestBar() {
    const loginBox = document.getElementById('login');
    if (!loginBox || document.getElementById('fc-guest-bar')) return;

    const strip = el('div', '');
    strip.id = 'fc-guest-bar';
    const copy = el('div');
    copy.appendChild(el('strong', '', 'Zero-Friction Guest Play: '));
    copy.appendChild(document.createTextNode('Jump into FrogCrawl v0.1 in 1 click without registering. Claim an account anytime to keep saves & morgues.'));

    const actions = el('div', 'fc-bar-right');
    const btnGuest = el('button', 'fc-btn fc-btn-emerald', 'Play Now as Guest →');
    btnGuest.type = 'button';
    btnGuest.addEventListener('click', async () => {
      btnGuest.disabled = true;
      btnGuest.textContent = 'Starting guest session...';
      try {
        const res = await fetch('/api/guest-session', { method: 'POST', credentials: 'same-origin' });
        const data = await res.json();
        if (!res.ok || !data.cookie) {
          btnGuest.textContent = (data && data.error) ? data.error : 'Guest slots full — please register';
          btnGuest.disabled = false;
          return;
        }
        // Authenticate directly over active WebTiles socket via native token_login
        const startGuest = (c) => {
          c.send_message('token_login', { cookie: data.cookie });
          window.setTimeout(() => {
            c.send_message('play', { game_id: data.default_game || 'frogcrawl-0.1' });
          }, 350);
        };
        if (commRef && typeof commRef.send_message === 'function') {
          startGuest(commRef);
        } else {
          let handled = false;
          resolveComm((c) => {
            if (!handled) {
              handled = true;
              startGuest(c);
            }
          });
          window.setTimeout(() => {
            if (!handled) {
              window.location.hash = '#play-' + (data.default_game || 'frogcrawl-0.1');
              window.location.reload();
            }
          }, 500);
        }
      } catch (_) {
        btnGuest.textContent = 'Connection error — retry';
        btnGuest.disabled = false;
      }
    });
    actions.appendChild(btnGuest);
    strip.appendChild(copy);
    strip.appendChild(actions);
    loginBox.parentNode.insertBefore(strip, loginBox.nextSibling);
  }

  /* ------------------------------------------------------------------------
     4. Mobile & Tablet Touch HUD (DCSS 0.35 Keycodes)
     ------------------------------------------------------------------------ */
  const TOUCH_PRESETS = {
    melee: [
      { label: 'Inv', sub: 'i', code: 105 },
      { label: 'Swap', sub: "'", code: 39 },
      { label: 'Evoke', sub: 'V', code: 86 }
    ],
    caster: [
      { label: 'Cast', sub: 'z', code: 122 },
      { label: 'Abil', sub: 'a', code: 97 },
      { label: 'Evoke', sub: 'V', code: 86 }
    ],
    ranged: [
      { label: 'Fire', sub: 'f', code: 102 },
      { label: 'Quiver', sub: 'Q', code: 81 },
      { label: 'Evoke', sub: 'V', code: 86 }
    ]
  };

  let touchHudEl = null;

  function updateTouchVisibility() {
    if (!touchHudEl) return;
    const inGame = isInActiveGame();
    const coarse = Boolean(window.matchMedia && window.matchMedia('(pointer: coarse)').matches);
    const narrow = (window.innerWidth || 1024) <= 860;
    const show = inGame && (prefs.touchMode === 'on' || (prefs.touchMode === 'auto' && (coarse || narrow)));
    touchHudEl.classList.toggle('fc-hidden', !show);
  }

  function mountTouchHud() {
    if (document.getElementById('fc-touch-hud')) return;
    touchHudEl = el('div', 'fc-hidden');
    touchHudEl.id = 'fc-touch-hud';

    // Bottom-left 8-way compass (vi/numpad keycodes: y/k/u/h/./l/b/j/n)
    const compass = el('div', 'fc-touch-compass');
    const dirs = [
      ['↖', 121], ['↑', 107], ['↗', 117],
      ['←', 104], ['•', 46],  ['→', 108],
      ['↙', 98],  ['↓', 106], ['↘', 110]
    ];
    let repeatDelay = 0;
    let repeatTimer = 0;
    const stopRep = () => { clearTimeout(repeatDelay); clearInterval(repeatTimer); };

    dirs.forEach(([glyph, code]) => {
      const b = el('button', 'fc-touch-btn', glyph);
      b.type = 'button';
      b.addEventListener('pointerdown', (ev) => {
        ev.preventDefault();
        stopRep();
        sendKeycode(code);
        repeatDelay = setTimeout(() => { repeatTimer = setInterval(() => sendKeycode(code), 95); }, 220);
      });
      ['pointerup', 'pointercancel', 'pointerleave'].forEach((e) => b.addEventListener(e, stopRep));
      compass.appendChild(b);
    });

    // Bottom-right action cluster + collapsible drawer
    const actions = el('div', 'fc-touch-actions');
    const drawer = el('div', 'fc-touch-drawer fc-hidden');
    [
      ['Travel', 'G', 71], ['Atlas', '^O', 15], ['Stash', '^F', 6], ['Skills', 'm', 109],
      ['Sheet', '%', 37], ['Down', '>', 62], ['Up', '<', 60], ['Esc', 'Esc', 27]
    ].forEach(([lbl, sub, code]) => {
      const b = el('button', 'fc-touch-btn');
      b.type = 'button';
      b.appendChild(el('span', '', lbl));
      b.appendChild(el('span', 'fc-touch-sub', sub));
      b.addEventListener('click', () => sendKeycode(code));
      drawer.appendChild(b);
    });

    const quickRow = el('div', 'fc-touch-row');
    (TOUCH_PRESETS[prefs.touchPreset] || TOUCH_PRESETS.melee).forEach((item) => {
      const b = el('button', 'fc-touch-btn');
      b.type = 'button';
      b.appendChild(el('span', '', item.label));
      b.appendChild(el('span', 'fc-touch-sub', item.sub));
      b.addEventListener('click', () => sendKeycode(item.code));
      quickRow.appendChild(b);
    });
    const moreBtn = el('button', 'fc-touch-btn');
    moreBtn.type = 'button';
    moreBtn.appendChild(el('span', '', 'More'));
    moreBtn.appendChild(el('span', 'fc-touch-sub', 'Menu'));
    moreBtn.addEventListener('click', () => drawer.classList.toggle('fc-hidden'));
    quickRow.appendChild(moreBtn);

    const primaryRow = el('div', 'fc-touch-row');
    [
      ['Explore', 'o', 111],
      ['Fight', 'Tab', 9],
      ['Rest', '5', 53]
    ].forEach(([lbl, sub, code]) => {
      const b = el('button', 'fc-touch-btn fc-touch-primary');
      b.type = 'button';
      b.appendChild(el('span', '', lbl));
      b.appendChild(el('span', 'fc-touch-sub', sub));
      b.addEventListener('click', () => sendKeycode(code));
      primaryRow.appendChild(b);
    });

    actions.appendChild(drawer);
    actions.appendChild(quickRow);
    actions.appendChild(primaryRow);

    touchHudEl.appendChild(compass);
    touchHudEl.appendChild(actions);
    document.body.appendChild(touchHudEl);

    window.addEventListener('resize', updateTouchVisibility);
    window.setInterval(updateTouchVisibility, 800);
    updateTouchVisibility();
  }

  /* ------------------------------------------------------------------------
     5. Steam Deck & Gamepad Poller (1:1 CrawlBand Muscle Memory)
     ------------------------------------------------------------------------ */
  function initGamepadPoller() {
    if (typeof navigator.getGamepads !== 'function') return;
    const prev = new Array(20).fill(false);
    let lastDir = 0;
    let nextDirAt = 0;

    const dirKey = [
      [121, 107, 117], // y k u
      [104, 46,  108], // h . l
      [98,  106, 110]  // b j n
    ];

    function poll() {
      window.requestAnimationFrame(poll);
      if (!isInActiveGame()) return;
      const pads = navigator.getGamepads();
      if (!pads) return;
      let gp = null;
      for (let i = 0; i < pads.length; i += 1) {
        if (pads[i] && pads[i].connected) { gp = pads[i]; break; }
      }
      if (!gp) return;

      const now = performance.now();
      const b = (i) => Boolean(gp.buttons[i] && gp.buttons[i].pressed);
      const lb = b(4);
      const rb = b(5);

      let dx = b(14) ? -1 : (b(15) ? 1 : ((gp.axes[0] || 0) < -0.4 ? -1 : ((gp.axes[0] || 0) > 0.4 ? 1 : 0)));
      let dy = b(12) ? -1 : (b(13) ? 1 : ((gp.axes[1] || 0) < -0.4 ? -1 : ((gp.axes[1] || 0) > 0.4 ? 1 : 0)));
      const code = (dx || dy) ? dirKey[dy + 1][dx + 1] : 0;
      if (code) {
        if (code !== lastDir) {
          lastDir = code;
          nextDirAt = now + 220;
          sendKeycode(code);
        } else if (now >= nextDirAt) {
          nextDirAt = now + 95;
          sendKeycode(code);
        }
      } else {
        lastDir = 0;
      }

      for (let i = 0; i < Math.min(gp.buttons.length, prev.length); i += 1) {
        const down = b(i);
        const pressed = down && !prev[i];
        prev[i] = down;
        if (!pressed) continue;

        if (i === 0) sendKeycode(rb ? 105 : 9);                 // A: Tab (Auto-Fight) / RB+A: i (Inv)
        else if (i === 1) sendKeycode(rb ? 39 : 27);            // B: Esc / RB+B: ' (Swap)
        else if (i === 2) sendKeycode(rb ? 71 : (lb ? 53 : 111)); // X: o (Explore) / LB+X: 5 (Rest) / RB+X: G (Travel)
        else if (i === 3) sendKeycode(rb ? 6 : (lb ? 122 : 86));  // Y: V (Evoke) / LB+Y: z (Cast) / RB+Y: ^F (Stash)
        else if (i === 8) sendKeycode(15);                      // Back/View: ^O (Branch Atlas)
        else if (i === 9) sendKeycode(rb ? 109 : 37);           // Start: % (Sheet) / RB+Start: m (Skills)
      }
    }
    window.requestAnimationFrame(poll);
  }

  document.addEventListener('DOMContentLoaded', () => {
    mountTopbarAndModals();
    mountGuestBar();
    mountTouchHud();
    initGamepadPoller();
  });
})();
