/* Ende: Dach, Titel, Abspann, letzter Bildschirm. Zeilen aus story/hauptquests.md (H9). Läuft je Spieler, die Welt bleibt nicht stehen. */
(function () {
  const root = document.querySelector('.dch'), box = root.querySelector('.buehne'), m = root.querySelector('.m'), $ = (s) => m.querySelector(s), still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  const ZEILEN = [['Tully', 'Foreman! Command answered!'], ['Garrity', 'What did they say?'], ['Tully', 'They said, who is this?'], ['Tully', 'Then they sent a list. Posts gone quiet. Four hundred and twelve.'], ['Garrity', 'Four hundred and eleven.', 1], ['Garrity', 'Spare. Pick one.'], ['Ovid', 'Somewhere, it runs.'], ['Squad', 'So we run!']];
  // Der Cult nennt die Ausrüstung vor den Leuten. Namen in [ ] fehlen noch
  const ABSPANN = [
    ['gross', 'Down Comes Heaven'], ['paar', 'Created by', '[Team name]'], ['paar', 'Made for', 'AI Game Jam 2027'],
    ['teil', 'Equipment'], ['paar', 'Heavy machine gun', 'Patience'], ['paar', 'Rifle, forty years', 'Calder’s'], ['paar', 'East gun', 'She’s shy'], ['paar', 'Clock', 'Ten past four'],
    ['teil', 'Personnel'], ['paar', 'Foreman', 'Garrity'], ['paar', 'Radio', 'Tully'], ['paar', 'Shield', 'Dunmore'], ['paar', 'Medic', 'Wick'], ['paar', 'Rifle', 'Calder'], ['paar', 'Rifle', 'Calder'], ['paar', 'Tender', 'Ovid'], ['paar', 'Keeper', 'Hobday'], ['paar', 'Spare', 'You'],
    ['teil', 'Made with AI'], ['paar', 'Design, story and code', 'Claude, GPT and Gemini'], ['paar', 'Models', 'GPT and Claude with Blender'], ['paar', 'Paintings', 'GPT Image 2.6'],
    ['teil', 'Made by people'], ['paar', 'Scanned surfaces and plants', 'Poly Haven, CC0'], ['paar', 'Steel and ground', 'Lennart Demes, ambientCG, CC0'], ['paar', 'Flame', 'Unity Technologies, CC0'], ['paar', 'Typefaces', 'Rokkitt, Libre Franklin, Noto Sans, SIL OFL 1.1'], ['paar', 'Engine', 'Unreal Engine'],
    ['satz', 'Somewhere, it runs.'],
  ], BILDER = ['ankunft', 'tor', 'ruine', 'porter', 'nest', 'posten'];
  let S = {}, uhr = [], pendel = null; const nach = (ms, f) => uhr.push(setTimeout(f, ms)), halt = () => { uhr.forEach(clearTimeout); uhr = []; }, dauer = (t) => Math.max(1600, (t.split(' ').length / 2.6) * 1000) + 450, satz = (w, t) => { $('.satz[role]').innerHTML = t ? `<b>${w}:</b>${t}` : ''; };
  $('.rolle').innerHTML = ABSPANN.map(([a, b, c]) => (a === 'paar' ? `<p class="paar"><span>${b}</span><b>${c}</b></p>` : a === 'teil' ? `<h2>${b}</h2>` : `<p class="${a}">${b}</p>`)).join(''); $('.bilder').innerHTML = BILDER.map((n) => `<div class="a-${n}"></div>`).join('');
  const stelle = (art) => { halt(); satz(); S = { art, y: 0, schnell: 0 }; m.className = 'm ' + art; };
  function dach() { stelle('dach'); $('.zahl b').textContent = '412'; $('.zahl').classList.remove('neu'); nach(900, () => zeile(0)); }
  function zeile(i) { if (i >= ZEILEN.length) return titel(); const [w, t, an] = ZEILEN[i]; satz(w, t); let d = dauer(t); if (an) { nach(1800, () => satz()); d = 4600; } /* im Spiel schwenkt die Kamera hier zu den drei Fernzielen */ nach(d, () => zeile(i + 1)); }
  function titel() { stelle('titel'); nach(still ? 0 : 1700, () => { $('.zahl b').textContent = '411'; $('.zahl').classList.add('neu'); }); nach(6500, abspann); }
  function abspann() { stelle('abspann'); S.y = 0; bild(0); if (still) $('.lauf').focus({ preventScroll: true }); rolle(0); }
  const bild = (i) => { if (S.bild === i) return; S.bild = i; [...$('.bilder').children].forEach((e, k) => e.classList.toggle('da', k === i)); };
  // Rollt von selbst. Halten beschleunigt. Bei reduzierter Bewegung steht die Liste still und lässt sich selbst rollen
  function rolle(dt) { const h = $('.rolle').offsetHeight + 1080; if (still) return; S.y += dt * (S.schnell ? 620 : 92); $('.rolle').style.transform = `translateY(${1080 - S.y}px)`; bild(Math.min(BILDER.length - 1, Math.floor((S.y / h) * BILDER.length))); if (S.y > h - 420) schluss(); }
  function schluss() { stelle('schluss'); $('.zahl b').textContent = '411'; $('[data-weiter]').focus({ preventScroll: true }); }
  const vor = () => ({ dach: titel, titel: abspann, abspann: schluss })[S.art]?.();
  root.addEventListener('click', (e) => { const b = e.target.closest('button'), d = b?.dataset; if (!b) return; if ('weiter' in d) { stelle('spiel'); nach(2600, schluss); } else if ('nochmal' in d) abspann(); else if ('vor' in d) { b.blur(); vor(); } else if (d.zu) { b.blur(); ({ dach, abspann, schluss })[d.zu](); } });
  m.addEventListener('pointerdown', (e) => { if (S.art === 'abspann' && !e.target.closest('button')) S.schnell = 1; }); for (const n of ['pointerup', 'pointercancel', 'blur']) addEventListener(n, () => (S.schnell = 0));
  addEventListener('keydown', (e) => { if (e.ctrlKey || e.metaKey || e.altKey || e.target.closest?.('.dch-wahl')) return; const k = e.key.toLowerCase(); if (S.art === 'abspann' && (k === ' ' || k === 'e')) { e.preventDefault(); S.schnell = 1; } else if (k === 'escape' && !e.repeat) vor(); else if (S.art === 'schluss' && (k === 'arrowleft' || k === 'arrowright')) { const L = [...m.querySelectorAll('.danach button')], i = L.indexOf(document.activeElement); L[(i + (k === 'arrowright' ? 1 : -1) + L.length) % L.length].focus(); } }); addEventListener('keyup', () => (S.schnell = 0));
  root.querySelector('form').addEventListener('submit', (e) => e.preventDefault()); const mass = () => m.style.setProperty('--s', box.clientWidth / 1920); mass(); new ResizeObserver(mass).observe(box);
  let alt = []; function pad() { let g; try { g = [...navigator.getGamepads()].find((p) => p?.mapping === 'standard'); } catch { return; } if (!g) return; const j = g.buttons.map((b) => b.pressed), n = (i) => j[i] && !alt[i]; if (S.art === 'abspann' && (j[0] || alt[0])) S.schnell = j[0] ? 1 : 0; if (n(1)) vor(); if (S.art === 'schluss') { const L = [...m.querySelectorAll('.danach button')], i = L.indexOf(document.activeElement); if (n(14)) L[Math.max(0, i - 1)].focus(); if (n(15)) L[Math.min(L.length - 1, i + 1)].focus(); if (n(0)) document.activeElement.click(); } alt = j; }
  const lade = (u) => new Promise((ok) => { const i = new Image(); i.onload = () => ok(i); i.src = u; }), adr = (n) => getComputedStyle(m).getPropertyValue(n).match(/url\(["']?(.*?)["']?\)/)[1]; Promise.all([lade(adr('--marke-ganz')), lade(adr('--marke-naht'))]).then((b) => { pendel = window.MARKEN($('canvas'), b, still); });
  let l = 0; (function tick(t) { requestAnimationFrame(tick); const dt = Math.min(0.05, (t - l) / 1000 || 0); l = t; if (document.hidden) return; pad(); if (S.art === 'abspann') rolle(dt); if (pendel && !still && ['titel', 'schluss'].includes(S.art)) { pendel.step(dt); pendel.draw(); } })(0);
  dach(); window.DCHa = { get S() { return S; }, dach, titel, abspann, schluss };
})();
