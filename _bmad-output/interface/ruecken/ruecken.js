/* Leben auf der Rückenplatte: drei Ideen. Gezeichnet im Feld -100 bis 100, dann schräg auf die Rüstung gelegt. */
(function () {
  const D = window.DCH, { C, P, pts, r1, clamp, T } = D;
  const form = document.querySelector('.dch-wahl'), E = form.elements;
  const S = { hp: 1, ghost: 1, t: 0, spin: 0, hit: 0, next: 1.5, parts: [], n: 0 };
  const hot = () => (S.low ? '#ff5230' : '#ffb347'), core = () => (S.low ? '#ffb09a' : '#fff0c4');
  const lamp = (d, on, flash) => on ? `<path d="${d}" fill="${hot()}" stroke="${hot()}" stroke-width="9" stroke-linejoin="round" opacity=".28"/><path d="${d}" fill="${core()}"/>` : flash ? `<path d="${d}" fill="${C.foe}"/>` : `<path d="${d}" fill="#2b2622" stroke="#4a443c" stroke-width="1.500"/>`;
  const sec = (r0, r, a, b) => { const p = P(0, 0, r, a), q = P(0, 0, r, b), u = P(0, 0, r0, b), v = P(0, 0, r0, a); return `M${r1(p[0])} ${r1(p[1])}A${r} ${r} 0 0 1 ${r1(q[0])} ${r1(q[1])}L${r1(u[0])} ${r1(u[1])}A${r0} ${r0} 0 0 0 ${r1(v[0])} ${r1(v[1])}z`; };
  const bed = (r) => `<circle r="${r}" fill="#0c0b0a"/><circle r="${r}" fill="none" stroke="#5a554e" stroke-width="5"/><circle r="${r - 4}" fill="none" stroke="#000" stroke-width="3" opacity=".7"/>`;
  const bolts = (r, n) => Array.from({ length: n }, (_, i) => { const p = P(0, 0, r, (360 / n) * (i + 0.5)); return `<circle cx="${r1(p[0])}" cy="${r1(p[1])}" r="3.500" fill="${C.brass}" stroke="#000" stroke-width="1.500"/>`; }).join('');

  // A: Zeichen des Cult. Die Strahlen verlöschen von oben nach unten, die Flamme wird kleiner
  function zeichen() {
    let g = bed(104); const n = 24;
    for (let i = 0; i < n; i++) {
      const a = (360 / n) * (i + 0.5), up = Math.abs(a > 180 ? 360 - a : a), th = 1 - up / 180, w = i % 3 === 1 ? 5.200 : 4, out = i % 3 === 1 ? 97 : 86;
      const d = pts([P(0, 0, 66, a - w * 0.8), P(0, 0, out, a - w), P(0, 0, out, a + w), P(0, 0, 66, a + w * 0.8)]);
      g += lamp(d, S.hp > th, S.ghost > th);
    }
    g += `<path d="M0-62C26-46 44-28 46-4V26L0 58-46 26V-4C-44-28-26-46 0-62z" fill="#171310" stroke="${C.dim}" stroke-width="5" stroke-linejoin="round"/>`;
    const k = 0.45 + 0.6 * S.hp, f = Math.sin(S.t * (S.low ? 23 : 9)) * 3 + Math.sin(S.t * 17) * 1.500, h = 52 * k;
    const fl = (q, dx) => `M${r1(dx)} ${r1(24 - h * 1.250 * q)}C${r1(5 * q + f)} ${r1(24 - h * 0.85 * q)} ${r1(21 * k * q)} ${r1(24 - h * 0.62 * q)} ${r1(20 * k * q)} ${r1(24 - h * 0.24 * q)}C${r1(18 * k * q)} 28 ${r1(-18 * k * q)} 28 ${r1(-20 * k * q)} ${r1(24 - h * 0.26 * q)}C${r1(-20 * k * q)} ${r1(24 - h * 0.6 * q)} ${r1(-6 * q + f)} ${r1(24 - h * 0.72 * q)} ${r1(dx)} ${r1(24 - h * 1.250 * q)}z`;
    if (S.hp > 0) g += `<ellipse cy="2" rx="${r1(34 * k)}" ry="${r1(42 * k)}" fill="${hot()}" opacity=".3"/><path d="${fl(1, f * 1.400)}" fill="${S.low ? '#e83a1c' : '#ff8a2a'}"/><path d="${fl(0.58, f * 0.6)}" fill="${core()}"/>`;
    return g + `<path d="M-38 6V24L-5 50V38L-20 24-26 10zM38 6V24L5 50V38L20 24 26 10z" fill="${C.enamel}" stroke="#000" stroke-width="2"/>` + bolts(100, 0);
  }
  // B: Kleine Maschine. Sie läuft, solange man lebt. Jeder Treffer nimmt ihr Schwung
  function maschine() {
    let g = bed(104) + `<circle r="68" fill="${S.hp > 0 ? (S.low ? '#8f2412' : '#c8671c') : '#1a1613'}"/>`;
    if (S.hp > 0) g += `<circle r="${r1(28 + 30 * S.hp + Math.sin(S.t * 11) * 2)}" fill="${hot()}"/><circle r="${r1(16 + 22 * S.hp)}" fill="${core()}"/>`;
    const n = 9; g += `<g transform="rotate(${r1(S.spin % 360)})">`;
    for (let i = 0; i < n; i++) g += `<path transform="rotate(${r1((360 / n) * i)})" d="M-5-16C-16-34-14-54 4-69L21-66C6-52 4-36 7-15z" fill="#1d1a17" stroke="#6e675d" stroke-width="2"/>`;
    g += `</g><circle r="17" fill="#25211d" stroke="${C.brass}" stroke-width="4"/><path d="M0-9L9 0 0 9-9 0z" fill="${S.hp > 0 ? core() : '#3a342e'}" transform="rotate(${r1(S.spin % 360)})"/>`;
    for (let i = 0; i < 12; i++) { const th = i / 12, a = 180 + 30 * i; g += lamp(sec(76, 94, a + 3.500, a + 26.500), S.hp > th, S.ghost > th); }
    return g;
  }
  // C: Kolben wie Rippen. Sechs arbeiten, von oben fällt einer nach dem anderen aus
  function kolben() {
    let g = `<path d="M-92-90H92L104-70V74L86 98H-86L-104 74V-70z" fill="#0c0b0a" stroke="#5a554e" stroke-width="5"/>`;
    for (let i = 0; i < 6; i++) {
      const row = 2 - Math.floor(i / 2), side = i % 2 ? 1 : -1, th = i / 6, on = S.hp > th, was = S.ghost > th, y = -58 + row * 50, pump = on ? Math.sin(S.t * (S.low ? 15 : 7) + i * 1.050) : -1, ext = 30 + 11 * pump;
      g += `<g transform="translate(0 ${y}) scale(${side} 1) rotate(14)"><path d="M12-7h${r1(ext)}v14h-${r1(ext)}z" fill="${on ? '#c9c2b4' : '#4a453e'}" stroke="#000" stroke-width="2"/><path d="M${r1(10 + ext)}-17H88q6 0 6 6V11q0 6-6 6H${r1(10 + ext)}z" fill="#25211d" stroke="#6e675d" stroke-width="3"/>`;
      const x0 = 16 + ext, glow = 84 - x0; g += lamp(`M${r1(x0)}-9h${r1(glow)}v18h${r1(-glow)}z`, on, was) + `<path d="M${r1(x0 + glow * 0.33)}-10v20M${r1(x0 + glow * 0.66)}-10v20" stroke="#1a1613" stroke-width="3.500"/></g>`;
    }
    g += `<path d="M-13-84h26v176h-26z" fill="#2a2621" stroke="#6e675d" stroke-width="3"/>`;
    for (let i = 0; i < 7; i++) g += `<path d="M-13 ${-72 + i * 24 + (S.spin / 8) % 24 - 12}l26 9" stroke="#8d857a" stroke-width="5" opacity="${S.hp > 0 ? 1 : 0.3}"/>`;
    return g + `<path d="M-17-94h34v14h-34zM-17 88h34v14h-34z" fill="#3a352f" stroke="#6e675d" stroke-width="2"/>`;
  }
  const IDEEN = { zeichen, maschine, kolben }, NAMEN = { zeichen: 'A Zeichen', maschine: 'B Kleine Maschine', kolben: 'C Kolben' };
  const ORT = { dschungel: { m: [0.59, 0, -0.12, 0.56, 303, 588], view: [168, 462, 270, 250] }, nest: { m: [0.49, 0, -0.03, 0.6, 453, 603], view: [318, 480, 270, 250] } };
  // Licht auf der Rüstung, Funken und Rauch
  function onBack(k, o) {
    const m = ORT[o].m, str = (o === 'nest' ? 0.5 : 0.26) * S.hp + (S.low && S.hp > 0 ? 0.12 : 0);
    let g = `<circle cx="${m[4]}" cy="${m[5]}" r="120" fill="url(#schein${S.low ? 'r' : ''})" opacity="${r1(str * 10) / 10}"/><g transform="matrix(${m.join(' ')})">${IDEEN[k]()}</g>`;
    for (const p of S.parts) g += p.smoke ? `<circle cx="${r1(m[4] + p.x)}" cy="${r1(m[5] + p.y)}" r="${r1(p.r)}" fill="#1b1815" opacity="${r1(p.l * 4) / 10}"/>` : `<path d="M${r1(m[4] + p.x)} ${r1(m[5] + p.y)}l${r1(-p.vx * 0.045)} ${r1(-p.vy * 0.045)}" stroke="#ffd98a" stroke-width="2.200" opacity="${r1(clamp(p.l * 2.500, 0, 1) * 10) / 10}"/>`;
    return g;
  }
  const grad = `<defs><radialGradient id="schein"><stop offset=".3" stop-color="#ffb347"/><stop offset="1" stop-color="#ffb347" stop-opacity="0"/></radialGradient><radialGradient id="scheinr"><stop offset=".3" stop-color="#ff4a28"/><stop offset="1" stop-color="#ff4a28" stop-opacity="0"/></radialGradient></defs>`;
  const near = Object.fromEntries(Object.keys(IDEEN).map((k) => [k, document.querySelector(`[data-nah=${k}]`)])), far = document.querySelector('[data-weit]');
  let bg = ''; function place() { const o = E.ort.value; if (bg === o) return; bg = o; for (const e of document.querySelectorAll('[data-sz]')) e.dataset.sz = o; for (const k in near) { const v = ORT[o].view; near[k].setAttribute('viewBox', v.join(' ')); near[k].parentElement.style.setProperty('--z', 1920 / v[2]); near[k].parentElement.style.backgroundPosition = `${(v[0] / (1920 - v[2])) * 100}% ${(v[1] / (1080 - v[3])) * 100}%`; } }
  function draw() { S.low = S.hp < 0.35; place(); for (const k in near) near[k].innerHTML = grad + onBack(k, bg); far.innerHTML = grad + onBack(E.idee.value, bg); E.hp.value = S.hp * 100; }
  function hurt(v) { S.hp = Math.max(0, v); S.hit = 1; for (let i = 0; i < 12; i++) S.parts.push({ x: (Math.random() - 0.5) * 50, y: (Math.random() - 0.5) * 50, vx: (Math.random() - 0.5) * 320, vy: -60 - Math.random() * 200, l: 0.3 + Math.random() * 0.35 }); }
  function step(dt) {
    S.t += dt; S.spin += dt * (S.hp <= 0 ? 0 : S.low ? 90 + 130 * Math.max(0, Math.sin(S.t * 7)) : 160 + 420 * S.hp);
    if (E.auto.checked) { S.next -= dt; if (S.next <= 0) { S.next = 1.700; if (S.hp < 0.18) S.hp = S.ghost = 1; else hurt(S.hp - 0.12 - Math.random() * 0.06); } }
    S.ghost = S.ghost > S.hp ? Math.max(S.hp, S.ghost - dt * 0.28) : S.hp;
    if (S.low && S.hp > 0 && Math.random() < dt * 9) S.parts.push({ smoke: 1, x: (Math.random() - 0.5) * 50, y: -30, vx: 6, vy: -34, r: 6, l: 1 });
    for (const p of S.parts) { p.x += p.vx * dt; p.y += p.vy * dt; if (p.smoke) { p.r += dt * 13; p.l -= dt * 0.8; } else { p.vy += 620 * dt; p.l -= dt; } } S.parts = S.parts.filter((p) => p.l > 0);
  }
  let last = 0; function tick(now) { requestAnimationFrame(tick); if (now - last < 30 || document.hidden) return; const dt = Math.min(0.06, (now - last) / 1000); last = now; if (still) return; step(dt); draw(); }
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches; if (still) E.auto.checked = false;
  form.addEventListener('input', (e) => { if (e.target.name === 'hp') { E.auto.checked = false; const v = E.hp.value / 100; if (v < S.hp) S.ghost = Math.max(S.ghost, S.hp); S.hp = v; if (still) S.ghost = v; } draw(); });
  form.addEventListener('submit', (e) => e.preventDefault());
  window.DCHr = { S, draw, E, set(v, g) { E.auto.checked = false; S.hp = v; S.ghost = g ?? v; draw(); } }; draw(); requestAnimationFrame(tick);
})();
