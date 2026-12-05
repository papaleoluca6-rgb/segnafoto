// SLEEP / CHECK_LIGHT / READING / CLOSING (ARCH section 7). Pure logic: the caller
// measures light, collects events and executes the returned actions.
#pragma once
#include <stdint.h>

namespace sm {

enum class State : uint8_t { kSleep, kCheckLight, kReading, kClosing };

enum class Button : uint8_t { kNone, kMode, kNext, kAction, kActionLong };

struct Config {
  uint32_t light_confirm_ms;     // light on at least one face before READING (3 s)
  uint32_t dark_confirm_ms;      // dark on both faces before CLOSING (5 s)
  uint32_t check_poll_ms;        // light polling during CHECK_LIGHT
  uint32_t reading_poll_ms;      // light polling during READING (10 s)
  uint32_t dark_poll_ms;         // light polling while confirming darkness
  uint32_t idle_pause_ms;        // no motion -> timer paused (config.h)
  uint32_t maintenance_ms;       // full refresh of the same image (24 h)
};

struct Input {
  uint32_t now_ms;
  bool wake;      // accelerometer, button or NFC field event while sleeping
  bool lit;       // light on at least one face (measured now)
  bool motion;    // accelerometer event since last step
  Button button;  // debounced button event since last step
};

enum Action : uint32_t {
  kNone = 0,
  kShowNextPhoto = 1u << 0,
  kShowClosing = 1u << 1,
  kSaveSession = 1u << 2,
  kNextAlbum = 1u << 3,
  kToggleLock = 1u << 4,
  kMaintenanceRefresh = 1u << 5,
  kEnterSleep = 1u << 6,
};

struct Output {
  uint32_t actions;
  uint32_t session_s;     // valid with kSaveSession
  uint32_t next_poll_ms;  // when to call step() again if nothing happens
};

class Machine {
 public:
  void init(const Config& cfg, uint32_t now_ms);
  Output step(const Input& in);
  // Call after every display refresh (restarts the 24 h maintenance timer).
  void display_refreshed(uint32_t now_ms) { last_refresh_ms_ = now_ms; }
  State state() const { return state_; }
  bool paused() const { return paused_; }

 private:
  Output sleep_output(uint32_t now) const;
  Config cfg_;
  State state_;
  uint32_t lit_since_ms_;
  uint32_t dark_since_ms_;
  bool dark_;
  bool paused_;
  uint32_t seg_start_ms_;     // start of the not yet committed reading segment
  uint32_t last_motion_ms_;
  uint32_t committed_ms_;
  uint32_t last_refresh_ms_;
};

}  // namespace sm
