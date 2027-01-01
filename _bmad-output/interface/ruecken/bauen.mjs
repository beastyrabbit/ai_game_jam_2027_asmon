#!/usr/bin/env node
// Baut vorschau.html, eine einzige Datei ohne Adressen nach außen. Aufruf: node bauen.mjs
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), read = (f) => fs.readFileSync(path.join(dir, f), 'utf8'), M = { '.woff2': 'font/woff2', '.jpg': 'image/jpeg' };
const fonts = read('../kampf/schriften.css').split('\n').filter((l) => /Rokkitt|Libre Franklin/.test(l)).join('\n');
const base = read('../konzepte/seite.css').split('\n').filter((l) => !/dch-rahmen/.test(l)).join('\n');
const extra = `\n.nah{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-bottom:8px}\n.nah figure{margin:0}\n.nah figure>div{aspect-ratio:270/250;border-radius:var(--rd);overflow:hidden;background-size:calc(var(--z)*100%) auto}\n.nah figcaption{margin-top:4px;font-weight:600}\n.weit{aspect-ratio:16/9;border-radius:var(--rd);overflow:hidden;background-size:cover}\n[data-sz=dschungel]{background-image:url("../kampf/hintergrund/dschungel.jpg")}\n[data-sz=nest]{background-image:url("../kampf/hintergrund/nest.jpg")}\n.nah svg,.weit svg{display:block;width:100%;height:100%}\n`;
const css = (fonts + '\n' + base + extra).replace(/url\("([^"]+)"\)/g, (m, f) => `url("data:${M[path.extname(f)]};base64,${fs.readFileSync(path.join(dir, f)).toString('base64')}")`);
const js = ['../kampf/symbole.js', '../konzepte/teile.js', 'ruecken.js'].map(read).join('\n');
fs.writeFileSync(path.join(dir, 'vorschau.html'), `<!doctype html>\n<html lang="de">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Leben auf dem Rücken: drei Ideen</title>\n<style>\n${css}\n</style>\n</head>\n<body>\n${read('seite.html')}<script>\n${js}\n</script>\n</body>\n</html>\n`);
