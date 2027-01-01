/* Die zwei Erkennungsmarken als Pendel. Kette und Marke schwingen getrennt, Wind hält sie in Bewegung, die Maus kann sie anstoßen. */
window.MARKEN = function (cv, bilder, still) {
  const x = cv.getContext('2d'), SK = 0.352, LOCH = [92, 212], ACHSE = (103 * Math.PI) / 180;
  // Anker in der Leinwand, Kettenlänge, Ruhewinkel, Tempo
  const T = [{ img: bilder[0], ax: 131, ay: 24, l: 80, a0: 0.03, b0: 0.07, f: 1.0 }, { img: bilder[1], ax: 162, ay: 24, l: 90, a0: -0.2, b0: -0.36, f: 1.13 }].map((t) => ({ ...t, a: t.a0, b: t.b0, va: 0, vb: 0, d: 0, vd: 0 })); let z = 0, mx = null;
  function step(dt) {
    z += dt; const wind = Math.sin(z * 0.9) * 0.55 + Math.sin(z * 2.3 + 1) * 0.25 + (Math.sin(z * 0.31) > 0.82 ? 1.1 : 0);
    for (const t of T) { t.va += (-(t.a - t.a0) * 17 * t.f - t.va * 0.9 + wind * 1.7) * dt; t.vb += (-(t.b - t.b0) * 30 * t.f + (t.a - t.a0) * 16 - t.vb * 0.8 + wind * 1.5) * dt; t.vd += (-t.d * 9 - t.vd * 0.7 + Math.sin(z * 1.3 + t.f * 9) * 2.6 + t.va * 1.8) * dt; t.a += t.va * dt; t.b += t.vb * dt; t.d += t.vd * dt; }
    // Die vordere Marke stößt die hintere an, statt durch sie hindurchzuschwingen
    const n = T[0].b - T[1].b - 0.2; if (n < 0) { const s = T[0].vb - T[1].vb; if (s < 0) { T[0].vb -= s * 0.8; T[1].vb += s * 0.8; } T[0].b -= n / 2; T[1].b += n / 2; }
  }
  function draw() {
    x.clearRect(0, 0, cv.width, cv.height);
    for (const t of T) {
      const hx = t.ax - Math.sin(t.a) * t.l, hy = t.ay + Math.cos(t.a) * t.l; x.save(); x.translate(hx, hy); x.rotate(t.b); x.scale(Math.cos(t.d * 0.9), 1); x.rotate(ACHSE); x.scale(SK, SK); x.shadowColor = 'rgba(0,0,0,.6)'; x.shadowBlur = 12; x.shadowOffsetY = 7; x.drawImage(t.img, -LOCH[0], -LOCH[1]); x.restore();
      // Kugelkette, leicht durchgebogen
      const qx = (t.ax + hx) / 2 + (t.b - t.a) * 9 + t.va * 3, qy = (t.ay + hy) / 2, n = Math.round(t.l / 6.2); for (let i = 0; i <= n; i++) { const u = i / n, v = 1 - u, X = v * v * t.ax + 2 * v * u * qx + u * u * hx, Y = v * v * t.ay + 2 * v * u * qy + u * u * hy; x.fillStyle = '#2b2013'; x.beginPath(); x.arc(X, Y, 3.7, 0, 7); x.fill(); x.fillStyle = '#c9ad78'; x.beginPath(); x.arc(X, Y, 2.8, 0, 7); x.fill(); x.fillStyle = '#fff3d6'; x.beginPath(); x.arc(X - 0.9, Y - 0.9, 1, 0, 7); x.fill(); }
    }
  }
  cv.addEventListener('pointermove', (e) => { if (still) return; const r = cv.getBoundingClientRect(), X = ((e.clientX - r.left) / r.width) * cv.width; if (mx !== null) { const s = Math.max(-26, Math.min(26, X - mx)); for (const t of T) { t.va -= s * 0.03; t.vb -= s * 0.05; } } mx = X; }); cv.addEventListener('pointerleave', () => (mx = null));
  draw(); return { step, draw, T };
};
