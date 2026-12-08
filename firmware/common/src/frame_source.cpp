#include "frame_source.h"

#include <string.h>

#include "sf6.h"

static const uint8_t kBars[6] = {sf6::kBlack, sf6::kWhite, sf6::kYellow,
                                 sf6::kRed,   sf6::kBlue,  sf6::kGreen};

bool DemoBarsSource::read(uint32_t offset, uint8_t* buf, uint32_t len) {
  const uint32_t rows_per_bar = sf6::kHeight / 6;  // 120
  for (uint32_t i = 0; i < len; i++) {
    uint32_t row = (offset + i) / sf6::kRowBytes;
    uint32_t bar = row / rows_per_bar;
    if (bar > 5) bar = 5;
    buf[i] = sf6::pack(kBars[bar], kBars[bar]);
  }
  return true;
}

bool RotatedSource::load_band(uint32_t first_line) {
  const uint32_t half = band_lines_ / 2;
  band_xmin_ = mode_ == kCw ? kLines - first_line - band_lines_ : first_line;
  for (uint32_t y = 0; y < sf6::kHeight; y++) {
    if (!src_.read(y * sf6::kRowBytes + band_xmin_ / 2, band_ + y * half, half)) {
      band_first_ = kNoBand;
      return false;
    }
  }
  band_first_ = first_line;
  return true;
}

uint8_t RotatedSource::pixel(uint32_t line, uint32_t p) const {
  uint32_t x = mode_ == kCw ? kLines - 1 - line : line;
  uint32_t y = mode_ == kCw ? p : sf6::kHeight - 1 - p;
  uint32_t dx = x - band_xmin_;
  uint8_t b = band_[y * (band_lines_ / 2) + dx / 2];
  return (dx & 1) ? (b & 0x0F) : (b >> 4);
}

bool RotatedSource::read(uint32_t offset, uint8_t* buf, uint32_t len) {
  if (mode_ == kNone) return src_.read(offset, buf, len);
  for (uint32_t i = 0; i < len; i++) {
    uint32_t o = offset + i;
    uint32_t line = o / kLineBytes;
    uint32_t p = (o % kLineBytes) * 2;
    uint32_t first = line - line % band_lines_;
    if (first != band_first_ && !load_band(first)) return false;
    buf[i] = sf6::pack(pixel(line, p), pixel(line, p + 1));
  }
  return true;
}

bool StripOverlaySource::read(uint32_t offset, uint8_t* buf, uint32_t len) {
  const uint32_t split = sf6::kPixelBytes - strip_bytes_;
  uint32_t done = 0;
  if (offset < split) {
    uint32_t n = split - offset < len ? split - offset : len;
    if (!photo_.read(offset, buf, n)) return false;
    done = n;
  }
  if (done < len) {
    uint32_t s_off = offset + done - split;
    memcpy(buf + done, strip_ + s_off, len - done);
  }
  return true;
}
