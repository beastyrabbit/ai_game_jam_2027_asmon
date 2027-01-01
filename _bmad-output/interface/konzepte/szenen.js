(function () {
  const C = DCH.C, f = C.foe, a = '#fff', b = '#8f8671';
  DCH.SZENEN = {
    dschungel: {
      hpMax: 520, hp: 0.79, mag: 30, ammo: 24, spare: 3, heavy: false, weapon: 'carbine', weaponName: 'Ashlar Carbine', second: 'heavy', soul: 295,
      dodge: [1, 0.4], from: 128, level: 7, xp: 0.62, area: 'Post Relief', body: { hx: 672, hy: 630, ax: 808, ay: 616 },
      status: [{ kind: 'good', ic: 'blessed', t: 42 }, { kind: 'good', ic: 'plated', t: 9 }, { kind: 'bad', ic: 'acid', t: 4 }],
      slots: [{ k: 1, ic: 'grenade', st: 'done' }, { k: 2, ic: 'rush', st: 'next' }, { k: 3, ic: 'followup', st: 'wait' }, { k: 4, ic: 'burst', st: 'ready', ch: 2 }, { k: 5, ic: 'dressing', st: 'cd', cd: 0.4, txt: '8' }, { k: 9, ic: 'benediction', st: 'lock' }],
      enemy: { x: 1322, y: 496, name: 'Old Breaker', hp: 0.68, w: 112, age: 2 }, crit: { x: 1118, y: 432, n: 112 }, pin: { x: 1478, y: 420 },
      quest: { main: 'Hold the south wall', more: ['Find grease 2/3', 'Recover rifles and tags 3/8'] },
      squad: [['Garrity', 0.91], ['Tully', 0.64], ['Calder', 0], ['Dunmore', 0.47], ['Wick', 1]],
      speech: ['Garrity', 'Spare. South wall. Bring Patience.'],
      chat: [['Quillon', 'south wall needs a gun'], ['Hollowpoint', 'Shepherd run, need one'], ['Brassknee', 'reloading, cover me'], ['Mother Gasket', 'grease for trade, gate']],
      mapArt: `<path d="M1700 210l70-60 60-30 90 40v60z" fill="#15140f"/><path d="M1754 74h22v12h-10v28h-12zM1796 62h40v12h-40zM1828 120h34v12h-22v26h-12z" fill="${b}"/><path d="M1796 190c-6-30-4-60 20-86s40-30 60-52" fill="none" stroke="${b}" stroke-width="4" stroke-dasharray="7 6"/>`,
      marks: [['mapFoe', 20, -24, 15, f], ['mapFoe', 34, -34, 15, f], ['mapFoe', 30, -8, 15, f], ['mapFoe', 8, -38, 15, f], ['mapAlly', -18, 14, 12, a], ['mapAlly', 48, 12, 12, a], ['diamond', 52, -44, 24, C.gold]],
    },
    nest: {
      hpMax: 560, hp: 0.6, mag: 120, ammo: 87, spare: 2, heavy: true, weapon: 'heavy', weaponName: 'Patience', second: 'carbine', soul: 148,
      dodge: [1, 1], from: 318, level: 9, xp: 0.3, area: 'Under Relief', body: { hx: 790, hy: 530, ax: 1000, ay: 640 },
      status: [{ kind: 'good', ic: 'blessed', t: 18 }, { kind: 'good', ic: 'plated', t: 31 }, { kind: 'bad', ic: 'acid', t: 6 }],
      slots: [{ k: 1, ic: 'stomp', st: 'done' }, { k: 2, ic: 'oil', st: 'done' }, { k: 3, ic: 'fireroll', st: 'next' }, { k: 4, ic: 'shockwave', st: 'ready', ch: 3 }, { k: 5, ic: 'dressing', st: 'cd', cd: 0.7, txt: '14' }, { k: 9, ic: 'benediction', st: 'cd', cd: 0.38, txt: '' }],
      enemy: { x: 1206, y: 650, name: 'Hatchling', hp: 0.4, w: 92 }, crit: { x: 1104, y: 404, n: 164 },
      boss: { name: 'Brood Mother', hp: 0.58 },
      quest: { main: 'Kill the Brood Mother', sub: 'Egg heaps 5/8', more: [] },
      squad: [['Garrity', 0.91], ['Tully', 0.64], ['Calder', 0.86], ['Dunmore', 0.47], ['Wick', 1]],
      speech: ['Garrity', 'It’s on the ceiling. The ceiling is it.'],
      chat: [['Hollowpoint', 'left eggs are moving'], ['Quillon', 'on them'], ['Brassknee', 'claw comes down the middle'], ['Mother Gasket', 'dressing is up in ten']],
      mapArt: `<circle cx="1798" cy="110" r="66" fill="#38342c"/><path d="M1756 70h20v11h-20zM1820 70h20v11h-20zM1744 108h11v22h-11zM1842 108h11v22h-11z" fill="${b}"/>`,
      marks: [['mapFoe', 0, -40, 26, f], ['mapFoe', -12, 20, 14, f], ['mapFoe', 14, 18, 14, f], ['mapAlly', -24, 36, 12, a], ['mapAlly', -8, 44, 12, a], ['mapAlly', 14, 46, 12, a]],
    },
  };
})();
