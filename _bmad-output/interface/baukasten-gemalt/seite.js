(async function () {
  const K = await window.DCHkern(window.BILDER), { S } = K, form = document.querySelector('.dch-wahl'), E = form.elements, cv = document.querySelector('.buehne canvas'), svg = document.querySelector('.buehne svg'), q = cv.getContext('2d'), D = window.DCH;
  q.imageSmoothingQuality = 'high'; await document.fonts.ready; const B = window.DCHbaukasten(K, q);
  const defs = '<defs><pattern id="leer" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><path d="M0 0v10" stroke="#57524a" stroke-width="3"/></pattern><linearGradient id="woelbung"><stop offset="0" stop-color="#000" stop-opacity=".28"/><stop offset=".22" stop-color="#fff" stop-opacity=".25"/><stop offset=".55" stop-color="#fff" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity=".38"/></linearGradient><clipPath id="karte"><circle cx="1798" cy="110" r="69"/></clipPath></defs>';
  function laden(voll) {
    const mag = +E.mag.value, h = mag >= 120, b = D.SZENEN[E.ort.value]; S.ort = E.ort.value; S.sc = Object.assign({}, b, { mag, heavy: h, weapon: h ? 'heavy' : 'carbine', second: h ? 'carbine' : 'heavy', weaponName: h ? 'Patience' : 'Ashlar Carbine' });
    S.mag = mag; S.ammo = Math.round(mag * 0.8); S.lev = 0.8; S.wait = 0; S.cast = 0.56; if (voll) { S.hp = S.ghost = b.hp; S.cracks = []; }
  }
  function draw() {
    S.calm = E.lage.value === 'ruhe'; S.num = E.num.checked; S.hpArt = E.hpArt.value; S.amArt = E.amArt.value; S.ab = E.ab.value; S.low = K.lowH(); S.dry = K.lowA(); S.hit = !S.calm && S.heat > 0.1; S.hurt = !S.calm && S.hitT > 0; S.fromR = 0; svg.innerHTML = defs + B.bild();
  }
  form.addEventListener('input', (e) => {
    const n = e.target.name; if (n === 'vorlage' && E.vorlage.value !== 'eigen') [E.hpArt.value, E.amArt.value, E.ab.value] = B.VORLAGEN[E.vorlage.value];
    if (['hpArt', 'amArt', 'ab'].includes(n)) { const j = [E.hpArt.value, E.amArt.value, E.ab.value].join(); E.vorlage.value = Object.keys(B.VORLAGEN).find((k) => B.VORLAGEN[k].join() === j) || 'eigen'; }
    if (n === 'ort') { E.mag.value = E.ort.value === 'nest' ? '120' : '30'; laden(true); } if (n === 'mag') laden(); draw();
  });
  form.addEventListener('submit', (e) => e.preventDefault());
  const fb = document.getElementById('feuer'), on = (e) => { e.preventDefault(); S.hold = true; E.lauf.checked = false; E.lage.value = 'kampf'; }, off = () => (S.hold = false); fb.addEventListener('pointerdown', on); addEventListener('pointerup', off); addEventListener('pointercancel', off); addEventListener('blur', off); fb.addEventListener('keydown', (e) => (e.key === ' ' || e.key === 'Enter') && on(e)); fb.addEventListener('keyup', off);
  document.getElementById('treffer').addEventListener('click', () => { E.lauf.checked = false; E.lage.value = 'kampf'; K.hit(0.15); draw(); });
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches; if (still) E.lauf.checked = false;
  let last = 0; function tick(n) { requestAnimationFrame(tick); if (document.hidden || n - last < 30) return; const dt = Math.min(0.06, (n - last) / 1000); last = n; if (still && !S.hold) return; S.auto = E.lauf.checked && E.lage.value !== 'ruhe'; if (E.lage.value !== 'ruhe') S.cast = (S.cast + dt / 3) % 1; K.step(dt); draw(); }
  window.DCHtest = (a) => { for (const k of ['hpArt', 'amArt', 'ab', 'mag', 'ort', 'lage']) if (a[k] !== undefined) E[k].value = a[k]; E.num.checked = !!a.num; E.lauf.checked = false; laden(true); if (a.hp != null) { S.hp = a.hp; S.ghost = Math.min(1, a.hp + 0.08); } if (a.ammo != null) { S.ammo = Math.round(a.ammo * S.mag); S.lev = S.ammo / S.mag; } S.heat = a.lage === 'ruhe' ? 0 : 0.5; S.hitT = a.lage === 'ruhe' ? 0 : 0.5; draw(); };
  window.DCHk = { K, S, E, draw }; laden(true); draw(); window.DCHbereit = true; requestAnimationFrame(tick);
})();
