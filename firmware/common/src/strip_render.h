// Statistics strip shown at the bottom of the closing screen.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "stats.h"

namespace strip {

const uint16_t kWidth = 480;
const uint16_t kHeight = 60;
const size_t kBytes = (size_t)kWidth * kHeight / 2;  // 14400

struct Style {
  uint8_t background;  // palette indices (sf6::Color)
  uint8_t text;
  uint8_t bar;
  uint8_t bar_done;
  uint8_t scale;       // font scale (5x7 glyph * scale)
};

struct Info {
  stats::View view;
  uint16_t goal_min;
  uint8_t battery_pct;  // 255 = unknown
  bool locked;
};

// Formats minutes as "34 min" or "6 h 12" into out (>= 16 bytes).
void format_duration(uint32_t minutes, char* out, size_t n);

// Renders into buf (kBytes, same packing as .sf6 rows).
void render(uint8_t* buf, const Info& info, const Style& style);

}  // namespace strip
