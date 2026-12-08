// Page logic: photo crop, dithering in a worker, BLE actions.
(function () {
  'use strict';
  var W = SF6.WIDTH, H = SF6.HEIGHT, MAX_SRC = 2400;
  var $ = function (id) { return document.getElementById(id); };
  var tela = $('tela'), ctx = tela.getContext('2d');
  var work = document.createElement('canvas');
  work.width = W; work.height = H;
  var wctx = work.getContext('2d', { willReadFrequently: true });

  var st = {
    img: null, iw: 0, ih: 0, name: 'foto',
    rot: 0, fit: false, zoom: 1, ox: 0, oy: 0,
    view: 'orig', dragging: false,
    file: null, preview: null, job: null, timer: 0
  };

  // ---------- log and messages ----------
  function log(msg) {
    var t = new Date().toLocaleTimeString('it-IT');
    $('log').textContent = t + '  ' + msg + '\n' + $('log').textContent;
    console.log('[segnafoto] ' + msg);
  }
  function bar(frac, text) {
    $('barra').hidden = false;
    $('barra-v').style.width = Math.round(Math.max(0, Math.min(1, frac)) * 100) + '%';
    $('barra-t').textContent = text;
  }

  // ---------- crop geometry ----------
  function rotated() { return st.rot & 1 ? [st.ih, st.iw] : [st.iw, st.ih]; }
  function scale() {
    var d = rotated();
    var base = st.fit ? Math.min(W / d[0], H / d[1]) : Math.max(W / d[0], H / d[1]);
    return base * st.zoom;
  }
  function clamp() {
    var d = rotated(), s = scale();
    var hx = (d[0] * s - W) / 2, hy = (d[1] * s - H) / 2;
    st.ox = hx <= 0 ? 0 : Math.max(-hx, Math.min(hx, st.ox));
    st.oy = hy <= 0 ? 0 : Math.max(-hy, Math.min(hy, st.oy));
  }
  function drawSource(c) {
    var s = scale();
    c.save();
    c.fillStyle = '#fff';
    c.fillRect(0, 0, W, H);
    c.imageSmoothingEnabled = true;
    c.imageSmoothingQuality = 'high';
    c.translate(W / 2 + st.ox, H / 2 + st.oy);
    c.rotate(st.rot * Math.PI / 2);
    c.drawImage(st.img, -st.iw * s / 2, -st.ih * s / 2, st.iw * s, st.ih * s);
    c.restore();
  }
  function render() {
    if (!st.img) return;
    if (st.view === 'dither' && st.preview && !st.dragging) ctx.putImageData(st.preview, 0, 0);
    else drawSource(ctx);
  }

  // ---------- dithering (worker) ----------
  var worker = new Worker('worker.js');
  var jobs = {}, jobId = 0;
  worker.onmessage = function (e) {
    var j = jobs[e.data.id];
    delete jobs[e.data.id];
    if (j) j.resolve(e.data);
  };
  worker.onerror = function (e) {
    log('errore nel worker: ' + e.message);
    var err = new Error('conversione non riuscita');
    Object.keys(jobs).forEach(function (k) { jobs[k].reject(err); });
    jobs = {};
    st.job = null;
  };

  function options() {
    return {
      saturation: parseFloat($('sat').value),
      contrast: parseFloat($('con').value),
      serpentine: $('serp').checked,
      locked: $('blocca').checked
    };
  }
  function ditherNow() {
    drawSource(wctx);
    var rgba = wctx.getImageData(0, 0, W, H).data.buffer;
    var id = ++jobId;
    var job = new Promise(function (resolve, reject) { jobs[id] = { resolve: resolve, reject: reject }; });
    worker.postMessage({ id: id, rgba: rgba, opts: options() }, [rgba]);
    st.job = job.then(function (r) {
      if (id !== jobId) return null;              // photo changed meanwhile: result is stale
      st.file = r.file;
      st.preview = new ImageData(r.preview, W, H);
      st.job = null;
      render();
      return r.file;
    });
    return st.job;
  }
  function changed() {
    st.file = null;
    st.preview = null;
    st.job = null;
    jobId++;                                     // invalidates jobs still running
    clearTimeout(st.timer);
    if (st.view === 'dither') st.timer = setTimeout(ditherNow, 250);
    render();
    updateButtons();
  }
  async function ensureFile() {
    while (!st.file) await (st.job || ditherNow());
    return st.file;
  }

  // ---------- photo loading ----------
  async function loadFile(f) {
    if (!f) return;
    var src;
    try {
      src = await createImageBitmap(f, { imageOrientation: 'from-image' });
    } catch (e) {
      src = await new Promise(function (ok, ko) {
        var im = new Image();
        im.onload = function () { ok(im); };
        im.onerror = function () { ko(new Error('formato immagine non supportato')); };
        im.src = URL.createObjectURL(f);
      });
    }
    var w = src.width, h = src.height, k = Math.min(1, MAX_SRC / Math.max(w, h));
    if (k < 1) {   // shrink big camera photos once, so dragging stays smooth
      var c = document.createElement('canvas');
      c.width = Math.round(w * k); c.height = Math.round(h * k);
      var cc = c.getContext('2d');
      cc.imageSmoothingQuality = 'high';
      cc.drawImage(src, 0, 0, c.width, c.height);
      src = c;
    }
    st.img = src; st.iw = src.width; st.ih = src.height;
    st.name = (f.name || 'foto').replace(/\.[^.]+$/, '').replace(/[^A-Za-z0-9_-]+/g, '_').replace(/^_+|_+$/g, '') || 'foto';
    st.rot = 0; st.zoom = 1; st.ox = 0; st.oy = 0;
    $('zoom').value = 1;
    $('vuoto').hidden = true;
    $('strumenti').hidden = false;
    log('foto caricata: ' + st.iw + '×' + st.ih);
    changed();
  }
  ['scegli', 'scatta'].forEach(function (id) {
    $(id).addEventListener('change', function (e) {
      loadFile(e.target.files[0]).catch(function (err) { log(err.message); bar(0, err.message); });
      e.target.value = '';
    });
  });

  // ---------- crop gestures ----------
  var pts = new Map();
  function toCanvas(dx) { return dx * W / tela.clientWidth; }
  tela.addEventListener('pointerdown', function (e) {
    if (!st.img) return;
    tela.setPointerCapture(e.pointerId);
    pts.set(e.pointerId, { x: e.clientX, y: e.clientY });
    st.dragging = true;
  });
  tela.addEventListener('pointermove', function (e) {
    var p = pts.get(e.pointerId);
    if (!p) return;
    if (pts.size === 1) {
      st.ox += toCanvas(e.clientX - p.x);
      st.oy += toCanvas(e.clientY - p.y);
    } else if (pts.size === 2) {
      var other = Array.from(pts.entries()).find(function (kv) { return kv[0] !== e.pointerId; })[1];
      var before = Math.hypot(p.x - other.x, p.y - other.y);
      var after = Math.hypot(e.clientX - other.x, e.clientY - other.y);
      if (before > 0) setZoom(st.zoom * after / before, true);
    }
    p.x = e.clientX; p.y = e.clientY;
    clamp();
    drawSource(ctx);
  });
  function endDrag(e) {
    pts.delete(e.pointerId);
    if (pts.size === 0 && st.dragging) { st.dragging = false; changed(); }
  }
  tela.addEventListener('pointerup', endDrag);
  tela.addEventListener('pointercancel', endDrag);
  tela.addEventListener('wheel', function (e) {
    if (!st.img) return;
    e.preventDefault();
    setZoom(st.zoom * Math.exp(-e.deltaY * 0.0015));
  }, { passive: false });

  function setZoom(z, live) {
    st.zoom = Math.max(1, Math.min(5, z));
    $('zoom').value = st.zoom;
    clamp();
    if (live) drawSource(ctx); else changed();
  }
  $('zoom').addEventListener('input', function (e) { st.dragging = true; setZoom(parseFloat(e.target.value), true); });
  $('zoom').addEventListener('change', function () { st.dragging = false; changed(); });

  $('ruota').addEventListener('click', function () { st.rot = (st.rot + 1) & 3; st.ox = st.oy = 0; clamp(); changed(); });
  $('modo').addEventListener('click', function () {
    st.fit = !st.fit;
    $('modo').textContent = st.fit ? 'Riempi' : 'Adatta';
    st.zoom = 1; $('zoom').value = 1; st.ox = st.oy = 0;
    changed();
  });
  $('vista').addEventListener('click', function () {
    st.view = st.view === 'dither' ? 'orig' : 'dither';
    $('vista').setAttribute('aria-pressed', st.view === 'dither');
    if (st.view === 'dither' && !st.file) ditherNow(); else render();
  });
  [['sat', 'sat-v'], ['con', 'con-v']].forEach(function (p) {
    $(p[0]).addEventListener('input', function (e) { $(p[1]).textContent = parseFloat(e.target.value).toFixed(2); });
    $(p[0]).addEventListener('change', changed);
  });
  ['serp', 'blocca'].forEach(function (id) { $(id).addEventListener('change', changed); });

  // ---------- download ----------
  $('scarica').addEventListener('click', async function () {
    var file = await ensureFile();
    var a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([file], { type: 'application/octet-stream' }));
    a.download = st.name + '.sf6';
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(function () { URL.revokeObjectURL(a.href); }, 5000);
    log('scaricato ' + a.download + ' (' + file.length + ' byte): copialo in FOTO/ sulla chiavetta');
  });

  // ---------- Bluetooth ----------
  var ble = new SegnafotoBLE(log);
  var busy = false;

  function updateButtons() {
    var on = ble.connected();
    $('connetti').hidden = on;
    $('invia').hidden = !on;
    $('invia').disabled = !st.img || busy;
    $('scarica').disabled = !st.img || busy;
    $('aggiorna').disabled = !on || busy;
    $('foto-succ').disabled = !on || busy;
    $('album-succ').disabled = !on || busy;
    $('salva-libro').disabled = !on || busy;
    $('stato').disabled = !on;
    $('stato').classList.toggle('on', on);
    $('stato').textContent = on ? ble.device.name : 'non connesso';
    $('stato').setAttribute('aria-label', on ? 'Connesso a ' + ble.device.name + ', tocca per disconnettere' : 'non connesso');
  }
  ble.onDisconnect = function () { busy = false; updateButtons(); };

  // ---------- reading: stats, progress, goal, history ----------
  var rd = Lettura.load();
  var lastStats = null;

  function renderReading() {
    var goal = rd.goalMin;
    $('obiettivo').value = goal;
    if (lastStats) {
      $('st-oggi').textContent = lastStats.todayMin + ' / ' + goal + ' min';
      $('st-obiettivo').style.width = Math.min(100, Math.round(lastStats.todayMin * 100 / goal)) + '%';
      $('st-libro').textContent = Lettura.duration(lastStats.bookMin);
      $('st-streak').textContent = lastStats.streak;
      $('st-batt').textContent = lastStats.battery + ' %';
    }
    var c = rd.current;
    $('progresso').hidden = !c;
    $('fine-libro').hidden = !c;
    if (c) {
      var perc = Lettura.percent(c.page, c.total);
      $('pr-titolo').textContent = c.title || 'Libro senza titolo';
      $('pr-perc').textContent = perc + ' %';
      $('pr-barra').style.width = perc + '%';
      var parts = ['Pagina ' + c.page + ' di ' + c.total];
      var p = Lettura.pace(c.page, c.startPage, c.bookMin, c.startMin);
      if (p) {
        var est = Lettura.estimate(c.total, c.page, p, goal);
        parts.push(Math.round(p) + ' pagine/ora');
        if (est.minutesLeft != null) {
          parts.push('mancano circa ' + Lettura.duration(est.minutesLeft) +
                     ' (≈ ' + est.daysAtGoal + (est.daysAtGoal === 1 ? ' giorno' : ' giorni') + ' a ' + goal + ' min al giorno)');
        }
      } else {
        parts.push('il ritmo e il tempo per finire compaiono dopo ' + Lettura.MIN_MINUTES_FOR_PACE +
                   ' minuti di lettura, quando aggiorni la pagina');
      }
      $('pr-testo').textContent = parts.join(' · ');
    }
    var list = $('storico');
    list.textContent = '';
    rd.finished.slice().reverse().forEach(function (b) {
      var li = document.createElement('li');
      li.textContent = (b.title || 'Senza titolo') + (b.author ? ' — ' + b.author : '');
      var meta = document.createElement('span');
      meta.textContent = [b.shelf === 'read' ? 'finito il ' + b.dateRead : 'abbandonato il ' + b.dateRead,
                          b.pages ? b.pages + ' pagine' : '', b.minutes ? Lettura.duration(b.minutes) + ' di lettura' : '',
                          b.rating ? '★★★★★'.slice(0, b.rating) : ''].filter(Boolean).join(' · ');
      li.appendChild(meta);
      list.appendChild(li);
    });
    $('storico-titolo').textContent = 'Libri letti (' + rd.finished.length + ')';
    $('esporta').disabled = !rd.finished.length;
  }

  // Keeps the local record of the current book in step with the bookmark (title, pages, minutes).
  function syncCurrent(book, author) {
    if (!book || !(book.totalPages > 0)) return;
    var mins = lastStats ? lastStats.bookMin : 0, c = rd.current;
    if (!c || c.title !== book.title) {
      c = rd.current = { title: book.title, author: author || '', startPage: book.currentPage, startMin: mins,
                         startDate: Lettura.isoDate() };
    }
    if (author !== undefined) c.author = author;
    c.total = book.totalPages;
    c.page = book.currentPage;
    c.bookMin = mins;
    if (mins < c.startMin) { c.startMin = mins; c.startPage = c.page; }   // counter reset on the bookmark
    Lettura.save(rd);
    renderReading();
  }

  async function refreshStats() {
    try { lastStats = await ble.getStats(); renderReading(); } catch (e) { log('statistiche: ' + e.message); }
  }

  async function loadBook() {
    try {
      var b = await ble.getBook();
      if (b.totalPages > 0) {
        $('titolo').value = b.title;
        $('pag-tot').value = b.totalPages;
        $('pag-att').value = b.currentPage;
        syncCurrent(b);
        $('autore').value = rd.current ? rd.current.author : '';
      } else if (rd.current) {   // bookmark has no book (e.g. after a reset): offer the local one again
        $('titolo').value = rd.current.title;
        $('autore').value = rd.current.author;
        $('pag-tot').value = rd.current.total;
        $('pag-att').value = rd.current.page;
        log('il segnalibro non ha un libro impostato: tocca "Salva sul segnalibro" per rimandarlo');
      }
    } catch (e) { log('libro non letto: ' + e.message); }
  }

  function finishBook(shelf) {
    var c = rd.current;
    if (!c) return;
    var what = shelf === 'read' ? 'finito' : 'abbandonato';
    if (!window.confirm('Segnare “' + (c.title || 'libro senza titolo') + '” come ' + what + '?')) return;
    rd.finished.push({ title: c.title, author: c.author, pages: c.total, rating: parseInt($('voto').value, 10) || 0,
                       dateRead: Lettura.isoDate(), dateAdded: c.startDate, minutes: c.bookMin, shelf: shelf });
    rd.current = null;
    Lettura.save(rd);
    ['titolo', 'autore', 'pag-tot', 'pag-att'].forEach(function (id) { $(id).value = ''; });
    $('voto').value = '0';
    renderReading();
    log('libro ' + what + ': ' + c.title + '. Imposta il prossimo libro e salvalo sul segnalibro.');
  }
  $('finito').addEventListener('click', function () { finishBook('read'); });
  $('abbandonato').addEventListener('click', function () { finishBook('did-not-finish'); });

  $('obiettivo').addEventListener('change', function (e) {
    var v = parseInt(e.target.value, 10);
    if (v > 0) { rd.goalMin = v; Lettura.save(rd); }
    renderReading();
  });

  $('esporta').addEventListener('click', function () {
    var a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([Lettura.toCSV(rd.finished)], { type: 'text/csv;charset=utf-8' }));
    a.download = 'segnafoto-libri.csv';
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(function () { URL.revokeObjectURL(a.href); }, 5000);
    log('esportati ' + rd.finished.length + ' libri: importali da Goodreads (My Books → Import) o StoryGraph (Import Goodreads)');
  });

  $('connetti').addEventListener('click', async function () {
    $('connetti').disabled = true;
    try {
      await ble.connect();
      updateButtons();
      await refreshStats();
      await loadBook();
    } catch (e) {
      if (e.name !== 'NotFoundError') { log('connessione non riuscita: ' + e.message); bar(0, 'Connessione non riuscita'); }
    } finally {
      $('connetti').disabled = false;
      updateButtons();
    }
  });
  $('stato').addEventListener('click', function () { ble.disconnect(); });
  $('aggiorna').addEventListener('click', refreshStats);

  async function showOnBookmark(what) {
    try {
      await ble.show(what);
      log(what ? 'album successivo: il display si aggiorna (circa 30 s)' : 'foto successiva: il display si aggiorna (circa 30 s)');
    } catch (e) {
      log(e.code === 1 ? 'il display si sta già aggiornando, riprova tra poco' : e.message);
    }
  }
  $('foto-succ').addEventListener('click', function () { showOnBookmark(0); });
  $('album-succ').addEventListener('click', function () { showOnBookmark(1); });

  $('invia').addEventListener('click', async function () {
    busy = true;
    updateButtons();
    try {
      bar(0, 'Preparo la foto…');
      var file = await ensureFile();
      var kb = function (n) { return Math.round(n / 1024); };
      ble.onProgress = function (n) { bar(n / file.length, kb(n) + ' / ' + kb(file.length) + ' KB'); };
      bar(0, 'Invio…');
      var t0 = performance.now();
      var count = await ble.sendPhoto(file, parseInt($('album').value, 10) || 0);
      var sec = ((performance.now() - t0) / 1000).toFixed(1);
      bar(1, 'Foto salvata · ' + count + ' sul segnalibro');
      log('foto inviata in ' + sec + ' s, foto sul segnalibro: ' + count);
    } catch (e) {
      log('invio non riuscito: ' + e.message);
      bar(0, 'Invio non riuscito: ' + e.message);
    } finally {
      busy = false;
      updateButtons();
    }
  });

  $('libro').addEventListener('submit', async function (e) {
    e.preventDefault();
    var tot = parseInt($('pag-tot').value, 10), cur = parseInt($('pag-att').value, 10);
    if (!(tot > 0) || !(cur >= 0) || cur > tot) { log('pagine non valide'); return; }
    try {
      var title = $('titolo').value.trim();
      await ble.setBook(tot, cur, title);
      await refreshStats();
      // the bookmark stores at most 32 UTF-8 bytes: read back the title it kept
      var kept = await ble.getBook().catch(function () { return { title: title, totalPages: tot, currentPage: cur }; });
      syncCurrent(kept, $('autore').value.trim());
      log('libro salvato: ' + (title || '(senza titolo)'));
      bar(1, 'Libro salvato');
    } catch (err) { log('libro: ' + err.message); bar(0, 'Libro non salvato'); }
  });

  // ---------- availability ----------
  // Slider defaults come from tools/palette.py (SATURAZIONE_PREDEFINITA, CONTRASTO_PREDEFINITO).
  [['sat', 'sat-v', SF6.SATURAZIONE_PREDEFINITA], ['con', 'con-v', SF6.CONTRASTO_PREDEFINITO]].forEach(function (p) {
    $(p[0]).value = p[2];
    $(p[1]).textContent = Number(p[2]).toFixed(2);
  });

  // Bluefy can open a page from a custom URL scheme, but its syntax is not documented.
  // ⚠ TBD - Luca: ask bluefy.support@pnnsoft.com (or try on the iPhone), then set e.g. a function url -> scheme link.
  var BLUEFY_OPEN = null;

  function isIOS() {
    return /iPhone|iPad|iPod/.test(navigator.userAgent) ||
           (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
  }

  function iosHelp(box) {
    var pageUrl = location.origin + location.pathname;
    var p = function (text) { var e = document.createElement('p'); e.textContent = text; box.appendChild(e); return e; };
    p('Safari su iPhone non ha il Bluetooth per le pagine web. Due modi per usarlo:');
    p('1) Con iOS 26 o successivo: installa dall’App Store l’estensione Safari “ioswebble” (beacio), attivala in ' +
      'Impostazioni → App → Safari → Estensioni e scegli “Consenti su tutti i siti web”. Poi ricarica questa pagina: ' +
      'il tag NFC funzionerà direttamente in Safari.');
    p('2) Installa l’app gratuita Bluefy e apri lì questa pagina:');
    var row = document.createElement('div');
    row.className = 'riga';
    if (BLUEFY_OPEN) {
      var open = document.createElement('a');
      open.className = 'btn primario';
      open.textContent = 'Apri in Bluefy';
      open.href = BLUEFY_OPEN(pageUrl);
      row.appendChild(open);
    }
    var copy = document.createElement('button');
    copy.type = 'button';
    copy.className = 'btn';
    copy.textContent = 'Copia indirizzo';
    copy.addEventListener('click', function () {
      var done = function (ok) {
        log(ok ? 'indirizzo copiato: ' + pageUrl : 'copia automatica non riuscita: selezionato da copiare a mano');
        if (ok) { copy.textContent = 'Copiato: incollalo in Bluefy'; return; }
        var field = document.createElement('input');   // manual copy: selectable text field
        field.readOnly = true;
        field.value = pageUrl;
        field.className = 'indirizzo';
        copy.replaceWith(field);
        field.focus();
        field.select();
      };
      if (navigator.clipboard) navigator.clipboard.writeText(pageUrl).then(function () { done(true); }, function () { done(false); });
      else done(false);
    });
    row.appendChild(copy);
    box.appendChild(row);
    p('In Bluefy salvala nei preferiti: la prossima volta basta aprirla da lì. Intanto puoi preparare la foto e usare ' +
      '“Scarica .sf6” per la chiavetta USB.');
  }

  function checkSupport() {
    var box = $('avviso');
    box.textContent = '';
    box.hidden = true;
    $('connetti').disabled = false;
    if (window.SF6_SIM) {
      $('sim-banner').hidden = false;
      return;
    }
    if (!window.isSecureContext) {
      box.textContent = 'Il Bluetooth funziona solo da una pagina https (o localhost). Apri l’indirizzo https della pagina.';
    } else if (!navigator.bluetooth) {
      if (isIOS()) iosHelp(box);
      else box.textContent = 'Questo browser non supporta il Bluetooth. Usa Chrome (Android, Windows, Mac) o Edge. ' +
                             'Intanto puoi preparare la foto e usare “Scarica .sf6” per la chiavetta USB.';
    } else {
      return;
    }
    box.hidden = false;
    $('connetti').disabled = true;
  }
  if (window.SF6_SIM) log('simulatore attivo (MTU ' + SF6_SIM.mtu + (SF6_SIM.bluefy ? ', come Bluefy' : '') + ')');
  checkSupport();
  // The Safari extension (beacio) installs navigator.bluetooth before page scripts; recheck if it reports late.
  window.addEventListener('beacio:extension:ready', checkSupport);
  renderReading();
  updateButtons();
})();
