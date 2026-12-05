// Offline cache for the installed app.
// Network first: when online the latest published version is always used; the cache is only a fallback.
// Bump VERSION when the file list changes.
var VERSION = 'segnafoto-v1';
var FILES = [
  './', 'index.html', 'style.css', 'manifest.webmanifest',
  'palette.js', 'dither.js', 'sim.js', 'ble.js', 'lettura.js', 'app.js', 'worker.js',
  'icone/icona-192.png', 'icone/icona-512.png', 'icone/icona-maskable-512.png', 'icone/apple-touch-icon.png'
];

self.addEventListener('install', function (e) {
  e.waitUntil(caches.open(VERSION).then(function (c) { return c.addAll(FILES); }));
  self.skipWaiting();
});

self.addEventListener('activate', function (e) {
  e.waitUntil(caches.keys().then(function (keys) {
    return Promise.all(keys.filter(function (k) { return k !== VERSION; })
      .map(function (k) { return caches.delete(k); }));
  }).then(function () { return self.clients.claim(); }));
});

self.addEventListener('fetch', function (e) {
  var req = e.request;
  if (req.method !== 'GET' || new URL(req.url).origin !== self.location.origin) return;
  e.respondWith(fetch(req).then(function (res) {
    if (res.ok) {
      var copy = res.clone();
      caches.open(VERSION).then(function (c) { c.put(req, copy); });
    }
    return res;
  }).catch(function () {
    // ignoreSearch: "?sim=1" and the plain page share the same cached HTML
    return caches.match(req, { ignoreSearch: true });
  }));
});
