(function () {
  const D = window.DCH, form = document.querySelector('.dch-wahl'), E = form.elements, box = document.querySelector('.buehne'), svg = box.querySelector('svg'), S = { t: 0, hp: 1, ghost: 1, acc: 0, wait: 0, hitT: 0, fireT: 0, next: 1.8, cast: 0.5 };
  const defs = '<defs><linearGradient id="unten" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0b0a09" stop-opacity="0"/><stop offset="1" stop-color="#0b0a09" stop-opacity=".72"/></linearGradient><clipPath id="rund"><circle cx="1766" cy="134" r="87"/></clipPath><clipPath id="eckig"><path d="M1620 44h236v148h-236z"/></clipPath></defs>', RATE = { 5: 0.83, 30: 10, 120: 12.5, 300: 12.5 };
  function laden(voll) { const mag = +E.mag.value, h = mag >= 120, b = D.SZENEN[E.ort.value]; S.sc = Object.assign({}, b, { heavy: h, weapon: h ? 'heavy' : 'carbine', second: h ? 'carbine' : 'heavy', weaponName: h ? 'Patience' : 'Ashlar Carbine' }); S.mag = mag; S.ammo = Math.round(mag * 0.8); S.wait = 0; if (voll) S.hp = S.ghost = b.hp; box.dataset.ort = E.ort.value; }
  function draw() { S.calm = E.lage.value === 'ruhe'; S.art = E.mun.value; S.pad = E.geraet.value === 'pad'; S.zusatz = E.zusatz.checked; S.low = S.hp < 0.35; S.dry = S.ammo <= (S.mag <= 10 ? 1 : S.mag * 0.17); S.hit = !S.calm && S.fireT > 0; S.hurt = !S.calm && S.hitT > 0; svg.innerHTML = defs + D.CLEAN[E.art.value](S); }
  const hit = () => { S.hp = S.hp < 0.12 ? 1 : Math.max(0.03, S.hp - 0.15); if (S.hp === 1) S.ghost = 1; S.hitT = 0.9; };
  function step(dt) {
    S.t += dt; const auto = E.lauf.checked && E.lage.value === 'kampf', f = S.hold || (auto && S.t % 2.6 < 1.7);
    if (S.wait > 0) { S.wait -= dt; if (S.wait <= 0) { S.ammo = S.mag; S.acc = 0; } } else if (f) { S.acc += dt * RATE[S.mag]; while (S.acc >= 1 && S.ammo > 0) { S.acc--; S.ammo--; S.fireT = 0.35; } if (!S.ammo) S.wait = 1.3; } else S.acc = Math.min(0.99, S.acc + dt * RATE[S.mag]);
    if (auto && (S.next -= dt) <= 0) { S.next = 2; hit(); } S.hitT -= dt; S.fireT -= dt; S.cast = (S.cast + dt / 3) % 1; S.ghost = S.ghost > S.hp ? Math.max(S.hp, S.ghost - dt * 0.28) : S.hp;
  }
  form.addEventListener('input', (e) => { const n = e.target.name; if (n === 'ort') { E.mag.value = E.ort.value === 'nest' ? '120' : '30'; laden(true); } if (n === 'mag') laden(); draw(); }); form.addEventListener('submit', (e) => e.preventDefault());
  const fb = document.getElementById('feuer'), on = (e) => { e.preventDefault(); S.hold = true; E.lauf.checked = false; E.lage.value = 'kampf'; }, off = () => (S.hold = false); fb.addEventListener('pointerdown', on); addEventListener('pointerup', off); addEventListener('pointercancel', off); addEventListener('blur', off); fb.addEventListener('keydown', (e) => (e.key === ' ' || e.key === 'Enter') && on(e)); fb.addEventListener('keyup', off);
  document.getElementById('treffer').addEventListener('click', () => { E.lauf.checked = false; E.lage.value = 'kampf'; hit(); draw(); });
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches; if (still) E.lauf.checked = false;
  let last = 0; function tick(n) { requestAnimationFrame(tick); if (document.hidden || n - last < 30) return; const dt = Math.min(0.06, (n - last) / 1000); last = n; if (still && !S.hold) return; step(dt); draw(); }
  window.DCHtest = (a) => { for (const k of ['art', 'mun', 'geraet', 'ort', 'lage', 'mag']) if (a[k]) E[k].value = a[k]; E.lauf.checked = false; if ('zusatz' in a) E.zusatz.checked = a.zusatz; laden(true); if (a.hp) { S.hp = a.hp; S.ghost = a.hp + 0.1; } if (a.ammo != null) S.ammo = a.ammo; S.hitT = S.fireT = a.ruhig ? 0 : 0.5; S.cast = 0.56; draw(); }; window.DCHs = S;
  laden(true); draw(); requestAnimationFrame(tick);
})();
