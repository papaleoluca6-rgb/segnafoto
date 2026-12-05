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
