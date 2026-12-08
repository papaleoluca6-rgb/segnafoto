// Application glue: ties the state machine, statistics, storage and BLE protocol to the HAL.
// Portable: uses only hal/*.h. All tunable numbers arrive through AppConfig.
#pragma once
#include <stdint.h>

#include "ble_proto.h"
#include "photo_list.h"
#include "state_machine.h"
#include "stats.h"
#include "strip_render.h"

struct AppConfig {
  sm::Config sm;
  uint16_t light_threshold_raw;  // ADC counts: above = face lit
  bool demo;                     // draw color bars instead of photos
  bool light_sensors;            // false: phototransistors not mounted, book always closed
  bool show_after_upload;        // refresh the panel when the phone disconnects after an upload
  bool show_strip;               // stats strip on the closing screen
  uint16_t goal_min;             // daily goal
  strip::Style strip_style;
  uint32_t vbat_empty_mv;
  uint32_t vbat_full_mv;
  const char* nfc_uri;
  const char* ble_name_prefix;
  uint32_t ble_poll_ms;          // loop period while a phone is connected
};

class App : public proto::DeviceApi {
 public:
  void setup(const AppConfig& cfg);
  void loop();

  // proto::DeviceApi
  bool set_time(uint32_t unix_utc, int16_t tz_offset_min) override;
  void get_stats(proto::StatsReply* out) override;
  bool set_book(uint16_t pages, uint16_t page, const char* title, size_t len) override;
  size_t get_book(uint16_t* pages, uint16_t* page, char* title) override;
  uint16_t max_data_payload() override;
  proto::Result request_show(uint8_t what) override;

 private:
  enum class Screen : uint8_t { kNone, kPhoto, kClosing };

  void process_ble();
  void update_advertising();
  static void on_display_busy(void* self);
  void show_direct(sm::Button button);
  void rescan();
  bool lit_now();
  int32_t today() const;
  uint8_t battery() const;
  bool current_file_locked();
  void advance_photo();
  void draw(Screen screen);
  void save();
  void record_session(uint32_t seconds);

  AppConfig cfg_;
  sm::Machine sm_;
  stats::SavedState st_;
  NameList photos_;
  proto::Handler* handler_ = nullptr;
  alignas(proto::Handler) unsigned char handler_buf_[sizeof(proto::Handler)];
  Screen last_screen_ = Screen::kNone;
  bool drawing_ = false;   // a refresh is running: BLE is served from the busy hook
  bool uploaded_ = false;       // a photo was committed during the current BLE connection
  bool show_uploaded_ = false;  // phone gone after an upload: refresh from loop()
  sm::Button pending_show_ = sm::Button::kNone;  // asked over BLE, drawn by loop()
};
