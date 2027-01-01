/* Quests und Karte für den Entwurf. Texte aus story/hauptquests.md und story/nebenquests.md, Orte aus karte/.
   Titel von H1 und H2 und die Lautsprecher aus den Spieldaten auf jam/quests. "Somebody Lives Here" und die Punkte der Nebenquests sind Vorschläge. Koordinaten: Meter ab Glasspindel, Ost und Süd positiv. */
window.QUESTS = (function () {
  // schritte: gleichzeitig offen, wenn sie dieselbe Runde haben. ziel: Punkt, kreis: Suchgebiet mit Radius
  const Q = [
    { id: 'H2b', haupt: 1, n: 'Somebody Lives Here', von: 'Foreman Garrity', kopf: 'garrity', bild: 'halle', wo: 'Post Relief', worte: 'Gun, clock, speakers. None of it works. Pick one.', frei: 'In any order', lohn: 'Each repair changes the outpost',
      schritte: [{ r: 0, t: 'Repair the east gun', ziel: [61, -7], e: 'outside' }, { r: 0, t: 'Restart the clock', ziel: [42, -12], e: 'outside' }, { r: 0, t: 'Fix the speakers', von: 3, hat: 1, ziele: [[-46, -87, 'outside'], [-7, 65, 'outside'], [14, 14, 'hall']] }, { r: 1, t: 'Report to Garrity', ziel: [-4, -4], e: 'hall' }], ende: 'It looks like somebody lives here. Get some rest.' },
    { id: 'N2', n: 'One Short', von: 'Tully', kopf: 'tully', funk: 1, bild: 'mauer', wo: 'Post Relief', worte: 'We’re one short on the south wall. Name’s Ennis. His rifle’s here, so that’s something.', lohn: 'Ammunition',
      schritte: [{ r: 0, t: 'Find Ennis', kreis: [-22, 52, 26], e: 'outside' }, { r: 1, t: 'Report Ennis at the field radio', oder: 'or walk away', ziel: [-2, 50], e: 'outside' }], ende: 'Copy.' },
    { id: 'N16', n: 'Hold That Pose', von: 'Picture Officer Lyle', bild: 'deck', wo: 'Soft Landing', worte: 'I need a hero for the poster, and everyone else is busy. Kill ten of them in front of my camera. Chin up.', lohn: 'A poster of your rifle',
      schritte: [{ r: 0, t: 'Fight in view of the camera', von: 10, hat: 4, ziel: [-30, -165], e: 'outside' }, { r: 1, t: 'Return to Lyle', ziel: [-44, -140], e: 'outside' }], ende: 'Marvellous. I’ll fix the face.' },
    { id: 'N4', n: 'Tags', von: 'Tender Ovid', bild: 'ruine', wo: 'Post Relief', worte: 'Eight of ours are lying out there. Bring me the rifles. Bring the tags too, if they’re loose.', lohn: 'Soul for one weapon',
      schritte: [{ r: 0, t: 'Recover rifles and tags', von: 8, hat: 5, kreis: [-66, -60, 34], e: 'outside' }, { r: 1, t: 'Return to Tender Ovid', ziel: [8, 12], e: 'hall' }], ende: 'Welcome home. You did so well, all eight of you.' },
    { id: 'N6', n: 'Warm Food', von: 'Finch, the cook', bild: 'ruine', wo: 'Post Relief', worte: 'I’ve a pot and no meat. Bring me six good cuts off the runners. Not the green ones.', lohn: 'A warm meal',
      schritte: [{ r: 0, t: 'Collect runner meat', von: 6, hat: 0, kreis: [-20, -112, 40], e: 'outside' }, { r: 1, t: 'Return to Finch', ziel: [14, 4], e: 'hall' }], ende: 'That’ll do for forty. Sit down, sit down.' },
    { id: 'N17', n: 'Top of the Board', von: 'Dunmore', kopf: 'dunmore', bild: 'halle', wo: 'Post Relief', worte: 'Thirty targets, sixty seconds! Beat my score and I’ll carry your pack! I won’t, but try!', immer: 1, lohn: 'Bragging rights',
      schritte: [{ r: 0, t: 'Beat Dunmore’s score', ziel: [-70, 8], e: 'outside' }], ende: 'Ha! Again!' },
    { id: 'H1', haupt: 1, fertig: 1, n: 'Impact', von: 'Foreman Garrity', kopf: 'garrity', bild: 'deck', wo: 'Soft Landing', worte: 'Sign first. Then the killing.', schritte: [{ t: 'Take a rifle' }, { t: 'Find the squad' }, { t: 'Raise the sign' }], ende: 'And Spare. Six. Good.' },
    { id: 'H2', haupt: 1, fertig: 1, n: 'Lower Level', von: 'Foreman Garrity', kopf: 'garrity', bild: 'ruine', wo: 'Post Relief', worte: 'Spare. Lower level. If it crawls, stop it crawling.', schritte: [{ t: 'Clear the lower level' }, { t: 'Kill the Porter' }, { t: 'Open the last door' }], ende: 'Five of us hold this floor now.' },
  ];
  const neu = () => structuredClone(Q).map((q) => { q.runde = 0; q.verfolgt = ['H2b', 'N2', 'N16'].includes(q.id); return q; });
  // Gebiete der Demo. Umrisse grob nach karte/the-lenience.svg, nur für noch unbekannte Gebiete gezeichnet
  const GEBIET = [
    { n: 'Soft Landing', p: [-38, -212], bekannt: 1 }, { n: 'Post Relief', p: [0, 0], bekannt: 1 },
    { n: 'Gratitude Road', p: [-410, -420], um: [[-80, -215], [-190, -150], [-420, -130], [-640, -200], [-660, -470], [-540, -640], [-250, -690], [-170, -560], [-150, -330]] },
    { n: 'Mount Courtesy', p: [370, -90], um: [[130, -170], [240, -330], [430, -370], [610, -250], [640, -20], [570, 170], [390, 210], [210, 130], [120, 0]] },
    { n: 'The Restful Mire', p: [-70, 350], um: [[-140, 90], [60, 92], [250, 190], [330, 400], [230, 570], [-60, 610], [-360, 560], [-600, 440], [-610, 250], [-400, 140]] },
    { n: 'Under Relief', p: [-36, 18], ebene: 'nest' },
  ];
  const REGION = [['Plenty', -4700, 1350], ['Deep Kindness', -4650, 5450], ['Safe Arrival', 2650, 3900], ['The Glass Wood', 700, 6500], ['Forbearance', -1100, 3000]];
  // Übergänge zwischen den Ebenen: liegt ein Ziel anderswo, zeigt die Karte zuerst den nächsten davon
  const TUER = { 'hall>outside': [[-38, -62], [22, 0], [0, 22]], 'outside>hall': [[-38, -62], [22, 0], [0, 22]], 'nest>hall': [[-46, 0], [8, 18]], 'hall>nest': [[-46, 0]], 'nest>outside': [[-46, 0], [8, 18]], 'outside>nest': [[-38, -62], [0, 22]] };
  const ORT = { draussen: { p: [-38, -128], w: -90, e: 'outside', n: 'Soft Landing' }, halle: { p: [-2, 15], w: -90, e: 'hall', n: 'Post Relief' }, nest: { p: [-46, 20], w: 0, e: 'nest', n: 'Under Relief' } };
  return { neu, GEBIET, REGION, TUER, ORT };
})();
