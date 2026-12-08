// HAL: hal_ble.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hal {

namespace ble {
const size_t kMaxPacket = 244;
enum class Channel : uint8_t { kCtrl, kData };
struct Packet {
  Channel ch;
  uint16_t len;
  uint8_t data[kMaxPacket];
};
bool begin(const char* name_prefix);
// Advertising on (no time limit) or off. An open connection is never dropped.
void advertise(bool on);
bool connected();
bool take_disconnect();
bool pop(Packet* out);
bool notify(const uint8_t* data, size_t len);
uint16_t max_data_payload();         // negotiated MTU - 3 (ATT) - 4 (offset)
}  // namespace ble

}  // namespace hal
