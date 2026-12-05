// HAL: e-paper panel.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "../frame_source.h"

namespace hal {

namespace display {
bool begin();
// Power on, reset, init, stream the frame in chunks, refresh, deep sleep.
// Blocks until the panel reports not busy.
bool show(FrameSource& src);
}  // namespace display

}  // namespace hal
