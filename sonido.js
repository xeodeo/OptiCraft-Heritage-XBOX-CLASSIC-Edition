// Música de fondo (C418, bajita) y clic de menú en botones.
// Los navegadores no dejan sonar una página al abrirla: la música arranca con el
// primer clic/tecla del visitante. El botón ♪ la silencia y se recuerda.
(function () {
  var TRACKS = ['audio/cancion1.ogg', 'audio/cancion2.ogg', 'audio/cancion3.ogg', 'audio/cancion4.ogg'];
  var MUSIC_VOL = 0.35, CLICK_VOL = 0.35;
  var KEY = 'oc-musica';
  var off = false;
  try { off = localStorage.getItem(KEY) === 'off'; } catch (e) {}

  var music = new Audio();
  music.preload = 'none';
  music.volume = MUSIC_VOL;
  var idx = Math.floor(Math.random() * TRACKS.length);
  music.addEventListener('ended', function () {
    // Siguiente al azar, sin repetir la que acaba de sonar.
    var next = Math.floor(Math.random() * (TRACKS.length - 1));
    idx = next >= idx ? next + 1 : next;
    music.src = TRACKS[idx];
    music.play().catch(function () {});
  });

  var started = false;
  function startMusic() {
    if (off) return;
    if (!started) { music.src = TRACKS[idx]; started = true; }
    music.play().catch(function () {});
  }

  // Clic: varias copias para que no se corte al pulsar rápido.
  var clicks = [];
  for (var i = 0; i < 3; i++) { var c = new Audio('audio/click.ogg'); c.volume = CLICK_VOL; c.preload = 'auto'; clicks.push(c); }
  var ci = 0;
  function click() { var c = clicks[ci++ % clicks.length]; try { c.currentTime = 0; } catch (e) {} c.play().catch(function () {}); }

  // Botón flotante
  var b = document.createElement('button');
  b.type = 'button';
  b.id = 'oc-musica';
  b.setAttribute('aria-label', 'Música');
  b.style.cssText = 'position:fixed;right:14px;bottom:14px;z-index:9999;width:44px;height:44px;cursor:pointer;' +
    'font:20px Minecraft,Segoe UI,sans-serif;color:#fff;text-shadow:2px 2px 0 #3f3f3f;background:#6f6f6f;border:2px solid #000;' +
    'box-shadow:inset 2px 2px 0 #aaa,inset -2px -2px 0 #444;image-rendering:pixelated';
  function paint() { b.textContent = off ? '♪̸' : '♪'; b.title = off ? 'Activar música' : 'Silenciar música'; b.style.opacity = off ? '0.6' : '1'; }
  paint();
  b.addEventListener('click', function (e) {
    e.stopPropagation();
    off = !off;
    try { localStorage.setItem(KEY, off ? 'off' : 'on'); } catch (err) {}
    if (off) music.pause(); else startMusic();
    paint();
    click();
  });
  document.addEventListener('DOMContentLoaded', function () { document.body.appendChild(b); });
  if (document.body) document.body.appendChild(b);

  // Primer gesto del visitante: arranca la música. Clic en botones/enlaces: sonido.
  function firstGesture() {
    startMusic();
    removeEventListener('pointerdown', firstGesture, true);
    removeEventListener('keydown', firstGesture, true);
  }
  addEventListener('pointerdown', firstGesture, true);
  addEventListener('keydown', firstGesture, true);
  document.addEventListener('click', function (e) {
    var t = e.target && e.target.closest && e.target.closest('a,button,.btn,.pg,.wf-go');
    if (t && t !== b) click();
  }, true);

  // Pestaña oculta: pausa; al volver, sigue.
  document.addEventListener('visibilitychange', function () {
    if (document.hidden) music.pause(); else if (started && !off) music.play().catch(function () {});
  });
})();
