/* Runde 3: Leben, Munition und Fähigkeiten sind einzelne Bausteine. Der Spieler mischt sie frei. */
(function () {
  const D = window.DCH, { C, P, T, G, ic, pts, plate, steel, enamel, round, spares, slot, r1, clamp } = D;
  const N = (S) => (S.mag <= 10 ? S.mag : 10); // höchstens zehn Zeichen, egal wie groß das Magazin ist
  const hpN = (S) => Math.round(S.hp * S.sc.hpMax);
  const num = (on, x, y, v, o) => (on ? T(x, y, v, Object.assign({ slab: 1, s: 30, w: 800, a: 'middle', out: 6 }, o)) : '');
  // Punkt in einem schrägen Viereck: u von links nach rechts, v von oben nach unten
  const quad = (q) => (u, v) => { const t = [q[0][0] + (q[1][0] - q[0][0]) * u, q[0][1] + (q[1][1] - q[0][1]) * u], b = [q[3][0] + (q[2][0] - q[3][0]) * u, q[3][1] + (q[2][1] - q[3][1]) * u]; return [t[0] + (b[0] - t[0]) * v, t[1] + (b[1] - t[1]) * v]; };
  const cell = (f, u0, v0, u1, v1) => pts([f(u0, v0), f(u1, v0), f(u1, v1), f(u0, v1)]);
  const glow = (d, col, w) => `<path d="${d}" fill="${col}" stroke="${col}" stroke-width="${w * 2.400}" stroke-linejoin="round" opacity=".16"/><path d="${d}" fill="${col}" stroke="${col}" stroke-width="${w}" stroke-linejoin="round" opacity=".3"/><path d="${d}" fill="${col}"/>`;
  const blink = (S) => 0.62 + 0.38 * Math.sin(S.t * 8);
  const few = (S) => S.ammo <= (S.mag <= 10 ? 1 : S.mag * 0.17);

  /* ---------- Leben ---------- */
  const hp = {
    marke(S, L) {
      const x = L.tagL, y = L.tagY, w = 92, h = 168;
      return steel(plate(x, y, w, h, 16, 11), S.low ? { edge: C.foe, sw: 4 } : null) + `<circle cx="${x + w / 2}" cy="${y + 15}" r="6.500" fill="${C.void}" stroke="${C.edge}" stroke-width="2"/>` + enamel(x + 12, y + 30, w - 24, h - 43, S.hp, S.ghost, 31) + num(S.num || S.low, x + w / 2, y + 98, hpN(S));
    },
    // Fünf Lampen in der Rückenplatte, sie gehen von oben nach unten aus
    soldat(S) {
      const b = S.sc.back, f = quad(b), n = 5; let g = `<path d="${cell(f, -0.09, -0.07, 1.09, 1.07)}" fill="${C.void}" stroke="#2c2925" stroke-width="4"/>`;
      for (let i = 0; i < n; i++) {
        const v0 = (n - 1 - i) / n + 0.04, v1 = (n - i) / n - 0.04, v = clamp(S.hp * n - i, 0, 1), gv = clamp(S.ghost * n - i, 0, 1), box = (k) => cell(f, 0.5 - 0.5 * k, v0, 0.5 + 0.5 * k, v1);
        g += `<path d="${box(1)}" fill="#1f1c19" stroke="#48433c" stroke-width="1.500"/>`;
        if (gv > v + 0.02) g += `<path d="${box(gv)}" fill="${C.foe}"/>`;
        if (v > 0.04) g += `<g opacity="${S.low ? r1(blink(S)) : 1}">` + glow(box(v), S.low ? '#ff5a38' : '#ffd07a', 7) + '</g>';
      }
      const p = f(0.5, -0.07);
      return g + num(S.num || S.low, p[0], p[1] - 12, hpN(S));
    },
    kessel(S) {
      const cx = 142, cy = 930, r = 112, oct = (q) => pts([[-0.5, -1], [0.5, -1], [1, -0.5], [1, 0.5], [0.5, 1], [-0.5, 1], [-1, 0.5], [-1, -0.5]].map((p) => [cx + p[0] * q * 0.86, cy + p[1] * q]));
      const lv = (v) => cy + r * 0.84 - r * 1.680 * v, wave = (y, a) => { let d = `M${cx - r} ${cy + r}L${cx - r} ${r1(y)}`; for (let i = 0; i <= 12; i++) d += `L${r1(cx - r + (i * r) / 6)} ${r1(y + Math.sin(i * 0.9 + S.t * 2.200) * a)}`; return d + `L${cx + r} ${cy + r}z`; };
      let g = steel(oct(r), S.low ? { edge: C.foe, sw: 5 } : { sw: 3 }) + `<path d="${oct(r * 0.84)}" fill="${C.void}"/><path d="${oct(r * 0.84)}" fill="url(#leer)"/><g clip-path="url(#kessel)">`;
      if (S.ghost > S.hp + 0.004) g += `<path d="${wave(lv(S.ghost), 3)}" fill="${C.foe}"/>`;
      g += `<path d="${wave(lv(S.hp), 4)}" fill="#a8341f"/><path d="${wave(lv(S.hp) + 14, 4)}" fill="#8a2818"/><path d="${wave(lv(S.hp), 4)}" fill="none" stroke="${C.enamel}" stroke-width="5"/></g>`;
      for (const q of [0.25, 0.5, 0.75]) g += `<path d="M${cx - 80} ${r1(lv(q))}h20M${cx + 80} ${r1(lv(q))}h-20" stroke="${C.enamel}" stroke-width="3"/>`;
      for (let i = 0; i < 8; i++) { const p = P(0, 0, r * 0.98, 22.500 + i * 45); g += `<circle cx="${r1(cx + p[0] * 0.88)}" cy="${r1(cy + p[1])}" r="5" fill="${C.brass}" stroke="${C.void}" stroke-width="2"/>`; }
      return g + num(S.num || S.low, cx, cy + 14, hpN(S), { s: 42 });
    },
    band(S, L) {
      const y = L.bandY, h = 34, w = 400, x1 = 948, x0 = x1 - w, bar = (v, j) => pts([[x1, y], [x1, y + h], [x1 - w * v, y + h], [x1 - w * v + j, y + h * 0.66], [x1 - w * v - j * 0.4, y + h * 0.33], [x1 - w * v + j * 0.700, y]]);
      let g = steel(plate(x0 - 9, y - 7, w + 18, h + 14, 10, 51), S.low ? { edge: C.foe, sw: 4 } : null) + `<path d="M${x0} ${y}h${w}v${h}h${-w}z" fill="${C.void}"/><path d="M${x0} ${y}h${w}v${h}h${-w}z" fill="url(#leer)"/>`;
      if (S.ghost > S.hp + 0.004) g += `<path d="${bar(S.ghost, 0)}" fill="${C.foe}"/>`;
      if (S.hp > 0.03) g += `<path d="${bar(S.hp, S.hp > 0.99 ? 0 : 9)}" fill="${S.low ? '#f0cdb4' : C.enamel}"/>`;
      for (const q of [0.25, 0.5, 0.75]) g += `<path d="M${x1 - w * q} ${y}v10" stroke="${q < S.hp ? C.ink : C.dim}" stroke-width="3"/>`;
      return g + num(S.num || S.low, x0 - 46, y + 28, hpN(S));
    },
  };

  /* ---------- Munition: zehn Zeichen oder eine Fläche ---------- */
  const am = {
    marke(S, L) {
      const x = L.tagR, y = L.tagY, w = 92, h = 168, wx = x + 12, wy = y + 30, ww = w - 24, wh = h - 43, v = S.ammo / S.mag, n = N(S), rh = wh / n;
      let g = steel(plate(x, y, w, h, 16, 12), S.dry ? { edge: C.foe, sw: 4 } : null) + `<circle cx="${x + w / 2}" cy="${y + 15}" r="6.500" fill="${C.void}" stroke="${C.edge}" stroke-width="2"/><path d="M${wx} ${wy}h${ww}v${wh}h${-ww}z" fill="${C.void}"/>`;
      if (S.art === 'flaeche') {
        // Eine einzige große Patrone, die sich leert
        const d = `M${wx + 14} ${wy + wh - 4}v-76q0-32 ${ww / 2 - 14}-42q${ww / 2 - 14} 10 ${ww / 2 - 14} 42v76z`, top = wy + wh - 4 - 118 * v;
        g += `<path d="${d}" fill="#26221d" stroke="${C.dim}" stroke-width="2"/><clipPath id="patrone"><path d="M${wx} ${r1(top)}h${ww}v${wh}h${-ww}z"/></clipPath><g clip-path="url(#patrone)"><path d="${d}" fill="${S.dry ? C.foe : C.brass}"/><path d="M${wx + 14} ${wy + 45}h${ww - 28}v-42h${28 - ww}z" fill="${C.copper}" opacity=".0"/><path d="M${wx + 19} ${wy + 46}h7v${wh - 54}h-7z" fill="#fff" opacity=".28"/></g><path d="M${wx + 14} ${wy + 45}h${ww - 28}M${wx + 12} ${wy + wh - 12}h${ww - 24}" stroke="${C.ink}" stroke-width="3"/>`;
      } else for (let i = 0; i < n; i++) {
        const k = clamp(v * n - i, 0, 1); if (k <= 0.01) break;
        g += round(wx + 3, wy + wh - (i + 1) * rh + 1.200, (ww - 6) * (0.3 + 0.7 * k), Math.min(rh - 2.400, 22), { last: i < Math.max(1, n * 0.15), dry: S.dry });
      }
      return g + num(S.num, x + w / 2, y + 98, S.ammo);
    },
    // Leuchtschlitz in der Waffe
    soldat(S) {
      const f = quad(S.sc.slit), n = N(S), v = S.ammo / S.mag, col = S.dry ? '#ff4f2e' : '#ffab3d'; let g = `<path d="${cell(f, -0.03, -0.16, 1.03, 1.16)}" fill="${C.void}" stroke="#2c2925" stroke-width="3"/>`;
      g += `<g opacity="${S.dry ? r1(blink(S)) : 1}">`;
      if (S.art === 'flaeche') { if (v > 0.01) g += glow(cell(f, 0, 0.06, v, 0.94), col, 5); }
      else for (let i = 0; i < n; i++) { const k = clamp(v * n - i, 0, 1), a = (i + 0.1) / n, b = (i + 0.1 + 0.8 * Math.max(0.25, k)) / n; if (k > 0.02) g += glow(cell(f, a, 0.06, b, 0.94), col, 3); }
      g += '</g>';
      const p = f(0.5, 1.160);
      return g + num(S.num, p[0], p[1] + 32, S.ammo);
    },
    trommel(S) {
      const x = 1772, y = 930, n = N(S), v = S.ammo / S.mag, col = S.dry ? C.foe : C.brass;
      let g = `<circle cx="${x}" cy="${y}" r="114" fill="${C.void}" opacity=".86"/><circle cx="${x}" cy="${y}" r="114" fill="none" stroke="${S.dry ? C.foe : C.edge}" stroke-width="${S.dry ? 5 : 3}"/>`;
      if (S.art === 'flaeche') {
        const a = Math.min(359.900, 360 * v), p = P(x, y, 89, -a), big = a > 180 ? 1 : 0;
        g += `<circle cx="${x}" cy="${y}" r="89" fill="none" stroke="#26221d" stroke-width="32"/>` + (v > 0.005 ? `<path d="M${x} ${y - 89}A89 89 0 ${big} 0 ${r1(p[0])} ${r1(p[1])}" fill="none" stroke="${col}" stroke-width="32"/><path d="M${x} ${y - 81}A81 81 0 ${big} 0 ${r1(P(x, y, 81, -a)[0])} ${r1(P(x, y, 81, -a)[1])}" fill="none" stroke="#fff" stroke-width="5" opacity=".28"/>` : '');
        for (const q of [0, 90, 180, 270]) { const a1 = P(x, y, 73, q), b1 = P(x, y, 105, q); g += `<path d="M${r1(a1[0])} ${r1(a1[1])}L${r1(b1[0])} ${r1(b1[1])}" stroke="${C.void}" stroke-width="5"/>`; }
      } else for (let i = 0; i < n; i++) {
        const a = -(360 * (i + 0.5)) / n, k = clamp(v * n - i, 0, 1), p = P(x, y, 69, a);
        g += `<g transform="translate(${r1(p[0])} ${r1(p[1])}) rotate(${r1(a - 90)})"><path d="M0-3h38v6h-38z" fill="#35302a"/>${k > 0.02 ? round(0, -9, 42 * (0.3 + 0.7 * k), 18, { last: i < Math.max(1, n * 0.15), dry: S.dry }) : ''}</g>`;
      }
      g += `<circle cx="${x}" cy="${y}" r="61" fill="${C.steel}" stroke="${C.edge}" stroke-width="3"/><circle cx="${x}" cy="${y}" r="61" fill="url(#korn)" opacity=".5"/>`;
      return g + (S.num ? T(x, y + 14, S.ammo, { slab: 1, s: 44, w: 800, a: 'middle' }) : ic(S.sc.weapon, x - 36, y - 50, 72) + D.seam(x - 44, y + 8, 88, 16, S.sc.soul / 400) + ic('tier1', x - 9, y + 30, 18));
    },
    band(S, L) {
      const y = L.bandY, h = 34, w = 400, x0 = 972, n = N(S), v = S.ammo / S.mag, st = w / n;
      let g = steel(plate(x0 - 9, y - 7, w + 18, h + 14, 10, 52), S.dry ? { edge: C.foe, sw: 4 } : null) + `<path d="M${x0} ${y}h${w}v${h}h${-w}z" fill="${C.void}"/>`;
      if (S.art === 'flaeche') g += `<path d="M${x0} ${y}h${r1(w * v)}v${h}h${r1(-w * v)}z" fill="${S.dry ? C.foe : C.brass}"/><path d="M${x0} ${y + 5}h${r1(w * v)}v7h${r1(-w * v)}z" fill="#fff" opacity=".28"/>` + [0.25, 0.5, 0.75].map((q) => `<path d="M${x0 + w * q} ${y}v10" stroke="${q < v ? C.ink : C.dim}" stroke-width="3"/>`).join('');
      else for (let i = 0; i < n; i++) { const k = clamp(v * n - i, 0, 1); if (k > 0.02) g += round(x0 + i * st + 3, y + 6, Math.min(st - 6, 90) * (0.3 + 0.7 * k), h - 12, { last: i < Math.max(1, n * 0.15), dry: S.dry }); }
      return g + num(S.num, x0 + w + 46, y + 28, S.ammo);
    },
  };

  /* ---------- Fähigkeiten ---------- */
  const list = (S) => S.sc.slots.concat(S.full ? S.sc.extra : []).sort((a, b) => a.k - b.k);
  const empty = (x, y, s, k) => G('slot-' + k, `<path d="M${x + s * 0.25} ${y + s - 6}h${s * 0.5}" stroke="${C.void}" stroke-width="9"/><path d="M${x + s * 0.25} ${y + s - 6}h${s * 0.5}" stroke="${C.dim}" stroke-width="4"/>`);
  const ab = {
    // Feste Plätze 1 bis 9, in Gruppen: Kombo, Waffe und Heilung, freie, große Fähigkeit
    reihe(S, x, y) {
      let g = '', s = 60, ox = x;
      g += `<path d="M${x + 30} ${y + s + 7}h${2 * 66}" stroke="${C.void}" stroke-width="8"/><path d="M${x + 30} ${y + s + 7}h${2 * 66}" stroke="${C.brass}" stroke-width="3"/>`;
      for (let k = 1; k <= 9; k++) { const d = list(S).find((e) => e.k === k); g += d ? slot(ox, y, s, d, S, { up: k === 5 }) : empty(ox, y, s, k); ox += s + ([3, 5, 8].includes(k) ? 18 : 6); }
      return g;
    },
    kompakt(S, x, y) {
      let ox = x + 86, g = D.combo(x, y - 18, 78, S);
      for (const d of list(S)) if (d.k > 3) { g += slot(ox, y, 60, d, S, { up: d.k === 5 }); ox += 68; }
      return g;
    },
    block(S, x, y) {
      let g = '';
      for (let k = 1; k <= 9; k++) { const d = list(S).find((e) => e.k === k), ox = x + ((k - 1) % 3) * 68, oy = y + Math.floor((k - 1) / 3) * 70; g += d ? slot(ox, oy, 60, d, S, { up: k === 5 }) : empty(ox, oy, 60, k); }
      return g;
    },
  };
  const width = { reihe: () => 9 * 60 + 5 * 6 + 3 * 18, kompakt: (S) => 86 + 68 * (S.full ? 6 : 3) - 8, block: () => 250 };

  /* ---------- Zusammensetzen ---------- */
  D.bauen = function (S) {
    const band = S.hpArt === 'band' || S.amArt === 'band', W = width[S.ab](S), base = band ? 984 : 1046;
    S.mag = S.sc.mag; S.dry = few(S);
    const L = { bandY: 1010, tagY: base - 168, tagL: 960 - W / 2 - 112, tagR: 960 + W / 2 + 20 };
    const x0 = 960 - W / 2, rowY = base - 70;
    let g = D.world(S) + D.from(S) + D.sight(S) + D.boss(S) + D.map(S) + D.quest(S);
    const corner = S.hpArt === 'kessel' || S.amArt === 'trommel';
    g += D.squad(S, 32, S.calm && S.hpArt === 'kessel' ? 310 : 350) + D.calm(S, { chatY: S.hpArt === 'kessel' ? 640 : 950, nameY: S.ab === 'block' ? 750 : S.amArt === 'trommel' ? 766 : 966 });
    g += G('health', hp[S.hpArt](S, L)) + G('ammo', am[S.amArt](S, L));
    // Warnung am Fadenkreuz
    if (S.dry) g += G('reload', `<path d="M918 592h84" stroke="${C.void}" stroke-width="10"/><path d="M918 592h${r1(84 * clamp(S.ammo / (S.mag <= 10 ? 1 : S.mag * 0.17), 0.04, 1))}" stroke="${C.foe}" stroke-width="5"/>` + T(950, 622, S.ammo ? 'Reload' : 'Empty', { a: 'middle', s: 22, slab: 1 }) + T(1000, 622, 'R', { s: 22, slab: 1, f: C.brass }));
    // Fähigkeiten
    if (S.ab === 'block') g += ab.block(S, S.amArt === 'trommel' ? 1436 : 1688, S.amArt === 'trommel' ? 806 : 792);
    else g += ab[S.ab](S, x0, rowY);
    // Zustände und Ausweichen: beim Kessel daneben, sonst über der Leiste
    const big = S.ab === 'kompakt' ? 30 : 0;
    if (S.hpArt === 'kessel') g += D.states(262, 920, 34, S, 46) + D.dodge(262, 1000, S);
    else if (S.ab === 'kompakt' && S.hpArt !== 'marke' && S.amArt !== 'marke') g += D.states(x0 - 152, rowY + 8, 32, S, 44) + D.dodge(x0 + W + 20, rowY + 22, S);
    else { const sy = S.ab === 'block' ? base - 52 : rowY - 64 - big, sx = S.ab === 'block' ? 840 : x0; g += D.states(sx, sy, 32, S, 44) + D.dodge(S.ab === 'block' ? 1010 : x0 + W - 62, sy + 12, S); }
    // Waffe, zweiter Satz, Vorrat
    const sp = (x, y) => G('reserve', spares(x, y, S.sc.spare, S.sc.heavy, S.sc.heavy ? 30 : 20));
    if (S.amArt === 'trommel') g += `<g transform="translate(1400 1024)">${D.swapTags(0, 0, S)}</g>` + sp(1566, 1030);
    else g += D.weaponTag(1480, 1018, 230, 30, S) + D.swapTags(1724, 1018, S) + sp(1404, 1024);
    const top = S.ab === 'block' ? (S.hpArt === 'marke' || S.amArt === 'marke' ? base - 190 : base - 76) : S.hpArt === 'marke' || S.amArt === 'marke' ? Math.min(L.tagY - 22, rowY - 88 - big) : rowY - (S.hpArt === 'kessel' || S.ab === 'kompakt' ? 26 : 88) - big;
    // Untertitel nie auf die leuchtende Waffe legen
    const sl = S.sc.slit, hit = S.amArt === 'soldat' && top > sl[1][1] - 20 && top < sl[3][1] + 45;
    return g + D.speech(S, hit ? sl[1][1] - 22 : top);
  };
  D.VORLAGEN = { marken: ['marke', 'marke', 'reihe'], soldat: ['soldat', 'soldat', 'reihe'], kessel: ['kessel', 'trommel', 'block'], band: ['band', 'band', 'kompakt'] };
  Object.assign(D.SZENEN.dschungel, { back: [[280, 545], [364, 545], [347, 634], [250, 634]], slit: [[634, 531], [748, 527], [748, 552], [634, 559]], extra: [{ k: 6, ic: 'plated', st: 'ready' }, { k: 7, ic: 'oil', st: 'cd', cd: 0.5, txt: '11' }, { k: 8, ic: 'stomp', st: 'ready' }] });
  Object.assign(D.SZENEN.nest, { back: [[418, 541], [492, 541], [490, 660], [410, 660]], slit: [[804, 820], [936, 799], [936, 829], [804, 850]], extra: [{ k: 6, ic: 'plated', st: 'ready' }, { k: 7, ic: 'grenade', st: 'ready' }, { k: 8, ic: 'rush', st: 'cd', cd: 0.3, txt: '4' }] });
})();
