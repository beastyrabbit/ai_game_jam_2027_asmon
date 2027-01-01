#!/usr/bin/env node
// Spielbilder ohne Minimap und Questanzeige, beides zeichnet der Entwurf selbst. PLAYWRIGHT=... CHROME=... node hintergrund.mjs
import path from 'node:path'; import fs from 'node:fs'; import { fileURLToPath, pathToFileURL } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), { chromium } = await import(pathToFileURL(path.join(process.env.PLAYWRIGHT, 'index.mjs')).href);
const b = await chromium.launch({ executablePath: process.env.CHROME }), p = await b.newPage({ viewport: { width: 1920, height: 1080 }, reducedMotion: 'reduce' });
await p.goto(pathToFileURL(path.join(dir, '../clean/vorschau.html')).href); await p.waitForFunction(() => window.DCHtest); await p.evaluate(() => document.fonts.ready);
const weg = ['damage', 'damage-from', 'speech', 'squad', 'map', 'quest', 'boss', 'enemy', 'goal', 'warning'].map((e) => `[data-el=${e}]`).join(); await p.addStyleTag({ content: `.dch-wahl,${weg}{display:none!important}body{margin:0!important}.buehne,.dch-rahmen{border-radius:0!important}` });
for (const [n, ort] of [['draussen', 'dschungel'], ['nest', 'nest'], ['halle', 'dschungel']]) {
  await p.evaluate((ort) => window.DCHtest({ art: 'linie', mun: 'beides', ort, mag: '30', lage: 'kampf', ruhig: true }), ort);
  if (n === 'halle') { const u = 'data:image/webp;base64,' + fs.readFileSync(path.join(dir, '../../concept-art-welt/07-zentrale-stellung.webp')).toString('base64'); await p.evaluate((u) => { for (const e of document.querySelectorAll('*')) if (getComputedStyle(e).backgroundImage.startsWith('url')) { e.style.setProperty('background-image', `url(${u})`, 'important'); e.style.setProperty('background-size', 'cover', 'important'); } for (const i of document.querySelectorAll('.dch image, .dch img')) { i.setAttribute('href', u); i.setAttribute('preserveAspectRatio', 'xMidYMid slice'); } }, u); await p.waitForTimeout(600); }
  await p.screenshot({ path: path.join(dir, `teile/${n}.jpg`), type: 'jpeg', quality: 82 });
}
await b.close();
