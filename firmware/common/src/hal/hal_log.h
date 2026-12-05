// HAL: debug output (no-op when disabled).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hal {

void log(const char* fmt, ...);

}  // namespace hal
