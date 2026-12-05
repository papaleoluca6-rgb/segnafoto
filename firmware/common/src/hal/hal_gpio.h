// HAL: buttons and misc pins.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "../state_machine.h"

namespace hal {

namespace gpio {
void begin();
sm::Button take_button();          // debounced event since last call
}  // namespace gpio

}  // namespace hal
