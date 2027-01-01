/* Runde 2: gemeinsame Bauteile. Alles wird als SVG im Feld 1920 x 1080 gezeichnet. */
(function () {
  const C = { steel: '#191817', edge: '#6a665f', void: '#0c0b0a', enamel: '#ece2c8', dim: '#b9ae93', red: '#b3412b', foe: '#ff6a4a', brass: '#d1a84e', copper: '#c0703a', gold: '#f2b632', paper: '#efe5cb', ink: '#141310' };
  const r1 = (n) => Math.round(n * 10) / 10;
  const pts = (a) => 'M' + a.map((p) => r1(p[0]) + ' ' + r1(p[1])).join('L') + 'z';
  const rng = (seed) => () => ((seed = (seed * 16807) % 2147483647) - 1) / 2147483646;
  const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
  const P = (cx, cy, r, a) => [cx + r * Math.sin((a * Math.PI) / 180), cy - r * Math.cos((a * Math.PI) / 180)];

  function ic(name, x, y, s, fill, extra) {
    const m = DCH.icon(name).match(/<path (.*)\/><\/svg>/)[1];
    return `<path ${m} transform="translate(${r1(x)} ${r1(y)}) scale(${r1(s) / 48})" fill="${fill || C.enamel}" ${extra || ''}/>`;
  }
  function T(x, y, str, o) {
    o = o || {};
    const out = o.out === undefined ? 5 : o.out;
    return `<text x="${r1(x)}" y="${r1(y)}" font-family="${o.slab ? 'Rokkitt' : 'Libre Franklin'}" font-weight="${o.w || (o.slab ? 700 : 600)}" font-size="${o.s || 20}" letter-spacing="${o.out === 0 ? 0 : 0.4}" text-anchor="${o.a || 'start'}" fill="${o.f || C.enamel}" ${out ? `stroke="#0c0b0a" stroke-opacity=".82" stroke-width="${out}" stroke-linejoin="round" paint-order="stroke"` : ''} ${o.x || ''}>${str}</text>`;
  }
  const G = (el, body, extra) => `<g data-el="${el}" ${extra || ''}>${body}</g>`;

  // Platte mit gekappten Ecken und kleinen, immer gleichen Kantenschäden
  function plate(x, y, w, h, c, seed) {
    const R = rng(seed || 7), out = [];
    const side = (ax, ay, bx, by) => {
      const L = Math.hypot(bx - ax, by - ay), nx = -(by - ay) / L, ny = (bx - ax) / L;
      out.push([ax, ay]);
      for (let d = 14 + R() * 30; d < L - 16; d += 26 + R() * 60) {
        const k = 1.5 + R() * 3, q = 4 + R() * 7, u = d / L, v = (d + q) / L;
        out.push([ax + (bx - ax) * u, ay + (by - ay) * u], [ax + (bx - ax) * (u + v) / 2 + nx * k, ay + (by - ay) * (u + v) / 2 + ny * k], [ax + (bx - ax) * v, ay + (by - ay) * v]);
      }
      out.push([bx, by]);
    };
    side(x + c, y, x + w - c, y); side(x + w, y + c, x + w, y + h - c); side(x + w - c, y + h, x + c, y + h); side(x, y + h - c, x, y + c);
    return pts(out);
  }
  const steel = (d, o) => `<path d="${d}" fill="#0c0b0a" opacity=".45" transform="translate(0 3)"/><path d="${d}" fill="${C.steel}" stroke="${(o && o.edge) || C.edge}" stroke-width="${(o && o.sw) || 2}"/><path d="${d}" fill="url(#korn)" opacity=".5"/>`;

  // Emaille: helle Fläche, die von oben her abplatzt
  function enamel(x, y, w, h, v, ghost, seed) {
    const R = rng(seed || 31), n = Math.max(4, Math.round(w / 9));
    const jag = Array.from({ length: n + 1 }, () => R());
    const edge = (val) => jag.map((j, i) => [x + (w * i) / n, clamp(y + h - h * val + (j - 0.5) * (val >= 0.995 ? 0 : 13), y, y + h)]);
    const shape = (val) => pts([...edge(val), [x + w, y + h], [x, y + h]]);
    let s = `<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${C.void}"/>`;
    s += `<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="url(#leer)"/>`;
    if (ghost > v + 0.004) s += `<path d="${shape(ghost)}" fill="${C.foe}"/>`;
    if (v > 0.004) s += `<path d="${shape(v)}" fill="${v < 0.35 ? '#f0cdb4' : C.enamel}"/>`;
    // feine Risse unterhalb der Bruchkante
    if (v < 0.97 && v > 0.08) {
      const e = edge(v);
      for (let i = 1; i < n; i += 2) s += `<path d="M${r1(e[i][0])} ${r1(e[i][1])}l${r1((R() - 0.5) * 12)} ${r1(8 + R() * 10)}l${r1((R() - 0.5) * 12)} ${r1(6 + R() * 12)}" fill="none" stroke="${C.ink}" stroke-width="1.6" opacity=".6"/>`;
    }
    for (const q of [0.25, 0.5, 0.75]) s += `<path d="M${x} ${r1(y + h - h * q)}h${r1(w * 0.16)}M${x + w} ${r1(y + h - h * q)}h${r1(-w * 0.16)}" stroke="${q < v ? C.ink : C.dim}" stroke-width="2.5"/>`;
    return s;
  }

  // Patrone, zeigt nach rechts. len = Länge, t = Dicke
  function round(x, y, len, t, o) {
    o = o || {};
    const c = len * 0.62, last = o.last, tip = last ? C.enamel : C.copper, b = last && o.dry ? C.foe : C.brass;
    return `<g transform="translate(${r1(x)} ${r1(y)}) rotate(${o.rot || 0}) scale(${o.flip ? -1 : 1} 1) translate(${o.flip ? -len : 0} 0)"><path d="M0 0h${r1(c)}v${r1(t)}H0z" fill="${b}"/><path d="M0 0h${r1(c)}v${r1(t * 0.3)}H0z" fill="#fff" opacity=".28"/><path d="M${r1(c)} ${r1(t * 0.08)}Q${r1(len * 0.9)} ${r1(t * 0.1)} ${r1(len)} ${r1(t / 2)}Q${r1(len * 0.9)} ${r1(t * 0.9)} ${r1(c)} ${r1(t * 0.92)}z" fill="${tip}"/></g>`;
  }
  // Ersatzmagazine oder Kisten
  function spares(x, y, n, heavy, step) {
    let s = '';
    for (let i = 0; i < n; i++) s += heavy
      ? `<path d="M${x + i * step} ${y}h22v17h-22z" fill="${C.brass}" stroke="${C.void}" stroke-width="3" paint-order="stroke"/><path d="M${x + 4 + i * step} ${y + 5}h14" stroke="${C.ink}" stroke-width="2.500"/>`
      : `<path d="M${x + i * step} ${y}h10l3 18h-11z" fill="${C.brass}" stroke="${C.void}" stroke-width="3" paint-order="stroke"/>`;
    return s;
  }
  // Goldnaht, wächst mit der Seele
  function seam(x, y, w, h, v, seed) {
    const R = rng(seed || 5), n = Math.max(6, Math.round(w / 16)), a = [];
    for (let i = 0; i <= n; i++) a.push([x + (w * i) / n, y + h / 2 + (i % 2 ? 1 : -1) * (0.15 + R() * 0.35) * h]);
    const line = (arr) => 'M' + arr.map((p) => r1(p[0]) + ' ' + r1(p[1])).join('L');
    const k = v * n, full = a.slice(0, Math.floor(k) + 1), i = Math.floor(k);
    if (i < n) full.push([a[i][0] + (a[i + 1][0] - a[i][0]) * (k - i), a[i][1] + (a[i + 1][1] - a[i][1]) * (k - i)]);
    return `<path d="${line(a)}" fill="none" stroke="#000" stroke-width="5"/><path d="${line(a)}" fill="none" stroke="#4b4843" stroke-width="1.500"/><path d="${line(full)}" fill="none" stroke="${C.gold}" stroke-width="4" stroke-linejoin="round"/>`;
  }
  // Marke der aktiven Waffe: Umriss, Stufe als Form, Naht
  function weaponTag(x, y, w, h, S) {
    const s = h * 0.95;
    return G('weapon', steel(plate(x, y, w, h, 8, 41)) + ic('tier1', x + 8, y + h / 2 - 10, 20, C.enamel) + ic(S.sc.weapon, x + 32, y + h / 2 - s / 2, s, C.enamel) + seam(x + 40 + s, y + 5, w - s - 50, h - 10, S.sc.soul / 400));
  }
  function swapTags(x, y, S, dir) {
    const one = (ox, key, icon, extra) => steel(plate(x + ox, y, 74, 30, 6, 9 + ox)) + T(x + ox + 9, y + 21, key, { slab: 1, s: 19, out: 0, f: C.brass }) + ic(icon, x + ox + 28, y + 2, 26, C.dim) + (extra || '');
    return G('sets', one(0, 'Q', S.sc.second) + one(80, 'X', 'pistol', ic('infinity', x + 80 + 54, y + 8, 15, C.dim)));
  }

  function slot(x, y, s, d, S, o) {
    o = o || {};
    const next = d.st === 'next', cd = d.st === 'cd', lock = d.st === 'lock', done = d.st === 'done', up = o.up && S.low;
    const yy = y - (up ? 8 : 0);
    const shape = plate(x, yy, s, s, s * 0.14, 20 + d.k);
    let g = '';
    if (next) g += `<path d="${plate(x - 5, yy - 5, s + 10, s + 10, s * 0.17, 3)}" fill="${C.brass}" opacity="${r1(0.75 + 0.25 * Math.sin(S.t * 4))}"/>`;
    g += steel(shape, next ? { edge: C.brass, sw: 3 } : up ? { edge: C.foe, sw: 4 } : null);
    const q = s * 0.62;
    g += ic(d.ic, x + (s - q) / 2, yy + (s - q) / 2 + s * 0.05, q, C.enamel, done || lock || cd ? 'opacity=".32"' : '');
    if (cd) g += `<path d="M${x + 3} ${yy + 3}h${s - 6}v${r1((s - 6) * d.cd)}h${-(s - 6)}z" fill="${C.void}" opacity=".72"/>` + T(x + s / 2, yy + s * 0.68, d.txt, { slab: 1, s: s * 0.42, a: 'middle' });
    if (done) g += ic('check', x + s - 24, yy + s - 24, 20, C.brass);
    if (lock) g += ic('lock', x + s / 2 - 11, yy + s / 2 - 8, 22, C.dim);
    g += T(x + 7, yy + 18, d.k, { slab: 1, s: 19, f: next ? C.brass : C.dim, out: 3 });
    if (d.ch !== undefined) for (let i = 0; i < 3; i++) {
      const cx = x + s / 2 + (i - 1) * s * 0.25, cy = yy + s;
      g += i < d.ch ? `<circle cx="${r1(cx)}" cy="${cy}" r="${r1(s * 0.095)}" fill="${C.brass}" stroke="${C.void}" stroke-width="3"/>` : `<circle cx="${r1(cx)}" cy="${cy}" r="${r1(s * 0.085)}" fill="${C.void}" stroke="${C.dim}" stroke-width="2.500"/>`;
    }
    return G('slot-' + d.k, g);
  }
  // Ein Feld für die ganze Kombo: zeigt den nächsten Schritt, drei Zacken zeigen den Stand
  function combo(x, y, s, S) {
    const n = S.sc.slots.find((d) => d.st === 'next');
    let g = slot(x, y, s, n, S);
    for (let i = 1; i <= 3; i++) g += `<path d="M${x + s / 2 + (i - 2) * 22 - 8} ${y + s - 7}h12l4 12h-12z" fill="${i < n.k ? C.brass : i === n.k ? C.enamel : C.void}" stroke="${C.void}" stroke-width="3" paint-order="stroke"/>` + (i > n.k ? `<path d="M${x + s / 2 + (i - 2) * 22 - 8} ${y + s - 7}h12l4 12h-12z" fill="none" stroke="${C.dim}" stroke-width="2"/>` : '');
    return G('combo', g);
  }
  function dodge(x, y, S, vert) {
    return G('dodge', S.sc.dodge.map((v, i) => {
      const ox = x + (vert ? 0 : i * 30), oy = y + (vert ? i * 24 : 0), d = `M${ox + 6} ${oy}h22l-6 16h-22z`;
      return `<path d="${d}" fill="${C.void}" stroke="${C.void}" stroke-width="5"/><path d="${d}" fill="${v >= 1 ? C.enamel : '#3a3631'}" stroke="${C.dim}" stroke-width="2"/>`;
    }).join(''));
  }
  // Zustände: gut zeigt nach oben, schlecht nach unten. Sekunden erst unter zehn.
  function states(x, y, s, S, step) {
    return G('states', S.sc.status.map((d, i) => {
      const ox = x + i * (step || s + 8), good = d.kind === 'good';
      const frame = good ? 'M30 3l26 15v38H4V18z' : 'M4 4h52v38L30 57 4 42z';
      return `<path d="${frame}" transform="translate(${ox} ${y}) scale(${s / 60})" fill="${good ? C.steel : C.red}" stroke="${good ? C.brass : C.enamel}" stroke-width="5"/>` + ic(d.ic, ox + s * 0.25, y + s * (good ? 0.3 : 0.16), s * 0.5) + (d.t < 10 ? T(ox + s / 2, y + s + 17, d.t, { slab: 1, s: 20, a: 'middle' }) : '');
    }).join(''));
  }

  /* ---------- Gemeinsame Anzeigen ---------- */
  function sight(S) {
    let g = '';
    const tick = (a, r, l, w, col) => { const p = P(960, 540, r, a), q = P(960, 540, r + l, a); return `<path d="M${r1(p[0])} ${r1(p[1])}L${r1(q[0])} ${r1(q[1])}" stroke="${C.void}" stroke-width="${w + 3}"/><path d="M${r1(p[0])} ${r1(p[1])}L${r1(q[0])} ${r1(q[1])}" stroke="${col || '#fff'}" stroke-width="${w}"/>`; };
    for (const a of [0, 90, 180, 270]) g += tick(a, 10, 12, 3);
    if (S.hit) for (const a of [45, 135, 225, 315]) g += tick(a, 13, 10, 3, C.enamel);
    g += `<circle cx="960" cy="540" r="2.500" fill="#fff" stroke="${C.void}" stroke-width="2"/>`;
    return G('sight', g);
  }
  // Warnung bei wenig Munition, direkt unter dem Fadenkreuz
  const reload = (S) => S.dry ? G('reload', `<path d="M918 ${592}h84" stroke="${C.void}" stroke-width="10"/><path d="M918 592h${r1(84 * Math.max(0.04, S.ammo / (S.sc.mag * 0.17)))}" stroke="${C.foe}" stroke-width="5"/>` + T(960, 622, S.ammo ? 'Reload' : 'Empty', { a: 'middle', s: 22, slab: 1 }) + T(1010, 622, 'R', { s: 22, slab: 1, f: C.brass, x: S.ammo ? '' : 'dx="-4"' })) : '';
  function from(S) {
    const a = S.sc.from, mk = (r, d) => { const p = P(960, 540, r, a - d), q = P(960, 540, r, a + d); return `M${r1(p[0])} ${r1(p[1])}A${r} ${r} 0 0 1 ${r1(q[0])} ${r1(q[1])}`; };
    return S.hurt ? G('damage-from', `<path d="${mk(S.fromR || 205, 13)}" fill="none" stroke="${C.void}" stroke-width="20"/><path d="${mk(S.fromR || 205, 12.300)}" fill="none" stroke="${C.foe}" stroke-width="13"/>`) : '';
  }
  function world(S) {
    let g = '';
    const e = S.sc.enemy;
    g += G('enemy', (e.age ? `<circle cx="${e.x - e.w / 2 - 20}" cy="${e.y - 7}" r="13" fill="${C.void}"/>` + ic('age2', e.x - e.w / 2 - 31, e.y - 18, 22, C.gold) : '') + T(e.x, e.y, e.name, { a: 'middle', s: 21, w: 700 }) + `<path d="M${e.x - 62} ${e.y + 9}h124v9h-124z" fill="${C.void}" stroke="${C.void}" stroke-width="4"/><path d="M${e.x - 62} ${e.y + 9}h${r1(124 * e.hp)}v9h${r1(-124 * e.hp)}z" fill="${C.foe}"/>`);
    if (S.sc.pin) g += G('goal', ic('diamond', S.sc.pin.x - 22, S.sc.pin.y - 22, 44, C.gold, `stroke="${C.void}" stroke-width="4"`) + `<circle cx="${S.sc.pin.x}" cy="${S.sc.pin.y}" r="5" fill="${C.ink}"/>` + T(S.sc.pin.x, S.sc.pin.y + 44, '64 m', { a: 'middle', s: 21 }));
    if (S.hit) g += G('damage', T(S.sc.crit.x, S.sc.crit.y, S.sc.crit.n, { s: 38, slab: 1, w: 800, a: 'middle', f: '#ffd980', out: 7 }));
    return g;
  }
  function boss(S) {
    const b = S.sc.boss; if (!b) return '';
    let g = T(600, 58, b.name, { slab: 1, s: 36, w: 800 });
    g += `<path d="${plate(596, 68, 600, 22, 6, 77)}" fill="${C.void}" stroke="${C.edge}" stroke-width="2"/><path d="M601 73h${r1(590 * b.hp)}v12h${r1(-590 * b.hp)}z" fill="${C.foe}"/>`;
    for (let i = 0; i < 2; i++) g += ic('diamond', 1210 + i * 36, 64, 30, C.void, `stroke="${C.foe}" stroke-width="6"`);
    let c = `<g transform="rotate(-.6 960 130)"><path d="M716 108h488v56H716z" fill="${C.red}" transform="translate(6 6)"/><path d="M716 108h488v56H716z" fill="${C.paper}"/>` + ic('tLine', 728, 114, 36, C.red) + T(776, 138, 'Claw Sweep', { slab: 1, s: 28, w: 800, f: C.ink, out: 0 }) + T(1192, 137, 'Leave the strip', { s: 21, a: 'end', f: C.ink, out: 0, w: 700 }) + `<path d="M776 147h416v9H776z" fill="${C.ink}" opacity=".2"/><path d="M776 147h${r1(416 * S.cast)}v9h${r1(-416 * S.cast)}z" fill="${C.red}"/></g>`;
    return G('boss', g) + G('warning', c);
  }
  function map(S) {
    const cx = 1798, cy = 110, r = 78; let g = `<circle cx="${cx}" cy="${cy}" r="${r}" fill="#22201d" stroke="${C.void}" stroke-width="9"/><circle cx="${cx}" cy="${cy}" r="${r}" fill="none" stroke="${C.edge}" stroke-width="4"/><g clip-path="url(#karte)">`;
    g += S.sc.mapArt + '</g>';
    for (const m of S.sc.marks) g += ic(m[0], cx + m[1] - m[3] / 2, cy + m[2] - m[3] / 2, m[3], m[4], `stroke="${C.void}" stroke-width="5"`);
    g += ic('mapPlayer', cx - 12, cy - 12, 24, '#fff', `stroke="${C.void}" stroke-width="5"`) + T(cx, cy - r + 7, 'N', { slab: 1, s: 21, a: 'middle', f: C.brass });
    return G('map', g);
  }
  function quest(S) {
    const q = S.sc.quest; let y = 222;
    let g = ic('diamond', 1866, y - 18, 22, C.gold, `stroke="${C.void}" stroke-width="5"`) + T(1856, y, q.main, { a: 'end', s: 23, w: 700 });
    if (q.sub) g += T(1888, (y += 30), q.sub, { a: 'end', s: 20, f: C.dim });
    if (S.calm) for (const o of q.more) g += T(1888, (y += 30), o, { a: 'end', s: 20, f: C.dim });
    return G('quest', g);
  }
  function squad(S, x, y) {
    const L = S.calm ? S.sc.squad : S.sc.squad.filter((m) => m[1] < 0.5);
    return G('squad', L.map((m, i) => {
      const yy = y + i * 34, down = m[1] <= 0;
      return (down ? ic('caret', x, yy - 16, 18, C.foe) : '') + T(x + (down ? 24 : 0), yy, m[0], { s: 20, f: down ? '#ff9d83' : C.enamel }) + (down ? T(x + 100, yy, 'Down', { s: 20, w: 700, f: '#ff9d83' }) : `<path d="M${x + 100} ${yy - 11}h84v8h-84z" fill="${C.void}" stroke="${C.void}" stroke-width="4"/><path d="M${x + 100} ${yy - 11}h${r1(84 * m[1])}v8h${r1(-84 * m[1])}z" fill="${m[1] < 0.5 ? C.foe : C.enamel}"/>`);
    }).join(''));
  }
  const speech = (S, y) => {
    const s = S.sc.speech;
    return G('speech', `<text x="960" y="${y}" text-anchor="middle" font-size="25" stroke="#0c0b0a" stroke-opacity=".85" stroke-width="6" stroke-linejoin="round" paint-order="stroke" fill="${C.enamel}" font-family="Libre Franklin" font-weight="600"><tspan font-weight="800" fill="${C.gold}">${s[0]}</tspan><tspan dx="12">${s[1]}</tspan></text>`);
  };
  // Alles, was nur in Ruhe oder auf Tastendruck erscheint
  function calm(S, o) {
    if (!S.calm) return '';
    o = o || {};
    let g = G('chat', S.sc.chat.map((c, i) => `<text x="32" y="${(o.chatY || 950) + i * 28}" font-size="20" stroke="#0c0b0a" stroke-opacity=".82" stroke-width="5" stroke-linejoin="round" paint-order="stroke" font-family="Libre Franklin" font-weight="600" fill="${C.enamel}"><tspan fill="${C.brass}">${c[0]}</tspan><tspan dx="7">${c[1]}</tspan></text>`).join(''));
    g += G('menu', ['character', 'bag', 'log', 'map', 'wrench'].map((n, i) => steel(plate(1448 + i * 50, 32, 42, 42, 7, 60 + i)) + ic(n, 1457 + i * 50, 41, 24)).join(''));
    g += G('xp', `<path d="M700 1064h520v6H700z" fill="${C.void}" stroke="${C.void}" stroke-width="4"/><path d="M700 1064h${r1(520 * S.sc.xp)}v6h${r1(-520 * S.sc.xp)}z" fill="${C.brass}"/>` + T(690, 1072, 'Level ' + S.sc.level, { a: 'end', s: 19 }));
    const wy = o.nameY || 1010;
    g += G('weapon-name', T(1888, wy, S.sc.weaponName, { a: 'end', s: 28, slab: 1 }) + T(1888, wy + 28, `Common, soul ${S.sc.soul} of 400`, { a: 'end', s: 20, f: C.dim }));
    g += G('place', T(1700, 150, S.sc.area, { a: 'end', s: 26, slab: 1 }) + T(1700, 177, 'The Lenience', { a: 'end', s: 20, f: C.dim }));
    return g;
  }

  Object.assign(DCH, { C, P, T, G, ic, pts, plate, steel, enamel, round, spares, seam, weaponTag, swapTags, slot, combo, dodge, states, sight, reload, from, world, boss, map, quest, squad, speech, calm, rng, r1, clamp });
})();
