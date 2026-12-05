// Dithering off the main thread.
importScripts('palette.js', 'dither.js');

onmessage = function (e) {
  var m = e.data;
  var file = SF6Dither.convertRGB(new Uint8Array(m.rgba), 4, m.opts);
  var preview = SF6Dither.previewRGBA(file);
  postMessage({ id: m.id, file: file, preview: preview }, [file.buffer, preview.buffer]);
};
