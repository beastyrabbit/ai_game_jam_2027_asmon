#!/usr/bin/env node
// Baut vorschau.html, eine einzige Datei ohne Adressen nach außen. Aufruf: node bauen.mjs
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), read = (f) => fs.readFileSync(path.join(dir, f), 'utf8'), M = { '.woff2': 'font/woff2', '.jpg': 'image/jpeg' };
const fonts = read('../kampf/schriften.css').split('\n').filter((l) => /Libre Franklin/.test(l)).join('\n'), css = (fonts + '\n' + read('../konzepte/seite.css').split('\n').filter((l) => !/dch-rahmen/.test(l)).join('\n') + `
.dch-sel{display:flex;flex-direction:column;gap:4px;font-size:14px;color:var(--mu)}
.dch-sel select{min-height:44px;padding:0 10px;font:600 15px system-ui,sans-serif;color:var(--fg);background:var(--card,Canvas);border:1px solid var(--bd);border-radius:var(--rd)}
.dch-sel option{color:CanvasText;background:Canvas}
.dch button{min-height:44px;padding:0 16px;font:700 15px system-ui,sans-serif;color:var(--primary-foreground,#fff);background:var(--pr);border:0;border-radius:var(--rd);cursor:pointer;touch-action:none;user-select:none}
.dch button:focus-visible{outline:3px solid var(--fg);outline-offset:2px}
.buehne{aspect-ratio:16/9;border-radius:var(--rd);overflow:hidden;background-size:cover}.buehne svg{display:block;width:100%;height:100%}
.buehne[data-ort=dschungel]{background-image:url("../kampf/hintergrund/dschungel.jpg")}
.buehne[data-ort=nest]{background-image:url("../kampf/hintergrund/nest.jpg")}`).replace(/url\("([^"]+)"\)/g, (m, f) => `url("data:${M[path.extname(f)]};base64,${fs.readFileSync(path.join(dir, f.startsWith('../schriften') ? f : f)).toString('base64')}")`);
const js = ['../kampf/symbole.js', '../konzepte/teile.js', '../konzepte/szenen.js', 'clean.js', 'seite.js'].map(read).join('\n');
fs.writeFileSync(path.join(dir, 'vorschau.html'), `<!doctype html>\n<html lang="de">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Kampfbildschirm, minimalistisch</title>\n<style>\n${css}\n</style>\n</head>\n<body>\n${read('seite.html')}<script>\n${js}\n</script>\n</body>\n</html>\n`);
