#!/usr/bin/env node
// Baut vorschau.html, eine einzige Datei ohne Adressen nach außen. Aufruf: node bauen.mjs
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), read = (f) => fs.readFileSync(path.join(dir, f), 'utf8');
const M = { '.woff2': 'font/woff2', '.jpg': 'image/jpeg' };
const fonts = read('../kampf/schriften.css').split('\n').filter((l) => /Rokkitt|Libre Franklin/.test(l)).join('\n');
const extra = `\n.dch-sel{display:flex;flex-direction:column;gap:4px;font-size:14px;color:var(--mu)}\n.dch-sel select{min-height:44px;padding:0 10px;font:600 15px system-ui,sans-serif;color:var(--fg);background:var(--card,Canvas);border:1px solid var(--bd);border-radius:var(--rd)}\n.dch-sel option{color:CanvasText;background:Canvas}\n`;
const css = (fonts + '\n' + read('../konzepte/seite.css') + extra).replace(/url\("([^"]+)"\)/g, (m, f) => `url("data:${M[path.extname(f)]};base64,${fs.readFileSync(path.join(dir, f)).toString('base64')}")`);
const js = ['../kampf/symbole.js', '../konzepte/teile.js', '../konzepte/szenen.js', 'baukasten.js', 'seite.js'].map(read).join('\n');
const out = `<!doctype html>\n<html lang="de">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Kampfbildschirm zum Mischen</title>\n<style>\n${css}\n</style>\n</head>\n<body>\n${read('seite.html')}<script>\n${js}\n</script>\n</body>\n</html>\n`;
fs.writeFileSync(path.join(dir, 'vorschau.html'), out); console.log('vorschau.html', (out.length / 1048576).toFixed(2), 'MB');
