// hal_log + hal_time on the Adafruit nRF52 core (FreeRTOS: a blocked loop = System ON sleep).
#include <segnafoto.h>
#include <stdarg.h>

#include "config.h"

void hal::log(const char* fmt, ...) {
#if CFG_DEBUG_SERIAL
  char buf[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  Serial.print(buf);
#else
  (void)fmt;
#endif
}

namespace hal {
namespace time {

static SemaphoreHandle_t s_event;
static uint64_t s_ms64;
static uint32_t s_last_ms;
static uint64_t s_unix_base_ms64;
static uint32_t s_unix_base;
static bool s_valid;

static uint64_t ms64() {
  uint32_t m = millis();
  s_ms64 += (uint32_t)(m - s_last_ms);  // called at least daily, so no lost wrap
  s_last_ms = m;
  return s_ms64;
}

void begin() {
  s_event = xSemaphoreCreateBinary();
  s_last_ms = millis();
  s_ms64 = s_last_ms;
}

uint32_t now_ms() { return millis(); }

uint32_t unix_now() { return s_unix_base + (uint32_t)((ms64() - s_unix_base_ms64) / 1000); }

bool unix_valid() { return s_valid; }

void set_unix(uint32_t unix_utc) {
  s_unix_base_ms64 = ms64();
  s_unix_base = unix_utc;
  s_valid = true;
}

void wait_event(uint32_t timeout_ms) {
  ms64();
  if (timeout_ms == 0 || s_event == nullptr) return;
  xSemaphoreTake(s_event, pdMS_TO_TICKS(timeout_ms));
}

void signal_event() {
  if (s_event == nullptr) return;
  if (SCB->ICSR & SCB_ICSR_VECTACTIVE_Msk) {
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_event, &woken);
    portYIELD_FROM_ISR(woken);
  } else {
    xSemaphoreGive(s_event);
  }
}

}  // namespace time
}  // namespace hal
