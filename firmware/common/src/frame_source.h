// Producers of the 172800 pixel bytes of a frame (file palette indices, .sf6 packing).
#pragma once
#include <stddef.h>
#include <stdint.h>

class FrameSource {
 public:
  virtual ~FrameSource() {}
  // Fills buf with pixel bytes [offset, offset + len) of the frame.
  virtual bool read(uint32_t offset, uint8_t* buf, uint32_t len) = 0;
};

// Six horizontal bars along the 720 rows (black, white, yellow, red, blue, green).
class DemoBarsSource : public FrameSource {
 public:
  bool read(uint32_t offset, uint8_t* buf, uint32_t len) override;
};

// Portrait .sf6 frame (rows of 480 px) streamed in the panel's line order. The JD7601 scans
// lines of 720 px along the long side (seen on EPD037A02): line L, pixel p (high nibble first).
//   kCw:  x = 479 - L, y = p        kCcw: x = L, y = 719 - p
// Lines are built in bands of band_lines (even, divides 480) cached in band_buf
// (band_lines / 2 * 720 bytes). Reads must be sequential for speed, but any offset works.
class RotatedSource : public FrameSource {
 public:
  enum Mode : uint8_t { kNone = 0, kCw = 1, kCcw = 2 };
  static const uint32_t kLinePixels = 720;
  static const uint32_t kLineBytes = kLinePixels / 2;  // 360
  static const uint32_t kLines = 480;
  RotatedSource(FrameSource& src, Mode mode, uint8_t* band_buf, uint32_t band_lines)
      : src_(src), mode_(mode), band_(band_buf), band_lines_(band_lines), band_first_(kNoBand) {}
  bool read(uint32_t offset, uint8_t* buf, uint32_t len) override;

 private:
  static const uint32_t kNoBand = 0xFFFFFFFFu;
  bool load_band(uint32_t first_line);
  uint8_t pixel(uint32_t line, uint32_t p) const;
  FrameSource& src_;
  Mode mode_;
  uint8_t* band_;
  uint32_t band_lines_;
  uint32_t band_first_;  // first line cached, kNoBand if none
  uint32_t band_xmin_;   // first image column held in the band
};

// Photo rows on top, a RAM strip replacing the last rows (closing screen).
class StripOverlaySource : public FrameSource {
 public:
  StripOverlaySource(FrameSource& photo, const uint8_t* strip, uint32_t strip_bytes)
      : photo_(photo), strip_(strip), strip_bytes_(strip_bytes) {}
  bool read(uint32_t offset, uint8_t* buf, uint32_t len) override;

 private:
  FrameSource& photo_;
  const uint8_t* strip_;
  uint32_t strip_bytes_;
};
