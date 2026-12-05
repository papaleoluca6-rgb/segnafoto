// HAL: mass storage.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hal {

namespace usb {
bool begin();
bool mounted();
}  // namespace usb

}  // namespace hal
