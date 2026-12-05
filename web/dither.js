// Image -> .sf6 conversion. Must stay identical to tools/converti_foto.py (adjust, tone, dither, pack).
(function (root) {
  'use strict';
  var SF6 = root.SF6 || require('./palette.js');
  var W = SF6.WIDTH, H = SF6.HEIGHT, LUT = SF6.SRGB_TO_LIN, TOP = SF6.LIN_MAX;

  // Tables for one palette (inks as seen on the panel): linear ink colours, indices and, per channel,
  // sRGB -> linear light squeezed between panel black and white (same integer maths as panel_luts()).
  function tables(palette) {
    var byIdx = {};
    palette.forEach(function (p) { byIdx[p.index] = p.rgb; });
    var black = byIdx[SF6.BLACK_INDEX], white = byIdx[SF6.WHITE_INDEX], lin = [];
    for (var c = 0; c < 3; c++) {
      var lo = LUT[black[c]], span = LUT[white[c]] - lo, t = new Int32Array(256);
      for (var v = 0; v < 256; v++) t[v] = lo + Math.floor((LUT[v] * span + (TOP >> 1)) / TOP);
      lin.push(t);
    }
    return {
      pal: palette.map(function (p) { return [LUT[p.rgb[0]], LUT[p.rgb[1]], LUT[p.rgb[2]]]; }),
      idx: palette.map(function (p) { return p.index; }),
      lin: lin
    };
  }
  var DEFAULT = tables(SF6.PALETTE);

  // RGB(A) bytes -> RGB bytes with contrast then saturation (float64, same order as numpy).
  function adjust(src, channels, saturation, contrast) {
    var n = W * H, out = new Uint8Array(n * 3);
    var doC = contrast !== 1, doS = saturation !== 1;
    for (var i = 0; i < n; i++) {
      var r = src[i * channels], g = src[i * channels + 1], b = src[i * channels + 2];
      if (doC || doS) {
        if (doC) {
          r = (r - 128) * contrast + 128;
          g = (g - 128) * contrast + 128;
          b = (b - 128) * contrast + 128;
        }
        if (doS) {
          var y = r * 0.299 + g * 0.587 + b * 0.114;
          r = y + (r - y) * saturation;
          g = y + (g - y) * saturation;
          b = y + (b - y) * saturation;
        }
        r = Math.floor(Math.min(Math.max(r, 0), 255) + 0.5);
        g = Math.floor(Math.min(Math.max(g, 0), 255) + 0.5);
        b = Math.floor(Math.min(Math.max(b, 0), 255) + 0.5);
      }
      out[i * 3] = r; out[i * 3 + 1] = g; out[i * 3 + 2] = b;
    }
    return out;
  }

  // Tone curve as a 256-entry table (default SF6.TONE_LUT), in place on RGB bytes.
  function tone(rgb, lut) {
    lut = lut || SF6.TONE_LUT;
    for (var i = 0; i < 256 && lut[i] === i; i++);
    if (i === 256) return rgb;
    for (var j = 0; j < rgb.length; j++) rgb[j] = lut[rgb[j]];
    return rgb;
  }

  // Integer Floyd-Steinberg in linear RGB against the inks as seen on the panel.
  // rgb: W*H*3 bytes -> W*H palette indices. palette: optional, default SF6.PALETTE.
  function dither(rgb, serpentine, palette) {
    var T = palette ? tables(palette) : DEFAULT, PAL = T.pal, IDX = T.idx, LIN = T.lin;
    var out = new Uint8Array(W * H);
    var stride = (W + 2) * 3;
    var cur = new Int32Array(stride), nxt = new Int32Array(stride);
    var px = [0, 0, 0];
    for (var y = 0; y < H; y++) {
      var rev = serpentine && (y & 1);
      var d = rev ? -1 : 1;
      var row = y * W;
      for (var s = 0; s < W; s++) {
        var x = rev ? W - 1 - s : s;
        var p = (row + x) * 3, e = (x + 1) * 3;
        for (var c = 0; c < 3; c++) {
          var v = LIN[c][rgb[p + c]] + cur[e + c];
          px[c] = v < 0 ? 0 : (v > TOP ? TOP : v);
        }
        var best = 0, bd = -1;
        for (var k = 0; k < PAL.length; k++) {
          var dr = px[0] - PAL[k][0], dg = px[1] - PAL[k][1], db = px[2] - PAL[k][2];
          var dist = dr * dr + dg * dg + db * db;
          if (bd < 0 || dist < bd) { bd = dist; best = k; }
        }
        out[row + x] = IDX[best];
        for (c = 0; c < 3; c++) {
          var err = px[c] - PAL[best][c];
          cur[e + d * 3 + c] += (err * 7) >> 4;
          nxt[e - d * 3 + c] += (err * 3) >> 4;
          nxt[e + c] += (err * 5) >> 4;
          nxt[e + d * 3 + c] += err >> 4;
        }
      }
      var t = cur; cur = nxt; nxt = t; nxt.fill(0);
    }
    return out;
  }

  // Header + 2 pixels per byte, high nibble = left pixel.
  function pack(indices, flags) {
    var f = new Uint8Array(SF6.FILE_SIZE);
    f.set([0x53, 0x47, 0x46, 0x36, SF6.VERSION, SF6.BPP, W & 255, W >> 8, H & 255, H >> 8, flags & 255]);
    for (var i = 0, j = SF6.HEADER_SIZE; i < indices.length; i += 2, j++) {
      f[j] = (indices[i] << 4) | indices[i + 1];
    }
    return f;
  }

  // opts: {saturation, contrast, serpentine, locked}
  function convertRGB(src, channels, opts) {
    var rgb = tone(adjust(src, channels, opts.saturation, opts.contrast));
    return pack(dither(rgb, opts.serpentine !== false), opts.locked ? SF6.FLAG_LOCKED : 0);
  }

  // .sf6 -> RGBA bytes with the palette colours (for previews).
  function previewRGBA(file) {
    var lut = [];
    SF6.PALETTE.forEach(function (p) { lut[p.index] = p.rgb; });
    var out = new Uint8ClampedArray(W * H * 4);
    for (var j = SF6.HEADER_SIZE, o = 0; j < file.length; j++) {
      var a = lut[file[j] >> 4], b = lut[file[j] & 15];
      out[o++] = a[0]; out[o++] = a[1]; out[o++] = a[2]; out[o++] = 255;
      out[o++] = b[0]; out[o++] = b[1]; out[o++] = b[2]; out[o++] = 255;
    }
    return out;
  }

  var CRC_TABLE = (function () {
    var t = new Uint32Array(256);
    for (var n = 0; n < 256; n++) {
      var c = n;
      for (var k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1;
      t[n] = c >>> 0;
    }
    return t;
  })();

  // CRC-32 IEEE (same as zlib.crc32).
  function crc32(bytes) {
    var c = 0xFFFFFFFF;
    for (var i = 0; i < bytes.length; i++) c = CRC_TABLE[(c ^ bytes[i]) & 255] ^ (c >>> 8);
    return (c ^ 0xFFFFFFFF) >>> 0;
  }

  var api = { adjust: adjust, tone: tone, dither: dither, pack: pack, convertRGB: convertRGB,
              previewRGBA: previewRGBA, crc32: crc32 };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.SF6Dither = api;
})(typeof self !== 'undefined' ? self : this);
