// Battery percentage from voltage (linear between empty and full, clamped).
#pragma once
#include <stdint.h>

inline uint8_t battery_pct(uint32_t mv, uint32_t empty_mv, uint32_t full_mv) {
  if (full_mv <= empty_mv || mv <= empty_mv) return 0;
  if (mv >= full_mv) return 100;
  return (uint8_t)((mv - empty_mv) * 100 / (full_mv - empty_mv));
}
