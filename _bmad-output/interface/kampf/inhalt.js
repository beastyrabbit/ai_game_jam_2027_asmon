/* Gemeinsamer Inhalt und Aufbau des Kampfbildschirms.
   Alle drei Stilrichtungen benutzen genau dieses Gerüst. Ein Stil ändert nur
   das Aussehen (stil-a.css, stil-b.css, stil-c.css), nie Ort oder Inhalt.
   Jeder Block trägt data-el und lässt sich einzeln verschieben, skalieren, ausblenden. */
(function () {
  const DCH = (window.DCH = window.DCH || {});
  const icon = DCH.icon;

  /* ---------- Inhalt je Szene ---------- */
  const SQUAD = (calder) => [
    { n: 'Garrity', hp: 0.91, role: 'Foreman' },
    { n: 'Tully', hp: 0.64 },
    { n: 'Calder', hp: calder },
    { n: 'Dunmore', hp: 0.47 },
    { n: 'Wick', hp: 1 },
    { n: 'Spare', hp: 0.79, you: true },
  ];

  const SZENEN = {
    dschungel: {
      titel: 'Dschungel',
      region: 'The Lenience', area: 'Post Relief',
      level: 7, xp: 0.62,
      hp: 412, hpMax: 520,
      dodge: [1, 0.45],
      status: [
        { kind: 'good', ic: 'blessed', name: 'Field blessing', t: 42 },
        { kind: 'good', ic: 'plated', name: 'Braced', t: 9 },
        { kind: 'bad', ic: 'acid', name: 'Acid', t: 4 },
      ],
      squad: SQUAD(0),
      chat: [
        ['Squad', 'Quillon', 'south wall needs a gun'],
        ['Area', 'Hollowpoint', 'Shepherd run, need one'],
        ['Squad', 'Brassknee', 'reloading, cover me'],
        ['Area', 'Mother Gasket', 'grease for trade, gate'],
      ],
      slots: [
        { k: 1, ic: 'grenade', name: 'Grenade', st: 'done' },
        { k: 2, ic: 'rush', name: 'Rush', st: 'next' },
        { k: 3, ic: 'followup', name: 'Follow-up', st: 'wait' },
        { k: 4, ic: 'burst', name: 'Burst', st: 'ready', charges: 2 },
        { k: 5, ic: 'dressing', name: 'Field dressing', st: 'cd', cd: 8, cdMax: 20 },
        { k: 6, st: 'empty' }, { k: 7, st: 'empty' }, { k: 8, st: 'empty' },
        { k: 9, ic: 'benediction', name: 'Benediction', st: 'locked' },
      ],
      weapon: { name: 'Ashlar Carbine', ic: 'carbine', mag: 24, magMax: 30, reserve: 90, tier: 1, soul: 295, next: 400 },
      second: { name: 'Patience', ic: 'heavy', mag: 120, key: 'Q' },
      pistol: { name: 'Service pistol', ic: 'pistol', key: 'X' },
      target: { name: 'Old Breaker', rank: 'Elder', age: 'age2', hp: 0.68 },
      quests: [
        { t: 'Hold the south wall', dist: 64, dir: 58, active: true },
        { t: 'Find grease', n: '2/3' },
        { t: 'Recover rifles and tags', n: '3/8' },
      ],
      sub: ['Garrity', 'Spare. South wall. Bring Patience.'],
      loot: 'Ashlar Carbine',
      marker: { x: 1478, y: 452, dist: 64, label: 'South wall' },
      tag: { x: 1322, y: 520, name: 'Old Breaker', age: 'age2', hp: 0.68 },
      dmg: [
        { x: 1012, y: 498, v: 38 },
        { x: 1064, y: 462, v: 41 },
        { x: 1118, y: 418, v: 112, crit: true },
      ],
      hitFrom: 122,
      map: 'post',
    },
    nest: {
      titel: 'Nest',
      region: 'The Lenience', area: 'Under Relief',
      level: 9, xp: 0.31,
      hp: 338, hpMax: 560,
      dodge: [1, 1],
      status: [
        { kind: 'good', ic: 'blessed', name: 'Field blessing', t: 18 },
        { kind: 'good', ic: 'plated', name: 'Braced', t: 31 },
        { kind: 'bad', ic: 'acid', name: 'Acid', t: 6 },
      ],
      squad: SQUAD(0.88),
      chat: [
        ['Squad', 'Hollowpoint', 'left eggs are moving'],
        ['Squad', 'Quillon', 'on them'],
        ['Squad', 'Brassknee', 'claw comes down the middle'],
        ['Squad', 'Mother Gasket', 'dressing is up in ten'],
      ],
      slots: [
        { k: 1, ic: 'stomp', name: 'Stomper', st: 'done' },
        { k: 2, ic: 'oil', name: 'Oil can', st: 'done' },
        { k: 3, ic: 'fireroll', name: 'Fire roller', st: 'next' },
        { k: 4, ic: 'shockwave', name: 'Shockwave', st: 'ready', charges: 3 },
        { k: 5, ic: 'dressing', name: 'Field dressing', st: 'cd', cd: 14, cdMax: 20 },
        { k: 6, st: 'empty' }, { k: 7, st: 'empty' }, { k: 8, st: 'empty' },
        { k: 9, ic: 'benediction', name: 'Benediction', st: 'charging', p: 0.62 },
      ],
      weapon: { name: 'Patience', ic: 'heavy', mag: 87, magMax: 120, reserve: 240, tier: 1, soul: 148, next: 400 },
      second: { name: 'Ashlar Carbine', ic: 'carbine', mag: 30, key: 'Q' },
      pistol: { name: 'Service pistol', ic: 'pistol', key: 'X' },
      boss: {
        name: 'Brood Mother', phase: 1, phases: 3, hp: [0.58, 1, 1],
        casts: [
          { name: 'Claw Sweep', ic: 'tLine', hint: 'Leave the strip', dur: 2600 },
          { name: 'Acid Arc', ic: 'tCone', hint: 'Cross to the other side', dur: 3200 },
        ],
        castAt: 0.56,
      },
      quests: [
        { t: 'Kill the Brood Mother', dist: 31, dir: 4, active: true },
        { t: 'Destroy egg heaps', n: '5/8' },
      ],
      sub: ['Garrity', 'It’s on the ceiling. The ceiling is it.'],
      loot: 'Heavy rounds ×40',
      marker: { x: 1079, y: 262, dist: 31, label: 'Brood Mother' },
      tag: { x: 1206, y: 668, name: 'Hatchling', hp: 0.4 },
      dmg: [
        { x: 1008, y: 470, v: 52 },
        { x: 1052, y: 432, v: 57 },
        { x: 1104, y: 392, v: 164, crit: true },
      ],
      hitFrom: -32,
      map: 'under',
    },
  };

  /* ---------- kleine Helfer ---------- */
  // Ziffern einzeln setzen: jede bekommt dieselbe Breite, damit Zahlen beim Ticken nicht springen.
  const z = (n) => String(n).split('').map((c) => (/\d/.test(c) ? `<b>${c}</b>` : `<s>${c}</s>`)).join('');
  const num = (n, live) => `<span class="z"${live ? ` data-live="${live}"` : ''}>${z(n)}</span>`;
  const bar = (v, cls, live) => `<div class="bar ${cls || ''}" style="--v:${v}"${live ? ` data-live="${live}"` : ''}><i class="fill"></i><i class="end"></i></div>`;
  const mmss = (s) => Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0');
  const esc = (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;');

  /* ---------- Karte: einfache Zeichnung, Farben kommen vom Stil ---------- */
  function mapSvg(kind, q) {
    const world = kind === 'post'
      ? `<path class="m-ground" d="M-20 236V96l60-46 70 10 36 52 58-18 56 30v112z"/>
         <path class="m-path" d="M104 250C100 190 84 150 104 104S170 70 196 30"/>
         <path class="m-wall" d="M44 64h40v22H62v40H44zM100 52h52v16h-52zM150 110h54v18h-36v44h-18zM60 150h44v16H60z"/>
         <path class="m-water" d="M-10 200c30-14 50 6 78-6s30 20 20 46H-10z"/>`
      : `<path class="m-ground" d="M104 14c52 0 92 38 92 90s-40 92-92 92-92-40-92-92 40-90 92-90z"/>
         <path class="m-path" d="M104 250V160"/>
         <path class="m-wall" d="M48 44h26v14H48zM136 44h26v14h-26zM30 96h14v30H30zM164 96h14v30h-14zM94 60a10 10 0 1 0 20 0 10 10 0 1 0-20 0z"/>
         <path class="m-water" d="M24 150c10-8 22-6 28 4s0 22-12 22-26-16-16-26zM160 152c10-6 22 0 24 10s-8 18-18 16-14-20-6-26z"/>`;
    const foes = kind === 'post'
      ? [[128, 78, 1], [146, 64, 0], [116, 58, 0], [160, 84, 0], [138, 46, 0]]
      : [[120, 124, 0], [88, 128, 0], [104, 140, 0]];
    const allies = kind === 'post' ? [[176, 104], [188, 112], [84, 122]] : [[90, 166], [118, 170], [76, 150]];
    const g = (x, y, s, name, cls) => `<g class="${cls}" transform="translate(${x - s / 2} ${y - s / 2}) scale(${s / 48})">${icon(name).replace(/<\/?svg[^>]*>/g, '')}</g>`;
    return `<svg class="mapsvg" viewBox="0 0 208 208" aria-hidden="true">${world}
      ${allies.map((a) => g(a[0], a[1], 12, 'mapAlly', 'm-ally')).join('')}
      ${foes.map((f) => g(f[0], f[1], f[2] ? 19 : 13, 'mapFoe', f[2] ? 'm-foe m-elite' : 'm-foe')).join('')}
      ${kind === 'under' ? `<g class="m-foe m-boss" transform="translate(89 46) scale(.625)">${icon('mapFoe').replace(/<\/?svg[^>]*>/g, '')}</g>` : ''}
      <g class="m-quest" transform="translate(${q[0] - 13} ${q[1] - 30})"><path d="M13 1l11 11-11 20L2 12z"/><circle cx="13" cy="12" r="3.500"/></g>
      ${g(104, 108, 22, 'mapPlayer', 'm-you')}
    </svg>`;
  }

  // Questzeichen: überall dieselbe Form (Welt, Karte, Questanzeige)
  const questMark = (cls) => `<svg class="qmark ${cls || ''}" viewBox="0 0 26 34" aria-hidden="true"><path d="M13 1l11 11-11 20L2 12z"/><circle cx="13" cy="12" r="3.500"/></svg>`;

  /* ---------- Blöcke ---------- */
  function slot(s) {
    const label = s.name ? ` title="${esc(s.name)}"` : '';
    let inner = '';
    if (s.ic) inner += icon(s.ic, 'glyph');
    if (s.st === 'cd') inner += `<i class="wipe" style="--p:${s.cd / s.cdMax}" data-live="cdwipe"></i><span class="cd">${num(s.cd, 'cd')}</span>`;
    if (s.st === 'charging') inner += `<i class="wipe" style="--p:${1 - s.p}"></i><span class="cd pct">${num(Math.round(s.p * 100))}<s>%</s></span>`;
    if (s.st === 'locked') inner += `<span class="mark">${icon('lock')}</span>`;
    if (s.st === 'done') inner += `<span class="mark">${icon('check')}</span>`;
    if (s.st === 'next') inner += `<em class="flag">Next</em><i class="pulse"></i>`;
    return `<div class="slot${s.k === 9 ? ' big' : ''}" data-state="${s.st}" data-key="${s.k}"${label}><i class="pl"></i>${inner}<span class="key">${s.k}</span></div>`;
  }

  function abilities(S) {
    const s = S.slots;
    const link = (a) => `<i class="link" data-state="${a}"><i></i></i>`;
    const l1 = s[0].st === 'done' ? 'on' : 'off';
    const l2 = s[1].st === 'done' ? 'on' : 'off';
    const ch = s[3].charges;
    return `<div data-el="abilities" data-charges="${ch}">
      <div class="combo" data-el-part="combo">${slot(s[0])}${link(l1)}${slot(s[1])}${link(l2)}${slot(s[2])}</div>
      <div class="wability">${slot(s[3])}<div class="charges" aria-label="${ch} of 3 charges">${[3, 2, 1].map((i) => `<i class="charge" data-n="${i}"${i <= ch ? ' data-on' : ''}></i>`).join('')}</div></div>
      ${slot(s[4])}
      <div class="free">${slot(s[5])}${slot(s[6])}${slot(s[7])}</div>
      ${slot(s[8])}
    </div>`;
  }

  function build(S) {
    const w = S.weapon;
    const parts = [];
    const add = (name, html, extra) => parts.push(`<div data-el="${name}"${extra || ''}>${html}</div>`);

    // Oben links: eigene Zustände
    add('status', S.status.map((e) => `<div class="fx" data-kind="${e.kind}" title="${esc(e.name)}">${icon(e.kind, 'fxshape')}${icon(e.ic, 'fxglyph')}<span class="fxt">${num(mmss(e.t))}</span></div>`).join(''));

    // Links: Trupp (für später geplant)
    add('squad', S.squad.map((m) => `<div class="mate${m.hp === 0 ? ' down' : ''}${m.you ? ' you' : ''}"><span class="mname">${m.n}</span>${m.hp === 0 ? '<span class="mdown">Down</span>' : bar(m.hp, 'thin')}</div>`).join(''), ' data-phase="later"');

    // Unten links: Chat (für später geplant)
    add('chat', S.chat.map((c) => `<p><span class="ch" data-ch="${c[0]}">${c[0]}</span> <span class="who">${c[1]}</span> ${esc(c[2])}</p>`).join(''), ' data-phase="later"');

    // Unten Mitte: Leben, Ausweichen, Fähigkeiten
    add('health', `<span class="hp">${num(S.hp, 'hp')}</span>${bar(S.hp / S.hpMax, 'hpbar', 'hpbar')}<span class="hpmax">${num(S.hpMax)}</span>`);
    add('dodge', `${icon('dodge', 'dglyph')}<span class="pips">${S.dodge.map((d) => `<i class="pip" style="--v:${d}"${d >= 1 ? ' data-on' : ''}><i></i></i>`).join('')}</span><span class="key">Shift</span>`);
    parts.push(abilities(S));

    // Unten rechts: Waffe mit Seele, Munition, zweiter Satz und Pistole
    add('weapon', `<span class="wname">${w.name}</span>
      <div class="soul" data-tier="${w.tier}">${icon('tier' + w.tier, 'tier')}<span class="tname">${DCH.TIERS[w.tier]}</span>${bar(w.soul / w.next, 'soulbar')}<span class="snum">${num(w.soul, 'soul')}<s class="of">/</s>${num(w.next)}</span></div>`);
    add('ammo', `<span class="mag">${num(String(w.mag).padStart(String(w.magMax).length, ' '), 'mag')}</span><span class="magmax"><s>/</s>${num(w.magMax)}</span><span class="reserve">${icon(w.ic, 'ricon')}<span class="rnum">${num(w.reserve, 'reserve')}</span></span>`);
    add('sets', `<div class="set"><span class="key">${S.second.key}</span>${icon(S.second.ic, 'sicon')}<span class="sname">${S.second.name}</span><span class="samm">${num(S.second.mag)}</span></div>
      <div class="set"><span class="key">${S.pistol.key}</span>${icon(S.pistol.ic, 'sicon')}<span class="sname">${S.pistol.name}</span><span class="samm">${icon('infinity', 'inf')}</span></div>`);
    add('menu', [['character', 'Character', 'C'], ['bag', 'Bag', 'B'], ['log', 'Quest log', 'L'], ['map', 'Map', 'M'], ['wrench', 'Settings', 'Esc']].map((m) => `<span class="mi" title="${m[1]} (${m[2]})">${icon(m[0])}</span>`).join(''));
    add('loot', `<span class="lk">Picked up</span> <span class="lv">${esc(S.loot)}</span>`);

    // Ganz unten: Erfahrung (für später geplant)
    add('xp', `<span class="lvl">Level ${num(S.level)}</span>${bar(S.xp, 'xpbar')}`, ' data-phase="later"');

    // Oben Mitte: Ziel oder Boss
    if (S.target) {
      const t = S.target;
      add('target', `<div class="thead">${icon(t.age, 'age')}<span class="tn">${t.name}</span><span class="rank">${t.rank}</span><span class="tpct">${num(Math.round(t.hp * 100))}<s>%</s></span></div>${bar(t.hp, 'tbar')}`);
    }
    if (S.boss) {
      const b = S.boss, c = b.casts[0];
      add('boss', `<div class="bhead"><span class="bn">${b.name}</span><span class="phase">Phase ${num(b.phase)} of ${num(b.phases)}</span></div>
        <div class="phases">${b.hp.map((v, i) => `<div class="pseg" data-state="${i + 1 === b.phase ? 'now' : i + 1 < b.phase ? 'past' : 'later'}">${bar(v, 'bbar')}</div>`).join('')}</div>`);
      add('cast', `<span class="cshape">${icon(c.ic)}</span><span class="cname" data-live="castname">${c.name}</span><span class="chint" data-live="casthint">${c.hint}</span>${bar(b.castAt, 'castbar', 'cast')}`);
    }

    // Oben rechts: Karte, Gebiet, Questanzeige
    const q = S.quests[0];
    const qa = (q.dir * Math.PI) / 180;
    const qpos = S.map === 'post' ? [104 + Math.sin(qa) * 70, 108 - Math.cos(qa) * 70] : [130, 58];
    add('minimap', `<div class="mframe"><div class="mclip">${mapSvg(S.map, qpos)}</div></div><span class="north">N</span>`);
    add('region', `<span class="area">${S.area}</span><span class="reg">${S.region}</span>`);
    add('quests', S.quests.map((x) => x.active
      ? `<div class="quest active">${questMark()}<span class="qt">${x.t}</span><span class="qd"><svg class="qdir" viewBox="0 0 48 48" style="transform:rotate(${x.dir}deg)" aria-hidden="true"><path d="M24 3l15 38-15-9-15 9z"/></svg>${num(x.dist, 'dist')}<s> m</s></span></div>`
      : `<div class="quest"><i class="qdot"></i><span class="qt">${x.t}</span><span class="qn">${num(x.n)}</span></div>`).join(''));

    // Mitte: Fadenkreuz, Treffer, Richtung von Schaden
    add('crosshair', `<i class="c-t"></i><i class="c-r"></i><i class="c-b"></i><i class="c-l"></i><i class="c-d"></i>`);
    add('hitmarker', `<i></i><i></i><i></i><i></i>`);
    add('hitfrom', `<svg viewBox="0 0 360 360" aria-hidden="true" style="transform:rotate(${S.hitFrom}deg)"><path class="hf" d="M131.200 25.300a162 162 0 0 1 97.600 0l-4.200 13.300a148 148 0 0 0-89.200 0z"/></svg>`);

    // In der Welt: Untertitel, Questziel, Gegnername, Schadenszahlen
    add('subtitle', `<span class="speaker">${S.sub[0]}</span><span class="line">${esc(S.sub[1])}</span>`);
    const m = S.marker;
    add('marker', `${questMark('big')}<span class="md">${num(m.dist, 'dist')}<s> m</s></span>`, ` style="left:${m.x}px;top:${m.y}px" title="${esc(m.label)}"`);
    const t = S.tag;
    add('nametag', `<span class="nt">${t.age ? icon(t.age, 'age') : ''}${t.name}</span>${bar(t.hp, 'ntbar')}`, ` style="left:${t.x}px;top:${t.y}px"`);
    S.dmg.forEach((d, i) => add('damage', `${num(d.v)}`, ` data-i="${i}"${d.crit ? ' data-crit' : ''} style="left:${d.x}px;top:${d.y}px"`));

    return parts.join('\n');
  }

  /* ---------- sanftes Leben: Munition, Abklingzeit, Ansage des Bosses ---------- */
  function live(root, S) {
    const $ = (k) => root.querySelector(`[data-live="${k}"]`);
    const $$ = (k) => root.querySelectorAll(`[data-live="${k}"]`);
    const setNum = (el, n) => { if (el) el.innerHTML = z(n); };
    const st = {
      mag: S.weapon.mag, reserve: S.weapon.reserve, hp: S.hp, cd: S.slots[4].cd * 1000,
      burst: 5, pause: 0, reload: 0, cast: S.boss ? S.boss.castAt : 0, castI: 0, castWait: 0, hurt: 1400,
    };
    const pad = String(S.weapon.magMax).length;
    const shotMs = S.weapon.magMax > 60 ? 95 : 130;
    let shotAcc = 0, last = performance.now(), raf = 0, timer = 0;
    const slot5 = root.querySelector('.slot[data-key="5"]');

    function step(now) {
      const dt = Math.min(200, now - last); last = now;
      // Munition: kurze Feuerstöße, dann nachladen
      if (st.reload > 0) {
        st.reload -= dt;
        if (st.reload <= 0) {
          const take = Math.min(S.weapon.magMax, st.reserve);
          st.reserve = st.reserve - take <= 0 ? S.weapon.reserve : st.reserve - take;
          st.mag = S.weapon.magMax;
          root.removeAttribute('data-reloading');
        }
      } else if (st.pause > 0) st.pause -= dt;
      else {
        shotAcc += dt;
        while (shotAcc >= shotMs) {
          shotAcc -= shotMs; st.mag -= 1; st.burst -= 1;
          if (st.mag <= 0) { st.mag = 0; st.reload = 1600; root.setAttribute('data-reloading', ''); break; }
          if (st.burst <= 0) { st.burst = S.weapon.magMax > 60 ? 14 : 5; st.pause = 1100; break; }
        }
      }
      setNum($('mag'), String(st.mag).padStart(pad, ' '));
      setNum($('reserve'), st.reserve);
      root.toggleAttribute('data-low', st.mag <= S.weapon.magMax * 0.2);

      // Leben: fällt langsam, der Verband holt es zurück
      st.hurt -= dt;
      if (st.hurt <= 0) { st.hurt = 1700; st.hp = Math.max(Math.round(S.hpMax * 0.35), st.hp - 9); }
      st.cd -= dt;
      if (st.cd <= 0) {
        st.cd = S.slots[4].cdMax * 1000;
        st.hp = Math.min(S.hpMax, st.hp + Math.round(S.hpMax * 0.3));
      }
      setNum($('hp'), st.hp);
      $('hpbar').style.setProperty('--v', (st.hp / S.hpMax).toFixed(3));
      setNum($('cd'), Math.ceil(st.cd / 1000));
      $('cdwipe').style.setProperty('--p', (st.cd / (S.slots[4].cdMax * 1000)).toFixed(3));

      // Boss: Ansage läuft ab, kurze Pause, nächste Ansage
      if (S.boss) {
        const c = S.boss.casts[st.castI];
        const el = root.querySelector('[data-el="cast"]');
        if (st.castWait > 0) {
          st.castWait -= dt;
          if (st.castWait <= 0) {
            st.castI = (st.castI + 1) % S.boss.casts.length; st.cast = 0;
            const n = S.boss.casts[st.castI];
            $('castname').textContent = n.name; $('casthint').textContent = n.hint;
            el.querySelector('.cshape').innerHTML = icon(n.ic);
            el.removeAttribute('data-hidden');
          }
        } else {
          st.cast += dt / c.dur;
          if (st.cast >= 1) { st.cast = 1; st.castWait = 1800; el.setAttribute('data-hidden', ''); }
        }
        $('cast').style.setProperty('--v', st.cast.toFixed(3));
      }
    }
    timer = setInterval(() => { raf = requestAnimationFrame(step); }, 100);
    return () => { clearInterval(timer); cancelAnimationFrame(raf); };
  }

  DCH.SZENEN = SZENEN;
  DCH.build = build;
  DCH.live = live;
})();
