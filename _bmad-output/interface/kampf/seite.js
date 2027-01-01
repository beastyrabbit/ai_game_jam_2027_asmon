/* Vorschau: Richtung und Szene umschalten, Bühne auf die Breite des Rahmens skalieren. */
(function () {
  const DCH = window.DCH;
  const root = document.querySelector('.dch');
  const frame = root.querySelector('.dch-rahmen');
  const stage = root.querySelector('.stage');
  const form = root.querySelector('.dch-wahl');
  const still = matchMedia('(prefers-reduced-motion: reduce)');
  const q = new URLSearchParams(location.search);
  let stop = null;

  function show() {
    const style = form.elements.richtung.value, scene = form.elements.szene.value;
    if (stop) stop();
    stage.dataset.style = style;
    stage.dataset.scene = scene;
    stage.dataset.later = form.elements.spaeter.checked ? 'on' : 'off';
    stage.removeAttribute('data-low'); stage.removeAttribute('data-reloading');
    stage.innerHTML = DCH.build(DCH.SZENEN[scene]);
    const frozen = still.matches || q.has('still');
    stage.toggleAttribute('data-still', frozen);
    stop = frozen ? null : DCH.live(stage, DCH.SZENEN[scene]);
  }
  function fit() { frame.style.setProperty('--dch-s', String(frame.clientWidth / 1920)); }

  if (q.get('richtung')) form.elements.richtung.value = q.get('richtung');
  if (q.get('szene')) form.elements.szene.value = q.get('szene');
  form.addEventListener('change', show);
  form.addEventListener('submit', (e) => e.preventDefault());
  still.addEventListener('change', show);
  new ResizeObserver(fit).observe(frame);
  fit(); show();
})();
