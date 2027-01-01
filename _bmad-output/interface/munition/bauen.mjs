#!/usr/bin/env node
// Baut vorschau.html, eine einzige Datei ohne Adressen nach außen. Aufruf: node bauen.mjs
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), read = (f) => fs.readFileSync(path.join(dir, f), 'utf8'), M = { '.woff2': 'font/woff2', '.jpg': 'image/jpeg' };
const fonts = read('../kampf/schriften.css').split('\n').filter((l) => /Rokkitt|Libre Franklin/.test(l)).join('\n');
const base = read('../konzepte/seite.css').split('\n').filter((l) => !/dch-rahmen/.test(l)).join('\n');
const extra = `\n.mun{aspect-ratio:980/440;border-radius:var(--rd);overflow:hidden;background:url("../kampf/hintergrund/dschungel.jpg") 62% 88%/190%}\n.mun svg{display:block;width:100%;height:100%}\n#feuer{min-height:44px;padding:0 18px;font:700 15px system-ui,sans-serif;color:var(--primary-foreground,#fff);background:var(--pr);border:0;border-radius:var(--rd);cursor:pointer;touch-action:none;user-select:none}\n#feuer:focus-visible{outline:3px solid var(--fg);outline-offset:2px}\n`;
const css = (fonts + '\n' + base + extra).replace(/url\("([^"]+)"\)/g, (m, f) => `url("data:${M[path.extname(f)]};base64,${fs.readFileSync(path.join(dir, f)).toString('base64')}")`);
const js = ['../kampf/symbole.js', '../konzepte/teile.js', 'munition.js'].map(read).join('\n');
fs.writeFileSync(path.join(dir, 'vorschau.html'), `<!doctype html>\n<html lang="de">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Munition: drei Anzeigen</title>\n<style>\n${css}\n</style>\n</head>\n<body>\n${read('seite.html')}<script>\n${js}\n</script>\n</body>\n</html>\n`);
