#!/usr/bin/env node
// Bilder in 1920 x 1080. PLAYWRIGHT=/pfad/playwright-core CHROME=/pfad/chrome node aufnehmen.mjs
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath, pathToFileURL } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url));
const { chromium } = await import(pathToFileURL(path.join(process.env.PLAYWRIGHT, 'index.mjs')).href);
const b = await chromium.launch({ executablePath: process.env.CHROME }), p = await b.newPage({ viewport: { width: 1920, height: 1080 }, reducedMotion: 'reduce' }), err = [];
p.on('console', (m) => m.type() === 'error' && err.push(m.text())); p.on('pageerror', (e) => err.push(String(e)));
await p.goto(pathToFileURL(path.join(dir, 'vorschau.html')).href); await p.evaluate(() => document.fonts.ready);
await p.addStyleTag({ content: '.dch-wahl{display:none!important}body{margin:0!important}.dch-rahmen{border-radius:0!important}' });
fs.mkdirSync(path.join(dir, 'bilder'), { recursive: true });
const V = { '1-marken': { hpArt: 'marke', amArt: 'marke', ab: 'reihe' }, '3-soldat': { hpArt: 'soldat', amArt: 'soldat', ab: 'reihe' }, '4-kessel': { hpArt: 'kessel', amArt: 'trommel', ab: 'block' }, '5-band': { hpArt: 'band', amArt: 'band', ab: 'kompakt' } };
const J = { szene: 'dschungel', mag: '30', lage: 'kampf', art: 'zehn' }, X = { szene: 'nest', mag: '300', lage: 'kampf', art: 'zehn' };
const shots = Object.entries(V).flatMap(([n, v]) => [[n + '-dschungel', { ...J, ...v }], [n + '-nest-300-schuss', { ...X, ...v }], [n + '-nest-knapp', { ...X, ...v, hp: 0.22, ammo: 0.12 }]]);
shots.push(['mischung-ruecken-trommel', { ...J, hpArt: 'soldat', amArt: 'trommel', ab: 'reihe', art: 'flaeche' }], ['mischung-kessel-waffe', { ...X, hpArt: 'kessel', amArt: 'soldat', ab: 'kompakt', art: 'flaeche' }], ['mischung-marke-band', { ...J, hpArt: 'marke', amArt: 'band', ab: 'block', art: 'flaeche', mag: '5' }], ['marken-flaeche-ruhe', { ...J, ...V['1-marken'], art: 'flaeche', lage: 'ruhe' }]);
for (const [n, a] of shots) { await p.evaluate((q) => window.DCHtest(q), a); await p.waitForTimeout(60); await p.screenshot({ path: path.join(dir, 'bilder', n + '.jpg'), type: 'jpeg', quality: 90 }); }
// Alle Kombinationen auf Rechenfehler und herausragende Teile prüfen
let bad = [], count = 0;
for (const hpArt of ['marke', 'soldat', 'kessel', 'band']) for (const amArt of ['marke', 'soldat', 'trommel', 'band']) for (const ab of ['reihe', 'kompakt', 'block']) for (const szene of ['dschungel', 'nest']) for (const mag of ['5', '30', '300']) for (const lage of ['kampf', 'ruhe']) {
  count++; const r = await p.evaluate((q) => { window.DCHtest(q); const s = document.querySelector('.dch-rahmen svg'); if (/NaN|undefined/.test(s.innerHTML)) return 'Rechenfehler';
    const ids = ['health', 'ammo', 'states', 'dodge', 'speech', 'sets', 'weapon', 'reserve', 'chat', 'weapon-name', 'xp'], bx = [];
    for (const e of s.querySelectorAll('[data-el]')) { const n = e.dataset.el; if (!ids.includes(n) && !/^(slot|combo)/.test(n)) continue; if (n.startsWith('slot') && e.parentElement.closest('[data-el=combo]')) continue; const r = e.getBoundingClientRect(); if (r.left < 0 || r.right > 1920 || r.bottom > 1081) return n + ' ragt hinaus'; bx.push([n.replace(/-\d$/, ''), r.left + 5, r.top + 5, r.right - 5, r.bottom - 5]); }
    for (let i = 0; i < bx.length; i++) for (let j = i + 1; j < bx.length; j++) { const [a, x0, y0, x1, y1] = bx[i], [c, u0, v0, u1, v1] = bx[j]; if (a === c) continue; if (x0 < u1 && u0 < x1 && y0 < v1 && v0 < y1) return a + ' auf ' + c; } return ''; }, { hpArt, amArt, ab, szene, mag, lage, art: 'zehn' });
  if (r) bad.push([hpArt, amArt, ab, szene, mag, lage, r].join(' '));
}
console.log(err.length ? 'FEHLER:\n' + err.join('\n') : 'Konsole sauber', shots.length, 'Bilder,', count, 'Kombinationen,', bad.length, 'Auffälligkeiten'); console.log(bad.slice(0, 40).join('\n')); await b.close();
