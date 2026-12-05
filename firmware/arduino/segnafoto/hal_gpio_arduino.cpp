// hal_gpio: buttons (interrupt + debounce + long press).
#include <segnafoto.h>

#include "config.h"

namespace hal {
namespace gpio {

static volatile bool s_pressed;

static void on_button() {
  s_pressed = true;
  hal::time::signal_event();
}

void begin() {
  const uint8_t pins[3] = {CFG_PIN_BTN_MODE, CFG_PIN_BTN_NEXT, CFG_PIN_BTN_ACTION};
  for (uint8_t i = 0; i < 3; i++) {
    pinMode(pins[i], INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(pins[i]), on_button, FALLING);
  }
}

sm::Button take_button() {
  if (!s_pressed) return sm::Button::kNone;
  s_pressed = false;
  delay(CFG_BTN_DEBOUNCE_MS);
  uint8_t pin;
  sm::Button shortp, longp;
  if (digitalRead(CFG_PIN_BTN_MODE) == LOW) {
    pin = CFG_PIN_BTN_MODE;
    shortp = longp = sm::Button::kMode;
  } else if (digitalRead(CFG_PIN_BTN_NEXT) == LOW) {
    pin = CFG_PIN_BTN_NEXT;
    shortp = longp = sm::Button::kNext;
  } else if (digitalRead(CFG_PIN_BTN_ACTION) == LOW) {
    pin = CFG_PIN_BTN_ACTION;
    shortp = sm::Button::kAction;
    longp = sm::Button::kActionLong;
  } else {
    return sm::Button::kNone;  // bounce
  }
  uint32_t t0 = millis();
  while (digitalRead(pin) == LOW) {
    if (millis() - t0 >= CFG_BTN_LONG_MS) return longp;
    delay(CFG_BTN_POLL_MS);
  }
  return shortp;
}

}  // namespace gpio
}  // namespace hal
