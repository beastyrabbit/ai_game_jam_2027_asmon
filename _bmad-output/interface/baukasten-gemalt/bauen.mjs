#!/usr/bin/env node
// Baut vorschau.html, eine einzige Datei ohne Adressen nach außen. Aufruf: node bauen.mjs
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), read = (f) => fs.readFileSync(path.join(dir, f), 'utf8'), b64 = (f) => fs.readFileSync(path.join(dir, f)).toString('base64');
const B = Object.fromEntries(['zeichen-an', 'zeichen-aus', 'zeichen-vorn', 'laterne-an', 'kammer-an', 'kammer-aus', 'flamme', 'rahmen-feld', 'rahmen-ring', 'rahmen-balken', 'rahmen-schild'].map((n) => [n, `data:image/webp;base64,${b64(`../anzeigen/teile/${n}.webp`)}`])); for (const n of ['dschungel', 'nest']) B[n] = `data:image/jpeg;base64,${b64(`../kampf/hintergrund/${n}.jpg`)}`;
const fonts = read('../kampf/schriften.css').split('\n').filter((l) => /Rokkitt|Libre Franklin/.test(l)).join('\n').replace(/url\("([^"]+)"\)/g, (m, f) => `url("data:font/woff2;base64,${b64('../kampf/' + f)}")`);
const css = fonts + '\n' + read('../konzepte/seite.css').split('\n').filter((l) => !/dch-rahmen/.test(l)).join('\n') + `
.dch-sel{display:flex;flex-direction:column;gap:4px;font-size:14px;color:var(--mu)}
.dch-sel select{min-height:44px;padding:0 10px;font:600 15px system-ui,sans-serif;color:var(--fg);background:var(--card,Canvas);border:1px solid var(--bd);border-radius:var(--rd)}
.dch-sel option{color:CanvasText;background:Canvas}
.dch button{min-height:44px;padding:0 16px;font:700 15px system-ui,sans-serif;color:var(--primary-foreground,#fff);background:var(--pr);border:0;border-radius:var(--rd);cursor:pointer;touch-action:none;user-select:none}
.dch button:focus-visible{outline:3px solid var(--fg);outline-offset:2px}
.buehne{position:relative;aspect-ratio:16/9;border-radius:var(--rd);overflow:hidden}
.buehne canvas,.buehne svg{position:absolute;inset:0;width:100%;height:100%;display:block}`;
const js = ['../kampf/symbole.js', '../konzepte/teile.js', '../konzepte/szenen.js', 'kern.js', 'baukasten.js', 'seite.js'].map(read).join('\n');
const out = `<!doctype html>\n<html lang="de">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Kampfbildschirm zum Mischen, gemalt</title>\n<style>\n${css}\n</style>\n</head>\n<body>\n${read('seite.html')}<script>window.BILDER=${JSON.stringify(B)}</script>\n<script>\n${js}\n</script>\n</body>\n</html>\n`;
fs.writeFileSync(path.join(dir, 'vorschau.html'), out); console.log('vorschau.html', (out.length / 1048576).toFixed(2), 'MB');
