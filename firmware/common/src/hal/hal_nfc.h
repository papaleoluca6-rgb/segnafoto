// HAL: read-only tag with the page URL.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hal {

namespace nfc {
bool begin(const char* uri);
bool take_field();                 // a phone field was detected since last call
}  // namespace nfc

}  // namespace hal
