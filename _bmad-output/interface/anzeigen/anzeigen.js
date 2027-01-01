/* Gemalte Anzeigen mit echter Flamme. Jede Anzeige zeichnet sich in eine eigene Leinwand, das Spielbild benutzt dieselben Leinwände. */
(async function () {
  const B = window.BILDER, I = {}; await Promise.all(Object.keys(B).map((k) => new Promise((ok) => { const i = new Image(); i.onload = ok; i.src = B[k]; I[k] = i; })));
  const form = document.querySelector('.dch-wahl'), E = form.elements, TAU = Math.PI * 2, rad = (a) => (a * Math.PI) / 180, M = 70;
  const clamp = (v, a, b) => Math.max(a, Math.min(b, v)), rnd = (a, b) => a + Math.random() * (b - a);
  const S = { t: 0, hp: 1, ghost: 1, hitT: 0, mag: 30, ammo: 30, kick: 0, heat: 0, spin: 0, wob: 0, wv: 0, lev: 1, wait: 0, acc: 0, next: 1.6, hold: false, cracks: [] };
  const RATE = { 5: 0.83, 30: 10, 120: 12.5, 300: 12.5 };
  const mk = (w, h) => { const c = document.createElement('canvas'); c.width = w; c.height = h; return c; }, tmp = mk(700, 720), tx = tmp.getContext('2d');
  const items = { zeichen: [542, 570], laterne: [496, 546], kammer: [312, 590], turbine: [564, 576] };
  for (const k in items) { const [w, h] = items[k], c = mk(w + 2 * M, h + 2 * M); items[k] = { w, h, c, x: c.getContext('2d'), p: [] }; }
  const lowH = () => S.hp < 0.35, lowA = () => S.ammo <= (S.mag <= 10 ? 1 : S.mag * 0.17), pulse = (q) => 0.5 + 0.5 * Math.sin(S.t * q);

  function glow(x, cx, cy, r, col, a) { const g = x.createRadialGradient(cx, cy, 0, cx, cy, r); g.addColorStop(0, `rgba(${col},${a})`); g.addColorStop(1, `rgba(${col},0)`); x.globalCompositeOperation = 'lighter'; x.fillStyle = g; x.fillRect(cx - r, cy - r, r * 2, r * 2); x.globalCompositeOperation = 'source-over'; }
  // Flamme aus der Bildfolge, zwei Bilder weich überblendet. Der Fußpunkt bleibt fest
  function flame(x, cx, base, h, red, seed) {
    const f = (S.t * 26 + seed) % 60, W = 2048 / 15, H = 256, w = h * 0.78; tx.clearRect(0, 0, 700, 720); tx.globalCompositeOperation = 'lighter';
    for (const [n, a] of [[Math.floor(f), 1 - (f % 1)], [(Math.floor(f) + 1) % 60, f % 1]]) { tx.globalAlpha = a; tx.drawImage(I.flamme, (n % 15) * W, Math.floor(n / 15) * H, W, H, 0, 0, 300, 600); }
    tx.globalAlpha = 1; if (red) { tx.globalCompositeOperation = 'multiply'; tx.fillStyle = '#ff5a30'; tx.fillRect(0, 0, 300, 600); } tx.globalCompositeOperation = 'source-over';
    x.globalCompositeOperation = 'lighter'; for (const q of [1, 0.45]) { x.globalAlpha = q; x.drawImage(tmp, 0, 0, 300, 600, cx - w / 2, base - h * 0.9, w, h); } x.globalAlpha = 1; x.globalCompositeOperation = 'source-over';
  }
  // Teil des leuchtenden Bildes, das innerhalb eines Winkels liegt
  function lit(x, img, cx, cy, mask, tint) { tx.setTransform(1, 0, 0, 1, 0, 0); tx.globalCompositeOperation = 'source-over'; tx.clearRect(0, 0, 700, 720); tx.drawImage(img, 0, 0); if (tint) { tx.globalCompositeOperation = 'source-atop'; tx.fillStyle = tint; tx.fillRect(0, 0, 700, 720); } tx.globalCompositeOperation = 'destination-in'; tx.fillStyle = mask(tx); tx.fillRect(0, 0, 700, 720); tx.globalCompositeOperation = 'source-over'; x.drawImage(tmp, 0, 0, 700, 720, 0, 0, 700, 720); }
  const arcMask = (cx, cy, v) => (q) => { const g = q.createConicGradient(Math.PI / 2, cx, cy), a = clamp(v, 0, 1) / 2, f = 0.018, st = (p, o) => g.addColorStop(clamp(p, 0, 1), `rgba(0,0,0,${o})`); if (v >= 0.999) { st(0, 1); return g; } if (v <= 0.001) { st(0, 0); return g; } st(0, 1); st(a - f, 1); st(a + f, 0); st(1 - a - f, 0); st(1 - a + f, 1); st(1, 1); return g; };
  function parts(o) { const x = o.x; for (const p of o.p) { x.globalCompositeOperation = 'lighter'; x.strokeStyle = `rgba(255,${p.red ? 90 : 190},${p.red ? 50 : 90},${clamp(p.l * 2, 0, 1)})`; x.lineWidth = p.s; x.lineCap = 'round'; x.beginPath(); x.moveTo(p.x, p.y); x.lineTo(p.x - p.vx * 0.035, p.y - p.vy * 0.035); x.stroke(); } x.globalCompositeOperation = 'source-over'; }
  const spray = (o, x, y, n, v, red) => { for (let i = 0; i < n; i++) o.p.push({ x: x + rnd(-14, 14), y: y + rnd(-14, 14), vx: rnd(-v, v), vy: rnd(-v * 1.3, v * 0.3), g: 700, l: rnd(0.3, 0.7), s: rnd(2, 5), red }); };
  const ember = (o, x, y, w) => o.p.push({ x: x + rnd(-w, w), y, vx: rnd(-14, 14), vy: rnd(-150, -70), g: -20, l: rnd(0.5, 1), s: rnd(2, 4) });

  function begin(o) { o.x.setTransform(1, 0, 0, 1, 0, 0); o.x.clearRect(0, 0, o.c.width, o.c.height); o.x.translate(M, M); return o.x; }
  function zeichen() {
    const o = items.zeichen, x = begin(o), cx = 271, cy = 285, red = lowH();
    x.drawImage(I['zeichen-aus'], 0, 0); x.save(); x.beginPath(); x.rect(-M, -M, 700, 720); x.arc(cx, cy, 157, 0, TAU, true); x.clip();
    if (S.ghost > S.hp + 0.004) lit(x, I['zeichen-an'], cx, cy, arcMask(cx, cy, S.ghost), 'rgba(255,60,25,.8)');
    x.globalAlpha = red ? 0.65 + 0.35 * pulse(9) : 1; if (S.hp > 0) lit(x, I['zeichen-an'], cx, cy, arcMask(cx, cy, S.hp), red ? 'rgba(255,50,15,.5)' : null); x.globalAlpha = 1; x.restore();
    if (S.hp > 0) {
      const k = 0.3 + 0.7 * S.hp, j = 1 + 0.05 * Math.sin(S.t * 13) - S.hitT * 0.35; x.save(); x.beginPath(); x.moveTo(271, 140); x.lineTo(378, 212); x.lineTo(378, 330); x.lineTo(271, 428); x.lineTo(162, 330); x.lineTo(162, 212); x.closePath(); x.clip();
      glow(x, cx, 330, 170 * k, red ? '255,60,20' : '255,120,30', 0.4); flame(x, cx, 404, 430 * k * j, red, 0); x.restore();
    }
    x.drawImage(I['zeichen-vorn'], 0, 0); if (S.hp > 0) { x.save(); x.globalCompositeOperation = 'source-atop'; const g = x.createRadialGradient(cx, 330, 10, cx, 330, 130); g.addColorStop(0, `rgba(255,${red ? 80 : 170},60,${0.42 * S.hp + 0.1})`); g.addColorStop(1, 'rgba(255,150,40,0)'); x.fillStyle = g; x.fillRect(150, 200, 242, 240); x.restore(); glow(x, cx, cy, 335, red ? '255,60,20' : '255,150,50', 0.2 * S.hp + 0.05); }
    parts(o);
  }
  function laterne() {
    const o = items.laterne, x = begin(o), cx = 249, red = lowH(); x.drawImage(I['laterne-an'], 0, 0);
    x.save(); x.beginPath(); x.arc(cx, 272, 148, 0, TAU); x.clip();
    if (S.hp > 0) { const k = 0.26 + 0.74 * S.hp, j = 1 + 0.05 * Math.sin(S.t * 11) - S.hitT * 0.4; glow(x, cx, 300, 180 * k + 40, red ? '255,50,20' : '255,120,30', 0.42); flame(x, cx, 352, 395 * k * j, red, 20); }
    x.lineCap = 'round'; for (const c of S.cracks) for (const l of c) { x.strokeStyle = 'rgba(0,0,0,.6)'; x.lineWidth = 5; x.beginPath(); l.forEach((p, i) => (i ? x.lineTo(p[0] + 2, p[1] + 2) : x.moveTo(p[0] + 2, p[1] + 2))); x.stroke(); x.strokeStyle = 'rgba(255,236,200,.7)'; x.lineWidth = 3; x.stroke(); }
    x.restore(); for (const [a, w] of [[241, 17]]) { x.save(); x.beginPath(); x.rect(a, 96, w, 352); x.clip(); x.drawImage(I['laterne-an'], 0, 0); x.restore(); }
    if (S.hp > 0) glow(x, cx, 272, 312, red ? '255,50,20' : '255,150,50', 0.26 * S.hp + 0.06); parts(o);
  }
  function kammer() {
    const o = items.kammer, x = begin(o), L = 67, R = 248, T = 86, Bt = 500, red = lowA(), y = Bt - (Bt - T) * S.lev; x.drawImage(I['kammer-aus'], 0, 0);
    const surf = (q) => { q.beginPath(); q.moveTo(L - 4, Bt + 6); for (let i = 0; i <= 16; i++) { const u = i / 16; q.lineTo(L - 4 + (R - L + 8) * u, y + (u - 0.5) * S.wob * 30 + Math.sin(u * 7 + S.t * 5) * (2.5 + S.heat * 4)); } q.lineTo(R + 4, Bt + 6); q.closePath(); };
    if (S.lev > 0.002) {
      x.save(); x.beginPath(); x.roundRect(L, T, R - L, Bt - T, 18); x.clip(); surf(x); x.clip();
      for (const [dx, dy, a] of [[0, 0, 1], [14, -40, 0.28]]) { x.globalAlpha = a; x.globalCompositeOperation = a < 1 ? 'screen' : 'source-over'; const oy = Math.sin(S.t * 0.8 + dy) * 26; x.drawImage(I['kammer-an'], 70, 92, 174, 400, L - 12 + Math.sin(S.t * 0.6 + dx) * 9, T - 44 + oy, R - L + 24, Bt - T + 88); }
      x.globalAlpha = 1; x.globalCompositeOperation = 'source-over'; if (red) { x.fillStyle = `rgba(255,30,0,${0.3 + 0.3 * pulse(10)})`; x.fillRect(L, T, 200, 430); } if (S.heat > 0.02) { x.globalCompositeOperation = 'lighter'; x.fillStyle = `rgba(120,40,10,${S.heat * 0.45})`; x.fillRect(L, T, 200, 430); x.globalCompositeOperation = 'source-over'; } x.restore();
      x.save(); x.beginPath(); x.rect(L, T - 6, R - L, Bt - T + 6); x.clip(); surf(x); x.shadowColor = red ? '#ff3a10' : '#ffb347'; x.shadowBlur = 24; x.strokeStyle = '#fff2c9'; x.lineWidth = 6 + S.kick * 5; x.stroke(); x.restore(); glow(x, 157, clamp((y + Bt) / 2, 150, 440), 215, red ? '255,50,20' : '255,140,40', 0.16 + 0.16 * S.lev + 0.1 * S.heat);
    }
    x.save(); x.globalCompositeOperation = 'lighter'; const g = x.createLinearGradient(L, 0, L + 70, 0); g.addColorStop(0, 'rgba(255,255,255,0)'); g.addColorStop(0.45, 'rgba(255,255,255,.17)'); g.addColorStop(1, 'rgba(255,255,255,0)'); x.fillStyle = g; x.fillRect(L + 6, T + 12, 64, Bt - T - 26); x.restore(); parts(o);
  }
  function turbine() {
    const o = items.turbine, x = begin(o), cx = 284, cy = 283, n = Math.ceil((S.ammo / S.mag) * 12 - 1e-6), red = lowA(); x.drawImage(I['turbine-aus'], 0, 0);
    const seg = (i) => { x.beginPath(); x.moveTo(cx, cy); x.arc(cx, cy, 290, rad(-90 - 15 + i * 30), rad(-90 + 15 + i * 30)); x.closePath(); };
    x.save(); x.beginPath(); x.rect(-20, -20, 620, 620); x.arc(cx, cy, 194, 0, TAU, true); x.clip(); for (let i = 0; i < 12; i++) { const on = 11 - i < n || i === 0 && n > 0; if (!(i === 0 ? n > 0 : 12 - i < n)) continue; x.save(); seg(i); x.clip(); x.drawImage(I['turbine-an'], 0, 0); if (red) { x.globalCompositeOperation = 'source-atop'; x.fillStyle = `rgba(255,30,0,${0.35 + 0.3 * pulse(10)})`; x.fillRect(0, 0, 600, 600); } x.restore(); } x.restore();
    x.save(); x.beginPath(); x.arc(cx, cy, 188, 0, TAU); x.clip(); x.translate(cx, cy); x.rotate(S.spin); x.drawImage(I['turbine-aus'], -cx, -cy); x.globalAlpha = S.ammo ? 0.35 + 0.65 * S.heat : 0.05; x.drawImage(I['turbine-an'], -cx, -cy); if (S.heat > 0.1) { x.globalAlpha = S.heat * 0.4; x.rotate(-0.12); x.drawImage(I['turbine-an'], -cx, -cy); } x.restore();
    glow(x, cx, cy, 340, red ? '255,50,20' : '255,140,40', 0.08 + 0.1 * (S.ammo / S.mag) + 0.2 * S.heat); parts(o);
  }

  const PL = { dschungel: { back: [0.325, 0, -0.066, 0.325, 303, 588], gun: [0, -0.115, 0.275, -0.009, 690, 541], drum: [0.155, -0.006, 0, 0.17, 690, 562] }, nest: { back: [0.275, 0, -0.016, 0.33, 453, 603], gun: [0, -0.125, 0.315, -0.05, 872, 824], drum: [0.165, -0.026, 0, 0.19, 868, 838] } };
  const view = document.querySelector('.welt'), vx = view.getContext('2d'), big = Object.fromEntries(Object.keys(items).map((k) => [k, document.querySelector(`[data-k=${k}]`)]));
  function put(k, m) { const o = items[k], cx = { zeichen: 271, laterne: 249, kammer: 157, turbine: 284 }[k], cy = { zeichen: 285, laterne: 272, kammer: 293, turbine: 283 }[k]; vx.save(); vx.transform(...m); vx.drawImage(o.c, -cx - M, -cy - M); vx.restore(); }
  function scene() {
    const o = E.ort.value, p = PL[o], h = E.leben.value, a = E.muni.value, fig = E.platz.value === 'figur'; vx.setTransform(view.width / 1920, 0, 0, view.width / 1920, 0, 0); vx.drawImage(I[o], 0, 0, 1920, 1080);
    const warm = lowH() ? '255,60,20' : '255,150,60';
    if (fig) { if (S.hp > 0) glow(vx, p.back[4], p.back[5], 210, warm, (o === 'nest' ? 0.34 : 0.2) * (0.3 + 0.7 * S.hp) * (0.92 + 0.08 * Math.sin(S.t * 13))); put(h, p.back); put(a, a === 'kammer' ? p.gun : p.drum); }
    else { put(h, [0.36, 0, 0, 0.36, 140, 940]); put(a, a === 'kammer' ? [0.36, 0, 0, 0.36, 1810, 945] : [0.36, 0, 0, 0.36, 1775, 940]); }
  }
  function draw() { zeichen(); laterne(); kammer(); turbine(); for (const k in big) { const c = big[k], q = c.getContext('2d'), o = items[k], s = c.height / 716; q.clearRect(0, 0, c.width, c.height); q.drawImage(o.c, c.width / 2 - (o.c.width * s) / 2, c.height / 2 - (o.c.height * s) / 2, o.c.width * s, o.c.height * s); } scene(); }

  function shot() { if (S.ammo <= 0 || S.wait > 0) return; const b = Math.ceil((S.ammo / S.mag) * 12 - 1e-6); S.ammo--; S.kick = 1; S.wv += rnd(-7, 7); S.heat = Math.min(1, S.heat + 0.12); const k = items.kammer; if (Math.random() < 0.6) spray(k, rnd(100, 215), 500 - 414 * S.lev, 2, 160); const n = Math.ceil((S.ammo / S.mag) * 12 - 1e-6); if (n < b) { const a = rad(-90 + ((12 - b) % 12) * 0 + (b === 1 ? 0 : (12 - b + 1)) * 30); spray(items.turbine, 284 + Math.cos(a) * 232, 283 + Math.sin(a) * 232, 14, 240); } if (!S.ammo) S.wait = 1.4; }
  function crack() { const x = 249 + rnd(-85, 85), y = 240 + rnd(-80, 70), L = []; for (let i = 0, n = 5 + Math.floor(rnd(0, 3)); i < n; i++) { let a = (TAU / n) * i + rnd(-0.4, 0.4), p = [x, y]; const l = [p]; for (let j = 0; j < 4; j++) { a += rnd(-0.5, 0.5); p = [p[0] + Math.cos(a) * rnd(10, 30), p[1] + Math.sin(a) * rnd(10, 30)]; l.push(p); } L.push(l); } S.cracks.push(L); S.cracks = S.cracks.slice(-4); }
  function hit(d) { if (S.hp <= 0) { heal(); return; } S.hp = Math.max(0, S.hp - d); S.hitT = 1; spray(items.zeichen, 271, 300, 26, 300, lowH()); spray(items.laterne, 249, 270, 26, 300, lowH()); crack(); }
  function heal() { S.hp = S.ghost = 1; S.cracks = []; for (let i = 0; i < 16; i++) { ember(items.zeichen, 271, 380, 60); ember(items.laterne, 249, 340, 50); } }
  function step(dt) {
    S.t += dt; const auto = E.auto.checked, fire = S.hold || (auto && S.t % 2.6 < 1.8);
    if (S.wait > 0) { S.wait -= dt; if (S.wait <= 0) { S.ammo = S.mag; S.acc = 0; S.wv += 14; } } else if (fire) { S.acc += dt * RATE[S.mag]; while (S.acc >= 1) { S.acc--; shot(); } } else S.acc = Math.min(0.99, S.acc + dt * RATE[S.mag]);
    if (auto) { S.next -= dt; if (S.next <= 0) { S.next = 1.9; S.hp < 0.16 ? heal() : hit(rnd(0.12, 0.2)); } }
    const tgt = S.ammo / S.mag; S.lev += (tgt - S.lev) * Math.min(1, dt * (tgt > S.lev ? 7 : 22)); S.kick = Math.max(0, S.kick - dt * 10); S.hitT = Math.max(0, S.hitT - dt * 3.5); S.heat = Math.max(0, S.heat - dt * 0.9); S.spin += dt * (S.ammo ? 0.7 + 15 * S.heat : 15 * S.heat);
    S.wv += (-S.wob * 190 - S.wv * 5) * dt; S.wob = clamp(S.wob + S.wv * dt, -1.2, 1.2); S.ghost = S.ghost > S.hp ? Math.max(S.hp, S.ghost - dt * 0.3) : S.hp;
    if (S.hp > 0 && Math.random() < dt * 9 * S.hp) { ember(items.zeichen, 271, 300, 40); ember(items.laterne, 249, 220, 45); } if (S.lev > 0.05 && Math.random() < dt * (3 + 20 * S.heat)) ember(items.kammer, 157, 500 - 414 * S.lev, 70);
    for (const k in items) { const o = items[k]; for (const p of o.p) { p.vy += p.g * dt; p.x += p.vx * dt; p.y += p.vy * dt; p.l -= dt; } o.p = o.p.filter((p) => p.l > 0).slice(-120); }
  }
  document.querySelector('.dch').addEventListener('input', () => { if (+E.mag.value !== S.mag) { S.mag = S.ammo = +E.mag.value; S.wait = 0; } draw(); }); form.addEventListener('submit', (e) => e.preventDefault());
  const fb = document.getElementById('feuer'), on = (e) => { e.preventDefault(); S.hold = true; E.auto.checked = false; }, off = () => (S.hold = false); fb.addEventListener('pointerdown', on); addEventListener('pointerup', off); addEventListener('pointercancel', off); addEventListener('blur', off); fb.addEventListener('keydown', (e) => (e.key === ' ' || e.key === 'Enter') && on(e)); fb.addEventListener('keyup', off);
  document.getElementById('treffer').addEventListener('click', () => { E.auto.checked = false; hit(0.15); draw(); });
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches; if (still) E.auto.checked = false;
  let last = 0; function tick(n) { requestAnimationFrame(tick); if (document.hidden || n - last < 24) return; const dt = Math.min(0.06, (n - last) / 1000); last = n; if (still && !S.hold) return; step(dt); draw(); }
  window.DCHa = { S, E, draw, step, shot, hit, crack }; draw(); requestAnimationFrame(tick);
})();
