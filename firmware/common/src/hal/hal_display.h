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
// Called repeatedly while show() waits for BUSY (most of a refresh), so the app can keep
// answering BLE. It must be short and must not call show().
typedef void (*BusyHook)(void* ctx);
void set_busy_hook(BusyHook fn, void* ctx);
}  // namespace display

}  // namespace hal
