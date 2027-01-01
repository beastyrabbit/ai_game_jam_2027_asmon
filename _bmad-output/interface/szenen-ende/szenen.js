/* Gespräch, am Boden, Ende. Texte aus story/hauptquests.md und story/nebenquests.md. Nichts davon hält die Welt an. */
(function () {
  const root = document.querySelector('.dch'), box = root.querySelector('.buehne'), m = root.querySelector('.m'), F = root.querySelector('form').elements, $ = (s) => m.querySelector(s), still = matchMedia('(prefers-reduced-motion: reduce)').matches;
  let S = {}, uhr = [], pendel = null; const nach = (ms, f) => uhr.push(setTimeout(f, ms)), halt = () => { uhr.forEach(clearTimeout); uhr = []; }, dauer = (t) => Math.max(1600, (t.split(' ').length / 2.6) * 1000) + 450;
  const satz = (wer, t) => { const e = $('.satz'); e.innerHTML = t ? `<b>${wer}</b>${t}` : ''; }, taste = (t) => `<kbd>${t}</kbd>`;

  /* Gespräch: Streifen unten, das Gesicht bleibt frei. Mausrad oder Pfeile wählen, E bestätigt, Weggehen beendet es */
  const TEXT = { auftrag: 'Eight of ours are lying out there. Bring me the rifles. Bring the tags too, if they’re loose.', frage: 'I’ll say a few words. They like that. The rifles.', abgabe: 'Welcome home. You did so well, all eight of you. Tags? In the box, please.' };
  const WAHL = { auftrag: [['ja', 'Take the quest'], ['frage', 'Ask what happens to them'], ['weg', 'Not now']], frage: [['ja', 'Take the quest'], ['weg', 'Not now']], abgabe: [['gib', 'Hand over the rifles and tags'], ['weg', 'Not now']] };
  function gespraech() {
    const t = S.t, L = WAHL[t] || [], e = $('.streifen'); e.hidden = !t;
    if (t) e.innerHTML = `<header><h2>Tender Ovid</h2>${t === 'abgabe' ? '' : '<p>Tags<span>Side quest</span></p>'}</header><p class="worte">${TEXT[t]}</p>${t === 'abgabe' ? '<p class="was"><b>Soul for the weapon in your hand</b></p>' : '<p class="was">Recover rifles and tags<b>Soul for one weapon</b></p>'}<div class="wahl">${L.map(([k, n], i) => `<button data-wahl="${k}" class="${i === S.i ? 'an' : ''}"><i></i>${n}${i === S.i ? taste('E') : ''}</button>`).join('')}</div>`;
    $('.zeichen').className = `zeichen ${S.stand}`; $('.rede').hidden = !!t; $('.rede').innerHTML = `${taste('E')}Talk to Ovid`; const q = $('.auftrag'); q.hidden = S.stand === 'neu' || S.stand === 'fertig'; q.innerHTML = `<b>Tags<i></i></b><span>${S.stand === 'bereit' ? 'Return to Tender Ovid' : 'Recover rifles and tags <strong>0/8</strong>'}</span>`;
  }
  function tu(k) {
    if (k === 'frage') { S.t = 'frage'; S.i = 0; } else if (k === 'weg') S.t = null; else if (k === 'ja') { S.t = null; S.stand = 'offen'; $('.auftrag').classList.add('blink'); nach(900, () => $('.auftrag').classList.remove('blink')); } else if (k === 'gib') { S.t = null; S.stand = 'fertig'; const g = $('.gewinn'); g.innerHTML = '<b>+40 soul</b>Ashlar Carbine'; g.classList.add('an'); nach(2600, () => g.classList.remove('an')); }
    gespraech();
  }
  const rede = () => { if (S.stand === 'fertig') return; S.t = S.stand === 'bereit' ? 'abgabe' : S.stand === 'neu' ? 'auftrag' : 'frage'; if (S.stand === 'offen') { S.t = null; satz('Ovid', 'The rifles, old friend. ... Not you, soldier.'); nach(2600, () => satz()); } S.i = 0; gespraech(); };

  /* Am Boden: was einen erwischt hat, was dagegen hilft, wie es weitergeht */
  function boden() {
    const trupp = S.trupp; $('.boden').innerHTML = `<div class="kopf_"><h1>You are down</h1><p>Your rifle is fine.</p></div>
      <section class="schuld"><h2>What got you</h2><div class="letzter"><span class="bild_"></span><div><b>Spitter</b><p>Acid spit<em>82</em></p></div></div><p class="rat">Leave the marked spot before it lands.</p><ul><li>Runner, bite<em>24</em></li><li>Runner, bite<em>24</em></li></ul></section>
      <div class="auf">${trupp ? '<div class="hilfe"><p>Wick is coming to help you up</p><div><i></i></div></div>' : ''}<button data-auf class="${trupp ? 'zweit' : ''}">${taste('E')}<span>Get up at the north gate<small>96 m back. You keep everything.</small></span></button></div>`;
    if (trupp) { void $('.hilfe i').offsetWidth; $('.hilfe i').classList.add('an'); nach(6000, () => { satz('Wick', 'Up. The rifle’s still working.'); hoch(); nach(2400, () => satz()); }); }
  }
  function hoch() { S.hoch = true; m.classList.add('hoch'); $('.boden').innerHTML = ''; nach(3400, () => S.was === 'boden' && zeig('boden')); }

  /* Ende: letzte Zeilen auf dem Dach, drei Lichter am Horizont, Titel, danach geht es weiter */
  const ZEILEN = [['Tully', 'Foreman! Command answered!'], ['Garrity', 'What did they say?'], ['Tully', 'They said, who is this?'], ['Tully', 'Then they sent a list. Posts gone quiet. Four hundred and twelve.'], ['Garrity', 'Four hundred and eleven.', 'licht'], ['Garrity', 'Spare. Pick one.'], ['Ovid', 'Somewhere, it runs.'], ['Squad', 'So we run!']];
  const LICHT = ['turm', 'grube', 'ring1', 'ring2', 'ring3'];
  function ende(i = 0) {
    if (i >= ZEILEN.length) return titel(); const [wer, t, was] = ZEILEN[i]; satz(wer, t); let d = dauer(t);
    if (was) { LICHT.forEach((n, k) => nach(1900 + [0, 1700, 3200, 3700, 4200][k], () => $(`.${n}`).classList.add('an'))); nach(1800, () => satz()); d = 7400; } nach(d, () => ende(i + 1));
  }
  function titel() { halt(); satz(); LICHT.forEach((n) => $(`.${n}`).classList.add('an')); m.classList.add('titelt'); S.titel = true; $('.zahl b').textContent = '412'; nach(still ? 0 : 1700, () => { $('.zahl b').textContent = '411'; $('.zahl').classList.add('neu'); }); nach(still ? 0 : 2700, () => { m.classList.add('fertig'); $('[data-weiter]').focus({ preventScroll: true }); }); }
  const dank = (an) => { m.classList.toggle('dankt', an); $(an ? '[data-zurueck]' : '[data-dank]').focus({ preventScroll: true }); };

  function zeig(was) {
    halt(); satz(); const trupp = F.trupp.value === 'trupp'; S = { was, trupp, t: null, i: 0, stand: 'neu' }; m.className = 'm ' + was; for (const n of LICHT) $(`.${n}`).classList.remove('an'); $('.zahl').classList.remove('neu'); $('.gewinn').classList.remove('an'); $('.boden').innerHTML = ''; for (const e of root.querySelectorAll('[data-nur]')) e.hidden = e.dataset.nur !== was;
    if (was === 'gespraech') { S.t = 'auftrag'; gespraech(); } else if (was === 'boden') boden(); else nach(900, () => ende());
  }
  root.addEventListener('click', (e) => { const b = e.target.closest('button'), d = b?.dataset; if (!b) return; if (d.wahl) tu(d.wahl); else if ('rede' in d) rede(); else if ('auf' in d) { halt(); hoch(); } else if ('weiter' in d) { halt(); m.classList.add('weg'); nach(2600, () => zeig('ende')); } else if ('dank' in d) dank(true); else if ('zurueck' in d) dank(false); else if (b.id === 'spaeter') { S.stand = 'bereit'; S.t = 'abgabe'; S.i = 0; gespraech(); } else if (b.id === 'vorn') zeig(S.was); else if (b.id === 'titel') titel(); });
  m.addEventListener('pointerover', (e) => { const b = e.target.closest('[data-wahl]'); if (!b) return; const i = [...b.parentNode.children].indexOf(b); if (i !== S.i) { S.i = i; gespraech(); } });
  const schritt = (d) => { const n = (WAHL[S.t] || []).length; if (n) { S.i = (S.i + d + n) % n; gespraech(); } }, ja = () => { if (S.was === 'gespraech') S.t ? tu(WAHL[S.t][S.i][0]) : rede(); else if (S.was === 'boden' && !S.hoch) $('[data-auf]')?.click(); };
  m.addEventListener('wheel', (e) => { if (S.was === 'gespraech' && S.t) { e.preventDefault(); schritt(Math.sign(e.deltaY)); } }, { passive: false });
  addEventListener('keydown', (e) => { if (e.ctrlKey || e.metaKey || e.altKey || e.target.matches('input')) return; const k = e.key.toLowerCase(); if (k === 'e') ja(); else if (k === 'arrowdown' || k === 'arrowup') { if (S.was === 'gespraech' && S.t) { e.preventDefault(); schritt(k === 'arrowdown' ? 1 : -1); } } else if ((k === 'arrowleft' || k === 'arrowright') && S.titel) { const L = [...m.querySelectorAll('.danach button')], i = L.indexOf(document.activeElement); L[(i + (k === 'arrowright' ? 1 : -1) + L.length) % L.length].focus(); } else if (k === 'escape') { if (m.classList.contains('dankt')) dank(false); else if (S.was === 'gespraech') tu('weg'); else if (S.was === 'ende' && !S.titel) titel(); } });
  root.querySelector('form').addEventListener('change', (e) => { e.target.blur(); zeig(e.target.name === 'was' ? e.target.value : S.was); }); root.querySelector('form').addEventListener('submit', (e) => e.preventDefault());
  let alt = [], ps = false; (function pad() { requestAnimationFrame(pad); let g; try { g = [...navigator.getGamepads()].find((p) => p?.mapping === 'standard'); } catch { return; } if (!g) return; const j = g.buttons.map((b) => b.pressed), n = (i) => j[i] && !alt[i]; if (n(12)) schritt(-1); if (n(13)) schritt(1); if (S.titel) { const L = [...m.querySelectorAll('.danach button')], i = L.indexOf(document.activeElement); if (n(14)) L[Math.max(0, i - 1)].focus(); if (n(15)) L[Math.min(L.length - 1, i + 1)].focus(); if (n(0)) document.activeElement.click(); if (n(1) && m.classList.contains('dankt')) dank(false); } else if (n(0) || n(2)) ja(); else if (n(1) && S.was === 'gespraech') tu('weg'); alt = j; })();
  const mass = () => m.style.setProperty('--s', box.clientWidth / 1920); mass(); new ResizeObserver(mass).observe(box);
  const lade = (u) => new Promise((ok) => { const i = new Image(); i.onload = () => ok(i); i.src = u; }), adr = (n) => getComputedStyle(m).getPropertyValue(n).match(/url\(["']?(.*?)["']?\)/)[1]; Promise.all([lade(adr('--marke-ganz')), lade(adr('--marke-naht'))]).then((b) => { pendel = window.MARKEN($('canvas'), b, still); let l = 0; const tick = (n) => { requestAnimationFrame(tick); if (still || document.hidden || !S.titel || n - l < 15) return; pendel.step(Math.min(0.06, (n - l) / 1000)); l = n; pendel.draw(); }; requestAnimationFrame(tick); });
  zeig('gespraech'); window.DCHe = { get S() { return S; }, zeig, titel, tu, dank };
})();
