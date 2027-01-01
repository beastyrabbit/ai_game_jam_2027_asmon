#!/usr/bin/env node
// Ovids Szene mit der Kampfanzeige Linie, ohne Gegner. PLAYWRIGHT=... CHROME=... node hintergrund.mjs
import path from 'node:path'; import fs from 'node:fs'; import { fileURLToPath, pathToFileURL } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), { chromium } = await import(pathToFileURL(path.join(process.env.PLAYWRIGHT, 'index.mjs')).href);
const b = await chromium.launch({ executablePath: process.env.CHROME }), p = await b.newPage({ viewport: { width: 1920, height: 1080 }, reducedMotion: 'reduce' });
await p.goto(pathToFileURL(path.join(dir, '../clean/vorschau.html')).href); await p.waitForFunction(() => window.DCHtest); await p.evaluate(() => document.fonts.ready);
const weg = ['damage', 'damage-from', 'speech', 'squad', 'quest', 'boss', 'map', 'states', 'enemy', 'goal', 'warning'].map((e) => `[data-el=${e}]`).join(); await p.addStyleTag({ content: `.dch-wahl,${weg}{display:none!important}body{margin:0!important}.buehne,.dch-rahmen{border-radius:0!important}` });
const u = 'data:image/jpeg;base64,' + fs.readFileSync(path.join(dir, 'teile/ovid.jpg')).toString('base64'); await p.evaluate(() => window.DCHtest({ art: 'linie', mun: 'beides', ort: 'dschungel', mag: '30', lage: 'kampf', ruhig: true, zusatz: true }));
await p.evaluate((u) => { const e = document.querySelector('.buehne'); e.style.setProperty('background-image', 'url(' + u + ')', 'important'); }, u); await p.waitForTimeout(600); await p.screenshot({ path: path.join(dir, 'teile/hof.jpg'), type: 'jpeg', quality: 84 });
await b.close();
