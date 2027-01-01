#!/usr/bin/env node
// Lädt von Google Fonts nur die Zeichen, die in sprachen.js vorkommen. Nur für die Vorschau. Aufruf: node schriften-holen.mjs
import fs from 'node:fs'; import path from 'node:path'; import { fileURLToPath } from 'node:url';
const dir = path.dirname(fileURLToPath(import.meta.url)), ziel = path.join(dir, '../schriften/noto'); fs.mkdirSync(ziel, { recursive: true });
globalThis.window = {}; await import('./sprachen.js'); const L = window.SPRACHEN, UA = 'Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 Chrome/130.0 Safari/537.36';
const P = [['Noto Sans SC', ['zh-CN']], ['Noto Sans TC', ['zh-TW']], ['Noto Sans JP', ['ja']], ['Noto Sans KR', ['ko']], ['Noto Sans Thai', ['th']], ['Noto Sans', ['ru', 'uk']], ['Rokkitt', ['en', 'de', 'es-ES', 'es-419', 'pt-BR', 'fr', 'pl', 'tr', 'it', 'cs']], ['Libre Franklin', ['en', 'de', 'es-ES', 'es-419', 'pt-BR', 'fr', 'pl', 'tr', 'it', 'cs']]]; let css = '/* Erzeugt von schriften-holen.mjs. Teilmengen nur für die Menü-Vorschau, alle SIL OFL 1.1 */\n';
for (const [f, c] of P) {
  const text = [...new Set(L.filter((l) => c.includes(l.code)).map((l) => l.name + Object.values(l.t).join('')).join('') + ' ')].join(''), u = `https://fonts.googleapis.com/css2?family=${f.replaceAll(' ', '+')}:wght@700&text=${encodeURIComponent(text)}`;
  const a = await (await fetch(u, { headers: { 'User-Agent': UA } })).text(), m = a.match(/url\((https:[^)]+)\)/); if (!m) throw new Error(f + ': ' + a.slice(0, 200)); const b = Buffer.from(await (await fetch(m[1])).arrayBuffer()), n = f.replaceAll(' ', '') + '-menue.woff2'; fs.writeFileSync(path.join(ziel, n), b);
  css += `@font-face{font-family:"${f === 'Rokkitt' ? 'Rokkitt Menue' : f === 'Libre Franklin' ? 'Franklin Menue' : f}";src:url("../schriften/noto/${n}") format("woff2");font-weight:100 900;font-display:block}\n`; console.log(f, text.length, 'Zeichen', b.length, 'Byte');
}
fs.writeFileSync(path.join(dir, 'schriften-menue.css'), css);
const o = await fetch('https://raw.githubusercontent.com/google/fonts/main/ofl/notosans/OFL.txt'); if (!o.ok) throw new Error('OFL'); fs.writeFileSync(path.join(ziel, 'OFL.txt'), await o.text());
for (const n of ['notosanssc', 'notosanstc', 'notosansjp', 'notosanskr', 'notosansthai']) { const r = await fetch(`https://raw.githubusercontent.com/google/fonts/main/ofl/${n}/OFL.txt`), t = await r.text(); fs.writeFileSync(path.join(ziel, `OFL-${n}.txt`), t); console.log(n, r.status, t.split('\n')[0]); }
