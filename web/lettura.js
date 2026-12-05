// Reading helpers: pace, time-to-finish estimate, finished-books history and Goodreads-style CSV export.
// Pure functions (tested from tools/test_converti.py with Node) + a small localStorage store.
(function (root) {
  'use strict';

  var MIN_MINUTES_FOR_PACE = 10;

  // Pages per hour since the book was set, or null when there is not enough data yet.
  function pace(page, startPage, bookMin, startMin) {
    var pages = page - startPage, minutes = bookMin - startMin;
    if (pages <= 0 || minutes < MIN_MINUTES_FOR_PACE) return null;
    return pages * 60 / minutes;
  }

  // {minutesLeft, daysAtGoal} (null fields when unknown).
  function estimate(totalPages, page, pagesPerHour, goalMin) {
    if (!pagesPerHour || !(totalPages > page)) return { minutesLeft: null, daysAtGoal: null };
    var minutesLeft = Math.round((totalPages - page) * 60 / pagesPerHour);
    return { minutesLeft: minutesLeft, daysAtGoal: goalMin > 0 ? Math.ceil(minutesLeft / goalMin) : null };
  }

  function percent(page, totalPages) {
    return totalPages > 0 ? Math.max(0, Math.min(100, Math.round(page * 100 / totalPages))) : 0;
  }

  function duration(min) {
    if (min == null) return '–';
    var h = Math.floor(min / 60), m = min % 60;
    return h ? h + ' h' + (m ? ' ' + m + ' min' : '') : m + ' min';
  }

  function isoDate(d) {
    d = d || new Date();
    var p = function (n) { return (n < 10 ? '0' : '') + n; };
    return d.getFullYear() + '-' + p(d.getMonth() + 1) + '-' + p(d.getDate());
  }

  // CSV in the Goodreads export layout, accepted by the Goodreads and StoryGraph importers.
  var CSV_COLUMNS = ['Title', 'Author', 'ISBN', 'My Rating', 'Number of Pages', 'Date Read', 'Date Added',
                     'Bookshelves', 'Exclusive Shelf'];
  function cell(v) {
    v = v == null ? '' : String(v);
    return /[",\n\r]/.test(v) ? '"' + v.replace(/"/g, '""') + '"' : v;
  }
  function toCSV(books) {
    var gd = function (iso) { return iso ? iso.replace(/-/g, '/') : ''; };
    var rows = books.map(function (b) {
      return [b.title, b.author, '', b.rating || 0, b.pages || '', gd(b.dateRead), gd(b.dateAdded),
              b.shelf, b.shelf].map(cell).join(',');
    });
    return [CSV_COLUMNS.join(',')].concat(rows).join('\r\n') + '\r\n';
  }

  // ---------- browser store (per device: each phone keeps its own history) ----------
  var KEY = 'segnafoto.lettura.v1';
  function load() {
    var s = null;
    try { s = JSON.parse(root.localStorage.getItem(KEY)); } catch (e) { s = null; }
    s = s || {};
    return { goalMin: s.goalMin > 0 ? s.goalMin : 30, current: s.current || null, finished: s.finished || [] };
  }
  function save(s) {
    try { root.localStorage.setItem(KEY, JSON.stringify(s)); return true; } catch (e) { return false; }
  }

  var api = { pace: pace, estimate: estimate, percent: percent, duration: duration, isoDate: isoDate,
              toCSV: toCSV, load: load, save: save, MIN_MINUTES_FOR_PACE: MIN_MINUTES_FOR_PACE };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.Lettura = api;
})(typeof self !== 'undefined' ? self : this);
