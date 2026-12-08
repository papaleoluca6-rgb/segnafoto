// BLE client for the Segnafoto GATT protocol (protocol section 4).
(function (root) {
  'use strict';

  var SERVICE = '9809e96b-442c-491c-af26-955451831c75';
  var CTRL = 'd0b625a0-ea31-485d-a729-3238439e86c4';
  var DATA = '10e77dc1-dc65-4da9-aaee-e442e230c748';
  var OP = { BEGIN: 0x01, END: 0x02, SET_TIME: 0x03, GET_STATS: 0x04, SET_BOOK: 0x05, ABORT: 0x06, GET_BOOK: 0x07, SHOW: 0x08, PROGRESS: 0x90 };
  var RESULT = ['ok', 'occupato (collegato al PC via USB: espelli la chiavetta "Foto" o scollega il cavo)', 'lunghezza errata', 'CRC errato',
                'memoria piena', 'errore sconosciuto', 'formato errato'];
  // Web Bluetooth does not expose the MTU. The BEGIN reply gives the max DATA payload (protocol rev. 2);
  // with older firmware (2-byte reply) try payload sizes for MTU 247, 185 (iPhone), ..., 23 (minimum).
  var CHUNKS = [240, 178, 120, 60, 16];
  var WINDOW = 16 * 1024;   // never send past last 0x90 confirmation + 16384 (firmware queue ~17 KB)

  function bytes() {
    var parts = [], n = 0;
    for (var i = 0; i < arguments.length; i++) { parts.push(arguments[i]); n += arguments[i].length; }
    var out = new Uint8Array(n), o = 0;
    parts.forEach(function (p) { out.set(p, o); o += p.length; });
    return out;
  }
  function u8(v) { return new Uint8Array([v & 255]); }
  function u16(v) { return new Uint8Array([v & 255, (v >> 8) & 255]); }
  function i16(v) { return u16(v & 0xFFFF); }
  function u32(v) { return new Uint8Array([v & 255, (v >>> 8) & 255, (v >>> 16) & 255, (v >>> 24) & 255]); }

  function withTimeout(p, ms, msg) {
    var t;
    return Promise.race([p, new Promise(function (_, ko) { t = setTimeout(function () { ko(new Error(msg)); }, ms); })])
      .finally(function () { clearTimeout(t); });
  }

  function resultError(what, code) {
    var e = new Error(what + ': ' + (RESULT[code] || 'esito ' + code));
    e.code = code;
    return e;
  }

  // Title truncated to 32 UTF-8 bytes without cutting a character.
  function titleBytes(title) {
    var enc = new TextEncoder(), chars = Array.from(title || '');
    var b = enc.encode(chars.join(''));
    while (b.length > 32) { chars.pop(); b = enc.encode(chars.join('')); }
    return b;
  }

  function SegnafotoBLE(log) {
    this.log = log || function () {};
    this.device = null;
    this.ctrl = null;
    this.data = null;
    this.pending = null;          // {op, resolve, reject, timer}
    this.queue = Promise.resolve();
    this.acked = 0;
    this.ackWaiters = [];
    this.onProgress = null;       // (confirmedBytes, total)
    this.onDisconnect = null;
    this.chunk = CHUNKS[0];     // current DATA payload size
    this.guessed = CHUNKS[0];   // best guess kept between photos when BEGIN gives no size
    this.withoutResponse = true;
  }

  SegnafotoBLE.prototype.bluetooth = function () {
    return root.SF6_SIM || root.navigator.bluetooth;
  };

  SegnafotoBLE.prototype.connect = async function () {
    var self = this;
    var device = await this.bluetooth().requestDevice({
      filters: [{ namePrefix: 'Segnafoto' }],
      optionalServices: [SERVICE]
    });
    if (!device._sf6Listening) {     // one listener per device, also after reconnections
      device._sf6Listening = true;
      device.addEventListener('gattserverdisconnected', function () {
        self.log('disconnesso');
        self.fail(new Error('connessione persa'));
        if (self.onDisconnect) self.onDisconnect();
      });
    }
    this.log('connessione a ' + device.name + '…');
    var server = await device.gatt.connect();
    var svc = await server.getPrimaryService(SERVICE);
    if (this.ctrl) this.ctrl.removeEventListener('characteristicvaluechanged', this.notifyHandler);
    this.ctrl = await svc.getCharacteristic(CTRL);
    this.data = await svc.getCharacteristic(DATA);
    this.notifyHandler = function (ev) { self.onNotify(ev.target.value); };
    this.ctrl.addEventListener('characteristicvaluechanged', this.notifyHandler);
    await this.ctrl.startNotifications();
    this.device = device;
    this.log('connesso a ' + device.name);
    try { await this.setTime(); } catch (e) { this.log('ora non impostata: ' + e.message); }
    return device.name;
  };

  SegnafotoBLE.prototype.disconnect = function () {
    if (this.device && this.device.gatt.connected) this.device.gatt.disconnect();
  };

  SegnafotoBLE.prototype.connected = function () {
    return !!(this.device && this.device.gatt.connected);
  };

  SegnafotoBLE.prototype.fail = function (err) {
    if (this.pending) { clearTimeout(this.pending.timer); this.pending.reject(err); this.pending = null; }
    this.ackWaiters.splice(0).forEach(function (w) { w.reject(err); });
  };

  SegnafotoBLE.prototype.onNotify = function (dv) {
    var op = dv.getUint8(0);
    if (op === OP.PROGRESS) {
      this.acked = dv.getUint32(1, true);
      if (this.onProgress) this.onProgress(this.acked);
      this.ackWaiters.splice(0).forEach(function (w) { w.resolve(); });
      return;
    }
    var p = this.pending;
    if (p && op === (p.op | 0x80)) {
      clearTimeout(p.timer);
      this.pending = null;
      p.resolve(dv);
    } else {
      this.log('notifica inattesa 0x' + op.toString(16));
    }
  };

  SegnafotoBLE.prototype.writeCtrl = function (value) {
    var c = this.ctrl;
    return c.writeValueWithResponse ? c.writeValueWithResponse(value) : c.writeValue(value);
  };

  // Sends one command on CTRL and waits for its reply (op | 0x80). Commands run one at a time.
  SegnafotoBLE.prototype.command = function (op, payload, timeoutMs) {
    var self = this;
    var run = function () {
      return new Promise(function (resolve, reject) {
        var timer = setTimeout(function () {
          self.pending = null;
          reject(new Error('nessuna risposta dal segnalibro (comando 0x' + op.toString(16) + ')'));
        }, timeoutMs || 5000);
        self.pending = { op: op, resolve: resolve, reject: reject, timer: timer };
        self.writeCtrl(bytes(u8(op), payload || new Uint8Array(0))).catch(function (e) {
          clearTimeout(timer); self.pending = null; reject(e);
        });
      });
    };
    var p = this.queue.then(run, run);
    this.queue = p.catch(function () {});
    return p;
  };

  SegnafotoBLE.prototype.setTime = async function () {
    var now = Math.floor(Date.now() / 1000);
    var tz = -new Date().getTimezoneOffset();
    var r = await this.command(OP.SET_TIME, bytes(u32(now), i16(tz)));
    if (r.getUint8(1) !== 0) throw resultError('Ora', r.getUint8(1));
    this.log('ora impostata (fuso ' + (tz >= 0 ? '+' : '') + tz + ' min)');
  };

  SegnafotoBLE.prototype.getStats = async function () {
    var r = await this.command(OP.GET_STATS);
    return {
      todayMin: r.getUint16(1, true),
      bookMin: r.getUint32(3, true),
      streak: r.getUint16(7, true),
      battery: r.getUint8(9)
    };
  };

  SegnafotoBLE.prototype.setBook = async function (totalPages, currentPage, title) {
    var r = await this.command(OP.SET_BOOK, bytes(u16(totalPages), u16(currentPage), titleBytes(title)));
    if (r.getUint8(1) !== 0) throw resultError('Libro', r.getUint8(1));
  };

  SegnafotoBLE.prototype.getBook = async function () {
    var r = await this.command(OP.GET_BOOK);
    return {
      totalPages: r.getUint16(1, true),
      currentPage: r.getUint16(3, true),
      title: new TextDecoder().decode(new Uint8Array(r.buffer, r.byteOffset + 5, r.byteLength - 5))
    };
  };

  // Changes the picture on the bookmark (what: 0 = next photo, 1 = next album).
  // The device replies at once, then refreshes the panel (about 30 s).
  SegnafotoBLE.prototype.show = async function (what) {
    var r = await this.command(OP.SHOW, u8(what));
    if (r.getUint8(1) !== 0) throw resultError('Cambio foto', r.getUint8(1));
  };

  function smaller(size) {
    for (var i = 0; i < CHUNKS.length; i++) if (CHUNKS[i] < size) return CHUNKS[i];
    return 0;
  }

  SegnafotoBLE.prototype.waitAck = function (ms) {
    var self = this;
    return new Promise(function (resolve, reject) {
      var timer;
      var w = {
        resolve: function () { clearTimeout(timer); resolve(); },
        reject: function (e) { clearTimeout(timer); reject(e); }
      };
      self.ackWaiters.push(w);
      timer = setTimeout(function () {
        var i = self.ackWaiters.indexOf(w);
        if (i >= 0) { self.ackWaiters.splice(i, 1); reject(new Error('il segnalibro non conferma i dati ricevuti')); }
      }, ms);
    });
  };

  SegnafotoBLE.prototype.writeData = async function (packet) {
    var d = this.data, msg = 'scrittura Bluetooth bloccata';
    var withResp = function () {
      return withTimeout(d.writeValueWithResponse ? d.writeValueWithResponse(packet) : d.writeValue(packet), 5000, msg);
    };
    if (this.withoutResponse && d.writeValueWithoutResponse) {
      try {
        await withTimeout(d.writeValueWithoutResponse(packet), 5000, msg);
        return;
      } catch (e) {
        if (!this.connected()) throw e;
        // Bluefy and some stacks refuse write-without-response: retry the same packet with response.
        await withResp();
        this.withoutResponse = false;
        this.log('scrittura senza risposta non disponibile: uso scrittura con risposta');
        return;
      }
    }
    await withResp();
  };

  SegnafotoBLE.prototype.sendData = async function (file) {
    var off = 0;
    this.acked = 0;
    while (off < file.length) {
      // 0x90 comes only at 16 KB multiples: the last packet before the limit is cut to end exactly on it.
      while (off >= this.acked + WINDOW) await this.waitAck(5000);
      var piece = file.subarray(off, Math.min(off + this.chunk, this.acked + WINDOW));
      try {
        await this.writeData(bytes(u32(off), piece));
      } catch (e) {
        var next = smaller(this.chunk);
        if (!this.connected() || !next) throw e;
        this.chunk = this.guessed = next;
        this.log('blocco troppo grande, riprovo con ' + next + ' byte');
        continue;   // offsets are explicit: resend from the same offset
      }
      off += piece.length;
    }
  };

  // Full photo transfer: BEGIN, DATA blocks, END with CRC-32. Returns the number of photos stored.
  SegnafotoBLE.prototype.sendPhoto = async function (file, album) {
    var crc = SF6Dither.crc32(file);
    for (;;) {
      var r = await this.command(OP.BEGIN, bytes(u32(file.length), u8(album || 0)));
      if (r.getUint8(1) !== 0) throw resultError('Inizio invio', r.getUint8(1));
      var told = r.byteLength >= 4 ? r.getUint16(2, true) : 0;
      this.chunk = told || this.guessed;
      this.log('invio ' + file.length + ' byte, blocchi da ' + this.chunk +
               (told ? ' (indicati dal segnalibro)' : ' (a tentativi)'));
      try {
        await this.sendData(file);
      } catch (e) {
        if (this.connected()) await this.command(OP.ABORT).catch(function () {});
        throw e;
      }
      r = await this.command(OP.END, u32(crc), 20000);
      var res = r.getUint8(1);
      if (res === 0) {
        if (this.onProgress) this.onProgress(file.length);
        return r.getUint16(2, true);
      }
      // Without a size from BEGIN, a CRC error can mean blocks over the MTU were silently truncated.
      var next = smaller(this.chunk);
      if (res === 3 && !told && next) {
        this.guessed = next;
        this.log('CRC errato, riprovo con blocchi da ' + next + ' byte');
        continue;
      }
      throw resultError('Fine invio', res);
    }
  };

  root.SegnafotoBLE = SegnafotoBLE;
  root.SF6_BLE = { SERVICE: SERVICE, CTRL: CTRL, DATA: DATA, OP: OP, RESULT: RESULT };
})(window);
