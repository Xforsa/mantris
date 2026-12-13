// a click on a screen shows it big; arrows flip through the screens of the page, Escape or a click closes
(function () {
  var imgs = [].slice.call(document.querySelectorAll('img.screen, .shots img, img.wide'));
  if (!imgs.length) return;
  var lb = document.createElement('div'); lb.id = 'lb';
  var big = document.createElement('img'); lb.appendChild(big); document.body.appendChild(lb);
  var at = 0;
  function show(i) { at = (i + imgs.length) % imgs.length; big.src = imgs[at].src; big.alt = imgs[at].alt; lb.className = 'on'; }
  imgs.forEach(function (im, i) { im.addEventListener('click', function () { show(i); }); });
  lb.addEventListener('click', function () { lb.className = ''; });
  document.addEventListener('keydown', function (e) {
    if (lb.className !== 'on') return;
    if (e.key === 'Escape') lb.className = '';
    else if (e.key === 'ArrowRight') show(at + 1);
    else if (e.key === 'ArrowLeft') show(at - 1);
  });
})();

// the demo player: one audio element, a list, a waveform to click, arrows and space while it has the focus
(function () {
  var box = document.getElementById('player');
  if (!box) return;
  var items = [].slice.call(box.querySelectorAll('li'));
  var au = new Audio(); au.preload = 'none';
  var cv = box.querySelector('canvas'), ctx = cv.getContext('2d');
  var pp = box.querySelector('.pp'), tl = box.querySelector('.t0'), tr = box.querySelector('.t1');
  var peaks = {}, at = 0, base = box.getAttribute('data-media') || 'media/';
  function fmt(s) { s = Math.max(0, Math.floor(s || 0)); return Math.floor(s / 60) + ':' + ('0' + s % 60).slice(-2); }
  function draw() {
    var w = cv.clientWidth, h = cv.clientHeight, r = window.devicePixelRatio || 1;
    if (cv.width !== Math.round(w * r)) { cv.width = Math.round(w * r); cv.height = Math.round(h * r); }
    ctx.setTransform(r, 0, 0, r, 0, 0); ctx.clearRect(0, 0, w, h);
    var p = peaks[items[at].getAttribute('data-id')], d = au.duration || (p ? p.d : 0), f = d ? au.currentTime / d : 0;
    var s = p ? p.p : '', n = s.length || 1, bw = w / n;
    for (var i = 0; i < n; i++) {
      var v = s ? (s.charCodeAt(i) - 48) / 60 : 0.05, bh = Math.max(2, v * (h - 6));
      ctx.fillStyle = i / n < f ? '#ff2e88' : '#4a4058';
      ctx.fillRect(i * bw, (h - bh) / 2, Math.max(1, bw - 1), bh);
    }
    tl.textContent = fmt(au.currentTime); tr.textContent = fmt(d);
  }
  function pick(i, play) {
    at = (i + items.length) % items.length;
    items.forEach(function (li, k) { li.className = k === at ? 'on' : ''; });
    var li = items[at];
    box.querySelector('.info b').textContent = li.querySelector('.t').textContent;
    box.querySelector('.info i').textContent = li.getAttribute('data-meta');
    box.querySelector('.desc').textContent = li.getAttribute('data-desc');
    au.src = base + li.getAttribute('data-id') + '.m4a';
    if (play) au.play();
    draw();
  }
  items.forEach(function (li, k) {
    var p = li.getAttribute('data-id'); li.querySelector('.d').textContent = '';
    li.addEventListener('click', function () { if (k === at && !au.paused) au.pause(); else if (k === at && au.src) au.play(); else pick(k, true); });
  });
  pp.addEventListener('click', function () { if (au.paused) au.play(); else au.pause(); });
  box.querySelector('.prev').addEventListener('click', function () { if (au.currentTime > 3) au.currentTime = 0; else pick(at - 1, !au.paused); });
  box.querySelector('.next').addEventListener('click', function () { pick(at + 1, !au.paused); });
  box.querySelector('.wave').addEventListener('click', function (e) {
    var r = cv.getBoundingClientRect(), d = au.duration || (peaks[items[at].getAttribute('data-id')] || {}).d;
    if (!d) return;
    var f = (e.clientX - r.left) / r.width;
    if (au.readyState < 1) { au.addEventListener('loadedmetadata', function o() { au.removeEventListener('loadedmetadata', o); au.currentTime = f * au.duration; }); au.play(); }
    else { au.currentTime = f * d; if (au.paused) au.play(); }
  });
  au.addEventListener('play', function () { pp.innerHTML = '&#10074;&#10074;'; });
  au.addEventListener('pause', function () { pp.innerHTML = '&#9654;'; });
  au.addEventListener('ended', function () { pick(at + 1, true); });
  au.addEventListener('timeupdate', draw);
  au.addEventListener('loadedmetadata', draw);
  window.addEventListener('resize', draw);
  box.addEventListener('keydown', function (e) {
    if (e.key === 'ArrowRight') { au.currentTime = Math.min((au.duration || 0) - 0.1, au.currentTime + 10); e.preventDefault(); }
    else if (e.key === 'ArrowLeft') { au.currentTime = Math.max(0, au.currentTime - 10); e.preventDefault(); }
    else if (e.key === 'ArrowDown') { pick(at + 1, !au.paused); e.preventDefault(); }
    else if (e.key === 'ArrowUp') { pick(at - 1, !au.paused); e.preventDefault(); }
  });
  fetch(base + 'peaks.json').then(function (r) { return r.json(); }).then(function (j) {
    peaks = j;
    items.forEach(function (li) { var p = j[li.getAttribute('data-id')]; if (p) li.querySelector('.d').textContent = fmt(p.d); });
    draw();
  }).catch(function () {});
  pick(0, false);
})();
