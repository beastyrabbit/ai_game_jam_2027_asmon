(function () {
  const D = window.DCH, form = document.querySelector('.dch-wahl'), frame = document.querySelector('.dch-rahmen'), svg = frame.querySelector('svg'), E = form.elements;
  document.getElementById('k').innerHTML = D.KONZEPTE.map((k, i) => `<label><input type="radio" name="konzept" value="${k.id}" ${i ? '' : 'checked'}>${i + 1} ${k.name}</label>`).join('');
  // Ein kleines Rauschbild für den Stahl, 64 x 64
  const cv = document.createElement('canvas'); cv.width = cv.height = 64;
  const cx = cv.getContext('2d'), R = D.rng(99), im = cx.createImageData(64, 64);
  for (let i = 0; i < im.data.length; i += 4) { const v = R() > 0.5 ? 255 : 0; im.data[i] = im.data[i + 1] = im.data[i + 2] = v; im.data[i + 3] = R() * 34; }
  cx.putImageData(im, 0, 0);
  const o = (r) => [[-0.5, -1], [0.5, -1], [1, -0.5], [1, 0.5], [0.5, 1], [-0.5, 1], [-1, 0.5], [-1, -0.5]].map((p) => `${142 + p[0] * r * 0.86},${930 + p[1] * r}`).join(' ');
  const defs = `<defs><pattern id="korn" width="128" height="128" patternUnits="userSpaceOnUse"><image href="${cv.toDataURL()}" width="128" height="128"/></pattern><pattern id="leer" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(45)"><path d="M0 0v10" stroke="#57524a" stroke-width="3"/></pattern><clipPath id="karte"><circle cx="1798" cy="110" r="76"/></clipPath><clipPath id="kessel"><polygon points="${o(94)}"/></clipPath></defs>`;
  const S = { t: 0 };
  function reset() { S.sc = D.SZENEN[E.szene.value]; S.hp = S.ghost = S.sc.hp; S.ammo = S.sc.ammo; S.phase = 0; S.cast = 0.56; S.wait = 0; S.hurtT = 1; frame.dataset.sz = E.szene.value; }
  function draw() {
    S.calm = E.lage.value === 'ruhe'; S.num = E.num.checked; S.fromR = 0;
    S.low = S.hp < 0.35; S.dry = S.ammo <= S.sc.mag * 0.17;
    S.hit = !S.calm && (!E.lauf.checked || S.fire); S.hurt = !S.calm && S.hurtT > 0;
    svg.innerHTML = defs + D.KONZEPTE.find((k) => k.id === E.konzept.value).fn(S);
    E.hp.value = S.hp * 100; E.ammo.value = (S.ammo / S.sc.mag) * 100;
  }
  let last = 0, acc = 0;
  function tick(now) {
    requestAnimationFrame(tick);
    if (!E.lauf.checked || document.hidden) return;
    const dt = Math.min(0.1, (now - last) / 1000); if (now - last < 50) return; last = now; S.t += dt;
    if (!S.calm) {
      // Feuerstöße, Nachladen, Treffer, Heilung
      S.phase += dt; const fireOn = S.phase % 1.800 < 1.100; S.fire = false;
      if (S.wait > 0) { S.wait -= dt; if (S.wait <= 0) S.ammo = S.sc.mag; }
      else if (fireOn) { S.fire = true; acc += dt * (S.sc.heavy ? 12 : 6); while (acc >= 1 && S.ammo > 0) { S.ammo--; acc--; } if (S.ammo <= 0) { acc = 0; S.wait = 1.400; } }
      S.hurtT -= dt; if (S.phase > (S.next || 2.500)) { S.next = S.phase + 2.400; S.hp = S.hp < 0.2 ? 0.92 : S.hp - 0.13; S.hurtT = 1; }
      S.cast = (S.cast + dt / 3) % 1;
    }
    S.ghost = S.ghost > S.hp ? Math.max(S.hp, S.ghost - dt * 0.14) : S.hp;
    draw();
  }
  form.addEventListener('input', (e) => {
    const n = e.target.name;
    if (n === 'hp' || n === 'ammo') { E.lauf.checked = false; if (n === 'hp') S.hp = S.ghost = E.hp.value / 100; else S.ammo = Math.round((E.ammo.value / 100) * S.sc.mag); S.hurtT = 0; }
    if (n === 'szene') { reset(); S.next = S.phase + 2.500; }
    if (n === 'lauf') S.hurtT = 1;
    draw();
  });
  form.addEventListener('submit', (e) => e.preventDefault());
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) E.lauf.checked = false;
  window.DCHtest = (k, sz, lage, hp, ammo, num) => { E.konzept.value = k; E.szene.value = sz; E.lage.value = lage; E.num.checked = !!num; E.lauf.checked = false; reset(); if (hp != null) { S.hp = hp; S.ghost = Math.min(1, hp + 0.08); } if (ammo != null) S.ammo = ammo; draw(); };
  reset(); draw(); requestAnimationFrame(tick);
})();
