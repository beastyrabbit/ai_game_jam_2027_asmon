/* Fünf Aufbauten. Inhalt und Regeln sind gleich, Ort und Art der Anzeige sind verschieden. */
(function () {
  const D = window.DCH, { C, P, T, G, ic, pts, plate, steel, enamel, round, spares, slot, r1 } = D;
  const s = (S, k) => S.sc.slots.find((d) => d.k === k);
  const num = (S, x, y, v, o) => (S.num || (o && o.force) ? T(x, y, v, Object.assign({ slab: 1, s: 30, w: 800, a: 'middle', out: 6 }, o)) : '');
  const hpN = (S) => Math.round(S.hp * S.sc.hpMax);
  const common = (S) => D.world(S) + D.from(S) + D.sight(S) + D.reload(S) + D.boss(S) + D.map(S) + D.quest(S);
  const lastN = (S) => (S.sc.heavy ? 20 : 5);

  /* 1. Zwei Marken: alles Wichtige in einem Block unten in der Mitte */
  function marken(S) {
    const y = 876, h = 176, w = 96, lx = 692, rx = 1132;
    const tag = (x, seed, low) => steel(plate(x, y, w, h, 16, seed), low ? { edge: C.foe, sw: 4 } : null) + `<circle cx="${x + w / 2}" cy="${y + 15}" r="6.500" fill="${C.void}" stroke="${C.edge}" stroke-width="2"/>`;
    let g = common(S) + D.squad(S, 32, 350) + D.calm(S);
    g += G('health', tag(lx, 11, S.low) + enamel(lx + 13, y + 30, w - 26, h - 44, S.hp, S.ghost, 31) + num(S, lx + w / 2, y + 100, hpN(S), { force: S.low }));
    // Magazin: gestapelte Patronen hinter einem Sichtfenster
    let m = tag(rx, 12, S.dry) + `<path d="M${rx + 13} ${y + 30}h${w - 26}v${h - 44}h${-(w - 26)}z" fill="${C.void}"/>`;
    const rows = S.sc.heavy ? 24 : 15, per = S.sc.mag / rows, rh = (h - 48) / rows;
    for (let i = 0; i < rows; i++) {
      const left = S.ammo - i * per; if (left <= 0) break;
      const yy = y + h - 16 - (i + 1) * rh, last = i * per < lastN(S);
      if (S.sc.heavy) m += round(rx + 17, yy + 0.6, 62 * Math.min(1, 0.35 + 0.65 * left / per), rh - 1.3, { last, dry: S.dry });
      else { m += round(rx + 15, yy + 0.8, 36, rh - 1.800, { last, dry: S.dry }); if (left > 1) m += round(rx + 45, yy + 0.8 - rh / 2, 36, rh - 1.800, { last, flip: 1, dry: S.dry }); }
    }
    g += G('ammo', m + num(S, rx + w / 2, y + 100, S.ammo));
    g += G('reserve', spares(rx + w + 10, y + h - 24, S.sc.spare, S.sc.heavy, S.sc.heavy ? 30 : 20));
    g += D.states(lx + w + 18, y + 2, 30, S, 42) + D.dodge(rx - 84, y + 10, S);
    g += D.combo(lx + w + 18, y + 54, 78, S) + slot(lx + w + 110, y + 62, 66, s(S, 4), S) + slot(lx + w + 188, y + 62, 66, s(S, 5), S, { up: 1 }) + slot(lx + w + 266, y + 68, 54, s(S, 9), S);
    g += D.weaponTag(lx + w + 18, y + h - 27, 302, 29, S) + D.swapTags(rx + w + 10, y + 4, S);
    return g + D.speech(S, 846);
  }

  /* 2. Um das Visier: Leben und Munition als Bögen um die Mitte */
  function visier(S) {
    S.fromR = 150;
    const R = 318, a0 = 232, a1 = 308;
    const arc = (r, a, b) => { const p = P(960, 540, r, a), q = P(960, 540, r, b); return `M${r1(p[0])} ${r1(p[1])}A${r} ${r} 0 0 1 ${r1(q[0])} ${r1(q[1])}`; };
    const at = (v) => a0 + (a1 - a0) * v;
    let g = D.from(S) + D.sight(S) + D.reload(S) + D.boss(S) + D.map(S) + D.quest(S) + D.squad(S, 32, 350) + D.calm(S);
    let h = `<path d="${arc(R, a0 - 1.500, a1 + 1.500)}" fill="none" stroke="${C.void}" stroke-width="32" opacity=".9"/><path d="${arc(R, a0 - 1, a1 + 1)}" fill="none" stroke="${C.edge}" stroke-width="27"/><path d="${arc(R, a0, a1)}" fill="none" stroke="${C.void}" stroke-width="22"/>`;
    if (S.ghost > S.hp + 0.004) h += `<path d="${arc(R, a0, at(S.ghost))}" fill="none" stroke="${C.foe}" stroke-width="16"/>`;
    if (S.hp > 0.01) h += `<path d="${arc(R, a0, at(S.hp))}" fill="none" stroke="${S.low ? '#f0cdb4' : C.enamel}" stroke-width="16"/>`;
    for (const q of [0.25, 0.5, 0.75]) { const p = P(960, 540, R - 12, at(q)), e = P(960, 540, R + 12, at(q)); h += `<path d="M${r1(p[0])} ${r1(p[1])}L${r1(e[0])} ${r1(e[1])}" stroke="${C.ink}" stroke-width="4"/>`; }
    const tip = P(960, 540, R + 34, a0 - 2);
    g += G('health', h + num(S, tip[0] - 8, tip[1] + 30, hpN(S), { force: S.low }), S.hp > 0.97 && !S.num ? 'opacity=".5"' : '');
    // Munition: Patronen stehen wie Strahlen auf dem rechten Bogen
    const n = 30, per = S.sc.mag / n; let m = '';
    for (let i = 0; i < n; i++) {
      const a = 128 - (76 * (i + 0.5)) / n, on = S.ammo > i * per, p = P(960, 540, R - 14, a), last = i * per < lastN(S);
      m += `<g transform="translate(${r1(p[0])} ${r1(p[1])}) rotate(${r1(a - 90)})"><path d="M-3-7h36v14h-36z" fill="${C.void}" opacity=".88"/>${on ? round(0, -5, 29, 10, { last, dry: S.dry }) : `<path d="M0-1.500h7v3H0z" fill="${C.dim}" opacity=".7"/>`}</g>`;
    }
    const am = P(960, 540, R + 34, 130);
    g += G('ammo', m + num(S, am[0] + 10, am[1] + 30, S.ammo)) + G('reserve', spares(am[0] + (S.num ? 46 : -6), am[1] + 10, S.sc.spare, S.sc.heavy, S.sc.heavy ? 30 : 20));
    // Kombo steht unter der freien Mitte, der Rest klein am Rand
    const cy = 868;
    g += D.combo(921, cy, 78, S) + D.states(786, cy + 20, 32, S, 42) + D.dodge(1020, cy + 30, S);
    g += [4, 5, 9].map((k, i) => slot(858 + i * 72, 984, 60, s(S, k), S, { up: k === 5 })).join('');
    g += D.weaponTag(1480, 1018, 230, 30, S) + D.swapTags(1724, 1018, S);
    return g + D.world(S) + D.speech(S, 842);
  }

  /* 3. Am Soldaten: Panzerplatten und Gurt hängen direkt neben Figur und Waffe */
  function soldat(S) {
    const A = S.sc.body;
    let g = common(S) + D.squad(S, 32, 350) + D.calm(S);
    let h = '';
    const n = 5, pw = 104, ph = 30, gap = 7;
    for (let i = 0; i < n; i++) {
      const y = A.hy + (n - 1 - i) * (ph + gap), v = D.clamp(S.hp * n - i, 0, 1), gv = D.clamp(S.ghost * n - i, 0, 1), x = A.hx;
      const sh = (k, j) => pts([[x + 9, y], [x + pw * k - (k >= 1 ? 9 : 0), y], [x + pw * k + (k >= 1 ? 0 : j), y + 9], [x + pw * k + (k >= 1 ? 0 : -j * 0.6), y + ph - 9], [x + pw * k - (k >= 1 ? 9 : 0), y + ph], [x + 9, y + ph], [x, y + ph - 9], [x, y + 9]]);
      h += `<path d="${sh(1, 0)}" fill="${C.void}" opacity=".85" stroke="${C.void}" stroke-width="7"/><path d="${sh(1, 0)}" fill="${C.steel}" stroke="${C.edge}" stroke-width="2"/>`;
      if (gv > v) h += `<path d="${sh(Math.max(0.15, gv), 4)}" fill="${C.foe}"/>`;
      if (v > 0.03) h += `<path d="${sh(Math.max(0.15, v), -7)}" fill="${S.low ? '#f0cdb4' : C.enamel}"/><path d="M${x + 9} ${y + ph - 3}h${r1(Math.max(4, pw * v - 18))}" stroke="${C.red}" stroke-width="6"/>`;
      if (v > 0.03 && v < 1) h += `<path d="M${r1(x + pw * Math.max(0.15, v) - 8)} ${y + 4}l-12 8 5 7-10 8" fill="none" stroke="${C.ink}" stroke-width="2"/>`;
    }
    g += G('health', h + num(S, A.hx + 56, A.hy - 12, hpN(S), { force: S.low }), `transform="skewY(-4) translate(0 ${r1(A.hx * 0.07)})"`);
    // Gurt: hängt und wird kürzer
    const N = 30, per = S.sc.mag / N; let m = '';
    const len = Math.ceil(S.ammo / per), step = 7.400;
    for (let i = 0; i < len; i++) {
      const u = i * step, sway = Math.sin(u / 46 + S.t * 1.300) * (u / 200) * 7, last = len - i <= 0 || S.ammo <= lastN(S);
      m += `<path d="M${r1(A.ax + sway - 3)} ${r1(A.ay + u - 1)}h46v8h-46z" fill="${C.void}" opacity=".85"/>` + round(A.ax + sway, A.ay + u, 40, 6, { last, flip: 1, dry: S.dry });
    }
    m = `<path d="${plate(A.ax - 10, A.ay - 20, 60, 20, 5, 15)}" fill="${C.steel}" stroke="${S.dry ? C.foe : C.edge}" stroke-width="${S.dry ? 4 : 2}"/>` + m;
    g += G('ammo', m + num(S, A.ax + 20, A.ay - 30, S.ammo)) + G('reserve', spares(A.ax + 56, A.ay - 19, S.sc.spare, S.sc.heavy, S.sc.heavy ? 30 : 20));
    g += D.dodge(A.hx + 20, A.hy + 5 * 37 + 6, S);
    // Dünne Leiste: alle neun Tasten an festem Platz, leere nur als Strich
    let x = 690; const sz = 54;
    for (let k = 1; k <= 9; k++) { const d = s(S, k); g += d ? slot(x, 994, sz, d, S, { up: k === 5 }) : G('slot-' + k, `<path d="M${x + 12} 1044h30" stroke="${C.void}" stroke-width="9"/><path d="M${x + 12} 1044h30" stroke="${C.dim}" stroke-width="4"/>`); x += 61; }
    g += D.states(560, 1004, 32, S, 42) + D.weaponTag(1480, 1018, 230, 30, S) + D.swapTags(1724, 1018, S);
    return g + D.speech(S, 966);
  }

  /* 4. Kessel und Trommel: links das Leben, rechts die Waffe, die Mitte unten ist leer */
  function kessel(S) {
    const oct = (cx, cy, r, k) => pts([[-k, -1], [k, -1], [1, -k], [1, k], [k, 1], [-k, 1], [-1, k], [-1, -k]].map((p) => [cx + p[0] * r * 0.86, cy + p[1] * r]));
    const cx = 142, cy = 930, r = 112;
    let g = common(S) + D.squad(S, 32, S.calm ? 330 : 350) + D.calm(S, { chatY: 640, nameY: 760 });
    const top = cy + r * 0.84 - r * 1.680 * S.hp, gt = cy + r * 0.84 - r * 1.680 * S.ghost;
    const wave = (y, amp) => { let d = `M${cx - r} ${cy + r}L${cx - r} ${r1(y)}`; for (let i = 0; i <= 12; i++) d += `L${r1(cx - r + (i * 2 * r) / 12)} ${r1(y + Math.sin(i * 0.9 + S.t * 2.200) * amp)}`; return d + `L${cx + r} ${cy + r}z`; };
    let h = steel(oct(cx, cy, r, 0.5), S.low ? { edge: C.foe, sw: 5 } : { sw: 3 }) + `<path d="${oct(cx, cy, r * 0.84, 0.5)}" fill="${C.void}"/><g clip-path="url(#kessel)">`;
    h += `<path d="${oct(cx, cy, r * 0.84, 0.5)}" fill="url(#leer)"/>`;
    if (S.ghost > S.hp + 0.004) h += `<path d="${wave(gt, 3)}" fill="${C.foe}"/>`;
    h += `<path d="${wave(top, 4)}" fill="#a8341f"/><path d="${wave(top + 14, 4)}" fill="#8a2818"/><path d="${wave(top, 4)}" fill="none" stroke="${C.enamel}" stroke-width="5"/></g>`;
    for (const q of [0.25, 0.5, 0.75]) { const y = cy + r * 0.84 - r * 1.680 * q; h += `<path d="M${cx - 80} ${r1(y)}h20M${cx + 80} ${r1(y)}h-20" stroke="${C.enamel}" stroke-width="3"/>`; }
    for (const a of [22.500, 67.500, 112.500, 157.500, 202.500, 247.500, 292.500, 337.500]) { const p = P(0, 0, r * 0.98, a); h += `<circle cx="${r1(cx + p[0] * 0.88)}" cy="${r1(cy + p[1])}" r="5" fill="${C.brass}" stroke="${C.void}" stroke-width="2"/>`; }
    g += G('health', h + num(S, cx, cy + 12, hpN(S), { s: 42, force: S.low }));
    g += D.states(262, 896, 34, S, 46) + slot(262, 964, 66, s(S, 5), S, { up: 1 }) + D.dodge(342, 988, S);
    // Trommel: Patronenkranz, der sich im Uhrzeigersinn leert
    const dx = 1772, dy = 930, n = S.sc.heavy ? 40 : 30, per = S.sc.mag / n;
    let m = `<circle cx="${dx}" cy="${dy}" r="114" fill="${C.void}" opacity=".8"/><circle cx="${dx}" cy="${dy}" r="114" fill="none" stroke="${S.dry ? C.foe : C.edge}" stroke-width="${S.dry ? 5 : 3}"/>`;
    for (let i = 0; i < n; i++) {
      const a = -(360 * (i + 0.5)) / n, on = S.ammo > i * per, p = P(dx, dy, 70, a), last = i * per < lastN(S);
      m += `<g transform="translate(${r1(p[0])} ${r1(p[1])}) rotate(${r1(a - 90)})">${on ? round(0, -5, 38, S.sc.heavy ? 8.500 : 11, { last, dry: S.dry }) : `<path d="M30-1.500h7v3h-7z" fill="${C.dim}" opacity=".6"/>`}</g>`;
    }
    m += `<circle cx="${dx}" cy="${dy}" r="62" fill="${C.steel}" stroke="${C.edge}" stroke-width="3"/><circle cx="${dx}" cy="${dy}" r="62" fill="url(#korn)" opacity=".5"/>`;
    g += G('ammo', m + (S.num ? T(dx, dy + 14, S.ammo, { slab: 1, s: 44, w: 800, a: 'middle' }) : G('weapon', ic(S.sc.weapon, dx - 36, dy - 50, 72) + D.seam(dx - 44, dy + 8, 88, 16, S.sc.soul / 400) + ic('tier1', dx - 9, dy + 30, 18))));
    g += G('reserve', spares(1616, 1030, S.sc.spare, S.sc.heavy, S.sc.heavy ? 30 : 20)) + D.swapTags(1480, 1064 - 42, S).replace('data-el="sets"', 'data-el="sets" transform="translate(-34 0)"');
    g += slot(1414, 850, 66, s(S, 1), S) + slot(1490, 850, 66, s(S, 2), S) + slot(1566, 850, 66, s(S, 3), S) + slot(1490, 934, 66, s(S, 4), S) + slot(1566, 934, 66, s(S, 9), S);
    return g + D.speech(S, 1030);
  }

  /* 5. Bodenlinie: ein einziges flaches Band am unteren Rand */
  function linie(S) {
    const y = 1000, h = 38, mid = 960, half = 440, core = 78;
    let g = common(S) + D.squad(S, 32, 350) + D.calm(S, { chatY: 880, nameY: 960 });
    const L = half - core;
    g += G('band', steel(plate(mid - half - 10, y - 7, half * 2 + 20, h + 14, 10, 51), S.low || S.dry ? { edge: C.foe, sw: 3 } : null));
    // Leben läuft von außen nach innen leer
    let hh = `<path d="M${mid - half} ${y}h${L}v${h}h${-L}z" fill="${C.void}"/><path d="M${mid - half} ${y}h${L}v${h}h${-L}z" fill="url(#leer)"/>`;
    const x1 = mid - core, bar = (v, j) => pts([[x1, y], [x1, y + h], [x1 - L * v, y + h], [x1 - L * v + j, y + h * 0.66], [x1 - L * v - j * 0.5, y + h * 0.33], [x1 - L * v + j * 0.700, y]]);
    if (S.ghost > S.hp + 0.004) hh += `<path d="${bar(S.ghost, 0)}" fill="${C.foe}"/>`;
    if (S.hp > 0.01) hh += `<path d="${bar(S.hp, S.hp > 0.99 ? 0 : 10)}" fill="${S.low ? '#f0cdb4' : C.enamel}"/>`;
    for (const q of [0.25, 0.5, 0.75]) hh += `<path d="M${r1(x1 - L * q)} ${y}v11" stroke="${q < S.hp ? C.ink : C.dim}" stroke-width="3"/>`;
    g += G('health', hh + num(S, mid - half + 44, y - 16, hpN(S), { force: S.low }));
    // Patronen liegen im Band und rücken zur Mitte nach
    const n = 30, per = S.sc.mag / n, st = L / n; let m = `<path d="M${mid + core} ${y}h${L}v${h}h${-L}z" fill="${C.void}"/>`;
    for (let i = 0; i < n; i++) if (S.ammo > i * per) m += `<g transform="translate(${r1(mid + core + i * st + 1)} ${y + h - 2}) rotate(-90)">${round(0, 0, h - 4, st - 2, { last: i * per < lastN(S), dry: S.dry })}</g>`;
    g += G('ammo', m + num(S, mid + half - 44, y - 16, S.ammo)) + G('reserve', spares(mid + half + 20, y + 10, S.sc.spare, S.sc.heavy, S.sc.heavy ? 30 : 20));
    g += D.combo(mid - 42, y - 34, 84, S);
    g += slot(mid - 42 - 66, y - 65, 50, s(S, 4), S) + slot(mid + 58, y - 65, 50, s(S, 5), S, { up: 1 }) + slot(mid + 116, y - 65, 50, s(S, 9), S);
    g += D.states(mid - 262, y - 56, 32, S, 44) + D.dodge(mid + 184, y - 42, S);
    g += D.weaponTag(1480, 1014, 230, 30, S) + D.swapTags(1724, 1014, S);
    return g + D.speech(S, 896);
  }

  D.KONZEPTE = [
    { id: 'marken', name: 'Zwei Marken', fn: marken },
    { id: 'visier', name: 'Um das Visier', fn: visier },
    { id: 'soldat', name: 'Am Soldaten', fn: soldat },
    { id: 'kessel', name: 'Kessel und Trommel', fn: kessel },
    { id: 'linie', name: 'Bodenlinie', fn: linie },
  ];
})();
