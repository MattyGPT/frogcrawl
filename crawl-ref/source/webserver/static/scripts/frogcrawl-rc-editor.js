/* ==========================================================================
   FrogCrawl Visual init.txt RC Editor Modal (v0.3)
   File: crawl-ref/source/webserver/static/scripts/frogcrawl-rc-editor.js

   - Upgrades WebTiles's raw `#rc_edit` textarea into a sleek Obsidian &
     Emerald Visual + Raw RC Editor modal accessible from `#fc-topbar` or
     any `.edit_rc_link` in `#lobby`.
   - 4 one-click starter presets: Competitive, Chill / Anti-Death, Caster,
     and Auto-Pickup Smart.
   - Live controls for all FrogCrawl birth/RC options (`frog_personality`,
     `frog_world_preset`, `frog_aoo_mode`, `frog_zot_clock`,
     `frog_flavor_mode`, `frog_coffee_break`) + essential DCSS QoL
     (`autofight_stop`, `hp_warning`, `default_manual_training`,
     `travel_delay`, `rest_delay`, `show_more`).
   - Preserves any custom user Lua/macros outside the managed
     `# === FROGCRAWL VISUAL RC START ===` / `END` block, and saves via
     WebTiles's native `set_rc` WebSocket message.
   ========================================================================== */

(function () {
  'use strict';

  const MARK_START = '# === FROGCRAWL VISUAL RC START ===';
  const MARK_END   = '# === FROGCRAWL VISUAL RC END ===';

  const PERSONALITIES = [
    { val: '',           label: 'Ask at Birth (Default)' },
    { val: 'ordinary',   label: 'Ordinary (Balanced)' },
    { val: 'mighty',     label: 'Mighty (+Str/+HP, -Int)' },
    { val: 'shrewd',     label: 'Shrewd (+Int/+MP, -HP)' },
    { val: 'nimble',     label: 'Nimble (+Dex/+EV, -Str)' },
    { val: 'lucky',      label: 'Lucky (Loot & Crit Bias)' },
    { val: 'patient',    label: 'Patient (+Regen/+Will)' },
    { val: 'chivalrous', label: 'Chivalrous (Honor / No Stab)' },
    { val: 'show-off',   label: 'Show-Off (+XP, Louder)' },
    { val: 'lazy',       label: 'Lazy (Challenge)' },
    { val: 'munchkin',   label: 'Munchkin (Unscored Sandbox)' }
  ];

  const PRESETS = {
    competitive: {
      label: 'Competitive',
      desc: 'Tight 0.35 tactical defaults, manual skilling, crisp travel, 55% autofight stop.',
      values: {
        frog_world_preset: 'curated',
        frog_aoo_mode: true,
        frog_zot_clock: 'standard',
        frog_flavor_mode: 'curated',
        frog_coffee_break: false,
        frog_no_portal_timers: false,
        frog_id_mode: 'standard',
        autofight_stop: 55,
        hp_warning: 35,
        default_manual_training: true,
        travel_delay: -1,
        rest_delay: -1,
        show_more: true
      },
      extra: [
        'explore_auto_rest = true',
        'autofight_throw = false',
        'show_gold_turns = true'
      ]
    },
    chill: {
      label: 'Chill / Anti-Death',
      desc: 'Relaxed Zot clock, no portal timers, classic AoO off, conservative 65% autofight stop & 45% HP warning.',
      values: {
        frog_world_preset: 'frog_forward',
        frog_aoo_mode: false,
        frog_zot_clock: 'relaxed',
        frog_flavor_mode: 'curated',
        frog_coffee_break: false,
        frog_no_portal_timers: true,
        frog_id_mode: 'standard',
        autofight_stop: 65,
        hp_warning: 45,
        default_manual_training: false,
        travel_delay: 0,
        rest_delay: 0,
        show_more: true
      },
      extra: [
        'explore_auto_rest = true',
        'force_more_message += distortion',
        'force_more_message += paralysis',
        'force_more_message += You are marked'
      ]
    },
    caster: {
      label: 'Caster',
      desc: 'Manual skilling, spell-focus safety alerts, Frog-Forward branches, 60% autofight stop.',
      values: {
        frog_world_preset: 'frog_forward',
        frog_aoo_mode: true,
        frog_zot_clock: 'standard',
        frog_flavor_mode: 'curated',
        frog_coffee_break: false,
        frog_no_portal_timers: false,
        frog_id_mode: 'standard',
        autofight_stop: 60,
        hp_warning: 40,
        default_manual_training: true,
        travel_delay: -1,
        rest_delay: -1,
        show_more: true
      },
      extra: [
        'explore_auto_rest = true',
        'spell_slot += blink:b',
        'spell_slot += mirror:m',
        'autofight_wait = false'
      ]
    },
    autopickup: {
      label: 'Auto-Pickup Smart',
      desc: 'Curated rotation + smart autopickup rules for artefacts, runes, staves, and consumables.',
      values: {
        frog_world_preset: 'curated',
        frog_aoo_mode: true,
        frog_zot_clock: 'standard',
        frog_flavor_mode: 'curated',
        frog_coffee_break: false,
        frog_no_portal_timers: false,
        frog_id_mode: 'standard',
        autofight_stop: 55,
        hp_warning: 35,
        default_manual_training: true,
        travel_delay: -1,
        rest_delay: -1,
        show_more: true
      },
      extra: [
        'explore_auto_rest = true',
        'ae += <artefact',
        'ae += <wand of',
        'ae += <magical staff',
        'ae += >curare',
        'ae += >throwing net'
      ]
    }
  };

  const DEFAULT_STATE = {
    frog_personality: '',
    frog_world_preset: 'curated',
    frog_aoo_mode: true,
    frog_zot_clock: 'standard',
    frog_flavor_mode: 'curated',
    frog_coffee_break: false,
    frog_no_portal_timers: false,
    frog_id_mode: 'standard',
    autofight_stop: 55,
    hp_warning: 35,
    default_manual_training: true,
    travel_delay: -1,
    rest_delay: -1,
    show_more: true
  };

  let state = { ...DEFAULT_STATE };
  let extraLines = [];
  let activeGameId = 'frogcrawl-0.1';
  let currentTab = 'visual';
  let commRef = null;
  let modalEl = null;
  let rawArea = null;
  let statusEl = null;
  let gameSelectEl = null;

  function resolveComm(cb) {
    if (commRef && typeof commRef.send_message === 'function') {
      if (cb) cb(commRef);
      return commRef;
    }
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

  /* ------------------------------------------------------------------------
     1. Lossless RC Text Parser & Serializer (Preserves Custom User Lines)
     ------------------------------------------------------------------------ */
  function stripManagedBlock(text) {
    const lines = String(text || '').replace(/\r\n/g, '\n').split('\n');
    const kept = [];
    let inBlock = false;
    for (let i = 0; i < lines.length; i += 1) {
      const t = lines[i].trim();
      if (t === MARK_START) { inBlock = true; continue; }
      if (t === MARK_END)   { inBlock = false; continue; }
      if (!inBlock) kept.push(lines[i]);
    }
    return kept.join('\n').replace(/\n{3,}$/g, '\n\n').trimEnd();
  }

  function parseBool(v, fallback) {
    const s = String(v || '').trim().toLowerCase();
    if (s === 'true' || s === 'yes' || s === '1') return true;
    if (s === 'false' || s === 'no' || s === '0') return false;
    return fallback;
  }

  function parseIntClamped(v, min, max, fallback) {
    const n = parseInt(String(v || '').trim(), 10);
    if (Number.isNaN(n)) return fallback;
    return Math.max(min, Math.min(max, n));
  }

  function parseRcToState(text) {
    const next = { ...DEFAULT_STATE };
    const lines = String(text || '').replace(/\r\n/g, '\n').split('\n');
    const managedExtras = [];
    let inManaged = false;

    const managedKeys = new Set(Object.keys(DEFAULT_STATE));
    for (let i = 0; i < lines.length; i += 1) {
      const raw = lines[i].trim();
      if (raw === MARK_START) { inManaged = true; continue; }
      if (raw === MARK_END)   { inManaged = false; continue; }
      if (!raw || raw.startsWith('#')) continue;

      const m = raw.match(/^([a-z0-9_]+)\s*=\s*(.+)$/i);
      if (!m) {
        if (inManaged) managedExtras.push(raw);
        continue;
      }
      const key = m[1].toLowerCase();
      const val = m[2].trim().replace(/^["']|["']$/g, '');

      if (key === 'frog_personality' || key === 'personality') next.frog_personality = val.toLowerCase();
      else if (key === 'frog_world_preset') next.frog_world_preset = val.toLowerCase();
      else if (key === 'frog_aoo_mode') next.frog_aoo_mode = parseBool(val, true);
      else if (key === 'frog_zot_clock') next.frog_zot_clock = val.toLowerCase();
      else if (key === 'frog_flavor_mode') next.frog_flavor_mode = val.toLowerCase();
      else if (key === 'frog_coffee_break') next.frog_coffee_break = parseBool(val, false);
      else if (key === 'frog_no_portal_timers') next.frog_no_portal_timers = parseBool(val, false);
      else if (key === 'frog_id_mode') next.frog_id_mode = val.toLowerCase();
      else if (key === 'autofight_stop') next.autofight_stop = parseIntClamped(val, 0, 90, 55);
      else if (key === 'hp_warning') next.hp_warning = parseIntClamped(val, 0, 90, 35);
      else if (key === 'default_manual_training') next.default_manual_training = parseBool(val, true);
      else if (key === 'travel_delay') next.travel_delay = parseIntClamped(val, -1, 50, -1);
      else if (key === 'rest_delay') next.rest_delay = parseIntClamped(val, -1, 50, -1);
      else if (key === 'show_more') next.show_more = parseBool(val, true);
      else if (inManaged && !managedKeys.has(key)) managedExtras.push(raw);
    }

    state = next;
    extraLines = managedExtras;
  }

  function buildManagedBlock() {
    const out = [MARK_START];
    if (state.frog_personality) out.push('frog_personality = ' + state.frog_personality);
    out.push('frog_world_preset = ' + state.frog_world_preset);
    out.push('frog_aoo_mode = ' + (state.frog_aoo_mode ? 'true' : 'false'));
    out.push('frog_zot_clock = ' + state.frog_zot_clock);
    out.push('frog_flavor_mode = ' + state.frog_flavor_mode);
    out.push('frog_coffee_break = ' + (state.frog_coffee_break ? 'true' : 'false'));
    out.push('frog_no_portal_timers = ' + (state.frog_no_portal_timers ? 'true' : 'false'));
    out.push('frog_id_mode = ' + state.frog_id_mode);
    out.push('autofight_stop = ' + state.autofight_stop);
    out.push('hp_warning = ' + state.hp_warning);
    out.push('default_manual_training = ' + (state.default_manual_training ? 'true' : 'false'));
    out.push('travel_delay = ' + state.travel_delay);
    out.push('rest_delay = ' + state.rest_delay);
    out.push('show_more = ' + (state.show_more ? 'true' : 'false'));
    extraLines.forEach((line) => {
      if (line && line.trim()) out.push(line.trim());
    });
    out.push(MARK_END);
    return out.join('\n');
  }

  function mergeManagedIntoRaw(existingRaw) {
    const userPart = stripManagedBlock(existingRaw);
    const block = buildManagedBlock();
    return userPart ? (userPart + '\n\n' + block + '\n') : (block + '\n');
  }

  /* ------------------------------------------------------------------------
     2. Obsidian & Emerald Modal UI
     ------------------------------------------------------------------------ */
  function injectStyles() {
    if (document.getElementById('fc-rc-editor-style')) return;
    const style = document.createElement('style');
    style.id = 'fc-rc-editor-style';
    style.textContent = [
      '#fc-rc-modal{position:fixed;inset:0;z-index:960;background:rgba(7,6,10,.78);display:flex;',
      '  align-items:center;justify-content:center;padding:16px;}',
      '#fc-rc-modal.fc-hidden{display:none;}',
      '.fc-rc-card{width:min(820px,96vw);max-height:90vh;display:flex;flex-direction:column;',
      '  background:#131117;border:1px solid #2d3d35;border-radius:10px;color:#f2eadc;',
      '  box-shadow:0 24px 60px rgba(0,0,0,.65);font-family:system-ui,sans-serif;overflow:hidden;}',
      '.fc-rc-head{display:flex;align-items:center;justify-content:space-between;gap:12px;',
      '  padding:12px 16px;background:#0e0d12;border-bottom:1px solid #25332d;}',
      '.fc-rc-head strong{font-size:15px;color:#79bf95;letter-spacing:.02em;}',
      '.fc-rc-tabs{display:flex;gap:8px;padding:10px 16px;border-bottom:1px solid #202825;background:#100f14;}',
      '.fc-rc-tab{background:#181a1f;color:#c9c1b4;border:1px solid #2d3338;border-radius:6px;',
      '  padding:5px 12px;cursor:pointer;font-size:13px;}',
      '.fc-rc-tab.is-active{background:#1d3529;color:#e8fff1;border-color:#4d8b66;}',
      '.fc-rc-body{padding:14px 16px;overflow-y:auto;flex:1;}',
      '.fc-rc-presets{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:8px;margin-bottom:14px;}',
      '.fc-rc-preset{text-align:left;background:#17161d;border:1px solid #2d2a3a;border-radius:8px;',
      '  padding:9px 10px;color:#f2eadc;cursor:pointer;}',
      '.fc-rc-preset:hover{border-color:#79bf95;background:#18241e;}',
      '.fc-rc-preset b{display:block;font-size:13px;color:#bda4f5;margin-bottom:3px;}',
      '.fc-rc-preset span{display:block;font-size:11px;color:#b8b0a3;line-height:1.35;}',
      '.fc-rc-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:10px 14px;}',
      '.fc-rc-field{background:#17161c;border:1px solid #26252f;border-radius:7px;padding:9px 11px;}',
      '.fc-rc-field label{display:flex;justify-content:space-between;align-items:center;font-size:12px;color:#d8d0c2;margin-bottom:5px;}',
      '.fc-rc-field select,.fc-rc-field input[type="range"]{width:100%;}',
      '.fc-rc-field select{background:#0e0d12;color:#f2eadc;border:1px solid #353844;border-radius:5px;padding:5px 7px;font-size:13px;}',
      '.fc-rc-check{display:flex;align-items:center;gap:8px;cursor:pointer;font-size:13px;color:#f2eadc;}',
      '.fc-rc-help{margin-top:6px;font-size:11px;line-height:1.4;color:#a8a095;}',
      '#fc-rc-raw{width:100%;min-height:330px;background:#0b0a0e;color:#e7e0d2;border:1px solid #2e343c;',
      '  border-radius:6px;padding:10px;font:13px/1.45 "Liberation Mono",monospace;resize:vertical;box-sizing:border-box;}',
      '.fc-rc-foot{display:flex;align-items:center;justify-content:space-between;gap:12px;',
      '  padding:11px 16px;background:#0e0d12;border-top:1px solid #25332d;}',
      '#fc-rc-status{font-size:12px;color:#9cc9ad;}'
    ].join('\n');
    document.head.appendChild(style);
  }

  function el(tag, cls, text) {
    const n = document.createElement(tag);
    if (cls) n.className = cls;
    if (text !== undefined && text !== null) n.textContent = String(text);
    return n;
  }

  function setStatus(msg) {
    if (statusEl) statusEl.textContent = msg;
  }

  function syncVisualToRaw() {
    if (!rawArea) return;
    rawArea.value = mergeManagedIntoRaw(rawArea.value);
  }

  function syncRawToVisual() {
    if (!rawArea) return;
    parseRcToState(rawArea.value);
    renderVisualFields();
  }

  let visualHost = null;

  function renderVisualFields() {
    if (!visualHost) return;
    visualHost.innerHTML = '';

    // Starter Presets
    const presetGrid = el('div', 'fc-rc-presets');
    Object.keys(PRESETS).forEach((key) => {
      const p = PRESETS[key];
      const btn = el('button', 'fc-rc-preset');
      btn.type = 'button';
      btn.appendChild(el('b', '', p.label));
      btn.appendChild(el('span', '', p.desc));
      btn.addEventListener('click', () => {
        state = { ...state, ...p.values };
        extraLines = p.extra.slice();
        renderVisualFields();
        syncVisualToRaw();
        setStatus('Applied "' + p.label + '" preset (click Save init.txt to commit).');
      });
      presetGrid.appendChild(btn);
    });
    visualHost.appendChild(presetGrid);

    // Structured Field Grid
    const grid = el('div', 'fc-rc-grid');

    function addSelect(key, title, options, help) {
      const box = el('div', 'fc-rc-field');
      box.appendChild(el('label', '', title));
      const sel = document.createElement('select');
      options.forEach(([v, lbl]) => {
        const opt = document.createElement('option');
        opt.value = v;
        opt.textContent = lbl;
        if (String(state[key]) === String(v)) opt.selected = true;
        sel.appendChild(opt);
      });
      const helpEl = help ? el('div', 'fc-rc-help', '') : null;
      function updateHelp() {
        if (!helpEl) return;
        helpEl.textContent = typeof help === 'function' ? help(sel.value) : help;
      }
      sel.addEventListener('change', () => {
        state[key] = sel.value;
        updateHelp();
        syncVisualToRaw();
      });
      box.appendChild(sel);
      if (helpEl) {
        updateHelp();
        box.appendChild(helpEl);
      }
      grid.appendChild(box);
    }

    function addCheck(key, title, help) {
      const box = el('div', 'fc-rc-field');
      const lbl = el('label', 'fc-rc-check');
      const cb = document.createElement('input');
      cb.type = 'checkbox';
      cb.checked = Boolean(state[key]);
      cb.addEventListener('change', () => {
        state[key] = cb.checked;
        syncVisualToRaw();
      });
      lbl.appendChild(cb);
      lbl.appendChild(document.createTextNode(title));
      box.appendChild(lbl);
      if (help) box.appendChild(el('div', 'fc-rc-help', help));
      grid.appendChild(box);
    }

    function addRange(key, title, min, max, unit, help) {
      const box = el('div', 'fc-rc-field');
      const lbl = el('label');
      lbl.appendChild(el('span', '', title));
      const readout = el('strong', '', String(state[key]) + (unit || ''));
      lbl.appendChild(readout);
      const inp = document.createElement('input');
      inp.type = 'range';
      inp.min = String(min);
      inp.max = String(max);
      inp.value = String(state[key]);
      inp.addEventListener('input', () => {
        state[key] = Number(inp.value);
        readout.textContent = String(state[key]) + (unit || '');
        syncVisualToRaw();
      });
      box.appendChild(lbl);
      box.appendChild(inp);
      if (help) box.appendChild(el('div', 'fc-rc-help', help));
      grid.appendChild(box);
    }

    addSelect('frog_world_preset', 'World Branch Preset (frog_world_preset)', [
      ['curated',      'Curated Rotation (Balanced, Default)'],
      ['frog_forward', 'Frog-Forward (Guaranteed Frog S-Branches)'],
      ['grand_atlas',  'Grand Atlas (All Branches Open)']
    ], (v) => {
      if (v === 'grand_atlas')
        return 'Spawns ALL vanilla and FrogCrawl branches simultaneously in one huge run (High-Score eligible).';
      if (v === 'frog_forward')
        return 'Guarantees every FrogCrawl branch spawns, keeping 1 vanilla Lair branch so the world stays tight.';
      return 'Default balanced rotation: mixes classic DCSS branches with a curated subset of FrogCrawl branches.';
    });
    addSelect('frog_personality', 'Default Personality (frog_personality)',
      PERSONALITIES.map((p) => [p.val, p.label]),
      'Pre-selects your starting FrogCrawl personality trait (modifies HP/MP, aptitudes, or loot).'
    );
    addSelect('frog_zot_clock', 'Zot Clock (frog_zot_clock)', [
      ['standard', 'Standard (0.35 Default)'],
      ['relaxed',  'Relaxed (2x Generous)'],
      ['off',      'Off (No Zot Clock)']
    ], (v) => {
      if (v === 'off')
        return 'Disables the anti-stalling Zot timer completely so you can explore every floor at your own pace.';
      if (v === 'relaxed')
        return 'Doubles the time allowed per floor before Zot warnings trigger (still High-Score eligible).';
      return 'Standard DCSS 0.35 anti-stalling timer that punishes lingering indefinitely on one floor.';
    });
    addSelect('frog_flavor_mode', 'Flavor / Humor (frog_flavor_mode)', [
      ['curated', 'Curated Fantasy (Default)'],
      ['parody',  'Classic Frog Parody & Humor']
    ], (v) => v === 'parody'
      ? 'Enables classic comedic FrogCrawl flavor text and joke/parody portals.'
      : 'Keeps a serious dark-fantasy tone and hides parody/joke portals.'
    );
    addSelect('frog_id_mode', 'Item Identification (frog_id_mode)', [
      ['standard', 'Standard (DCSS 0.35 Default)'],
      ['auto_all', 'Auto-ID All (Potions, Scrolls & Gear — Unscored)'],
      ['classic',  'Classic Manual ID (Try or Scroll of Identify — Challenge)']
    ], (v) => {
      if (v === 'auto_all')
        return 'Automatically identifies every item on sight/pickup (including potions, scrolls, wands, rings, gear, and artefacts). Marks run Modified (Unscored).';
      if (v === 'classic')
        return 'Old-school roguelike rules: no floor/pickup auto-ID. Equip, zap, drink, read, or use a Scroll of Identify to learn what items are (Scored Challenge).';
      return 'Default DCSS 0.35 rules: equipment & wands auto-identify on pickup; potions & scrolls stay unknown until tried or identified.';
    });
    addCheck('frog_aoo_mode', 'Attacks of Opportunity (frog_aoo_mode)',
      'When on, adjacent monsters get a free melee swing when you walk away. Turn off for classic DCSS retreats.');
    addCheck('frog_coffee_break', 'Coffee-Break Mode — 1.5x XP (frog_coffee_break)',
      'Faster sessions with 1.5x XP gain and shorter, condensed branch depths (still High-Score eligible).');
    addCheck('frog_no_portal_timers', 'Disable Portal Timers (frog_no_portal_timers)',
      'Prevents timed portals (Sewer, Ossuary, Ice Cave, WizLab, Frog portals) from expiring so every portal stays open (High-Score eligible).');
    addCheck('default_manual_training', 'Manual Skill Training (default_manual_training)',
      'Start runs with manual skill control so you choose exactly which skills receive XP.');
    addCheck('show_more', 'Pause on --More-- Prompts (show_more)',
      'Pause gameplay on important combat/event messages before continuing.');
    addRange('autofight_stop', 'Auto-Fight Stop HP% (autofight_stop)', 0, 90, '%',
      'Stops Tab auto-fighting automatically when your HP drops below this percentage.');
    addRange('hp_warning', 'Low-HP Warning Threshold (hp_warning)', 0, 90, '%',
      'Flashes a low-HP warning and interrupts auto-explore when HP falls below this threshold.');

    visualHost.appendChild(grid);
  }

  function buildModal() {
    if (modalEl) return;
    injectStyles();

    modalEl = el('div', 'fc-hidden');
    modalEl.id = 'fc-rc-modal';

    const card = el('div', 'fc-rc-card');
    const head = el('div', 'fc-rc-head');
    head.appendChild(el('strong', '', 'FrogCrawl Visual RC Editor (init.txt)'));

    const headRight = el('div', 'fc-bar-right');
    gameSelectEl = document.createElement('select');
    gameSelectEl.title = 'Select WebTiles game slot RC file';
    [
      ['frogcrawl-0.1',    'FrogCrawl Stable (v0.1 / v0.2)'],
      ['frogcrawl-sprint', 'FrogCrawl Sprints'],
      ['frogcrawl-dev',    'FrogCrawl Dev']
    ].forEach(([id, name]) => {
      const opt = document.createElement('option');
      opt.value = id;
      opt.textContent = name;
      gameSelectEl.appendChild(opt);
    });
    gameSelectEl.addEventListener('change', () => {
      activeGameId = gameSelectEl.value;
      requestRcFromServer(activeGameId);
    });
    headRight.appendChild(gameSelectEl);

    const btnClose = el('button', 'fc-btn', 'Close (Esc)');
    btnClose.type = 'button';
    btnClose.addEventListener('click', closeModal);
    headRight.appendChild(btnClose);
    head.appendChild(headRight);
    card.appendChild(head);

    const tabs = el('div', 'fc-rc-tabs');
    const tabVisual = el('button', 'fc-rc-tab is-active', 'Visual Presets & Toggles');
    const tabRaw = el('button', 'fc-rc-tab', 'Raw init.txt');
    tabVisual.type = 'button';
    tabRaw.type = 'button';
    tabs.appendChild(tabVisual);
    tabs.appendChild(tabRaw);
    card.appendChild(tabs);

    const body = el('div', 'fc-rc-body');
    visualHost = el('div');
    rawArea = document.createElement('textarea');
    rawArea.id = 'fc-rc-raw';
    rawArea.spellcheck = false;
    rawArea.style.display = 'none';
    body.appendChild(visualHost);
    body.appendChild(rawArea);
    card.appendChild(body);

    function switchTab(nextTab) {
      currentTab = nextTab;
      tabVisual.classList.toggle('is-active', nextTab === 'visual');
      tabRaw.classList.toggle('is-active', nextTab === 'raw');
      if (nextTab === 'raw') {
        syncVisualToRaw();
        visualHost.style.display = 'none';
        rawArea.style.display = 'block';
        rawArea.focus();
      } else {
        syncRawToVisual();
        rawArea.style.display = 'none';
        visualHost.style.display = 'block';
      }
    }
    tabVisual.addEventListener('click', () => switchTab('visual'));
    tabRaw.addEventListener('click', () => switchTab('raw'));

    const foot = el('div', 'fc-rc-foot');
    statusEl = el('span', '');
    statusEl.id = 'fc-rc-status';
    statusEl.textContent = 'Sign in on WebTiles to load & save your server init.txt.';

    const btnSave = el('button', 'fc-btn fc-btn-emerald', 'Save init.txt');
    btnSave.type = 'button';
    btnSave.addEventListener('click', saveRcToServer);

    foot.appendChild(statusEl);
    foot.appendChild(btnSave);
    card.appendChild(foot);

    modalEl.appendChild(card);
    modalEl.addEventListener('click', (e) => { if (e.target === modalEl) closeModal(); });
    document.body.appendChild(modalEl);

    renderVisualFields();
  }

  function requestRcFromServer(gameId) {
    activeGameId = gameId || activeGameId;
    if (gameSelectEl) gameSelectEl.value = activeGameId;
    setStatus('Loading ' + activeGameId + ' init.txt...');
    const send = (c) => c.send_message('get_rc', { game_id: activeGameId });
    if (commRef) send(commRef);
    else resolveComm(send);
  }

  function saveRcToServer() {
    if (currentTab === 'visual') syncVisualToRaw();
    const contents = rawArea ? rawArea.value : buildManagedBlock() + '\n';

    const legacyArea = document.getElementById('rc_file_contents');
    if (legacyArea) legacyArea.value = contents;

    const send = (c) => {
      c.send_message('set_rc', { game_id: activeGameId, contents: contents });
      setStatus('Saved ' + activeGameId + ' init.txt to WebTiles server!');
    };
    if (commRef) send(commRef);
    else if (window.socket && window.socket.readyState === 1) {
      window.socket.send(JSON.stringify({ msg: 'set_rc', game_id: activeGameId, contents: contents }));
      setStatus('Saved ' + activeGameId + ' init.txt to WebTiles server!');
    } else {
      resolveComm(send);
    }
  }

  function openModal(gameId) {
    buildModal();
    modalEl.classList.remove('fc-hidden');
    requestRcFromServer(gameId || activeGameId);
  }

  function closeModal() {
    if (modalEl) modalEl.classList.add('fc-hidden');
  }

  /* ------------------------------------------------------------------------
     3. Wire into WebTiles `rcfile_contents`, `#fc-topbar` & `.edit_rc_link`
     ------------------------------------------------------------------------ */
  let wired = false;
  function wireCommAndLinks() {
    if (!wired && typeof window.require === 'function' && window.jQuery && window.jQuery.toJSON) {
      try {
        window.require(['comm'], function (comm) {
          if (!comm || typeof comm.register_handlers !== 'function' || wired) return;
          commRef = comm;
          wired = true;
          comm.register_handlers({
            rcfile_contents: function (data) {
              if (!data) return;
              if (data.game_id) activeGameId = data.game_id;
              if (gameSelectEl) gameSelectEl.value = activeGameId;
              if (rawArea) rawArea.value = String(data.contents || '');
              parseRcToState(data.contents || '');
              renderVisualFields();
              setStatus('Loaded ' + activeGameId + ' init.txt (' + String(data.contents || '').length + ' bytes).');
            }
          });
        });
      } catch (_) {}
    }

    // Add "RC Editor" button into #fc-topbar .fc-bar-right
    const right = document.querySelector('#fc-topbar .fc-bar-right');
    if (right && !document.getElementById('fc-btn-rc')) {
      const btn = el('button', 'fc-btn', 'RC Editor');
      btn.type = 'button';
      btn.id = 'fc-btn-rc';
      btn.title = 'Open FrogCrawl Visual init.txt RC Editor';
      btn.addEventListener('click', () => openModal(activeGameId));
      const controlsBtn = Array.from(right.querySelectorAll('button'))
        .find((b) => b.textContent && b.textContent.trim() === 'Controls');
      right.insertBefore(btn, controlsBtn || right.firstChild);
    }

    // Intercept lobby `.edit_rc_link` clicks in capture phase to open Visual RC Editor
    if (!document.body.dataset.fcRcIntercepted) {
      document.body.dataset.fcRcIntercepted = '1';
      document.addEventListener('click', (evt) => {
        const link = evt.target && evt.target.closest ? evt.target.closest('.edit_rc_link') : null;
        if (!link) return;
        evt.preventDefault();
        evt.stopImmediatePropagation();
        const gid = link.getAttribute('data-game_id') || link.dataset.game_id || activeGameId;
        openModal(gid);
      }, { capture: true });

      document.addEventListener('keydown', (evt) => {
        if (evt.key === 'Escape' && modalEl && !modalEl.classList.contains('fc-hidden')) {
          closeModal();
        }
      });
    }

    return wired && Boolean(document.getElementById('fc-btn-rc'));
  }

  function init() {
    buildModal();
    wireCommAndLinks();
    let tries = 0;
    const timer = window.setInterval(() => {
      tries += 1;
      if (wireCommAndLinks() || tries >= 40) window.clearInterval(timer);
    }, 250);
  }

  window.FrogCrawlRcEditor = { open: openModal, close: closeModal, PRESETS };

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init);
  } else {
    init();
  }
})();
