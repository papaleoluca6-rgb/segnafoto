// hal_usb: the QSPI flash appears as a USB drive (TinyUSB MSC).
#include <Adafruit_TinyUSB.h>
#include <segnafoto.h>

#include "config.h"
#include "flash_shared.h"

static Adafruit_USBD_MSC s_msc;

static int32_t msc_read(uint32_t lba, void* buf, uint32_t size) {
  return g_flash.readBlocks(lba, (uint8_t*)buf, size / 512) ? (int32_t)size : -1;
}

static int32_t msc_write(uint32_t lba, uint8_t* buf, uint32_t size) {
  return g_flash.writeBlocks(lba, buf, size / 512) ? (int32_t)size : -1;
}

static void msc_flush() {
  g_flash.syncBlocks();
  g_fat.cacheClear();
  g_fat_changed = true;
  hal::time::signal_event();
}

namespace hal {
namespace usb {

bool begin() {
  s_msc.setID(CFG_USB_VENDOR, CFG_USB_PRODUCT, "1.0");
  s_msc.setReadWriteCallback(msc_read, msc_write, msc_flush);
  s_msc.setCapacity(g_flash.size() / 512, 512);
  s_msc.setUnitReady(true);
  bool ok = s_msc.begin();
  // Already enumerated (CDC): re-enumerate so the host sees the new interface.
  if (TinyUSBDevice.mounted()) {
    TinyUSBDevice.detach();
    delay(CFG_USB_REATTACH_MS);
    TinyUSBDevice.attach();
  }
  return ok;
}

bool mounted() { return TinyUSBDevice.mounted(); }

}  // namespace usb
}  // namespace hal
