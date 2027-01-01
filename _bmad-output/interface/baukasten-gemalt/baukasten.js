/* Baukasten im gemalten Stil. Unten eine Leinwand mit Spielbild, Rahmen und Füllungen, darüber SVG mit Schrift und Symbolen. */
window.DCHbaukasten = function (K, q) {
  const D = window.DCH, { C, P, T, G, ic, pts, enamel, spares, seam, r1, clamp, rng } = D, { S, I, M, items, glow } = K, TAU = Math.PI * 2;
  const box = (x, y, w, h) => `<path d="M${r1(x)} ${r1(y)}h${r1(w)}v${r1(h)}h${r1(-w)}z" fill="none"/>`;
  const num = (on, x, y, v, o) => (on ? T(x, y, v, Object.assign({ slab: 1, s: 30, w: 800, a: 'middle', out: 6 }, o)) : '');
  const hpN = () => Math.round(S.hp * S.sc.hpMax);

  /* ---------- Malen ---------- */
  // Rahmen in neun Teilen: Ecken bleiben heil, nur die geraden Kanten werden länger
  const KANTE = { feld: [72, 72], balken: [92, 34], platte: [72, 50], schild: [44, 44] };
  function rahmen(n, x, y, w, h, k) {
    const im = I['rahmen-' + n], W = im.width, H = im.height, [sx, sy] = KANTE[n], dx = Math.min(sx * k, w / 2), dy = Math.min(sy * k, h / 2), X = [0, sx, W - sx, W], Y = [0, sy, H - sy, H], U = [x, x + dx, x + w - dx, x + w], V = [y, y + dy, y + h - dy, y + h];
    for (let i = 0; i < 3; i++) for (let j = 0; j < 3; j++) if (U[i + 1] - U[i] > 0.3 && V[j + 1] - V[j] > 0.3) q.drawImage(im, X[i], Y[j], X[i + 1] - X[i], Y[j + 1] - Y[j], U[i], V[j], U[i + 1] - U[i] + 0.4, V[j + 1] - V[j] + 0.4);
  }
  const ring = (cx, cy, r) => q.drawImage(I['rahmen-ring'], cx - r * 1.017, cy - r * 1.03, r * 2.034, r * 2.06);
  // Glut als Füllung innerhalb einer Form
  function glut(path, x, y, w, h, tint, hot) {
    q.save(); q.clip(path); const t = S.t;
    const o = Math.sin(t * 0.7) * 0.06; q.drawImage(I['kammer-an'], 70, 92 + 40 + o * 200, 174, 320, x - w * 0.04 + Math.sin(t * 0.5) * w * 0.03, y - h * 0.05, w * 1.08, h * 1.1);
    if (tint) { if (tint[0] === '#') q.globalCompositeOperation = 'multiply'; q.fillStyle = tint; q.fillRect(x - 4, y - 4, w + 8, h + 8); q.globalCompositeOperation = 'source-over'; } if (hot) { q.globalCompositeOperation = 'lighter'; q.fillStyle = `rgba(255,190,90,${hot * 0.22})`; q.fillRect(x, y, w, h); q.globalCompositeOperation = 'source-over'; } q.restore();
  }
  // Liegende Glut braucht das gedrehte Bild, sonst wird sie verzerrt
  const quer = document.createElement('canvas'); quer.width = 400; quer.height = 174; { const z = quer.getContext('2d'); z.translate(0, 174); z.rotate(-Math.PI / 2); z.drawImage(I['kammer-an'], 70, 92, 174, 400, 0, 0, 174, 400); }
  function glutQuer(x, y, w, h, full, tint) {
    if (w < 1) return; q.save(); q.beginPath(); q.rect(x, y, w, h); q.clip(); const s = Math.max(h / 120, 0.2), W = 340 * s; for (let u = x - ((S.t * 9) % W); u < x + w; u += W * 2) { q.drawImage(quer, 30, 27, 340, 120, u, y, W + 1, h); q.save(); q.translate(u + 2 * W, 0); q.scale(-1, 1); q.drawImage(quer, 30, 27, 340, 120, -0.5, y, W + 1, h); q.restore(); }
    if (tint) { q.fillStyle = tint; q.fillRect(x, y, w, h); } q.restore();
  }
  const rot = () => (S.dry ? `rgba(255,20,0,${0.3 + 0.25 * Math.sin(S.t * 10)})` : null);
  const ringHell = (n, x, y, w, h, k, col, a) => { glow(q, x + w / 2, y + h / 2, Math.max(w, h) * 0.95, col, a); rahmen(n, x, y, w, h, k); q.globalCompositeOperation = 'lighter'; q.globalAlpha = a; rahmen(n, x, y, w, h, k); q.globalAlpha = 1; q.globalCompositeOperation = 'source-over'; };
  const kante = (x, y, w, h, c, col) => { q.strokeStyle = col; q.lineWidth = 4; q.beginPath(); q.moveTo(x + c, y); q.lineTo(x + w - c, y); q.lineTo(x + w, y + c); q.lineTo(x + w, y + h - c); q.lineTo(x + w - c, y + h); q.lineTo(x + c, y + h); q.lineTo(x, y + h - c); q.lineTo(x, y + c); q.closePath(); q.stroke(); };

  /* ---------- Die drei Anzeigen mit Flamme und Glut ---------- */
  const MITTE = { zeichen: [271, 285, 1], laterne: [249, 272, 1.06], kammer: [157, 293, 1] };
  const FIGUR = { dschungel: { ruecken: [0.325, 0, -0.066, 0.325, 303, 588], lauf: [0, -0.115, 0.275, -0.009, 690, 541] }, nest: { ruecken: [0.275, 0, -0.016, 0.33, 453, 603], lauf: [0, -0.125, 0.315, -0.05, 872, 824] } };
  function setze(k, m) { const o = items[k], [cx, cy, s] = MITTE[k]; K.zeichne[k](); q.save(); q.transform(...m); q.scale(s, s); q.drawImage(o.c, -cx - M, -cy - M); q.restore(); }

  const hp = {
    figur(L, k) { const p = FIGUR[S.ort].ruecken; if (S.hp > 0) glow(q, p[4], p[5], 210, S.low ? '255,60,20' : '255,150,60', (S.ort === 'nest' ? 0.34 : 0.2) * (0.3 + 0.7 * S.hp)); setze(k, p); return num(S.num || S.low, p[4], p[5] - 104, hpN()); },
    ecke(L, k) { setze(k, [0.38, 0, 0, 0.38, 146, 936]); return box(46, 832, 200, 208) + num(S.num || S.low, 146, 826, hpN()); },
    marke(L) {
      const x = L.tagL, y = L.tagY, w = 92, h = 168; rahmen('feld', x, y, w, h, 0.26); if (S.low) kante(x + 2, y + 2, w - 4, h - 4, 10, C.foe);
      return box(x, y, w, h) + enamel(x + 11, y + 20, w - 22, h - 40, S.hp, S.ghost, 31) + `<path d="M${x + 11} ${y + 20}h${w - 22}v${h - 40}h${22 - w}z" fill="url(#woelbung)"/>` + num(S.num || S.low, x + w / 2, y + 94, hpN());
    },
    kessel() {
      const x = 42, y = 826, w = 200, h = 220, X = x + 16, Y = y + 16, W = w - 32, H = h - 32, lv = (v) => Y + H * (1 - v); rahmen('feld', x, y, w, h, 0.5);
      const eck = new Path2D(pts([[X + 22, Y], [X + W - 22, Y], [X + W, Y + 22], [X + W, Y + H - 22], [X + W - 22, Y + H], [X + 22, Y + H], [X, Y + H - 22], [X, Y + 22]])), welle = (v, a) => { const p = new Path2D(); p.moveTo(X - 4, Y + H + 4); for (let i = 0; i <= 14; i++) p.lineTo(X - 4 + ((W + 8) * i) / 14, lv(v) + Math.sin(i * 0.8 + S.t * 2.4) * a + (i / 14 - 0.5) * S.hitT * 16); p.lineTo(X + W + 4, Y + H + 4); p.closePath(); return p; };
      q.save(); q.clip(eck); if (S.ghost > S.hp + 0.004) { q.fillStyle = C.foe; q.fill(welle(S.ghost, 2)); } if (S.hp > 0) { const p = welle(S.hp, 4); glut(p, X, Y, W, H, '#b8200f', 0); q.save(); q.clip(p); q.strokeStyle = '#ffd9b0'; q.lineWidth = 7; q.stroke(welle(S.hp, 4)); q.restore(); } q.restore(); if (S.low) kante(x + 3, y + 3, w - 6, h - 6, 17, C.foe);
      let g = box(x, y, w, h); for (const u of [0.25, 0.5, 0.75]) g += `<path d="M${X} ${r1(lv(u))}h18M${X + W} ${r1(lv(u))}h-18" stroke="${C.enamel}" stroke-width="3"/>`; return g + num(S.num || S.low, x + w / 2, y + h / 2 + 14, hpN(), { s: 42 });
    },
    band(L) {
      const y = L.bandY, w = 404, x = 952 - w, h = 50, X = x + 31, W = w - 62, Y = y + 9, H = h - 18; rahmen('balken', x, y, w, h, 0.34); const bar = (v) => [X + W * (1 - v), Y, W * v, H];
      if (S.ghost > S.hp) { q.fillStyle = C.foe; q.fillRect(...bar(S.ghost)); } const a = bar(S.hp), g = q.createLinearGradient(0, Y, 0, Y + H); g.addColorStop(0, S.low ? '#ffd9c4' : '#fbf3dc'); g.addColorStop(0.55, S.low ? '#eab79b' : '#e6d9b8'); g.addColorStop(1, S.low ? '#b97a5e' : '#b3a581'); q.fillStyle = g; q.beginPath(); q.moveTo(X + W, Y); q.lineTo(X + W, Y + H); q.lineTo(a[0], Y + H); if (S.hp < 0.99) { q.lineTo(a[0] + 8, Y + H * 0.66); q.lineTo(a[0] - 3, Y + H * 0.33); q.lineTo(a[0] + 6, Y); } else q.lineTo(a[0], Y); q.fill(); if (S.low) kante(x + 3, y + 2, w - 6, h - 4, 9, C.foe);
      return box(x, y, w, h) + [0.25, 0.5, 0.75].map((u) => `<path d="M${X + W * (1 - u)} ${Y}v9" stroke="${u < S.hp ? C.ink : C.dim}" stroke-width="3"/>`).join('') + num(S.num || S.low, x + w / 2, y + 36, hpN());
    },
  };
  const am = {
    figur(L, k) { const p = FIGUR[S.ort].lauf; setze(k, p); return num(S.num, p[4], p[5] + 62, S.ammo); },
    ecke(L, k) { const x = 1816; setze(k, [0.38, 0, 0, 0.38, x, 936]); return box(x - 58, 826, 116, 216) + num(S.num, x, 950, S.ammo, { s: 36 }); },
    marke(L) {
      const x = L.tagR, y = L.tagY, w = 92, h = 168, X = x + 11, Y = y + 20, W = w - 22, H = h - 40, top = Y + H * (1 - S.lev), p = new Path2D(); rahmen('feld', x, y, w, h, 0.26); p.rect(X, top, W, Y + H - top); if (S.lev > 0.004) { glut(p, X, Y, W, H, rot(), S.heat); q.fillStyle = '#fff2c9'; q.fillRect(X, top, W, 3 + S.kick * 4); } if (S.dry) kante(x + 2, y + 2, w - 4, h - 4, 10, C.foe);
      return box(x, y, w, h) + [0.25, 0.5, 0.75].map((u) => `<path d="M${X} ${Y + H * (1 - u)}h13M${X + W} ${Y + H * (1 - u)}h-13" stroke="${u < S.lev ? C.ink : C.dim}" stroke-width="3"/>`).join('') + num(S.num, x + w / 2, y + 94, S.ammo);
    },
    ring() {
      const x = 1774, y = 936, r = 110; ring(x, y, r); const a = -Math.PI / 2, e = a - TAU * clamp(S.lev, 0, 0.9999), p = new Path2D(); if (S.lev > 0.004) { p.arc(x, y, 79, a, e, true); p.arc(x, y, 49, e, a, false); p.closePath(); glut(p, x - 82, y - 82, 164, 164, rot(), S.heat); q.strokeStyle = '#fff2c9'; q.lineWidth = 3 + S.kick * 4; q.beginPath(); q.moveTo(x + Math.cos(e) * 49, y + Math.sin(e) * 49); q.lineTo(x + Math.cos(e) * 79, y + Math.sin(e) * 79); q.stroke(); }
      q.fillStyle = '#171513'; q.beginPath(); q.arc(x, y, 47, 0, TAU); q.fill(); q.strokeStyle = '#8a6a34'; q.lineWidth = 3; q.stroke(); if (S.dry) { q.strokeStyle = C.foe; q.lineWidth = 4; q.beginPath(); q.arc(x, y, r - 2, 0, TAU); q.stroke(); }
      return box(x - r, y - r, 2 * r, 2 * r) + (S.num ? T(x, y + 12, S.ammo, { slab: 1, s: 36, w: 800, a: 'middle' }) : ic(S.sc.weapon, x - 27, y - 40, 54) + seam(x - 34, y + 4, 68, 13, S.sc.soul / 400) + ic('tier1', x - 8, y + 20, 16));
    },
    band(L) {
      const y = L.bandY, w = 404, x = 968, h = 50, X = x + 31, W = w - 62, Y = y + 9, H = h - 18; rahmen('balken', x, y, w, h, 0.34); glutQuer(X, Y, W * S.lev, H, W, rot()); if (S.lev > 0.004) { q.fillStyle = '#fff2c9'; q.fillRect(X + W * S.lev - 2, Y, 3 + S.kick * 4, H); } if (S.dry) kante(x + 3, y + 2, w - 6, h - 4, 9, C.foe);
      return box(x, y, w, h) + [0.25, 0.5, 0.75].map((u) => `<path d="M${X + W * u} ${Y}v9" stroke="${u < S.lev ? C.ink : C.dim}" stroke-width="3"/>`).join('') + num(S.num, x + w / 2, y + 36, S.ammo);
    },
  };

  /* ---------- Leiste, Schilder, Karte, Boss ---------- */
  function slot(x, y, s, d) {
    const next = d.st === 'next', cd = d.st === 'cd', lock = d.st === 'lock', done = d.st === 'done', up = d.k === 5 && S.low, Y = y - (up ? 8 : 0), off = done || lock || cd, z = s * 0.58; let g = box(x, Y, s, s);
    if (next) ringHell('feld', x - 3, Y - 3, s + 6, s + 6, s / 300, '255,170,60', 0.6 + 0.2 * Math.sin(S.t * 4)), kante(x - 1, Y - 1, s + 2, s + 2, s * 0.1, '#ffb84a'); else rahmen('feld', x, Y, s, s, s / 300); if (up) kante(x + 1, Y + 1, s - 2, s - 2, s * 0.09, C.foe);
    g += ic(d.ic, x + (s - z) / 2, Y + (s - z) / 2 + s * 0.05, z, next ? '#ffe3ab' : C.enamel, off ? 'opacity=".34"' : '');
    if (cd) { const m = s * 0.08, e = s - 2 * m; g += `<path d="M${r1(x + m)} ${r1(Y + m)}h${r1(e)}v${r1(e * d.cd)}h${r1(-e)}z" fill="#000" opacity=".62"/>` + T(x + s / 2, Y + s * 0.68, d.txt, { slab: 1, s: s * 0.42, a: 'middle' }); }
    if (done) g += ic('check', x + s - 25, Y + s - 25, 19, C.gold); if (lock) g += ic('lock', x + s / 2 - 11, Y + s / 2 - 8, 22, C.dim);
    g += T(x + 8, Y + 20, d.k, { slab: 1, s: 19, f: next ? C.gold : C.dim, out: 4 });
    if (d.ch !== undefined) for (let i = 0; i < 3; i++) { const cx = x + s / 2 + (i - 1) * s * 0.25, cy = Y + s; if (i < d.ch) glow(q, cx, cy, 15, '255,160,50', 0.6); g += `<circle cx="${r1(cx)}" cy="${cy}" r="${r1(s * 0.09)}" fill="${i < d.ch ? '#ffc55e' : C.void}" stroke="${i < d.ch ? C.void : C.dim}" stroke-width="2.500"/>`; }
    return G('slot-' + d.k, g);
  }
  function combo(x, y, s) { const n = S.sc.slots.find((d) => d.st === 'next'); let g = slot(x, y, s, n); for (let i = 1; i <= 3; i++) { const d = `M${x + s / 2 + (i - 2) * 22 - 8} ${y + s - 7}h12l4 12h-12z`; g += `<path d="${d}" fill="${C.void}" stroke="${C.void}" stroke-width="6"/><path d="${d}" fill="${i < n.k ? C.gold : i === n.k ? C.enamel : '#2b2722'}" stroke="${i > n.k ? C.dim : C.void}" stroke-width="1.500"/>`; } return G('combo', g); }
  const alle = () => S.sc.slots.concat(S.sc.extra).sort((a, b) => a.k - b.k), W9 = 9 * 60 + 5 * 6 + 3 * 18;
  const ab = {
    reihe(x, y) { let g = `<path d="M${x + 30} ${y + 67}h132" stroke="${C.void}" stroke-width="8"/><path d="M${x + 30} ${y + 67}h132" stroke="${C.brass}" stroke-width="3"/>`, u = x; for (const d of alle()) { g += slot(u, y, 60, d); u += 60 + ([3, 5, 8].includes(d.k) ? 18 : 6); } return g; },
    kompakt(x, y) { let g = combo(x, y - 18, 78), u = x + 86; for (const d of alle()) if (d.k > 3) { g += slot(u, y, 60, d); u += 68; } return g; },
    block(x, y) { return alle().map((d) => slot(x + ((d.k - 1) % 3) * 68, y + Math.floor((d.k - 1) / 3) * 70, 60, d)).join(''); },
  };
  const waffe = (x, y) => { rahmen('schild', x, y, 230, 34, 0.24); return G('weapon', box(x, y, 230, 34) + ic('tier1', x + 10, y + 7, 20) + ic(S.sc.weapon, x + 34, y + 1, 32) + seam(x + 74, y + 7, 142, 20, S.sc.soul / 400)); };
  function saetze(x, y) { rahmen('schild', x, y, 76, 34, 0.24); rahmen('schild', x + 82, y, 76, 34, 0.24); return G('sets', box(x, y, 158, 34) + T(x + 10, y + 24, 'Q', { slab: 1, s: 20, out: 0, f: C.gold }) + ic(S.sc.second, x + 32, y + 3, 28, C.enamel) + T(x + 92, y + 24, 'X', { slab: 1, s: 20, out: 0, f: C.gold }) + ic('pistol', x + 110, y + 4, 25, C.enamel) + ic('infinity', x + 136, y + 11, 14, C.enamel)); }
  function karte() {
    const cx = 1792, cy = 122; ring(cx, cy, 94); let g = `<g transform="translate(${cx - 1798} ${cy - 110})"><g clip-path="url(#karte)"><path d="M1700 20h200v200h-200z" fill="#2a251d"/>${S.sc.mapArt}</g>`;
    for (const m of S.sc.marks) { const f = Math.min(1, 56 / Math.hypot(m[1], m[2])); g += ic(m[0], 1798 + m[1] * f - m[3] / 2, 110 + m[2] * f - m[3] / 2, m[3], m[4], `stroke="${C.void}" stroke-width="5"`); }
    return G('map', box(cx - 94, cy - 94, 188, 188) + g + ic('mapPlayer', 1786, 98, 24, '#fff', `stroke="${C.void}" stroke-width="5"`) + '</g>' + T(cx, cy - 73, 'N', { slab: 1, s: 21, a: 'middle', f: '#fff3cf' }));
  }
  function boss() {
    const b = S.sc.boss; if (!b) return ''; const x = 560, y = 58, w = 690, h = 44, X = x + 29, W = w - 58; rahmen('balken', x, y, w, h, 0.32); glutQuer(X, y + 8, W * b.hp, h - 16, W, 'rgba(190,14,0,.5)'); q.fillStyle = '#ffe2c0'; q.fillRect(X + W * b.hp - 1, y + 8, 3, h - 16); let g = box(x, y, w, h) + T(600, 50, b.name, { slab: 1, s: 34, w: 800 }); for (let i = 0; i < 2; i++) g += ic('diamond', 1260 + i * 36, 65, 30, C.void, `stroke="${C.foe}" stroke-width="6"`);
    const c = `<g transform="translate(0 8) rotate(-.6 960 130)"><path d="M716 108h488v56H716z" fill="${C.red}" transform="translate(6 6)"/><path d="M716 108h488v56H716z" fill="${C.paper}"/>` + ic('tLine', 728, 114, 36, C.red) + T(776, 138, 'Claw Sweep', { slab: 1, s: 28, w: 800, f: C.ink, out: 0 }) + T(1192, 137, 'Leave the strip', { s: 21, a: 'end', f: C.ink, out: 0, w: 700 }) + `<path d="M776 147h416v9H776z" fill="${C.ink}" opacity=".2"/><path d="M776 147h${r1(416 * S.cast)}v9h${r1(-416 * S.cast)}z" fill="${C.red}"/></g>`;
    return G('boss', g) + (S.calm ? '' : G('warning', c));
  }
  function ruhe(chatY, nameY) {
    if (!S.calm) return ''; let g = G('chat', S.sc.chat.map((c, i) => `<text x="32" y="${chatY + i * 28}" font-size="20" stroke="#0c0b0a" stroke-opacity=".82" stroke-width="5" stroke-linejoin="round" paint-order="stroke" font-family="Libre Franklin" font-weight="600" fill="${C.enamel}"><tspan fill="${C.gold}">${c[0]}</tspan><tspan dx="7">${c[1]}</tspan></text>`).join(''));
    g += G('menu', ['character', 'bag', 'log', 'map', 'wrench'].map((n, i) => { const x = 1420 + i * 50; rahmen('feld', x, 32, 44, 44, 0.15); return box(x, 32, 44, 44) + ic(n, x + 10, 42, 24); }).join(''));
    g += G('xp', `<path d="M700 1064h520v6H700z" fill="${C.void}" stroke="${C.void}" stroke-width="4"/><path d="M700 1064h${r1(520 * S.sc.xp)}v6h${r1(-520 * S.sc.xp)}z" fill="${C.brass}"/>` + T(690, 1072, 'Level ' + S.sc.level, { a: 'end', s: 19 }));
    return g + G('weapon-name', T(1888, nameY, S.sc.weaponName, { a: 'end', s: 28, slab: 1 }) + T(1888, nameY + 28, `Common, soul ${S.sc.soul} of 400`, { a: 'end', s: 20, f: C.dim })) + G('place', T(1676, 150, S.sc.area, { a: 'end', s: 26, slab: 1 }) + T(1676, 177, 'The Lenience', { a: 'end', s: 20, f: C.dim }));
  }

  /* ---------- Zusammensetzen ---------- */
  // Auswahl "zeichen-figur" heißt: Anzeige Zeichen, Platz an der Figur
  const ART = (v) => { const [k, o] = v.split('-'); return o ? [o, k] : [k, k]; };
  function bild() {
    const [hO, hK] = ART(S.hpArt), [aO, aK] = ART(S.amArt), band = hO === 'band' || aO === 'band', W = S.ab === 'reihe' ? W9 : S.ab === 'kompakt' ? 486 : 250, base = band ? 984 : 1042, linksUnten = hO === 'ecke' || hO === 'kessel', rechtsUnten = aO === 'ecke' || aO === 'ring', hang = hO === 'marke' || aO === 'marke', naht = aO === 'ring';
    const L = { bandY: 1002, tagY: base - 168, tagL: 960 - W / 2 - 112, tagR: 960 + W / 2 + 20 }, x0 = 960 - W / 2, rowY = base - 70, big = S.ab === 'kompakt' ? 30 : 0;
    q.globalCompositeOperation = 'source-over'; q.globalAlpha = 1; q.drawImage(I[S.ort], 0, 0, 1920, 1080);
    const hg = G('health', hp[hO](L, hK)), ag = G('ammo', am[aO](L, aK));
    let g = D.world(S) + D.from(S) + D.sight(S) + boss() + karte() + `<g transform="translate(0 24)">${D.quest(S)}</g>` + D.squad(S, 32, S.calm && linksUnten ? 310 : 350) + ruhe(linksUnten ? 640 : 950, S.ab === 'block' ? 710 : rechtsUnten ? 762 : 966) + hg + ag;
    if (S.dry && !S.calm) g += G('reload', `<path d="M918 592h84" stroke="${C.void}" stroke-width="10"/><path d="M918 592h${r1(84 * clamp(S.ammo / (S.mag <= 10 ? 1 : S.mag * 0.17), 0.04, 1))}" stroke="${C.foe}" stroke-width="5"/>` + T(950, 622, S.ammo ? 'Reload' : 'Empty', { a: 'middle', s: 22, slab: 1 }) + T(1000, 622, 'R', { s: 22, slab: 1, f: C.gold }));
    if (S.ab === 'block') g += rechtsUnten ? ab.block(1436, naht ? 796 : 754) : ab.block(1688, 788); else g += ab[S.ab](x0, rowY);
    if (linksUnten) g += D.states(266, 920, 34, S, 46) + D.dodge(266, 1000, S);
    else if (S.ab === 'kompakt' && !hang) g += D.states(x0 - 152, rowY + 8, 32, S, 44) + D.dodge(x0 + W + 20, rowY + 22, S);
    else { const b = S.ab === 'block', sy = b ? base - 52 : rowY - 64 - big; g += D.states(b ? 840 : x0, sy, 32, S, 44) + D.dodge(b ? 1010 : x0 + W - 62, sy + 12, S); }
    const vorrat = (x, y) => G('reserve', spares(x, y, S.sc.spare, S.sc.heavy, S.sc.heavy ? 30 : 20));
    if (rechtsUnten) g += (naht ? '' : waffe(1402, 978)) + saetze(1402, 1018) + vorrat(1572, 1026); else g += waffe(1474, 1016) + saetze(1712, 1016) + vorrat(1400, 1024);
    let top = S.ab === 'block' ? base - (hang ? 190 : 76) : hang ? Math.min(L.tagY - 22, rowY - 88 - big) : rowY - (linksUnten || S.ab === 'kompakt' ? 26 : 88) - big;
    if (aO === 'figur' && S.ort === 'nest' && top > 755 && top < 935) top = 752;
    return g + D.speech(S, top);
  }
  Object.assign(D.SZENEN.dschungel, { extra: [{ k: 6, ic: 'plated', st: 'ready' }, { k: 7, ic: 'oil', st: 'cd', cd: 0.5, txt: '11' }, { k: 8, ic: 'stomp', st: 'ready' }] });
  Object.assign(D.SZENEN.nest, { extra: [{ k: 6, ic: 'plated', st: 'ready' }, { k: 7, ic: 'grenade', st: 'ready' }, { k: 8, ic: 'rush', st: 'cd', cd: 0.3, txt: '4' }] });
  const VORLAGEN = { soldat: ['zeichen-figur', 'kammer-figur', 'reihe'], feuer: ['zeichen-ecke', 'kammer-ecke', 'reihe'], laterne: ['laterne-ecke', 'kammer-ecke', 'block'], marken: ['marke', 'marke', 'reihe'], kessel: ['kessel', 'ring', 'block'], band: ['band', 'band', 'kompakt'] };
  return { bild, VORLAGEN };
};
