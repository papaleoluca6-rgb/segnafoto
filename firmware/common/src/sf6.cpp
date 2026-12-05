#include "sf6.h"

#include <string.h>

namespace sf6 {

static uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

HeaderError parse_header(const uint8_t* buf, size_t len, Header* out) {
  if (len < kHeaderBytes) return HeaderError::kShort;
  if (memcmp(buf, "SGF6", 4) != 0) return HeaderError::kMagic;
  if (buf[4] != kVersion) return HeaderError::kVersion;
  if (buf[5] != kBpp) return HeaderError::kBpp;
  uint16_t w = rd16(buf + 6);
  uint16_t h = rd16(buf + 8);
  if (w != kWidth || h != kHeight) return HeaderError::kSize;
  if (out) {
    out->version = buf[4];
    out->bpp = buf[5];
    out->width = w;
    out->height = h;
    out->flags = buf[10];
  }
  return HeaderError::kOk;
}

void write_header(uint8_t* buf16, uint8_t flags) {
  memset(buf16, 0, kHeaderBytes);
  memcpy(buf16, "SGF6", 4);
  buf16[4] = kVersion;
  buf16[5] = kBpp;
  buf16[6] = (uint8_t)(kWidth & 0xFF);
  buf16[7] = (uint8_t)(kWidth >> 8);
  buf16[8] = (uint8_t)(kHeight & 0xFF);
  buf16[9] = (uint8_t)(kHeight >> 8);
  buf16[10] = flags;
}

bool is_palette_index(uint8_t idx) {
  return idx == kBlack || idx == kWhite || idx == kYellow || idx == kRed || idx == kBlue ||
         idx == kGreen;
}

}  // namespace sf6
