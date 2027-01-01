/* Zwei minimalistische Kampfbildschirme. Nur Linien, flache Umrisse und Schrift. Kein Metall, keine Rahmen, keine Texturen. */
(function () {
  const D = window.DCH, { ic, G, P, r1, clamp } = D, W = '#fff8ea', A = '#ffc247', R = '#ff6248', K = '#0b0a09';
  // Text mit dünnem dunklem Rand statt Kasten
  const t = (x, y, s, o = {}) => `<text x="${r1(x)}" y="${r1(y)}" font-family="Libre Franklin" font-size="${o.s || 20}" font-weight="${o.w || 500}" text-anchor="${o.a || 'start'}" fill="${o.f || W}" ${o.o ? `fill-opacity="${o.o}"` : ''} ${o.k === 0 ? '' : `stroke="${K}" stroke-opacity=".5" stroke-width="${o.k || 3.5}" stroke-linejoin="round" paint-order="stroke"`}>${s}</text>`;
  // Zahl mit gleich breiten Ziffern, damit beim Schießen nichts zittert. x ist der rechte Rand
  const z = (x, y, n, o = {}) => { const q = (o.s || 20) * 0.62; return [...String(n)].reverse().map((c, i) => t(x - q * (i + 0.5), y, c, { ...o, a: 'middle' })).join(''); };
  const bar = (x, y, w, h, f, o) => w > 0.2 ? `<path d="M${r1(x)} ${r1(y)}h${r1(w)}v${h}h${r1(-w)}z" fill="${f}" ${o ? `opacity="${o}"` : ''}/>` : '';
  const SIL = {
    carbine: [240, 72, 'M0 24L40 20H62L70 6H128L136 20H176V24H214V20H238V36H214V32H200L196 42H132L126 66H104L110 42H88L78 64H60L68 42 44 40 30 50H0zM80 12L76 20H126L122 12zM146 27V34H158V27zM164 27V34H176V27zM182 28V34H192V28zM9 30V43H27L35 28z'],
    heavy: [240, 84, 'M0 22L18 18H60L66 9H96L102 18 160 20 178 24V23H200L206 16H236L240 21V43L236 48H206L200 41H178L176 50H150L146 57H136L134 50H118V80H72V50H54L46 70H30L36 50H18L0 56zM71 14L68 18H94L91 14zM212 22V42H217V22zM221 22V42H226V22zM112 26L116 34H128L124 26zM131 27L135 35H147L143 27zM150 28L154 36H164L160 28zM78 58V62H112V58z'],
    pistol: [96, 60, 'M0 9L58 6H94V24H54L50 31H40L33 57H10L17 27 0 25zM60 12V16H86V12z'],
  };
  // Waffe als Umriss, zeigt zur Bildmitte. x ist der rechte Rand
  const sil = (n, x, y, w, f = W, o = 1) => { const [vw, , d] = SIL[n], s = w / vw; return `<path d="${d}" fill-rule="evenodd" transform="translate(${r1(x)} ${r1(y)}) scale(${r1(-s * 1000) / 1000} ${r1(s * 1000) / 1000})" fill="${f}" opacity="${o}" stroke="${K}" stroke-opacity=".45" stroke-width="${r1(2.5 / s)}" paint-order="stroke"/>`; };
  const sym = (n, x, y, s, f = W, o = 1) => ic(n, x, y, s, f, `opacity="${o}" stroke="${K}" stroke-opacity=".45" stroke-width="${r1(150 / s)}" paint-order="stroke"`);
  const hpN = (S) => Math.round(S.hp * S.sc.hpMax);

  // Leben: eine Linie. Verlorenes bleibt kurz rot stehen. dir -1 leert sich nach rechts
  function leben(S, x, y, w, h, dir) {
    const f = S.low ? R : W, seg = (v, c) => bar(dir < 0 ? x + w * (1 - v) : x, y, w * v, h, c);
    return `<path d="M${x - 2} ${y - 2}h${w + 4}v${h + 4}h${-w - 4}z" fill="${K}" opacity=".45"/>` + bar(x, y, w, h, W, 0.22) + (S.ghost > S.hp ? seg(S.ghost, R) : '') + seg(S.hp, f);
  }
  // Munition: bis 40 Schuss ein Strich je Schuss, darüber eine durchgehende Linie. Ein Strich ist da oder weg
  function munition(S, x, y, w, h, dir) {
    const n = S.mag, f = S.dry ? R : W; let g = `<path d="M${x - 2} ${y - 2}h${w + 4}v${h + 4}h${-w - 4}z" fill="${K}" opacity=".45"/>`;
    if (n > 40) { const v = S.ammo / n, a = dir < 0 ? x + w * (1 - v) : x; return g + bar(x, y, w, h, W, 0.22) + bar(a, y, w * v, h, f) + [0.25, 0.5, 0.75].map((q) => bar(x + w * q - 1.5, y, 3, h, K)).join(''); }
    const st = w / n, gap = n > 12 ? 4 : 6; for (let i = 0; i < n; i++) { const on = i < S.ammo, X = dir < 0 ? x + w - (i + 1) * st + gap / 2 : x + i * st + gap / 2; g += bar(X, y, st - gap, h, on ? f : W, on ? 1 : 0.2); } return g;
  }
  const ausweichen = (S, x, y, w) => G('dodge', S.sc.dodge.map((v, i) => bar(x + i * (w + 8) - 1, y - 1, w + 2, 7, K, 0.45) + bar(x + i * (w + 8), y, w, 5, W, 0.25) + bar(x + i * (w + 8), y, w * v, 5, v >= 1 ? W : A)).join(''));
  // Zustände: nur Symbol. Der kleine Pfeil zeigt gut (hoch) oder schlecht (runter)
  const zustand = (S, x, y, s, st) => G('states', S.sc.status.map((d, i) => { const X = x + i * st, good = d.kind === 'good'; return sym(d.ic, X, y, s, good ? W : R) + `<path d="${good ? 'M0 7L6 0 12 7z' : 'M0 0H12L6 7z'}" transform="translate(${X + s + 3} ${y + 2})" fill="${good ? W : R}" stroke="${K}" stroke-opacity=".5" stroke-width="3" paint-order="stroke"/>` + (d.t < 10 ? t(X + s + 9, y + s, d.t, { s: 18, a: 'middle', w: 600 }) : ''); }).join(''));
  // Fähigkeiten ohne Kästen. Nächster Schritt: Gold, größer und mit Strich darüber
  function koennen(S, x, y, st, s) {
    const L = S.sc.slots.concat(S.sc.extra).sort((a, b) => a.k - b.k); let g = '', X = x;
    for (const d of L) {
      const next = d.st === 'next', aus = ['cd', 'lock', 'done'].includes(d.st), heil = d.k === 5 && S.low, f = next ? A : heil ? R : W, q = next ? s * 1.16 : s, cx = X + st / 2; let e = bar(X, y - 12, st, s + 40, 'none');
      e += sym(d.ic, cx - q / 2, y + (s - q) / 2, q, f, aus ? (d.txt ? 0.16 : 0.34) : 1); if (d.st === 'cd' && d.txt) e += t(cx, y + s * 0.5 + 9, d.txt, { s: 25, w: 700, a: 'middle' }); if (d.st === 'done') e += sym('check', cx + s * 0.16, y + s * 0.5, 17, A);
      if (next || heil) e += bar(cx - st * 0.36, y - 13, st * 0.72, 4, f); e += S.pad ? (d.k > 3 || next ? pad(cx, y + s + 23, PAD[d.k], { f: next ? A : W }) : '') : t(cx, y + s + 23, d.k, { s: 18, a: 'middle', w: 600, f: next ? A : W, o: next ? 1 : 0.72 });
      if (d.ch !== undefined) for (let i = 0; i < 3; i++) e += `<circle cx="${cx + (i - 1) * 12}" cy="${y - 9}" r="${i < d.ch ? 4 : 3}" fill="${i < d.ch ? A : 'none'}" stroke="${i < d.ch ? K : W}" stroke-opacity=".6" stroke-width="1.500"/>`;
      g += G('slot-' + d.k, e); X += st + ([3, 5, 8].includes(d.k) ? 14 : 0);
    } return g;
  }
  // Controller: Schultertasten als Text, runde Knöpfe als Kreis. Die Kombo liegt auf einem Knopf und steht nur unter dem nächsten Schritt
  const PAD = { 1: 'RB', 2: 'RB', 3: 'RB', 4: 'LB X', 5: 'LB A', 6: 'LB B', 7: 'LB Y', 8: 'LB RB', 9: 'LB R3' };
  const pad = (cx, y, s, o = {}) => { const k = s.split(' '), b = k.map((q) => (q.length > 1 ? 25 : 23)), g = b.reduce((a, c) => a + c, 0) + (k.length - 1) * 3; let X = cx - g / 2; return k.map((q, i) => { const m = X + b[i] / 2; X += b[i] + 3; return q.length > 1 ? t(m, y, q, { s: 17, a: 'middle', w: 700, ...o }) : `<circle cx="${r1(m)}" cy="${y - 6}" r="10.500" fill="${K}" fill-opacity=".55" stroke="${o.f || W}" stroke-width="1.800"/>` + t(m, y - 0.5, q, { s: 16, a: 'middle', w: 700, k: 0, ...o }); }).join(''); };
  const links = (x, y) => `<path d="M${x + 12} ${y - 14}v15l-12-7.500z" fill="${W}" stroke="${K}" stroke-opacity=".5" stroke-width="3" paint-order="stroke"/>`;
  // Brille (N) und Gerät (G), nur wenn angelegt. An: Gold mit Strich darüber. Pause: blass mit Sekunden. Controller: Steuerkreuz hoch und runter
  const ZUSATZ = { brille: 'M0 17h5v10H0zM43 17h5v10h-5zM20 18h8v6h-8zM14 10a12 12 0 1 0 .1 0zM14 16a6 6 0 1 1-.1 0zM34 10a12 12 0 1 0 .1 0zM34 16a6 6 0 1 1-.1 0z', laterne: 'M18 3h12v4h-3v4h8l3 6H10l3-6h8V7h-3zM12 19h24v18H12zM17 23v10h14V23zM10 39h28v6H10z' };
  const zusatz = (S, x, y) => [['goggles', 'N', 'brille', S.sc.brille], ['device', 'G', 'laterne', S.sc.device]].map(([el, k, n, d], i) => { if (!d) return ''; const X = x + i * 92, f = d.an ? A : W, aus = !!d.txt; return G(el, (S.pad ? `<path d="${i ? 'M0 0H15L7.500 11z' : 'M0 11H15L7.500 0z'}" transform="translate(${X} ${y - 13})" fill="${W}" stroke="${K}" stroke-opacity=".5" stroke-width="3" paint-order="stroke"/>` : t(X, y, k, { s: 19, w: 700, o: d.an ? 1 : 0.8, f })) + `<path d="${ZUSATZ[n]}" fill-rule="evenodd" transform="translate(${X + 24} ${y - 21}) scale(.58)" fill="${f}" opacity="${aus ? 0.3 : 0.9}" stroke="${K}" stroke-opacity=".45" stroke-width="5" paint-order="stroke"/>` + (d.an ? bar(X + 25, y - 24, 26, 3, A) : '') + (aus ? t(X + 56, y, d.txt, { s: 20, w: 700 }) : '')); }).join('');
  const breite = (st) => 9 * st + 42;
  function welt(S) {
    const e = S.sc.enemy, p = S.sc.pin; let g = G('enemy', t(e.x, e.y + 2, e.name, { a: 'middle', s: 20, w: 600 }) + bar(e.x - 57, e.y + 11, 114, 8, K, 0.5) + bar(e.x - 55, e.y + 13, 110, 4, W, 0.25) + bar(e.x - 55, e.y + 13, 110 * e.hp, 4, R) + (e.age ? [0, 1].map((i) => `<circle cx="${e.x - e.w / 2 - 24 + i * 10}" cy="${e.y - 5}" r="3.500" fill="${A}" stroke="${K}" stroke-opacity=".5" stroke-width="2"/>`).join('') : ''));
    if (p) g += G('goal', `<path d="M${p.x} ${p.y - 15}l15 15-15 15-15-15z" fill="none" stroke="${K}" stroke-opacity=".55" stroke-width="8"/><path d="M${p.x} ${p.y - 15}l15 15-15 15-15-15z" fill="none" stroke="${A}" stroke-width="4"/>` + t(p.x, p.y + 40, '64 m', { a: 'middle', s: 20, w: 600 }));
    if (S.hit) g += G('damage', t(S.sc.crit.x, S.sc.crit.y, S.sc.crit.n, { s: 32, w: 600, a: 'middle', f: A }));
    for (const a of [0, 90, 180, 270]) { const u = P(960, 540, 9, a), v = P(960, 540, 19, a); g += `<path d="M${r1(u[0])} ${r1(u[1])}L${r1(v[0])} ${r1(v[1])}" stroke="${K}" stroke-opacity=".6" stroke-width="5"/><path d="M${r1(u[0])} ${r1(u[1])}L${r1(v[0])} ${r1(v[1])}" stroke="${W}" stroke-width="2.500"/>`; }
    if (S.hurt) { const q = S.sc.from, u = P(960, 540, 190, q - 11), v = P(960, 540, 190, q + 11), d = `M${r1(u[0])} ${r1(u[1])}A190 190 0 0 1 ${r1(v[0])} ${r1(v[1])}`; g += G('damage-from', `<path d="${d}" fill="none" stroke="${K}" stroke-opacity=".5" stroke-width="10"/><path d="${d}" fill="none" stroke="${R}" stroke-width="6"/>`); }
    if (S.dry && !S.calm) g += G('reload', t(960, 598, S.ammo ? 'Reload' : 'Empty', { a: 'middle', s: 21, w: 600, f: R }) + (S.pad ? pad(960, 625, 'X') : t(960, 622, 'R', { a: 'middle', s: 19, w: 700 })));
    return g;
  }
  const quest = (S, y) => { const q = S.sc.quest; let g = t(1830, y, q.main, { a: 'end', s: 22, w: 600 }) + `<path d="M1848 ${y - 15}l8 8-8 8-8-8z" fill="${A}" stroke="${K}" stroke-opacity=".5" stroke-width="3" paint-order="stroke"/>`; for (const o of [q.sub, ...(S.calm ? q.more : [])].filter(Boolean)) g += t(1856, (y += 29), o, { a: 'end', s: 20, o: 0.85 }); return G('quest', g); };
  const trupp = (S, y) => G('squad', (S.calm ? S.sc.squad : S.sc.squad.filter((m) => m[1] < 0.5)).map((m, i) => { const Y = y + i * 34, tot = m[1] <= 0; return t(64, Y, m[0], { s: 20, f: tot ? R : W, k: tot ? 5 : 3.5 }) + (tot ? t(164, Y, 'Down', { s: 20, w: 700, f: R, k: 5 }) : bar(162, Y - 10, 84, 8, K, 0.5) + bar(164, Y - 8, 80, 4, W, 0.25) + bar(164, Y - 8, 80 * m[1], 4, m[1] < 0.5 ? R : W)); }).join(''));
  const marken = (S, cx, cy, mx, my) => S.sc.marks.map((m) => { const X = clamp(m[1] * 1.15, -mx, mx), Y = clamp(m[2], -my, my), s = m[3] * 0.85; return sym(m[0], cx + X - s / 2, cy + Y - s / 2, s, m[0] === 'diamond' ? A : m[0] === 'mapFoe' ? R : W); }).join('') + sym('mapPlayer', cx - 10, cy - 10, 20);
  const satz = (S, y) => G('speech', `<text x="960" y="${y}" text-anchor="middle" font-family="Libre Franklin" font-size="25" font-weight="500" fill="${W}" stroke="${K}" stroke-opacity=".6" stroke-width="4.500" stroke-linejoin="round" paint-order="stroke"><tspan font-weight="700" fill="${A}">${S.sc.speech[0]}</tspan><tspan dx="12">${S.sc.speech[1]}</tspan></text>`);
  // Ansage des Bosses: das einzige gefüllte helle Feld
  const ansage = (S, y) => S.calm ? '' : G('warning', `<path d="M740 ${y}h440v46h-440z" fill="${W}"/>` + ic('tLine', 752, y + 9, 27, K) + t(792, y + 31, 'Claw Sweep', { s: 23, w: 700, f: K, k: 0 }) + t(1168, y + 31, 'Leave the strip', { s: 20, w: 500, a: 'end', f: K, k: 0 }) + bar(740, y + 46, 440, 5, K, 0.5) + bar(740, y + 46, 440 * S.cast, 5, R));
  function ruhe(S, o) {
    if (!S.calm) return ''; return G('chat', S.sc.chat.map((c, i) => `<text x="64" y="${o.chat + i * 28}" font-family="Libre Franklin" font-size="20" font-weight="500" fill="${W}" stroke="${K}" stroke-opacity=".5" stroke-width="3.500" stroke-linejoin="round" paint-order="stroke"><tspan font-weight="700">${c[0]}</tspan><tspan dx="8">${c[1]}</tspan></text>`).join('')) + G('menu', ['character', 'bag', 'log', 'map', 'wrench'].map((n, i) => sym(n, o.menu + i * 44, 50, 25)).join('')) + G('place', t(o.ort, 118, S.sc.area, { a: 'end', s: 24, w: 600 }) + t(o.ort, 145, 'The Lenience', { a: 'end', s: 19, o: 0.8 })) + G('weapon-name', t(1856, o.name, S.sc.weaponName, { a: 'end', s: 24, w: 600 }) + t(1856, o.name + 27, `Common, soul ${S.sc.soul} of 400`, { a: 'end', s: 19, o: 0.85 }));
  }
  const schatten = (h, o) => `<path d="M0 ${1080 - h}h1920v${h}H0z" fill="url(#unten)" opacity="${o}"/>`;

  /* 1. Linie: nichts hat eine Fläche. Leben links, Waffe rechts, Fähigkeiten dazwischen */
  function linie(S) {
    const y = 1004, w = 372, xr = 1856, zahl = S.art !== 'striche', strich = S.art !== 'zahl', cx = 1766, cy = 134; let g = schatten(300, 1) + welt(S);
    g += G('health', leben(S, 64, y, w, 8, 1) + (S.low ? z(64 + w, y - 16, hpN(S), { s: 34, w: 600, f: R }) : '')) + ausweichen(S, 64, y + 20, 44) + zustand(S, 64, y - 52, 28, 62) + (S.zusatz ? zusatz(S, 292, y + 40) : '');
    g += G('ammo', (strich ? munition(S, xr - w, y - (S.mag > 40 ? 0 : 6), w, S.mag > 40 ? 8 : 14, -1) : munition({ ...S, mag: 999, ammo: (S.ammo / S.mag) * 999 }, xr - w, y, w, 8, -1)) + (zahl ? z(xr - 232, y - 26, S.ammo, { s: 62, w: 300, f: S.dry ? R : W, k: 4 }) : ''));
    g += G('weapon', sil(S.sc.weapon, xr, y - (S.sc.heavy ? 92 : 84), 210)) + G('sets', (S.pad ? pad(xr - w + 9, y + 40, 'Y') : t(xr - w, y + 40, 'Q', { s: 19, w: 700, o: 0.8 })) + sil(S.sc.second, xr - w + 98, y + 22, 72, W, 0.75) + (S.pad ? links(xr - w + 126, y + 40) : t(xr - w + 128, y + 40, 'X', { s: 19, w: 700, o: 0.8 })) + sil('pistol', xr - w + 184, y + 23, 32, W, 0.75)) + G('reserve', Array.from({ length: S.sc.spare }, (_, i) => bar(xr - (i + 1) * 20, y + 22, 14, 18, W, 0.85)).join(''));
    g += koennen(S, 960 - breite(66) / 2, 972, 66, 38);
    g += G('map', `<circle cx="${cx}" cy="${cy}" r="88" fill="${K}" opacity=".42"/><circle cx="${cx}" cy="${cy}" r="88" fill="none" stroke="${W}" stroke-opacity=".8" stroke-width="2"/><g clip-path="url(#rund)" opacity=".55"><g transform="translate(${cx} ${cy}) scale(${S.sc.boss ? 1.33 : 1}) translate(-1798 -110)">${S.sc.mapArt}</g></g>` + marken(S, cx, cy, 58, 58) + bar(cx - 1.5, cy - 96, 3, 16, W)) + quest(S, 262);
    if (S.sc.boss) g += G('boss', t(960, 56, S.sc.boss.name, { a: 'middle', s: 27, w: 600 }) + bar(638, 70, 644, 10, K, 0.5) + bar(640, 72, 640, 6, W, 0.25) + bar(640, 72, 640 * S.sc.boss.hp, 6, R) + [0, 1].map((i) => `<circle cx="${1304 + i * 20}" cy="75" r="6" fill="none" stroke="${R}" stroke-width="3"/>`).join('')) + ansage(S, 100);
    return g + trupp(S, 350) + ruhe(S, { chat: 800, menu: 1424, ort: 1640, name: 850 }) + satz(S, 918);
  }
  /* 2. Leiste: ein einziges flaches Feld. Seine Oberkante ist links das Leben, rechts die Munition */
  function leiste(S) {
    const x0 = 392, x1 = 1528, y = 966, h = 84, half = (x1 - x0) / 2 - 5, zahl = S.art !== 'striche', strich = S.art !== 'zahl'; let g = welt(S);
    g += G('band', `<path d="M${x0} ${y}H${x1}L${x1 - 20} ${y + h}H${x0 + 20}z" fill="${K}" opacity=".68"/>`);
    g += G('health', leben(S, x0, y - 12, half, 12, -1) + (S.low ? t(x0 - 16, y + 2, hpN(S), { s: 32, w: 600, a: 'end', f: R }) : ''));
    g += G('ammo', munition(strich ? S : { ...S, mag: 999, ammo: (S.ammo / S.mag) * 999 }, 965, y - 12, half, 12, 1) + (zahl ? t(x1 + 16, y + 2, S.ammo, { s: 32, w: 600, f: S.dry ? R : W }) : ''));
    g += zustand(S, x0 + 34, y + 16, 25, 54) + ausweichen(S, x0 + 36, y + 60, 40) + koennen(S, 960 - breite(58) / 2 - 24, y + 21, 58, 33);
    g += G('weapon', sil(S.sc.weapon, x1 - 32, y + (S.sc.heavy ? 8 : 11), 128)) + G('sets', (S.pad ? pad(x1 - 160, y + 74, 'Y') : t(x1 - 166, y + 74, 'Q', { s: 18, w: 700, o: 0.8 })) + sil(S.sc.second, x1 - 92, y + 59, 54, W, 0.75) + (S.pad ? links(x1 - 83, y + 74) : t(x1 - 82, y + 74, 'X', { s: 18, w: 700, o: 0.8 })) + sil('pistol', x1 - 38, y + 59, 25, W, 0.75)) + G('reserve', Array.from({ length: S.sc.spare }, (_, i) => bar(x1 - 196 - 0, y + 16 + i * 14, 16, 9, W, 0.85)).join(''));
    const mx = 1620, my = 44, mw = 236, mh = 148; g += G('map', `<path d="M${mx} ${my}h${mw}v${mh}h${-mw}z" fill="${K}" opacity=".6"/><g clip-path="url(#eckig)" opacity=".55"><g transform="translate(${mx + mw / 2} ${my + mh / 2}) scale(${S.sc.boss ? 1.33 : 1}) translate(-1798 -110)">${S.sc.mapArt}</g></g>` + marken(S, mx + mw / 2, my + mh / 2, 98, 56) + bar(mx + mw / 2 - 1.5, my, 3, 12, W)) + quest(S, 228);
    if (S.sc.boss) g += G('boss', `<path d="M640 40h640v44h-640z" fill="${K}" opacity=".62"/>` + t(656, 71, S.sc.boss.name, { s: 25, w: 600, k: 0 }) + t(1264, 70, 'Phase 1 of 3', { s: 20, a: 'end', o: 0.85, k: 0 }) + bar(640, 84, 640, 9, K, 0.6) + bar(640, 84, 640 * S.sc.boss.hp, 9, R)) + ansage(S, 106);
    return g + trupp(S, 350) + ruhe(S, { chat: 800, menu: 1376, ort: 1596, name: 850 }) + satz(S, 926);
  }
  D.CLEAN = { linie, leiste };
  D.SZENEN.dschungel.brille = {}; D.SZENEN.dschungel.device = { txt: '32' }; D.SZENEN.nest.brille = { an: true }; D.SZENEN.nest.device = {};
  const ex = (a) => [{ k: 6, ic: 'plated', st: 'ready' }, ...a]; D.SZENEN.dschungel.extra = ex([{ k: 7, ic: 'oil', st: 'cd', txt: '11' }, { k: 8, ic: 'stomp', st: 'ready' }]); D.SZENEN.nest.extra = ex([{ k: 7, ic: 'grenade', st: 'ready' }, { k: 8, ic: 'rush', st: 'cd', txt: '4' }]);
})();
