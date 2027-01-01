#!/usr/bin/env node
// Nimmt die sechs Bilder (drei Richtungen mal zwei Szenen) in 1920 x 1080 auf.
// Playwright liegt außerhalb des Repos. Aufruf:
//   PLAYWRIGHT=/pfad/zu/node_modules/playwright-core CHROME=/pfad/zu/chrome node aufnehmen.mjs
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const dir = path.dirname(fileURLToPath(import.meta.url));
const { chromium } = await import(pathToFileURL(path.join(process.env.PLAYWRIGHT, 'index.mjs')).href);
const browser = await chromium.launch({ executablePath: process.env.CHROME });
const page = await browser.newPage({ viewport: { width: 1920, height: 1080 }, reducedMotion: 'reduce' });
const errors = [];
page.on('console', (m) => { if (m.type() === 'error') errors.push(m.text()); });
page.on('pageerror', (e) => errors.push(String(e)));
await page.goto(pathToFileURL(path.join(dir, 'vorschau.html')).href);
await page.evaluate(() => document.fonts.ready);
// Nur die Bühne zeigen, in voller Größe
await page.addStyleTag({ content: '.dch-wahl{display:none!important}body{margin:0!important}.dch-rahmen{border:0!important;border-radius:0!important;width:1920px!important}' });
fs.mkdirSync(path.join(dir, 'bilder'), { recursive: true });
const only = process.argv[2];
for (const style of ['a', 'b', 'c']) for (const scene of ['dschungel', 'nest']) {
  if (only && only !== style) continue;
  await page.evaluate(([s, c]) => {
    const f = document.querySelector('.dch-wahl');
    f.elements.richtung.value = s; f.elements.szene.value = c;
    f.dispatchEvent(new Event('change'));
  }, [style, scene]);
  await page.waitForTimeout(150);
  await page.screenshot({ path: path.join(dir, 'bilder', `${style}-${scene}.png`), clip: { x: 0, y: 0, width: 1920, height: 1080 } });
}
const fonts = await page.evaluate(() => [...document.fonts].map((f) => `${f.family} ${f.weight} ${f.status}`));
console.log(fonts.join('\n'));
console.log(errors.length ? 'FEHLER:\n' + errors.join('\n') : 'Konsole sauber');
await browser.close();
