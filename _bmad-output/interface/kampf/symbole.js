/* Eigene Symbole für das Kampf-Interface. Alle im Feld 48 x 48, als geschlossene
   Flächen gezeichnet. Ein Stil kann sie gefüllt (Stanzung, Druck) oder nur als
   Umriss (Gravur) zeigen. In Unreal: je Symbol eine kleine Maske. */
(function () {
  const P = (cx, cy, r, a) => [cx + r * Math.sin((a * Math.PI) / 180), cy - r * Math.cos((a * Math.PI) / 180)];
  const f = (n) => Math.round(n * 10) / 10;
  const poly = (pts) => 'M' + pts.map((p) => f(p[0]) + ' ' + f(p[1])).join('L') + 'z';
  const ngon = (n, r, rot = 0, cx = 24, cy = 24) => poly(Array.from({ length: n }, (_, i) => P(cx, cy, r, rot + (360 / n) * i)));
  const star = (n, r1, r2, rot = 0, cx = 24, cy = 24) =>
    poly(Array.from({ length: n * 2 }, (_, i) => P(cx, cy, i % 2 ? r2 : r1, rot + (180 / n) * i)));
  // Ringstück zwischen zwei Radien und zwei Winkeln (0 Grad = oben, im Uhrzeigersinn)
  const sector = (r1, r2, a1, a2, cx = 24, cy = 24) => {
    const [x1, y1] = P(cx, cy, r2, a1), [x2, y2] = P(cx, cy, r2, a2), [x3, y3] = P(cx, cy, r1, a2), [x4, y4] = P(cx, cy, r1, a1);
    const big = a2 - a1 > 180 ? 1 : 0;
    return `M${f(x1)} ${f(y1)}A${r2} ${r2} 0 ${big} 1 ${f(x2)} ${f(y2)}L${f(x3)} ${f(y3)}A${r1} ${r1} 0 ${big} 0 ${f(x4)} ${f(y4)}z`;
  };
  const ring = (r1, r2, cx = 24, cy = 24) =>
    `M${cx - r2} ${cy}a${r2} ${r2} 0 1 0 ${r2 * 2} 0a${r2} ${r2} 0 1 0 ${-r2 * 2} 0zM${cx - r1} ${cy}a${r1} ${r1} 0 1 1 ${r1 * 2} 0a${r1} ${r1} 0 1 1 ${-r1 * 2} 0z`;
  const rays = (n, r1, r2, w) =>
    Array.from({ length: n }, (_, i) => {
      const a = (360 / n) * i;
      return poly([P(24, 24, r1, a - w), P(24, 24, r2, a - w * 0.55), P(24, 24, r2, a + w * 0.55), P(24, 24, r1, a + w)]);
    }).join('');
  const bullet = (x) => `M${x} 42V20q0-9 5-14q5 5 5 14v22z`;
  const flame = 'M25 3c1 9 13 14 13 27a14 14 0 0 1-28 0c0-6 3-10 6-13 1 5 3 7 5 7 0-7 1-14 4-21z';

  const I = {
    // Fähigkeiten, leichte Klasse
    grenade: 'M19 9h10v6h4v4.6a14 14 0 1 1-18 0V15h4zM31 6h7l4 10h-5l-2-5h-4z',
    rush: 'M24 7l15 17-15 17h-9l15-17L15 7zM9 13l9.5 11L9 35H3l9.5-11L3 13z',
    followup: bullet(5) + bullet(19) + bullet(33),
    burst: star(8, 21, 8.5, 0) ,
    dressing: 'M31.5 5.5a7.8 7.8 0 0 1 11 11l-26 26a7.8 7.8 0 0 1-11-11zM18 20l10 10 2.5-2.5-10-10z',
    benediction: ring(7, 12) + rays(12, 15.5, 22.5, 6),
    // Fähigkeiten, schwere Klasse
    stomp: 'M17 4h14v17h9L24 37 8 21h9zM5 40h38v5H5z',
    oil: 'M8 21h22v22H8zM13 14h12v7H13zM30 26l11-9 3.5 4L30 34zM40 27c2 3 4 5 4 7.5a4 4 0 0 1-8 0c0-2.500 2-4.500 4-7.500z',
    fireroll: flame,
    shockwave: 'M6 18h8v12H6z' + sector(8, 13, 35, 145, 12, 24) + sector(18, 23, 40, 140, 12, 24) + sector(28, 33, 45, 135, 12, 24),
    // Zustände
    blessed: flame,
    plated: 'M24 4l16 6v13c0 10-7 18-16 21-9-3-16-11-16-21V10z',
    acid: 'M24 4c7 11 14 18 14 27a14 14 0 0 1-28 0c0-9 7-16 14-27z',
    // Leiste und Anzeigen
    lock: 'M12 22h24v20H12zM17 22v-7a7 7 0 0 1 14 0v7h-4.500v-7a2.500 2.500 0 0 0-5 0v7z',
    check: 'M6 25l6.500-6.500 8 8L36 8l7 5.500-22 26z',
    dodge: 'M5 30a19 19 0 0 1 32-14l5-5v17H25l6-6a10.500 10.500 0 0 0-17.500 8z',
    arrow: 'M24 3l15 38-15-9-15 9z',
    caret: 'M6 12h36L24 38z',
    diamond: 'M24 2l22 22-22 22L2 24z',
    dot: 'M24 12a12 12 0 1 1 0 24 12 12 0 0 1 0-24z',
    // Waffen
    carbine: 'M1 19h46v7H35l-2 9h-7l1-9H15l-4 13H4l3-13H1z',
    heavy: 'M1 20h29v-5h11v5h6v9h-9v11h-7V29H1zM4 12h20v4H4z',
    pistol: 'M5 13h38v9H30l-2 7h-7l-3 14H8l3-21H5z',
    infinity: 'M24 19c-3.500-4.500-7-7-12-7a12 12 0 0 0 0 24c5 0 8.500-2.500 12-7 3.500 4.500 7 7 12 7a12 12 0 0 0 0-24c-5 0-8.500 2.500-12 7zm-4 5c-2.500 3.500-4.500 5.500-8 5.500a5.500 5.500 0 0 1 0-11c3.500 0 5.500 2 8 5.500zm8 0c2.500-3.500 4.500-5.500 8-5.500a5.500 5.500 0 0 1 0 11c-3.500 0-5.500-2-8-5.500z',
    // Menü
    character: 'M24 4a10 10 0 1 1 0 20 10 10 0 0 1 0-20zM6 44c0-10 8-17 18-17s18 7 18 17z',
    bag: 'M9 18h30l4 26H5zM16 18v-5a8 8 0 0 1 16 0v5h-5v-5a3 3 0 0 0-6 0v5z',
    log: 'M9 5h26a5 5 0 0 1 5 5v34H14a5 5 0 0 1-5-5zM16 13v5h17v-5zM16 23v5h17v-5z',
    map: 'M4 11l13-5 14 5 13-5v31l-13 5-14-5-13 5zM17 12v24l14 5V17z',
    wrench: 'M33 4a11 11 0 0 0-10 15L6 36a4.200 4.200 0 0 0 6 6l17-17a11 11 0 0 0 15-10l-7 7-7-2-2-7 7-7z',
    // Ankündigung am Boden: Linie, Kegel, Ring, Kreis
    tLine: 'M36 3l9 9-33 33-9-9z',
    tCone: sector(0.1, 22, -52, 52, 24, 44) ,
    tRing: ring(11, 21),
    tCircle: 'M24 4a20 20 0 1 1 0 40 20 20 0 0 1 0-40z',
    // Alter eines Gegners: ein Ring, zwei Ringe, drei Ringe
    age1: ring(4, 9),
    age2: ring(4, 9) + ring(13, 17),
    age3: ring(3, 7) + ring(10.500, 14) + ring(18, 21.500),
    // Seelenstufe: die Form wächst mit der Seele
    tier0: ring(12, 17),
    tier1: ngon(3, 21, 0, 24, 27),
    tier2: ngon(4, 21),
    tier3: ngon(5, 21, 0, 24, 25),
    tier4: ngon(6, 21),
    tier5: star(8, 22, 14),
    // Zustandsrahmen: gut zeigt nach oben, schlecht nach unten
    good: 'M30 3l26 15v38H4V18z',
    bad: 'M4 4h52v38L30 57 4 42z',
    // Karte
    mapPlayer: 'M24 4l14 36-14-8-14 8z',
    mapFoe: 'M6 10h36L24 42z',
    mapAlly: 'M24 8a16 16 0 1 1 0 32 16 16 0 0 1 0-32z',
  };

  const EVENODD = new Set(['benediction', 'tRing', 'age1', 'age2', 'age3', 'tier0', 'infinity', 'log', 'map']);
  const BOX = { good: '0 0 60 60', bad: '0 0 60 60' };

  function icon(name, cls) {
    const d = I[name];
    if (!d) throw new Error('Symbol fehlt: ' + name);
    return `<svg class="ic ${cls || ''}" data-ic="${name}" viewBox="${BOX[name] || '0 0 48 48'}" aria-hidden="true" focusable="false"><path ${EVENODD.has(name) ? 'fill-rule="evenodd" ' : ''}d="${d}"/></svg>`;
  }

  window.DCH = window.DCH || {};
  window.DCH.icon = icon;
  window.DCH.iconNames = Object.keys(I);
  window.DCH.TIERS = ['Soulless', 'Common', 'Uncommon', 'Rare', 'Epic', 'Legendary'];
})();
