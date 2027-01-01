#!/usr/bin/env node
// Baut vorschau.html, eine einzige Datei ohne Adressen nach außen. Aufruf: node bauen.mjs
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), read = (f) => fs.readFileSync(path.join(dir, f), 'utf8'), uri = (f) => `data:image/${f.endsWith('jpg') ? 'jpeg' : 'webp'};base64,${fs.readFileSync(path.join(dir, f)).toString('base64')}`;
const B = Object.fromEntries(['zeichen-an', 'zeichen-aus', 'zeichen-vorn', 'laterne-an', 'kammer-an', 'kammer-aus', 'turbine-an', 'turbine-aus', 'flamme'].map((n) => [n, uri(`teile/${n}.webp`)])); B.dschungel = uri('../kampf/hintergrund/dschungel.jpg'); B.nest = uri('../kampf/hintergrund/nest.jpg');
const css = read('../konzepte/seite.css').split('\n').filter((l) => !/dch-rahmen/.test(l)).join('\n') + `
.dch-sel{display:flex;flex-direction:column;gap:4px;font-size:14px;color:var(--mu)}
.dch-sel select{min-height:44px;padding:0 10px;font:600 15px system-ui,sans-serif;color:var(--fg);background:var(--card,Canvas);border:1px solid var(--bd);border-radius:var(--rd)}
.dch-sel option{color:CanvasText;background:Canvas}
.dch button{min-height:44px;padding:0 16px;font:700 15px system-ui,sans-serif;color:var(--primary-foreground,#fff);background:var(--pr);border:0;border-radius:var(--rd);cursor:pointer;touch-action:none;user-select:none}
.dch button:focus-visible{outline:3px solid var(--fg);outline-offset:2px}
.vier{display:grid;grid-template-columns:repeat(4,1fr);gap:8px;margin-bottom:14px}
.vier figure{margin:0}.vier canvas{display:block;width:100%;border-radius:var(--rd);background:#1b1a17}.vier figcaption{margin-top:4px;font-weight:600}
.welt{display:block;width:100%;border-radius:var(--rd)}
@media(max-width:560px){.vier{grid-template-columns:repeat(2,1fr)}}`;
const out = `<!doctype html>\n<html lang="de">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Gemalte Anzeigen für Leben und Munition</title>\n<style>\n${css}\n</style>\n</head>\n<body>\n${read('seite.html')}<script>window.BILDER=${JSON.stringify(B)}</script>\n<script>\n${read('anzeigen.js')}\n</script>\n</body>\n</html>\n`;
fs.writeFileSync(path.join(dir, 'vorschau.html'), out); console.log((out.length / 1048576).toFixed(2), 'MB');
