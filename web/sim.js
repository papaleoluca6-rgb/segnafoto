// Bookmark simulator, active with ?sim=1 in the URL. Replaces navigator.bluetooth with a fake
// device that answers the protocol opcodes and checks the CRC, so the page can be tried on a PC.
// Options: &mtu=185 (default 185) · &bluefy=1 (write-without-response fails, as in Bluefy)
//          &vecchio=1 (firmware before protocol rev. 2: BEGIN reply without the max payload)
(function (root) {
  'use strict';
  var q = new URLSearchParams(root.location.search);
  if (!q.has('sim') || q.get('sim') === '0') return;

  var MTU = parseInt(q.get('mtu') || '185', 10);
  var BLUEFY = q.get('bluefy') === '1';
  var OLD_FW = q.get('vecchio') === '1';
  var PROGRESS_STEP = 16 * 1024;
  var QUEUE_BYTES = 17 * 1024;          // firmware receive queue
  var FLASH_BYTES_PER_TICK = 600;       // ~60 KB/s simulated flash writes (10 ms tick)

  function later(fn, ms) { return new Promise(function (r) { setTimeout(function () { r(fn && fn()); }, ms || 0); }); }
  function toBytes(v) {
    return v instanceof Uint8Array ? v : new Uint8Array(v.buffer || v, v.byteOffset || 0, v.byteLength);
  }

  function Char(uuid, onWrite) {
    this.uuid = uuid;
    this.value = null;
    this.listeners = [];
    this.onWrite = onWrite;
  }
  Char.prototype.addEventListener = function (t, fn) { if (t === 'characteristicvaluechanged') this.listeners.push(fn); };
  Char.prototype.removeEventListener = function (t, fn) {
    this.listeners = this.listeners.filter(function (l) { return l !== fn; });
  };
  Char.prototype.startNotifications = function () { return later(function () { return this; }.bind(this), 5); };
  Char.prototype.notify = function (bytes) {
    var self = this;
    setTimeout(function () {
      self.value = new DataView(new Uint8Array(bytes).buffer);
      self.listeners.forEach(function (fn) { fn({ target: self }); });
    }, 3);
  };
  Char.prototype.write = function (v, withResponse) {
    var b = toBytes(v);
    if (b.length > MTU - 3) return Promise.reject(new DOMException('valore oltre MTU (' + b.length + ' > ' + (MTU - 3) + ')', 'NotSupportedError'));
    var self = this;
    return later(function () { self.onWrite(b); }, withResponse ? 4 : 1);
  };
  Char.prototype.writeValueWithResponse = function (v) { return this.write(v, true); };
  Char.prototype.writeValue = function (v) { return this.write(v, true); };
  Char.prototype.writeValueWithoutResponse = function (v) {
    if (BLUEFY) return Promise.reject(new DOMException('write without response non supportato', 'NotSupportedError'));
    return this.write(v, false);
  };

  var state = {
    photos: 0, buf: null, expected: 0, written: 0, nextProgress: PROGRESS_STEP,
    queue: [], queued: 0, dropped: 0,
    todayMin: 23, bookMin: 412, streak: 5, battery: 87,
    book: { total: 0, current: 0, title: '' }, time: null,
    lastFile: null, lastAlbum: 0
  };

  function le16(v) { return [v & 255, (v >> 8) & 255]; }
  function le32(v) { return [v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255]; }

  // Like the firmware: a ~17 KB receive queue drained by a slow "flash" writer; packets that do not fit are lost.
  function drain() {
    var budget = FLASH_BYTES_PER_TICK;
    while (state.buf && state.queue.length && budget > 0) {
      var pk = state.queue.shift();
      state.queued -= pk.payload.length;
      budget -= pk.payload.length;
      state.buf.set(pk.payload, pk.off);
      state.written += pk.payload.length;
      while (state.written >= state.nextProgress) {   // 0x90 only at multiples of 16 KB
        ctrl.notify([0x90].concat(le32(state.nextProgress)));
        state.nextProgress += PROGRESS_STEP;
      }
    }
  }
  setInterval(drain, 10);
  function whenDrained(fn) {
    if (!state.queue.length) return fn();
    setTimeout(function () { whenDrained(fn); }, 10);
  }
  function headerOk(f) {
    var dv = new DataView(f.buffer);
    return f[0] === 0x53 && f[1] === 0x47 && f[2] === 0x46 && f[3] === 0x36 && f[4] === SF6.VERSION &&
           f[5] === SF6.BPP && dv.getUint16(6, true) === SF6.WIDTH && dv.getUint16(8, true) === SF6.HEIGHT;
  }

  var ctrl, data;
  function onCtrl(b) {
    var dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
    var op = b[0];
    var tail = OLD_FW ? [] : le16(MTU - 3 - 4);
    switch (op) {
      case 0x01: {   // BEGIN_PHOTO -> 0x81 + result + u16 max DATA payload
        var len = dv.getUint32(1, true);
        if (state.buf) return ctrl.notify([0x81, 1].concat(tail));
        if (len !== SF6.FILE_SIZE) return ctrl.notify([0x81, 2].concat(tail));
        state.buf = new Uint8Array(len); state.expected = len; state.written = 0;
        state.queue = []; state.queued = 0; state.dropped = 0;
        state.nextProgress = PROGRESS_STEP; state.lastAlbum = b[5];
        return ctrl.notify([0x81, 0].concat(tail));
      }
      case 0x02:     // END_PHOTO
        if (!state.buf) return ctrl.notify([0x82, 5].concat(le16(state.photos)));
        return whenDrained(function () {
          var crc = dv.getUint32(1, true), mine = SF6Dither.crc32(state.buf);
          var res = crc !== mine ? 3 : (headerOk(state.buf) ? 0 : 6);
          if (res === 0) { state.photos++; state.lastFile = state.buf; }
          var msg = '[sim] END: crc ricevuto ' + crc.toString(16) + ', calcolato ' + mine.toString(16) +
                    ', esito ' + res + ', pacchetti persi per coda piena ' + state.dropped;
          if (state.dropped) console.warn(msg); else console.info(msg);
          state.buf = null;
          later(function () { ctrl.notify([0x82, res].concat(le16(state.photos))); }, 300);
        });
      case 0x03:     // SET_TIME
        state.time = { unix: dv.getUint32(1, true), tz: dv.getInt16(5, true) };
        return ctrl.notify([0x83, 0]);
      case 0x04:     // GET_STATS
        return ctrl.notify([0x84].concat(le16(state.todayMin), le32(state.bookMin), le16(state.streak), [state.battery]));
      case 0x05:     // SET_BOOK
        if (b.length - 5 > 32) return ctrl.notify([0x85, 2]);
        var title = new TextDecoder().decode(b.subarray(5));
        if (title !== state.book.title) state.bookMin = 0;   // assumption: a new book restarts its minutes
        state.book = { total: dv.getUint16(1, true), current: dv.getUint16(3, true), title: title };
        return ctrl.notify([0x85, 0]);
      case 0x06:     // ABORT
        state.buf = null; state.queue = []; state.queued = 0;
        return ctrl.notify([0x86, 0]);
      case 0x07:     // GET_BOOK
        return ctrl.notify([0x87].concat(le16(state.book.total), le16(state.book.current),
                                         Array.from(new TextEncoder().encode(state.book.title))));
      case 0x08:     // SHOW
        return ctrl.notify([0x88, b.length >= 2 && b[1] <= 1 ? 0 : 5]);
      default:
        return ctrl.notify([op | 0x80, 5]);
    }
  }
  function onData(b) {
    if (!state.buf) return;
    var off = new DataView(b.buffer, b.byteOffset, 4).getUint32(0, true);
    var payload = b.slice(4);
    if (off + payload.length > state.expected) return;
    if (state.queued + payload.length > QUEUE_BYTES) { state.dropped++; return; }
    state.queue.push({ off: off, payload: payload });
    state.queued += payload.length;
  }

  ctrl = new Char('ctrl', onCtrl);
  data = new Char('data', onData);

  var device = {
    name: 'Segnafoto-5A1C',
    listeners: [],
    addEventListener: function (t, fn) { if (t === 'gattserverdisconnected') this.listeners.push(fn); },
    gatt: {
      connected: false,
      connect: function () { var g = this; return later(function () { g.connected = true; return g; }, 200); },
      disconnect: function () {
        this.connected = false;
        state.buf = null;
        device.listeners.forEach(function (fn) { setTimeout(fn, 0); });
      },
      getPrimaryService: function () {
        return later(function () {
          return {
            getCharacteristic: function (uuid) {
              return later(function () { return uuid === SF6_BLE.CTRL ? ctrl : data; });
            }
          };
        });
      }
    }
  };

  root.SF6_SIM = {
    requestDevice: function () { return later(function () { return device; }, 300); },
    state: state,
    mtu: MTU,
    bluefy: BLUEFY
  };
})(window);
