// HAL: light sensors and battery.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hal {

namespace adc {
void begin();
void read_light(uint16_t* front, uint16_t* back);  // raw ADC counts
uint32_t battery_mv();
}  // namespace adc

}  // namespace hal
