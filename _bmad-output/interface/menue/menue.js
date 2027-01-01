/* Hauptmenü, Escape-Menü und Einstellungen zum Durchklicken. Eine Liste links, immer an derselben Stelle. */
(function () {
  const root = document.querySelector('.dch'), box = root.querySelector('.buehne'), m = root.querySelector('.m'), note = root.querySelector('.hinweis'), still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  const A = { base: 'main', page: null, tab: 'Display', i: 0, ask: null, wait: null, msg: '' };
  const wahl = (n, o, v, h) => ({ t: 'wahl', n, o, v, h }), an = (n, v, h) => ({ t: 'an', n, v, h }), reg = (n, v, a, b, u, h) => ({ t: 'reg', n, v, a, b, u: u || '', h });
  const bau = () => ({
    Display: [wahl('Screen mode', ['Borderless', 'Fullscreen', 'Window'], 0), wahl('Resolution', ['1280 x 720', '1920 x 1080', '2560 x 1440', '3840 x 2160'], 1), wahl('Quality', ['Low', 'Medium', 'High', 'Very high'], 2), wahl('Frame rate limit', ['30', '60', '120', '144', 'None'], 2), an('V-Sync', false), reg('Field of view', 90, 70, 110, '°'), reg('Brightness', 50, 0, 100), an('Motion blur', false)],
    Sound: [reg('Master volume', 80, 0, 100), reg('Weapons and effects', 90, 0, 100), reg('Voices', 100, 0, 100), reg('Music', 70, 0, 100), reg('Interface', 60, 0, 100), an('Mute in background', true)],
    Language: [wahl('Voices', ['English', 'Deutsch'], 0), an('Subtitles', true), wahl('Subtitle size', ['Small', 'Medium', 'Large'], 1)],
    Controls: [wahl('Device', ['Keyboard and mouse', 'Controller'], 0), reg('Mouse sensitivity', 45, 1, 100), reg('Sensitivity while aiming', 35, 1, 100), an('Invert mouse', false), reg('Stick sensitivity', 50, 1, 100), reg('Sensitivity while aiming', 35, 1, 100), wahl('Aim assist', ['Off', 'Light', 'Medium'], 1), an('Vibration', true), wahl('Button labels', ['Automatic', 'Letters', 'Shapes'], 0)],
    Interface: [wahl('Layout', ['Line', 'Strip', 'On the soldier', 'Fire below', 'Lantern below', 'Two tags', 'Boiler and ring', 'Ground line', 'Your own'], 0), wahl('Health', ['Emblem, on the back', 'Emblem, lower left', 'Lantern, on the back', 'Lantern, lower left', 'Tag', 'Boiler', 'Bar'], 0), wahl('Ammo', ['Ember chamber, on the gun', 'Ember chamber, lower right', 'Tag', 'Ring', 'Bar'], 0), wahl('Abilities', ['Row 1 to 9', 'Compact', 'Block 3 x 3'], 0), wahl('Ammo', ['Number and marks', 'Number', 'Marks'], 0), wahl('Shown in combat', ['Essentials', 'Everything'], 0), an('Exact numbers', false), wahl('Damage numbers', ['All', 'Critical only', 'None'], 1), reg('Interface size', 100, 75, 150, '%'), an('Stream mode', false, 'Hides the names and chat of other players')],
    Comfort: [reg('Camera shake', 60, 0, 100), an('Fewer flashes', false), wahl('Hit effects', ['Full', 'Reduced'], 0), wahl('Colours', ['Standard', 'Red-green', 'Blue-yellow'], 0), an('Strong text outlines', false), an('Hold to sprint', true)],
  });
  let W = bau(); const tastBau = () => [['Fire', 'Left mouse'], ['Aim', 'Right mouse'], ['Forward', 'W'], ['Back', 'S'], ['Left', 'A'], ['Right', 'D'], ['Sprint', 'Shift'], ['Jump', 'Space'], ['Dodge', 'Alt'], ['Crouch', 'Ctrl'], ['Lie down', 'Z'], ['Reload', 'R'], ['Swap weapons', 'Q'], ['Pistol', 'X'], ['Use', 'E'], ['Goggles', 'N'], ['Device', 'G'], ['Show everything', 'Tab'], ['Character', 'C'], ['Bag', 'B'], ['Inspect', 'F'], ['Quests', 'L'], ['Map', 'M'], ['Chat', 'Enter'], ...Array.from({ length: 9 }, (_, i) => [`Ability ${i + 1}`, String(i + 1)])]; let K = tastBau();
  const padBau = () => [['Fire', 'RT'], ['Aim', 'LT'], ['Next combo step', 'RB'], ['Dodge', 'B'], ['Jump', 'A'], ['Reload, hold to use', 'X'], ['Swap weapons', 'Y'], ['Pistol', 'Left'], ['Ability 4', 'LB X'], ['Ability 5', 'LB A'], ['Ability 6', 'LB B'], ['Ability 7', 'LB Y'], ['Ability 8', 'LB RB'], ['Ability 9', 'LB R3'], ['Sprint', 'L3'], ['Crouch', 'R3'], ['Goggles, hold to show everything', 'Up'], ['Device', 'Down'], ['Bag', 'Right'], ['Map, hold for quests', 'View']]; let C = padBau(), spr = 0;
  const wort = (n) => SPRACHEN[spr].t[n] || n, geraet = () => W.Controls[0].v, tasten = () => (geraet() ? C : K);
  const VOR = [[0, 0, 0], [1, 1, 0], [3, 1, 2], [4, 2, 0], [5, 3, 2], [6, 4, 1]];
  // Linie und Leiste sind feste Entwürfe. Mischen geht nur bei den gemalten Anzeigen
  const sichtbar = (i) => { if (A.tab === 'Controls') return !i || (geraet() ? i > 3 : i < 4); if (A.tab !== 'Interface') return true; const clean = W.Interface[0].v < 2; return clean ? ![1, 2, 3, 6].includes(i) : i !== 4; };
  const pfeil = (r) => `<svg viewBox="0 0 20 24" aria-hidden="true"><path d="${r ? 'M4 2l14 10L4 22z' : 'M16 2L2 12l14 10z'}"/></svg>`;
  const FRAGE = { Unstuck: ['Moves you back to Post Relief.', 'Move me'], 'Main menu': ['Your progress is saved.', 'Leave'], 'Quit game': ['Your progress is saved.', 'Quit'], Quit: ['Leave the game?', 'Quit'] };
  const FORM = { B: 'M8 3a5 5 0 1 0 .01 0z', X: 'M3.500 3.500h9v9h-9z', Y: 'M8 3l5.500 9.500h-11z' }, PFEIL = { Left: 180, Right: 0, Up: 270, Down: 90 };
  // Knöpfe als eigene einfache Zeichen: Kreis mit Buchstabe oder Form, sonst Kappe
  const knopf = (s) => `<span class="kn" aria-label="${s}">${s.split(' ').map((k) => 'ABXY'.includes(k) ? `<i class="rund">${W.Controls[8].v === 2 ? `<svg viewBox="0 0 16 16"><path d="${k === 'A' ? 'M4 4l8 8M12 4l-8 8' : FORM[k]}"/></svg>` : k}</i>` : PFEIL[k] !== undefined ? `<i class="kreuz"><svg viewBox="0 0 16 16" style="transform:rotate(${PFEIL[k]}deg)"><path d="M4 3l9 5-9 5z"/></svg></i>` : `<i>${k}</i>`).join('')}</span>`;
  const hilfe = () => A.pad ? `<div class="hilfe">${knopf('A')} Select ${knopf('B')} Back</div>` : '';
  const liste = () => A.page === 'settings' ? [...Object.keys(W), 'Back'] : A.page === 'credits' ? ['Back'] : A.base === 'main' ? ['Play', 'Settings', 'Credits', 'Quit'] : ['Resume', 'Settings', 'Edit interface', 'Unstuck', 'Main menu', 'Quit game'];
  function zeile(w, i) {
    const l = `<div id="l${i}">${w.n}${w.h ? `<small>${w.h}</small>` : ''}</div>`;
    if (w.t === 'an') return `<div class="zeile">${l}<button class="schalter" role="switch" aria-checked="${w.v}" aria-labelledby="l${i}" data-an="${i}"><i></i>${w.v ? 'On' : 'Off'}</button></div>`;
    if (w.t === 'reg') return `<div class="zeile">${l}<div class="regler"><input type="range" min="${w.a}" max="${w.b}" value="${w.v}" aria-labelledby="l${i}" data-reg="${i}" style="--v:${((w.v - w.a) / (w.b - w.a)) * 100}%"><output>${w.v}${w.u}</output></div></div>`;
    return `<div class="zeile">${l}<div class="wahl" role="group" aria-labelledby="l${i}"><button data-wahl="${i},-1" aria-label="Previous">${pfeil(0)}</button><span aria-live="polite">${w.o[w.v]}</span><button data-wahl="${i},1" aria-label="Next">${pfeil(1)}</button></div></div>`;
  }
  function tafel() {
    if (A.page === 'credits') return `<section class="tafel"><h2>Credits</h2><dl class="dank"><dt>Made for</dt><dd>AI Game Jam 2027</dd><dt>Images</dt><dd>GPT Image 2.6</dd><dt>Design and code</dt><dd>Claude, GPT and Gemini</dd><dt>Fonts</dt><dd>Rokkitt and Libre Franklin, SIL Open Font License 1.1</dd><dt>Other scripts</dt><dd>Noto Sans, SIL Open Font License 1.1</dd><dt>Flame</dt><dd>Unity Technologies, CC0</dd></dl></section>`;
    if (A.page !== 'settings') return '';
    return `<section class="tafel"><h2 class="wort" lang="${SPRACHEN[spr].code}">${wort(A.tab)}</h2><div class="rolle"><div>${W[A.tab].map((w, i) => (sichtbar(i) ? zeile(w, i) : '')).join('')}</div>${A.tab === 'Controls' ? `<div class="tasten">${tasten().map((k, i) => `<button data-taste="${i}" class="${A.wait === i ? 'warte' : k[1] ? '' : 'leer'}"><span>${k[0]}</span><kbd>${A.wait === i ? (geraet() ? 'Press a button' : 'Press a key') : k[1] ? (geraet() ? knopf(k[1]) : k[1]) : 'None'}</kbd></button>`).join('')}</div>` : ''}${A.tab === 'Language' ? `<h3 id="tx">Text and subtitles</h3><div class="sprachen" role="radiogroup" aria-labelledby="tx">${SPRACHEN.map((l, i) => `<button role="radio" aria-checked="${i === spr}" lang="${l.code}" data-spr="${i}">${l.name}</button>`).join('')}</div>` : ''}</div><div class="unten"><div class="status" role="status">${A.msg || hilfe()}</div><button class="knopf" data-reset>Reset ${A.tab.toLowerCase()}</button></div></section>`;
  }
  function draw(fokus) {
    m.dataset.base = A.base; const ro = m.querySelector('.rolle')?.scrollTop || 0, rt = m.dataset.tab; m.dataset.tab = A.tab + geraet(); A.page ? (m.dataset.page = A.page) : delete m.dataset.page; const L = liste(); A.i = Math.min(A.i, L.length - 1);
    m.querySelector('.inhalt').innerHTML = (A.base === 'main' ? '<div class="titel" role="img" aria-label="Down Comes Heaven"></div>' : '<div class="ort"><b>Post Relief</b><span>The Lenience, level 7</span><em>Hold the south wall</em></div>') +
      `<nav class="liste" aria-label="Menu">${L.map((n, i) => `<button class="punkt ${i === A.i ? 'an' : ''} ${n === 'Back' ? 'zurueck' : ''}" data-i="${i}" ${A.page === 'settings' && n === A.tab ? 'aria-current="true"' : ''} lang="${SPRACHEN[spr].code}">${wort(n)}</button>${A.ask === n ? `<div class="frage"><p>${FRAGE[n][0]}</p><div><button class="knopf stark" data-ja>${FRAGE[n][1]}</button><button class="knopf" data-nein>Stay</button></div></div>` : ''}`).join('')}</nav>` + tafel() + (A.base === 'main' && !A.page ? `<div class="fuss"><i></i>Version 0.1 ${hilfe()}</div>` : A.base === 'pause' && !A.page && A.pad ? `<div class="fuss">${hilfe()}</div>` : '');
    const neu = m.querySelector('.rolle'); if (neu && rt === m.dataset.tab) neu.scrollTop = ro;
    for (const r of root.querySelectorAll('[name=eingabe]')) r.checked = (r.value === 'pad') === !!A.pad;
    if (fokus) m.querySelector(typeof fokus === 'string' ? fokus : `[data-i="${A.i}"]`)?.focus();
    for (const r of root.querySelectorAll('[name=ansicht]')) r.checked = r.value === (A.page === 'settings' ? 'settings' : A.base);
  }
  const sag = (t) => (note.textContent = t || '');
  function zurueck() { if (A.wait !== null) { A.wait = null; A.msg = ''; } else if (A.ask) A.ask = null; else if (A.page) { const p = A.page; A.page = null; A.msg = ''; A.i = liste().indexOf(p === 'settings' ? 'Settings' : 'Credits'); } else if (A.base === 'pause') return sag('Resume: zurück ins Spiel.'); draw(true); }
  function los(n) {
    sag(''); if (n !== A.ask) A.ask = null;
    if (n === 'Back') return zurueck(); if (A.page === 'settings') { A.tab = n; A.msg = ''; A.wait = null; return draw(true); }
    if (n === 'Settings') { A.page = 'settings'; A.i = Object.keys(W).indexOf(A.tab); } else if (n === 'Credits') { A.page = 'credits'; A.i = 0; } else if (FRAGE[n]) { A.ask = n; return draw('[data-nein]'); }
    else sag({ Play: 'Play: weiter zur Figur. Kommt als eigener Entwurf.', Resume: 'Resume: zurück ins Spiel.', 'Edit interface': 'Edit interface: Anzeigen verschieben. Kommt als eigener Entwurf.' }[n]); draw(true);
  }
  m.addEventListener('click', (e) => {
    const b = e.target.closest('button'); if (!b) return; const d = b.dataset, R = W[A.tab];
    if (d.i !== undefined) { A.i = +d.i; return los(liste()[A.i]); }
    if ('nein' in d) { A.ask = null; return draw(true); }
    if ('ja' in d) { const a = A.ask; A.ask = null; if (a === 'Main menu') { A.base = 'main'; A.i = 0; } else sag(a === 'Unstuck' ? 'Unstuck: Die Figur steht wieder in Post Relief.' : 'Quit: Das Spiel würde jetzt schließen.'); return draw(true); }
    if (d.an !== undefined) { R[d.an].v = !R[d.an].v; return draw(`[data-an="${d.an}"]`); }
    if (d.wahl) { const [i, s] = d.wahl.split(',').map(Number), w = R[i]; w.v = (w.v + s + w.o.length) % w.o.length; if (A.tab === 'Interface') { if (i === 0) { if (w.v === 8) w.v = s > 0 ? 0 : 7; if (w.v > 1) VOR[w.v - 2].forEach((v, j) => (R[j + 1].v = v)); } else if (i < 4) { const j = VOR.findIndex((v) => v.every((x, q) => x === R[q + 1].v)); R[0].v = j < 0 ? 8 : j + 2; } } return draw(`[data-wahl="${d.wahl}"]`); }
    if (d.spr !== undefined) { spr = +d.spr; return draw(`[data-spr="${d.spr}"]`); }
    if (d.taste !== undefined) { A.wait = +d.taste; A.msg = geraet() ? '' : 'Esc keeps the old key'; A.warten = performance.now(); return draw(`[data-taste="${d.taste}"]`); }
    if ('reset' in d) { W[A.tab] = bau()[A.tab]; if (A.tab === 'Controls') { const g = geraet(); K = tastBau(); C = padBau(); W.Controls[0].v = g; } if (A.tab === 'Language') spr = 0; A.wait = null; A.msg = `${A.tab} reset`; draw('[data-reset]'); }
  });
  m.addEventListener('input', (e) => { const i = e.target.dataset.reg; if (i === undefined) return; const w = W[A.tab][i]; w.v = +e.target.value; e.target.style.setProperty('--v', ((w.v - w.a) / (w.b - w.a)) * 100 + '%'); e.target.nextElementSibling.textContent = w.v + w.u; });
  m.addEventListener('pointerover', (e) => { const b = e.target.closest('.punkt'); if (!b || +b.dataset.i === A.i) return; m.querySelector('.punkt.an')?.classList.remove('an'); b.classList.add('an'); A.i = +b.dataset.i; });
  m.addEventListener('focusin', (e) => { const b = e.target.closest('.punkt'); if (!b) return; m.querySelector('.punkt.an')?.classList.remove('an'); b.classList.add('an'); A.i = +b.dataset.i; });
  m.addEventListener('keydown', (e) => {
    if (A.wait !== null) { e.preventDefault(); const i = A.wait; if (e.key === 'Escape') return zurueck(), draw(`[data-taste="${i}"]`); if (!geraet()) belege(e.key === ' ' ? 'Space' : e.key.length === 1 ? e.key.toUpperCase() : e.key); return; }
    if (e.key === 'Escape') { e.preventDefault(); return zurueck(); }
    const r = { ArrowUp: 'hoch', ArrowDown: 'runter', ArrowLeft: 'links', ArrowRight: 'rechts' }[e.key]; if (r) { e.preventDefault(); gehe(r); }
  });
  function belege(k) { const B = tasten(), i = A.wait, alt = B.findIndex((x, j) => j !== i && x[1] === k); A.msg = ''; if (alt >= 0) { B[alt][1] = ''; A.msg = `${B[alt][0]} has no ${geraet() ? 'button' : 'key'} now`; } B[i][1] = k; A.wait = null; draw(`[data-taste="${i}"]`); }
  // Maustasten belegen: der Klick danach zählt nicht
  let schluck = false; m.addEventListener('pointerdown', (e) => { if (A.wait === null || geraet()) return; e.preventDefault(); e.stopPropagation(); schluck = e.button === 0; belege(['Left mouse', 'Middle mouse', 'Right mouse', 'Mouse 4', 'Mouse 5'][e.button]); }, true);
  m.addEventListener('click', (e) => { if (schluck) { schluck = false; e.stopPropagation(); } }, true); m.addEventListener('contextmenu', (e) => e.preventDefault());
  // Ein Weg für Pfeiltasten und Controller
  function gehe(r) {
    const f = document.activeElement, hin = (e) => { e?.focus(); e?.scrollIntoView({ block: 'nearest' }); }, q = (s) => [...m.querySelectorAll(s)]; if (!m.contains(f) || f === m) return hin(m.querySelector(`[data-i="${A.i}"]`));
    if (f.closest('.frage')) { const b = q('.frage button'); return hin(b[(b.indexOf(f) + 1) % b.length]); }
    if (f.closest('.punkt')) { const n = liste().length; if (r === 'hoch' || r === 'runter') return hin(m.querySelector(`[data-i="${(A.i + (r === 'runter' ? 1 : n - 1)) % n}"]`)); if (r === 'rechts' && A.page === 'settings') { if (liste()[A.i] !== 'Back' && liste()[A.i] !== A.tab) los(liste()[A.i]); hin(ziele()[0]); } return; }
    const Z = ziele(), i = Z.findIndex((e) => e === f || (f.dataset.wahl && e.dataset.wahl?.split(',')[0] === f.dataset.wahl.split(',')[0])), sp = f.dataset.taste !== undefined ? 2 : f.dataset.spr !== undefined ? 3 : 1, raster = (e) => e && (sp === 2 ? e.dataset.taste : e.dataset.spr) !== undefined, nr = sp > 1 ? +(f.dataset.taste ?? f.dataset.spr) : 0;
    if (r === 'runter') { const z = Z[i + sp]; return hin(sp > 1 && !raster(z) ? Z[Z.length - 1] : z); } if (r === 'hoch') { const z = Z[i - sp]; return hin(sp > 1 && !raster(z) ? Z[i - nr - 1] : z || Z[i]); }
    if (sp > 1) { if (r === 'links') return nr % sp ? hin(Z[i - 1]) : hin(m.querySelector('[aria-current=true]')); return nr % sp < sp - 1 && raster(Z[i + 1]) ? hin(Z[i + 1]) : undefined; }
    if (f.dataset.wahl) return m.querySelector(`[data-wahl="${f.dataset.wahl.split(',')[0]},${r === 'rechts' ? 1 : -1}"]`).click(); if (f.dataset.an !== undefined) return f.click();
    if (f.type === 'range') { f.value = +f.value + (r === 'rechts' ? 5 : -5); return f.dispatchEvent(new Event('input', { bubbles: true })); } if (r === 'links') hin(m.querySelector('[aria-current=true]'));
  }
  const ziele = () => [...m.querySelectorAll('.tafel [data-wahl$=",1"],.tafel [data-an],.tafel [data-reg],.tafel [data-taste],.tafel [data-spr],.tafel [data-reset]')];
  // Echter Controller über den Browser. Reihenfolge nach dem Standard der Gamepad-Schnittstelle
  const NAME = ['A', 'B', 'X', 'Y', 'LB', 'RB', 'LT', 'RT', 'View', 'Menu', 'L3', 'R3', 'Up', 'Down', 'Left', 'Right']; let alt = [], stick = '', halt = 0;
  function pad(n) {
    let g = null; try { g = [...navigator.getGamepads()].find((p) => p && p.mapping === 'standard'); } catch { return; } if (!g) return;
    const jetzt = g.buttons.map((b) => b.pressed || b.value > 0.5), neu = NAME.filter((_, i) => jetzt[i] && !alt[i]), los_ = NAME.filter((_, i) => !jetzt[i] && alt[i]), vor = alt; alt = jetzt;
    if (A.wait !== null && geraet()) { if (n - A.warten > 250 && los_.length) { const h = ['LB', 'L3'].find((k) => k !== los_[0] && vor[NAME.indexOf(k)]); belege((h ? h + ' ' : '') + los_[0]); } return; }
    const ax = g.axes, s = ax[1] < -0.6 ? 'hoch' : ax[1] > 0.6 ? 'runter' : ax[0] < -0.6 ? 'links' : ax[0] > 0.6 ? 'rechts' : ''; let r = { Up: 'hoch', Down: 'runter', Left: 'links', Right: 'rechts' }[neu.find((k) => PFEIL[k] !== undefined)]; if (s && (s !== stick || n > halt)) { r = s; halt = n + (s === stick ? 130 : 380); } stick = s;
    if ((neu.length || r) && !A.pad) { A.pad = true; W.Controls[0].v = 1; draw(true); } if (r) gehe(r);
    if (neu.includes('A')) { const f = document.activeElement; m.contains(f) && f.click ? f.click() : gehe('hoch'); } if (neu.includes('B')) { const t = document.activeElement?.closest?.('.tafel'); t && A.page === 'settings' ? m.querySelector('[aria-current=true]').focus() : zurueck(); }
  }
  root.addEventListener('change', (e) => { if (e.target.name === 'eingabe') { A.pad = e.target.value === 'pad'; W.Controls[0].v = A.pad ? 1 : 0; A.wait = null; return draw(); } if (e.target.name !== 'ansicht') return; const v = e.target.value; Object.assign(A, { ask: null, msg: '', wait: null, i: 0 }); if (v === 'settings') { A.page = 'settings'; A.i = Object.keys(W).indexOf(A.tab); } else { A.page = null; A.base = v; } sag(''); draw(); });
  // Funken im Hauptmenü
  const cv = m.querySelector('canvas.funken'), x = cv.getContext('2d'), F = Array.from({ length: 34 }, () => ({ x: Math.random() * 1920, y: Math.random() * 1080, v: 18 + Math.random() * 46, s: 1.5 + Math.random() * 2.6, p: Math.random() * 6 }));
  let last = 0; function tick(n) { requestAnimationFrame(tick); pad(n); if (still || document.hidden || n - last < 15) return; const dt = Math.min(0.06, (n - last) / 1000); last = n; x.clearRect(0, 0, 1920, 1080); if (A.base !== 'main') return; if (pendel) { pendel.step(dt); pendel.draw(); } for (const f of F) { f.y -= f.v * dt; f.x += Math.sin(n / 900 + f.p) * 14 * dt + 10 * dt; if (f.y < -10) { f.y = 1090; f.x = Math.random() * 1920; } x.globalAlpha = 0.25 + 0.5 * Math.abs(Math.sin(n / 700 + f.p)); x.fillStyle = '#ffae4a'; x.beginPath(); x.arc(f.x, f.y, f.s, 0, 7); x.fill(); } }
  let pendel = null; const lade = (u) => new Promise((ok) => { const i = new Image(); i.onload = () => ok(i); i.src = u; }), stil = getComputedStyle(m), adr = (n) => stil.getPropertyValue(n).match(/url\(["']?(.*?)["']?\)/)[1];
  Promise.all([lade(adr('--marke-ganz')), lade(adr('--marke-naht'))]).then((b) => { pendel = MARKEN(m.querySelector('canvas.marken'), b, still); window.DCHm.pendel = pendel; });
  requestAnimationFrame(tick);
  new ResizeObserver(() => m.style.setProperty('--s', box.clientWidth / 1920)).observe(box); m.style.setProperty('--s', box.clientWidth / 1920);
  window.DCHm = { A, draw, sprache(i) { spr = i; draw(); } }; draw();
})();
