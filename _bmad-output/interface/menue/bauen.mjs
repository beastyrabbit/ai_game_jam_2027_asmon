#!/usr/bin/env node
// Baut vorschau.html, eine einzige Datei ohne Adressen nach außen. Aufruf: node bauen.mjs
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), read = (f) => fs.readFileSync(path.join(dir, f), 'utf8'), M = { '.woff2': 'font/woff2', '.jpg': 'image/jpeg', '.png': 'image/png', '.webp': 'image/webp' };
const fonts = (read('schriften-menue.css') + read('../kampf/schriften.css')).split('\n').filter((l) => /Rokkitt|Libre Franklin|Franklin Menue|Noto/.test(l)).join('\n');
const css = (fonts + '\n' + read('../konzepte/seite.css').split('\n').filter((l) => !/dch-rahmen/.test(l)).join('\n') + '\n' + read('menue.css')).replace(/url\("([^"]+)"\)/g, (m, f) => `url("data:${M[path.extname(f)]};base64,${fs.readFileSync(path.join(dir, f)).toString('base64')}")`);
const out = `<!doctype html>\n<html lang="de">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Hauptmenü, Escape-Menü, Einstellungen</title>\n<style>\n${css}\n</style>\n</head>\n<body>\n${read('seite.html')}<script>\n${read('sprachen.js')}
${read('marken.js')}
${read('menue.js')}\n</script>\n</body>\n</html>\n`;
fs.writeFileSync(path.join(dir, 'vorschau.html'), out); console.log('vorschau.html', (out.length / 1048576).toFixed(2), 'MB');
