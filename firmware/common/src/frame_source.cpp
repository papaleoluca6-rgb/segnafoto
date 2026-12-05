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
