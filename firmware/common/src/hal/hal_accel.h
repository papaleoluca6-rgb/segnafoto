// HAL: motion / wake-up.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hal {

namespace accel {
bool begin();
bool take_motion();                // true if motion was detected since last call
}  // namespace accel

}  // namespace hal
