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

static volatile bool s_ejected;  // host ejected the drive: storage back to the firmware

// TinyUSB weak hook (SCSI START STOP UNIT): "Eject" on the PC sends load_eject with start = 0.
extern "C" bool tud_msc_start_stop_cb(uint8_t, uint8_t, bool start, bool load_eject) {
  if (load_eject && !start) {
    s_msc.setUnitReady(false);
    s_ejected = true;
    msc_flush();  // the host may have written: drop caches, rescan
  }
  return true;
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
#if CFG_DEBUG_SERIAL
    // The serial port came back with a new enumeration: give the monitor time to reopen it.
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < CFG_DEBUG_WAIT_MS) delay(10);
#endif
  }
  return ok;
}

bool mounted() {
  if (!TinyUSBDevice.mounted()) {
    if (s_ejected) {  // cable unplugged: the drive shows again at the next connection
      s_ejected = false;
      s_msc.setUnitReady(true);
    }
    return false;
  }
  return !s_ejected;
}

}  // namespace usb
}  // namespace hal
