/* Drei Anzeigen für Munition. Keine Patrone wird kürzer: Entweder sie ist ganz da oder weg. */
(function () {
  const D = window.DCH, { C, P, T, ic, pts, plate, steel, round, r1, clamp, rng } = D;
  const form = document.querySelector('.dch-wahl'), E = form.elements, svg = document.querySelector('.mun svg'), btn = document.getElementById('feuer');
  const cv = document.createElement('canvas'); cv.width = cv.height = 64; const cx = cv.getContext('2d'), R = rng(99), im = cx.createImageData(64, 64);
  for (let i = 0; i < im.data.length; i += 4) { im.data[i] = im.data[i + 1] = im.data[i + 2] = R() > 0.5 ? 255 : 0; im.data[i + 3] = R() * 34; } cx.putImageData(im, 0, 0);
  const defs = `<defs><pattern id="korn" width="128" height="128" patternUnits="userSpaceOnUse"><image href="${cv.toDataURL()}" width="128" height="128"/></pattern><pattern id="leer" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><path d="M0 0v10" stroke="#57524a" stroke-width="3"/></pattern><clipPath id="fenster"><path d="M388 262h264v62h-264z"/></clipPath><clipPath id="mag"><path d="M795 176h84q4 74-10 156h-84q14-82 10-156z"/></clipPath></defs>`;
  const S = { mag: 30, ammo: 30, kick: 0, off: 0, needle: 1, level: 1, trail: 1, wait: 0, acc: 0, cas: [], hold: false, t: 0 };
  const RATE = { 5: 0.83, 30: 10, 120: 12.5, 300: 12.5 };
  const few = () => S.ammo <= (S.mag <= 10 ? 1 : S.mag * 0.17);

  // A: Zeiger wie bei einer Tankuhr
  function zeiger() {
    const x = 170, y = 268, r = 96, a = (v) => -120 + 240 * v, arc = (q, v0, v1) => { const p = P(x, y, q, a(v0)), e = P(x, y, q, a(v1)); return `M${r1(p[0])} ${r1(p[1])}A${q} ${q} 0 ${v1 - v0 > 0.75 ? 1 : 0} 1 ${r1(e[0])} ${r1(e[1])}`; };
    const dry = few(); let g = `<circle cx="${x}" cy="${y}" r="${r + 12}" fill="${C.void}" opacity=".55"/><circle cx="${x}" cy="${y}" r="${r + 7}" fill="${C.steel}" stroke="${dry ? C.foe : C.edge}" stroke-width="${dry ? 6 : 4}"/><circle cx="${x}" cy="${y}" r="${r + 7}" fill="url(#korn)" opacity=".5"/>`;
    g += `<path d="${arc(r - 14, 0, 0.17)}" fill="none" stroke="${C.foe}" stroke-width="18"/><path d="${arc(r - 14, 0.185, 1)}" fill="none" stroke="${C.enamel}" stroke-width="18"/>`;
    for (let i = 0; i <= 8; i++) { const big = i % 2 === 0, p = P(x, y, r - 4, a(i / 8)), e = P(x, y, r - (big ? 34 : 24), a(i / 8)); g += `<path d="M${r1(p[0])} ${r1(p[1])}L${r1(e[0])} ${r1(e[1])}" stroke="${C.ink}" stroke-width="${big ? 5 : 3}"/>`; }
    g += ic(S.mag >= 120 ? 'heavy' : 'carbine', x - 27, y + 22, 54, C.dim);
    const t = clamp(S.needle, -0.03, 1.03), an = a(t) - S.kick * 5, tip = P(x, y, r - 8, an), l = P(x, y, 9, an - 90), q = P(x, y, 9, an + 90), b = P(x, y, 22, an + 180), d = pts([l, tip, q, b]);
    return g + `<path d="${d}" fill="${C.void}" stroke="${C.void}" stroke-width="7" stroke-linejoin="round"/><path d="${d}" fill="${dry ? C.foe : C.gold}"/><circle cx="${x}" cy="${y}" r="11" fill="${C.steel}" stroke="${C.edge}" stroke-width="3"/>`;
  }
  // B: Gurt aus ganzen Patronen, rückt mit jedem Schuss eine Stelle weiter
  function gurt() {
    const x = 388, y = 262, w = 264, h = 62, st = 24, dry = few(), n = Math.ceil(w / st) + 2;
    let g = steel(plate(x - 12, y - 12, w + 24, h + 42, 11, 71), dry ? { edge: C.foe, sw: 5 } : { sw: 3 }) + `<path d="M${x} ${y}h${w}v${h}h${-w}z" fill="${C.void}"/><g clip-path="url(#fenster)">`;
    const off = S.off * st;
    if (S.ammo > 0) { const len = Math.min(n, S.ammo) * st; g += `<path d="M${r1(x + off)} ${y + 40}h${len}" stroke="#4a453e" stroke-width="9"/>`; }
    for (let i = 0; i < Math.min(n, S.ammo); i++) g += `<g transform="translate(${r1(x + 4 + i * st + off)} ${y + h - 4}) rotate(-90)">${round(0, 0, h - 9, 17, { last: S.ammo - i <= Math.min(5, S.mag * 0.2), dry })}</g>`;
    g += '</g>';
    if (S.kick > 0.5) g += `<path d="M${x - 2} ${y}v${h}" stroke="#ffe2a0" stroke-width="7"/>`;
    // schmaler Vorrat darunter, nur als Länge
    const v = S.level; g += `<path d="M${x} ${y + h + 9}h${w}v9h${-w}z" fill="${C.void}"/><path d="M${x} ${y + h + 9}h${r1(w * v)}v9h${r1(-w * v)}z" fill="${dry ? C.foe : C.enamel}"/>` + [0.25, 0.5, 0.75].map((q) => `<path d="M${x + w * q} ${y + h + 8}v11" stroke="${C.ink}" stroke-width="4"/>`).join('');
    for (const c of S.cas) g += `<g transform="translate(${r1(c.x)} ${r1(c.y)}) rotate(${r1(c.r)})" opacity="${r1(clamp(c.l * 3, 0, 1))}"><path d="M-10-5h20v10h-20z" fill="${C.brass}" stroke="${C.void}" stroke-width="2"/></g>`;
    return g;
  }
  // C: Magazin ohne Kugeln, ein fester Block mit harter Kante
  function fuell() {
    const o = 'M783 164h108q6 84-10 180h-108q16-96 10-180z', dry = few(), y0 = 176, h = 156, top = y0 + h * (1 - S.level), tr = y0 + h * (1 - S.trail);
    let g = `<path d="${o}" fill="${C.void}" opacity=".5" transform="translate(0 4)"/><path d="${o}" fill="${C.steel}" stroke="${dry ? C.foe : C.edge}" stroke-width="${dry ? 6 : 4}" stroke-linejoin="round"/><path d="${o}" fill="url(#korn)" opacity=".5"/><g clip-path="url(#mag)"><path d="M770 ${y0}h130v${h}h-130z" fill="${C.void}"/><path d="M770 ${y0}h130v${h}h-130z" fill="url(#leer)"/>`;
    if (S.trail > S.level) g += `<path d="M770 ${r1(tr)}h130V${r1(top)}h-130z" fill="#fff3cf"/>`;
    g += `<path d="M770 ${r1(top)}h130v${h}h-130z" fill="${dry ? C.foe : C.brass}"/><path d="M770 ${r1(top)}h130v7h-130z" fill="#fff3cf" opacity="${r1(0.45 + S.kick * 0.55)}"/><path d="M796 ${r1(top + 7)}h11v${h}h-11z" fill="#fff" opacity=".22"/>`;
    for (const q of [0.25, 0.5, 0.75]) g += `<path d="M770 ${y0 + h * (1 - q)}h46M900 ${y0 + h * (1 - q)}h-46" stroke="${q < S.level ? C.ink : C.dim}" stroke-width="4"/>`;
    return g + '</g>';
  }
  function draw() {
    const lab = (x, s, t) => T(x, 50, s, { a: 'middle', s: 30, w: 700, out: 7 });
    svg.innerHTML = defs + lab(170, 'A Zeiger') + lab(520, 'B Laufender Gurt') + lab(832, 'C Füllstand') + `<g data-el="a">${zeiger()}</g><g data-el="b">${gurt()}</g><g data-el="c">${fuell()}</g>` + (S.wait > 0 || !S.ammo ? T(520, 410, 'Nachladen', { a: 'middle', s: 24, f: '#ff9d83' }) : '');
  }
  function shot() {
    if (S.ammo <= 0 || S.wait > 0) return;
    S.ammo--; S.kick = 1; S.off = 1; S.level = S.ammo / S.mag;
    S.cas.push({ x: 384, y: 262, vx: -50 - Math.random() * 90, vy: -210 - Math.random() * 90, r: 0, vr: 500 + Math.random() * 500, l: 0.7 }); if (S.cas.length > 12) S.cas.shift();
    if (S.ammo <= 0) S.wait = 1.3;
  }
  function step(dt) {
    S.t += dt; const fire = S.hold || (E.auto.checked && (S.mag === 5 || S.t % 2.4 < 1.7));
    if (S.wait > 0) { S.wait -= dt; if (S.wait <= 0) { S.ammo = S.mag; S.level = S.trail = 1; S.acc = 0; S.off = 0; } }
    else if (fire) { S.acc += dt * RATE[S.mag]; while (S.acc >= 1) { S.acc--; shot(); } } else S.acc = Math.min(0.99, S.acc + dt * RATE[S.mag]);
    S.kick = Math.max(0, S.kick - dt * 11); S.off = Math.max(0, S.off - dt * 17);
    S.needle += (S.level - S.needle) * Math.min(1, dt * 20); S.trail = S.trail > S.level ? Math.max(S.level, S.trail - dt * 0.55 - (S.trail - S.level) * dt * 5) : S.level;
    for (const c of S.cas) { c.l -= dt; c.vy += 900 * dt; c.x += c.vx * dt; c.y += c.vy * dt; c.r += c.vr * dt; } S.cas = S.cas.filter((c) => c.l > 0);
  }
  let last = 0; function tick(now) { requestAnimationFrame(tick); const dt = Math.min(0.05, (now - last) / 1000); last = now; if (!document.hidden) { step(dt); draw(); } }
  function set(m) { Object.assign(S, { mag: m, ammo: m, level: 1, trail: 1, wait: 0, acc: 0, cas: [] }); }
  form.addEventListener('input', () => { if (+E.mag.value !== S.mag) set(+E.mag.value); });
  form.addEventListener('submit', (e) => e.preventDefault());
  const on = (e) => { e.preventDefault(); S.hold = true; E.auto.checked = false; }, off = () => { S.hold = false; };
  btn.addEventListener('pointerdown', on); addEventListener('pointerup', off); addEventListener('pointercancel', off); addEventListener('blur', off);
  btn.addEventListener('keydown', (e) => { if (e.key === ' ' || e.key === 'Enter') on(e); }); btn.addEventListener('keyup', off);
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) E.auto.checked = false;
  window.DCHmun = { S, set, shot, step, draw }; draw(); requestAnimationFrame(tick);
})();
