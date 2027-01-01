#!/usr/bin/env node
// Spielbild hinter dem Escape-Menü: Entwurf Linie ohne Trupp, Untertitel und Schadenszahlen. PLAYWRIGHT=... CHROME=... node hintergrund.mjs
import path from 'node:path'; import { fileURLToPath, pathToFileURL } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), { chromium } = await import(pathToFileURL(path.join(process.env.PLAYWRIGHT, 'index.mjs')).href);
const b = await chromium.launch({ executablePath: process.env.CHROME }), p = await b.newPage({ viewport: { width: 1920, height: 1080 }, reducedMotion: 'reduce' });
await p.goto(pathToFileURL(path.join(dir, '../clean/vorschau.html')).href); await p.waitForFunction(() => window.DCHtest);
await p.addStyleTag({ content: '.dch-wahl,[data-el=squad],[data-el=speech],[data-el=damage],[data-el=damage-from],[data-el=health],[data-el=dodge],[data-el=states]{display:none!important}body{margin:0!important}.buehne{border-radius:0!important}' });
await p.evaluate(() => window.DCHtest({ art: 'linie', mun: 'beides', ort: 'dschungel', mag: '30', lage: 'kampf' })); await p.screenshot({ path: path.join(dir, 'pause.jpg'), type: 'jpeg', quality: 84 }); await b.close();
