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
const ids = ['marken', 'visier', 'soldat', 'kessel', 'linie'];
const shots = ids.flatMap((k, i) => [[k, 'dschungel', 'kampf'], [k, 'nest', 'kampf'], [k, 'dschungel', 'ruhe'], [k, 'nest', 'knapp', 0.22, 14]].map((a) => [i + 1, ...a]));
for (const [i, k, sz, lage, hp, am] of shots) {
  await p.evaluate((a) => window.DCHtest(...a), [k, sz, lage === 'knapp' ? 'kampf' : lage, hp ?? null, am ?? null, false]);
  await p.waitForTimeout(60); await p.screenshot({ path: path.join(dir, 'bilder', `${i}-${k}-${sz}-${lage}.jpg`), type: "jpeg", quality: 90 });
}
console.log(err.length ? 'FEHLER:\n' + err.join('\n') : 'Konsole sauber', shots.length, 'Bilder'); await b.close();
