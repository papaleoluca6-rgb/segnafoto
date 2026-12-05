// HAL: hal_time.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hal {

namespace time {
void begin();
uint32_t now_ms();                 // monotonic, wraps after ~49 days
uint32_t unix_now();               // UTC seconds; counts from 0 until set
bool unix_valid();
void set_unix(uint32_t unix_utc);
void wait_event(uint32_t timeout_ms);  // low power wait, returns early on any event
void signal_event();               // wakes wait_event (callable from interrupts)
}  // namespace time

}  // namespace hal
