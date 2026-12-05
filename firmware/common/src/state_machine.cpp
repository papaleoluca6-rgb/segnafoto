#include "state_machine.h"

namespace sm {

void Machine::init(const Config& cfg, uint32_t now_ms) {
  cfg_ = cfg;
  state_ = State::kSleep;
  lit_since_ms_ = now_ms;
  dark_since_ms_ = now_ms;
  dark_ = false;
  paused_ = false;
  seg_start_ms_ = now_ms;
  last_motion_ms_ = now_ms;
  committed_ms_ = 0;
  last_refresh_ms_ = now_ms;
}

Output Machine::sleep_output(uint32_t now) const {
  Output o = {kEnterSleep, 0, 0};
  uint32_t since = now - last_refresh_ms_;
  o.next_poll_ms = since >= cfg_.maintenance_ms ? 0 : cfg_.maintenance_ms - since;
  return o;
}

Output Machine::step(const Input& in) {
  const uint32_t now = in.now_ms;
  Output out = {kNone, 0, 0};

  switch (state_) {
    case State::kSleep:
    case State::kClosing: {
      state_ = State::kSleep;
      if (now - last_refresh_ms_ >= cfg_.maintenance_ms) {
        out.actions |= kMaintenanceRefresh;
        last_refresh_ms_ = now;
      }
      if (in.wake && in.lit) {
        state_ = State::kCheckLight;
        lit_since_ms_ = now;
        out.next_poll_ms = cfg_.check_poll_ms;
        return out;
      }
      Output s = sleep_output(now);
      s.actions |= out.actions;
      return s;
    }

    case State::kCheckLight:
      if (!in.lit) {
        state_ = State::kSleep;
        return sleep_output(now);
      }
      if (now - lit_since_ms_ >= cfg_.light_confirm_ms) {
        state_ = State::kReading;
        dark_ = false;
        paused_ = false;
        committed_ms_ = 0;
        seg_start_ms_ = now;
        last_motion_ms_ = now;
        out.actions |= kShowNextPhoto;
        out.next_poll_ms = cfg_.reading_poll_ms;
        return out;
      }
      out.next_poll_ms = cfg_.check_poll_ms;
      return out;

    case State::kReading: {
      bool activity = in.motion || in.button != Button::kNone;
      if (activity) {
        if (paused_) {
          paused_ = false;
          seg_start_ms_ = now;
        } else {
          committed_ms_ += now - seg_start_ms_;
          seg_start_ms_ = now;
        }
        last_motion_ms_ = now;
      } else if (!paused_ && now - last_motion_ms_ >= cfg_.idle_pause_ms) {
        // Idle window is not reading time: drop the uncommitted segment.
        paused_ = true;
      }

      if (in.button == Button::kNext) out.actions |= kShowNextPhoto;
      if (in.button == Button::kMode) out.actions |= kNextAlbum | kShowNextPhoto;
      if (in.button == Button::kActionLong) out.actions |= kToggleLock;

      if (in.lit) {
        dark_ = false;
        out.next_poll_ms = cfg_.reading_poll_ms;
        return out;
      }
      if (!dark_) {
        dark_ = true;
        dark_since_ms_ = now;
      }
      if (now - dark_since_ms_ >= cfg_.dark_confirm_ms) {
        uint32_t total = committed_ms_;
        if (!paused_ && dark_since_ms_ - seg_start_ms_ < 0x80000000u) {
          total += dark_since_ms_ - seg_start_ms_;
        }
        state_ = State::kClosing;
        Output s = sleep_output(now);
        s.actions |= out.actions | kSaveSession | kShowClosing;
        s.session_s = total / 1000;
        state_ = State::kSleep;
        return s;
      }
      out.next_poll_ms = cfg_.dark_poll_ms;
      return out;
    }
  }
  return out;
}

}  // namespace sm
