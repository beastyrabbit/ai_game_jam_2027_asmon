#!/usr/bin/env node
// Misst den Kontrast jeder Schrift gegen den wirklich gerenderten Hintergrund.
// Je Richtung und Szene zwei Aufnahmen: mit Schrift und ohne Schrift. Die Schriftfarbe
// kommt aus der ersten, der Hintergrund aus der zweiten: genau die Bildpunkte hinter
// den Buchstaben plus ein Bildpunkt Rand. Gemessen wird ohne Schriftschatten und ohne
// Kontur, also eher zu streng als zu mild.
//   PLAYWRIGHT=... CHROME=... node pruefen.mjs
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const dir = path.dirname(fileURLToPath(import.meta.url));
const { chromium } = await import(pathToFileURL(path.join(process.env.PLAYWRIGHT, 'index.mjs')).href);
const browser = await chromium.launch({ executablePath: process.env.CHROME });
const page = await browser.newPage({ viewport: { width: 1920, height: 1080 }, reducedMotion: 'reduce' });
await page.goto(pathToFileURL(path.join(dir, 'vorschau.html')).href);
await page.evaluate(() => document.fonts.ready);
await page.addStyleTag({ content: '.dch-wahl{display:none!important}body{margin:0!important}.dch-rahmen{border:0!important;border-radius:0!important;width:1920px!important}' });
const clip = { x: 0, y: 0, width: 1920, height: 1080 };
const all = [];
for (const style of ['a', 'b', 'c']) for (const scene of ['dschungel', 'nest']) {
  await page.evaluate(([s, c]) => {
    const f = document.querySelector('.dch-wahl');
    f.elements.richtung.value = s; f.elements.szene.value = c; f.dispatchEvent(new Event('change'));
  }, [style, scene]);
  await page.waitForTimeout(120);
  const withText = (await page.screenshot({ clip })).toString('base64');
  const hide = await page.addStyleTag({ content: '.stage,.stage *,.stage *::before,.stage *::after{color:transparent!important;text-shadow:none!important;-webkit-text-stroke-color:transparent!important;text-decoration-color:transparent!important}' });
  const noText = (await page.screenshot({ clip })).toString('base64');
  await hide.evaluate((n) => n.remove());
  const rows = await page.evaluate(async ([a, b]) => {
    const load = async (d) => { const i = new Image(); i.src = 'data:image/png;base64,' + d; await i.decode(); const c = document.createElement('canvas'); c.width = 1920; c.height = 1080; const x = c.getContext('2d', { willReadFrequently: true }); x.drawImage(i, 0, 0); return x; };
    const A = await load(a), B = await load(b);
    const lin = (v) => { v /= 255; return v <= 0.03928 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4; };
    const L = (r, g, bl) => 0.2126 * lin(r) + 0.7152 * lin(g) + 0.0722 * lin(bl);
    const cr = (l1, l2) => (Math.max(l1, l2) + 0.05) / (Math.min(l1, l2) + 0.05);
    const out = [];
    const stage = document.querySelector('.stage');
    const walker = document.createTreeWalker(stage, NodeFilter.SHOW_TEXT);
    const seen = new Map();
    for (let n = walker.nextNode(); n; n = walker.nextNode()) {
      if (!n.nodeValue.trim()) continue;
      // Ziffern stehen einzeln; zur nächsten Gruppe zusammenfassen
      let el = n.parentElement; const z = el.closest('.z'); if (z) el = z.parentElement;
      if (!el.getClientRects().length || getComputedStyle(el).visibility === 'hidden') continue;
      const r = document.createRange(); r.selectNodeContents(n);
      const q = r.getBoundingClientRect(); if (q.width < 2) continue;
      const e = seen.get(el) || { el, x0: 1e9, y0: 1e9, x1: -1e9, y1: -1e9, text: '' };
      e.x0 = Math.min(e.x0, q.left); e.y0 = Math.min(e.y0, q.top); e.x1 = Math.max(e.x1, q.right); e.y1 = Math.max(e.y1, q.bottom); e.text += n.nodeValue;
      seen.set(el, e);
    }
    for (const e of seen.values()) {
      const x = Math.max(0, Math.floor(e.x0)), y = Math.max(0, Math.floor(e.y0)), w = Math.min(1920 - x, Math.ceil(e.x1 - e.x0)), h = Math.min(1080 - y, Math.ceil(e.y1 - e.y0));
      if (w < 2 || h < 2) continue;
      const pa = A.getImageData(x, y, w, h).data, pb = B.getImageData(x, y, w, h).data;
      // Schriftfarbe: Mittel der Bildpunkte, die sich am stärksten ändern (Kern der Buchstaben)
      const d = []; for (let i = 0; i < pa.length; i += 4) d.push([Math.abs(pa[i] - pb[i]) + Math.abs(pa[i + 1] - pb[i + 1]) + Math.abs(pa[i + 2] - pb[i + 2]), i]);
      d.sort((m, n) => n[0] - m[0]);
      if (d[0][0] < 24) continue;
      const k = Math.max(3, Math.round(d.length * 0.02)); let R = 0, G = 0, Bl = 0;
      for (let j = 0; j < k; j++) { const i = d[j][1]; R += pa[i]; G += pa[i + 1]; Bl += pa[i + 2]; }
      const lt = L(R / k, G / k, Bl / k);
      // Hintergrund: nur die Bildpunkte direkt hinter den Buchstaben und ein Bildpunkt Rand darum
      const thr = Math.max(24, d[0][0] * 0.35), mask = new Uint8Array(w * h);
      for (const [v, i] of d) { if (v < thr) break; const p = i / 4, px = p % w, py = (p / w) | 0;
        for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) { const xx = px + dx, yy = py + dy; if (xx >= 0 && yy >= 0 && xx < w && yy < h) mask[yy * w + xx] = 1; } }
      const cs = []; for (let p = 0; p < mask.length; p++) if (mask[p]) { const i = p * 4; cs.push(cr(lt, L(pb[i], pb[i + 1], pb[i + 2]))); }
      cs.sort((m, n) => m - n);
      const fs = parseFloat(getComputedStyle(e.el.closest('.z') ? e.el : e.el).fontSize);
      const block = e.el.closest('[data-el]');
      out.push({ block: block ? block.dataset.el : '?', text: e.text.trim().slice(0, 28), px: Math.round(fs), stroke: getComputedStyle(e.el).webkitTextStrokeWidth !== '0px',
        min: +cs[0].toFixed(2), p5: +cs[Math.floor(cs.length * 0.05)].toFixed(2), med: +cs[Math.floor(cs.length / 2)].toFixed(2), color: `rgb(${Math.round(R / k)},${Math.round(G / k)},${Math.round(Bl / k)})` });
    }
    return out;
  }, [withText, noText]);
  rows.forEach((r) => all.push({ style, scene, ...r }));
}
await browser.close();

const verbose = process.argv.includes('-v');
for (const style of ['a', 'b', 'c']) for (const scene of ['dschungel', 'nest']) {
  const rows = all.filter((r) => r.style === style && r.scene === scene && !r.stroke).sort((m, n) => m.min - n.min);
  const outl = all.filter((r) => r.style === style && r.scene === scene && r.stroke).sort((m, n) => m.min - n.min);
  const small = rows.filter((r) => r.px < 16);
  console.log(`\n${style.toUpperCase()} ${scene}: ${rows.length} Schriftgruppen, kleinste ${Math.min(...rows.map((r) => r.px))} px`);
  console.log(`  schlechtester Bildpunkt: ${rows[0].min}:1  (${rows[0].block}: "${rows[0].text}", ${rows[0].px} px, ${rows[0].color})`);
  const bad = rows.filter((r) => r.min < 4.5);
  console.log(`  unter 4,5:1 am schlechtesten Bildpunkt: ${bad.length}` + (bad.length ? '\n' + bad.map((r) => `    ${r.min} (5 %: ${r.p5}, Mitte: ${r.med})  ${r.block}: "${r.text}" ${r.px} px ${r.color}`).join('\n') : ''));
  if (outl.length) console.log(`  Schrift mit Kontur, ohne Kontur gemessen: ${outl.map((r) => `"${r.text}" ${r.min}`).join(', ')}`);
  if (small.length) console.log(`  UNTER 16 px: ${small.map((r) => `${r.block} "${r.text}" ${r.px}`).join(', ')}`);
  if (verbose) rows.forEach((r) => console.log(`    ${String(r.min).padStart(6)} ${String(r.p5).padStart(6)} ${String(r.med).padStart(6)}  ${String(r.px).padStart(3)}px ${r.block}: ${r.text}`));
}
