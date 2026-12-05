// Minimal 4 bpp canvas (same packing as .sf6: high nibble = left pixel) with a 5x7 font.
#pragma once
#include <stddef.h>
#include <stdint.h>

class Canvas4 {
 public:
  Canvas4(uint8_t* buf, uint16_t width, uint16_t height)
      : buf_(buf), w_(width), h_(height) {}

  uint16_t width() const { return w_; }
  uint16_t height() const { return h_; }
  size_t bytes() const { return (size_t)w_ * h_ / 2; }

  void fill(uint8_t color);
  void set_pixel(int x, int y, uint8_t color);
  uint8_t get_pixel(int x, int y) const;
  void fill_rect(int x, int y, int w, int h, uint8_t color);
  void rect(int x, int y, int w, int h, uint8_t color);
  // Draws ASCII text (0x20..0x7E, others as '?'); returns the x after the last glyph.
  int text(int x, int y, const char* s, uint8_t color, uint8_t scale);
  static int text_width(const char* s, uint8_t scale);

  static const uint8_t kGlyphW = 5;
  static const uint8_t kGlyphH = 7;
  static const uint8_t kAdvance = 6;  // glyph + 1 column of spacing

 private:
  uint8_t* buf_;
  uint16_t w_;
  uint16_t h_;
};
