#!/usr/bin/env node
// Baut aus den Quelldateien zwei Seiten:
//   index.html    zum Arbeiten, lädt die Dateien daneben
//   vorschau.html eine einzige Datei, alles eingebettet, keine Adressen nach außen
// Aufruf: node bauen.mjs
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const dir = path.dirname(fileURLToPath(import.meta.url));
const read = (f) => fs.readFileSync(path.join(dir, f), 'utf8');
const CSS = ['schriften.css', 'seite.css', 'layout.css', 'stil-a.css', 'stil-b.css', 'stil-c.css'];
const JS = ['symbole.js', 'inhalt.js', 'seite.js'];
const MIME = { '.woff2': 'font/woff2', '.ttf': 'font/ttf', '.jpg': 'image/jpeg', '.png': 'image/png' };
const body = read('seite.html');
const head = '<!doctype html>\n<html lang="de">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Down Comes Heaven: Kampfbildschirm, drei Richtungen</title>\n';

fs.writeFileSync(path.join(dir, 'index.html'),
  head + CSS.map((f) => `<link rel="stylesheet" href="${f}">`).join('\n') + '\n</head>\n<body>\n' + body + JS.map((f) => `<script src="${f}"></script>`).join('\n') + '\n</body>\n</html>\n');

const inline = (css) => css.replace(/url\("((?!data:)[^"]+)"\)/g, (m, rel) => {
  const file = path.join(dir, rel);
  const mime = MIME[path.extname(file)];
  if (!mime) throw new Error('Unbekannte Dateiart: ' + rel);
  return `url("data:${mime};base64,${fs.readFileSync(file).toString('base64')}")`;
});
const css = CSS.map((f) => `/* ${f} */\n` + inline(read(f))).join('\n');
const js = JS.map((f) => `/* ${f} */\n` + read(f)).join('\n');
const out = head + '<style>\n' + css + '\n</style>\n</head>\n<body>\n' + body + '<script>\n' + js.replace(/<\/script/g, '<\\/script') + '\n</script>\n</body>\n</html>\n';
if (/(?:src|href)="https?:|url\("?https?:/.test(out)) throw new Error('Vorschau enthält eine Adresse nach außen');
fs.writeFileSync(path.join(dir, 'vorschau.html'), out);
console.log('vorschau.html', (out.length / 1048576).toFixed(2), 'MB');
