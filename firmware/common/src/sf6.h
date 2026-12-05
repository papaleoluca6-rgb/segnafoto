// .sf6 photo file format (protocol contract, sections 1-2).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace sf6 {

const uint16_t kWidth = 480;
const uint16_t kHeight = 720;
const uint32_t kRowBytes = kWidth / 2;                    // 240, 2 px per byte
const uint32_t kHeaderBytes = 16;
const uint32_t kPixelBytes = kRowBytes * kHeight;          // 172800
const uint32_t kFileBytes = kHeaderBytes + kPixelBytes;    // 172816
const uint8_t kVersion = 1;
const uint8_t kBpp = 4;
const uint8_t kFlagLocked = 0x01;

// Palette indices stored in the file nibbles (contract section 2).
enum Color : uint8_t {
  kBlack = 0x0,
  kWhite = 0x1,
  kYellow = 0x2,
  kRed = 0x3,
  kBlue = 0x5,
  kGreen = 0x6,
};

struct Header {
  uint8_t version;
  uint8_t bpp;
  uint16_t width;
  uint16_t height;
  uint8_t flags;
};

enum class HeaderError : uint8_t { kOk, kShort, kMagic, kVersion, kBpp, kSize };

HeaderError parse_header(const uint8_t* buf, size_t len, Header* out);
void write_header(uint8_t* buf16, uint8_t flags);
bool is_palette_index(uint8_t idx);

// High nibble = left pixel.
inline uint8_t pack(uint8_t left, uint8_t right) {
  return (uint8_t)(((left & 0x0F) << 4) | (right & 0x0F));
}

}  // namespace sf6
