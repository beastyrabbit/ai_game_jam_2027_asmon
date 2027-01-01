/* Tasche als Raster ohne Boden. Jedes Ding hat Größe, Platz, Drehung und liegt in der Tasche oder in einer Box. */
window.RASTER = function (S) {
  const { MASS } = window.DATEN, SPALTEN = (c) => (c === 'bag' ? 10 : 7), mass = (i, rot = i.rot) => { const [w, h] = MASS[i.b] || [1, 1]; return rot ? [h, w] : [w, h]; };
  const inhalt = (c) => S.tasche.filter((i) => i.wo === c), boxen = () => S.tasche.filter((i) => i.slot === 'box');
  const belegt = (L, ohne) => { const B = new Set(); for (const i of L) { if (i === ohne || i.x0 === undefined) continue; const [w, h] = mass(i); for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) B.add(`${i.x0 + x},${i.y0 + y}`); } return B; };
  const frei = (B, sp, x, y, w, h) => { if (x < 0 || y < 0 || x + w > sp) return false; for (let b = 0; b < h; b++) for (let a = 0; a < w; a++) if (B.has(`${x + a},${y + b}`)) return false; return true; };
  const passt = (i, c, x, y, rot) => { const [w, h] = mass(i, rot); return frei(belegt(inhalt(c), i), SPALTEN(c), x, y, w, h); };
  // Erster freier Platz von oben. Nach unten ist immer Platz
  const suche = (B, sp, i, drehen = true) => { for (let y = 0; ; y++) for (let x = 0; x < sp; x++) for (const rot of drehen ? [false, true] : [!!i.rot]) { const [w, h] = mass(i, rot); if (frei(B, sp, x, y, w, h)) return { x0: x, y0: y, rot }; } };
  const nimmt = (c, i) => { if (c === 'bag') return true; const b = S.tasche.find((q) => 'k' + q.z === c); return i.slot !== 'box' && b.nimmt(i); };
  function lege(i, c, x, y, rot) { if (!nimmt(c, i)) return false; if (x !== undefined) { if (!passt(i, c, x, y, rot)) return false; Object.assign(i, { wo: c, x0: x, y0: y, rot }); return true; } Object.assign(i, { wo: c }, suche(belegt(inhalt(c), i), SPALTEN(c), { ...i, rot: false }, false)); return true; }
  const rang = (i) => (i.slot === 'box' ? 99 : 0) + mass(i)[0] * mass(i)[1];
  function packe(L, sp) { const B = new Set(), neu = new Map(); for (const i of [...L].sort((a, b) => rang(b) - rang(a) || a.b.localeCompare(b.b) || (b.soul || 0) - (a.soul || 0))) { let p = suche(B, sp, { ...i, rot: false }, false); // quer ist besser lesbar, hochkant nur, wenn es deutlich Platz spart
    if (i.slot === 'main') { const q = suche(B, sp, { ...i, rot: true }, false); if (q.y0 + mass(i, true)[1] < p.y0 + mass(i, false)[1]) p = q; } neu.set(i, p); const [w, h] = mass(i, p.rot); for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) B.add(`${p.x0 + x},${p.y0 + y}`); } return neu; }
  const sammler = (i) => i.slot !== 'box' && boxen().find((b) => b.sammelt && b.nimmt(i)), rein = (i) => lege(i, sammler(i) ? 'k' + sammler(i).z : 'bag');
  function raeume() { for (const i of inhalt('bag')) if (sammler(i)) lege(i, 'k' + sammler(i).z); for (const c of ['bag', ...boxen().map((b) => 'k' + b.z)]) for (const [i, p] of packe(inhalt(c), SPALTEN(c))) Object.assign(i, p); }
  return { SPALTEN, mass, inhalt, boxen, passt, nimmt, lege, packe, rein, raeume };
};
