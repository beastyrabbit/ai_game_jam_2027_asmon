(function () {
  const D = window.DCH, form = document.querySelector('.dch-wahl'), frame = document.querySelector('.dch-rahmen'), svg = frame.querySelector('svg'), E = form.elements, R = D.rng(99);
  const cv = document.createElement('canvas'); cv.width = cv.height = 64;
  const cx = cv.getContext('2d'), im = cx.createImageData(64, 64);
  for (let i = 0; i < im.data.length; i += 4) { im.data[i] = im.data[i + 1] = im.data[i + 2] = R() > 0.5 ? 255 : 0; im.data[i + 3] = R() * 34; }
  cx.putImageData(im, 0, 0);
  const o = [[-0.5, -1], [0.5, -1], [1, -0.5], [1, 0.5], [0.5, 1], [-0.5, 1], [-1, 0.5], [-1, -0.5]].map((p) => `${142 + p[0] * 80.8},${930 + p[1] * 94}`).join(' ');
  const defs = `<defs><pattern id="korn" width="128" height="128" patternUnits="userSpaceOnUse"><image href="${cv.toDataURL()}" width="128" height="128"/></pattern><pattern id="leer" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><path d="M0 0v10" stroke="#57524a" stroke-width="3"/></pattern><clipPath id="karte"><circle cx="1798" cy="110" r="76"/></clipPath><clipPath id="kessel"><polygon points="${o}"/></clipPath></defs>`;
  const S = { t: 0 };
  function reset(keep) {
    const b = D.SZENEN[E.szene.value], mag = +E.mag.value;
    S.sc = Object.assign({}, b, { mag, heavy: mag >= 120, weapon: mag >= 120 ? 'heavy' : 'carbine', second: mag >= 120 ? 'carbine' : 'heavy', weaponName: mag >= 120 ? 'Patience' : 'Ashlar Carbine' });
    if (!keep) { S.hp = S.ghost = b.hp; S.hurtT = 1; S.phase = 0; S.next = 2.5; S.cast = 0.56; }
    S.ammo = Math.round(mag * 0.8); S.wait = 0; frame.dataset.sz = E.szene.value;
  }
  function draw() {
    S.calm = E.lage.value === 'ruhe'; S.num = E.num.checked; S.full = E.full.checked; S.art = E.art.value; S.hpArt = E.hpArt.value; S.amArt = E.amArt.value; S.ab = E.ab.value; S.fromR = 0;
    S.low = S.hp < 0.35; S.hit = !S.calm && (!E.lauf.checked || S.fire); S.hurt = !S.calm && S.hurtT > 0;
    svg.innerHTML = defs + D.bauen(S);
    E.hp.value = S.hp * 100; E.ammo.value = (S.ammo / S.sc.mag) * 100;
  }
  let last = 0, acc = 0;
  function tick(now) {
    requestAnimationFrame(tick);
    if (!E.lauf.checked || document.hidden || now - last < 50) return;
    const dt = Math.min(0.1, (now - last) / 1000); last = now; S.t += dt;
    if (!S.calm) {
      S.phase += dt; S.fire = false;
      if (S.wait > 0) { S.wait -= dt; if (S.wait <= 0) S.ammo = S.sc.mag; }
      else if (S.phase % 1.8 < 1.1) { S.fire = true; acc += dt * S.sc.mag / 6; while (acc >= 1 && S.ammo > 0) { S.ammo--; acc--; } if (S.ammo <= 0) { acc = 0; S.wait = 1.4; } }
      S.hurtT -= dt; if (S.phase > S.next) { S.next = S.phase + 2.4; S.hp = S.hp < 0.2 ? 0.92 : S.hp - 0.13; S.hurtT = 1; }
      S.cast = (S.cast + dt / 3) % 1;
    }
    S.ghost = S.ghost > S.hp ? Math.max(S.hp, S.ghost - dt * 0.14) : S.hp;
    draw();
  }
  form.addEventListener('input', (e) => {
    const n = e.target.name;
    if (n === 'vorlage' && E.vorlage.value !== 'eigen') [E.hpArt.value, E.amArt.value, E.ab.value] = D.VORLAGEN[E.vorlage.value];
    if (n === 'hpArt' || n === 'amArt' || n === 'ab') { const now = [E.hpArt.value, E.amArt.value, E.ab.value].join(); E.vorlage.value = Object.keys(D.VORLAGEN).find((k) => D.VORLAGEN[k].join() === now) || 'eigen'; }
    if (n === 'hp' || n === 'ammo') { E.lauf.checked = false; S.hurtT = 0; if (n === 'hp') S.hp = S.ghost = E.hp.value / 100; else S.ammo = Math.round((E.ammo.value / 100) * S.sc.mag); }
    if (n === 'szene') { E.mag.value = E.szene.value === 'nest' ? '120' : '30'; reset(); }
    if (n === 'mag') reset(true);
    draw();
  });
  form.addEventListener('submit', (e) => e.preventDefault());
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) E.lauf.checked = false;
  window.DCHtest = (a) => { for (const k of ['hpArt', 'amArt', 'ab', 'art', 'mag', 'szene', 'lage']) if (a[k] !== undefined) E[k].value = a[k]; E.num.checked = !!a.num; E.full.checked = a.full !== false; E.lauf.checked = false; reset(); if (a.hp != null) { S.hp = a.hp; S.ghost = Math.min(1, a.hp + 0.08); } if (a.ammo != null) S.ammo = Math.round(a.ammo * S.sc.mag); draw(); };
  reset(); draw(); requestAnimationFrame(tick);
})();
