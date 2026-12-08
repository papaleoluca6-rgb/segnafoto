// Segnafoto - phase 1 firmware (Arduino, Seeed XIAO nRF52840 Plus or Sense).
// Portable logic: firmware/common (library SegnafotoCommon). Hardware: hal_*_arduino.cpp.
// Tunable values: config.h; pins and board values: board_*.h.
#include <Adafruit_TinyUSB.h>
#include <segnafoto.h>

#include "config.h"

static App g_app;

static AppConfig make_config() {
  AppConfig c;
  c.sm.light_confirm_ms = CFG_LIGHT_CONFIRM_MS;
  c.sm.dark_confirm_ms = CFG_DARK_CONFIRM_MS;
  c.sm.check_poll_ms = CFG_CHECK_POLL_MS;
  c.sm.reading_poll_ms = CFG_READING_POLL_MS;
  c.sm.dark_poll_ms = CFG_DARK_POLL_MS;
  c.sm.idle_pause_ms = CFG_IDLE_PAUSE_MS;
  c.sm.maintenance_ms = CFG_MAINTENANCE_MS;
  c.light_threshold_raw = CFG_LIGHT_THRESHOLD_RAW;
  c.demo = CFG_DEMO != 0;
  c.light_sensors = CFG_LIGHT_SENSORS != 0;
  c.show_after_upload = CFG_SHOW_AFTER_UPLOAD != 0;
  c.show_strip = CFG_SHOW_STRIP != 0;
  c.goal_min = CFG_GOAL_MIN;
  c.strip_style.background = CFG_STRIP_BG;
  c.strip_style.text = CFG_STRIP_TEXT;
  c.strip_style.bar = CFG_STRIP_BAR;
  c.strip_style.bar_done = CFG_STRIP_BAR_DONE;
  c.strip_style.scale = CFG_STRIP_FONT_SCALE;
  c.vbat_empty_mv = CFG_VBAT_EMPTY_MV;
  c.vbat_full_mv = CFG_VBAT_FULL_MV;
  c.nfc_uri = CFG_NFC_URI;
  c.ble_name_prefix = CFG_BLE_NAME_PREFIX;
  c.ble_poll_ms = CFG_BLE_POLL_MS;
  return c;
}

void setup() {
#if CFG_DEBUG_SERIAL
  Serial.begin(115200);
  // Catch boot messages; on battery (no USB host after 1 s) do not wait.
  while (!Serial && millis() < CFG_DEBUG_WAIT_MS && (millis() < 1000 || TinyUSBDevice.mounted())) {
    delay(10);
  }
#endif
  g_app.setup(make_config());
}

void loop() { g_app.loop(); }
