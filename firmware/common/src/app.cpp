#include "app.h"

#include <new>
#include <stdio.h>
#include <string.h>

#include "battery.h"
#include "datetime.h"
#include "frame_source.h"
#include "hal/hal.h"
#include "sf6.h"

namespace {

// Reads the pixel area of the photo currently opened in hal::flash.
class PhotoSource : public FrameSource {
 public:
  bool read(uint32_t offset, uint8_t* buf, uint32_t len) override {
    return hal::flash::read_photo(sf6::kHeaderBytes + offset, buf, len);
  }
};

uint8_t g_strip[strip::kBytes];

}  // namespace

void App::setup(const AppConfig& cfg) {
  cfg_ = cfg;
  hal::time::begin();
  hal::gpio::begin();
  hal::adc::begin();
  if (!hal::accel::begin()) hal::log("accel: not found\n");
  if (!hal::flash::begin()) hal::log("flash: init failed\n");
  if (!hal::usb::begin()) hal::log("usb: init failed\n");
  if (!hal::display::begin()) hal::log("display: init failed\n");
  if (!hal::ble::begin(cfg_.ble_name_prefix)) hal::log("ble: init failed\n");
  if (!hal::nfc::begin(cfg_.nfc_uri)) hal::log("nfc: init failed\n");

  if (!hal::flash::load_state(&st_, sizeof(st_)) || !stats::is_valid(&st_)) {
    hal::log("state: reset\n");
    stats::reset(&st_);
  }
  // One handler per App, built in place (no heap): it holds a reference to this App.
  handler_ = new (handler_buf_) proto::Handler(hal::flash::upload_store(), *this);
  hal::display::set_busy_hook(&App::on_display_busy, this);

  rescan();
  sm_.init(cfg_.sm, hal::time::now_ms());
  update_advertising();
  // First boot: show something so the panel is never left blank.
  draw(Screen::kPhoto);
  sm_.display_refreshed(hal::time::now_ms());
}

void App::rescan() {
  if (st_.album >= hal::flash::album_count()) st_.album = 0;
  hal::flash::list_photos(st_.album, photos_);
  if (st_.photo >= photos_.count()) st_.photo = 0;
  hal::log("album %u: %u photos\n", (unsigned)st_.album, (unsigned)photos_.count());
}

int32_t App::today() const { return dt::local_day(hal::time::unix_now(), st_.tz_offset_min); }

uint8_t App::battery() const {
  return battery_pct(hal::adc::battery_mv(), cfg_.vbat_empty_mv, cfg_.vbat_full_mv);
}

bool App::lit_now() {
  uint16_t front = 0, back = 0;
  if (!cfg_.light_sensors) return false;  // not mounted: floating inputs would read noise
  hal::adc::read_light(&front, &back);
  return front > cfg_.light_threshold_raw || back > cfg_.light_threshold_raw;
}

void App::save() {
  stats::seal(&st_);
  if (!hal::flash::save_state(&st_, sizeof(st_))) hal::log("state: save failed\n");
}

bool App::current_file_locked() {
  if (photos_.count() == 0) return false;
  uint8_t hdr[sf6::kHeaderBytes];
  bool locked = false;
  if (hal::flash::open_photo(st_.album, photos_.at(st_.photo)) &&
      hal::flash::read_photo(0, hdr, sizeof(hdr))) {
    sf6::Header h;
    locked = sf6::parse_header(hdr, sizeof(hdr), &h) == sf6::HeaderError::kOk &&
             (h.flags & sf6::kFlagLocked);
  }
  hal::flash::close_photo();
  return locked;
}

void App::advance_photo() {
  if (photos_.count() == 0 || st_.locked || current_file_locked()) return;
  st_.photo = photos_.next(st_.photo);
}

void App::draw(Screen screen) {
  if (!cfg_.demo && !hal::flash::readable()) {
    hal::log("draw: storage owned by USB host, panel unchanged\n");
    return;
  }
  DemoBarsSource bars;
  PhotoSource photo;
  FrameSource* base = &bars;

  if (!cfg_.demo) {
    // Open the current photo; skip files with a bad header.
    for (uint16_t tries = 0; tries < photos_.count(); tries++) {
      uint8_t hdr[sf6::kHeaderBytes];
      if (hal::flash::open_photo(st_.album, photos_.at(st_.photo)) &&
          hal::flash::read_photo(0, hdr, sizeof(hdr)) &&
          sf6::parse_header(hdr, sizeof(hdr), 0) == sf6::HeaderError::kOk) {
        base = &photo;
        hal::log("photo: %s\n", photos_.at(st_.photo));
        break;
      }
      hal::log("photo: bad file %s\n", photos_.at(st_.photo));
      hal::flash::close_photo();
      st_.photo = photos_.next(st_.photo);
    }
    if (base == &bars) hal::log("photo: none, showing bars\n");
  }

  bool ok;
  const uint32_t t0 = hal::time::now_ms();
  drawing_ = true;
  if (screen == Screen::kClosing && cfg_.show_strip) {
    strip::Info info;
    info.view = stats::view(&st_, today(), cfg_.goal_min);
    info.goal_min = cfg_.goal_min;
    info.battery_pct = battery();
    info.locked = st_.locked != 0;
    strip::render(g_strip, info, cfg_.strip_style);
    StripOverlaySource src(*base, g_strip, (uint32_t)strip::kBytes);
    ok = hal::display::show(src);
  } else {
    ok = hal::display::show(*base);
  }
  drawing_ = false;
  hal::flash::close_photo();
  if (!ok) hal::log("display: refresh failed\n");
  else hal::log("display: refresh ok, %lu ms\n", (unsigned long)(hal::time::now_ms() - t0));
  last_screen_ = screen;
}

void App::record_session(uint32_t seconds) {
  char date[11] = "";
  if (hal::time::unix_valid()) {
    int32_t day = today();
    stats::add_session(&st_, day, seconds);
    dt::format_iso_date(day, date);
  } else {
    stats::add_untimed(&st_, seconds);  // clock never set: no day, no streak
  }
  save();
  // CSV: ISO date (empty if unknown), rounded minutes, book (quoted, "" escapes a quote).
  const uint32_t kHalfMinute = 30;
  char line[96];
  int n = snprintf(line, sizeof(line), "%s,%lu,\"", date,
                   (unsigned long)((seconds + kHalfMinute) / 60));
  for (const char* p = st_.book_title; *p && n < (int)sizeof(line) - 4; p++) {
    if (*p == '"') line[n++] = '"';
    line[n++] = ((unsigned char)*p < 0x20) ? ' ' : *p;  // no control bytes in the CSV
  }
  line[n++] = '"';
  line[n] = '\0';
  if (!hal::flash::append_session(line)) hal::log("stats: csv append failed\n");
}

void App::process_ble() {
  hal::ble::Packet pkt;
  uint8_t reply[proto::kMaxReply];
  if (hal::ble::take_disconnect()) {
    handler_->on_disconnect();
    // Photos arrived over BLE: show one once the phone is gone (loop(), never mid transfer).
    if (uploaded_ && cfg_.show_after_upload) show_uploaded_ = true;
    uploaded_ = false;
  }
  while (hal::ble::pop(&pkt)) {
    size_t n = pkt.ch == hal::ble::Channel::kCtrl ? handler_->on_ctrl(pkt.data, pkt.len, reply)
                                                  : handler_->on_data(pkt.data, pkt.len, reply);
    if (n) hal::ble::notify(reply, n);
    if (pkt.ch == hal::ble::Channel::kCtrl && pkt.len && pkt.data[0] == proto::kEndPhoto &&
        reply[1] == proto::kOk) {
      rescan();
      uploaded_ = true;
    }
  }
}

// BLE visible only while the book is open (light on a face), no timer. Without light
// sensors there is nothing to decide on: always visible.
void App::update_advertising() {
  bool open = sm_.state() == sm::State::kCheckLight || sm_.state() == sm::State::kReading;
  hal::ble::advertise(!cfg_.light_sensors || open);
}

void App::on_display_busy(void* self) {
  App* app = static_cast<App*>(self);
  if (app->handler_) app->process_ble();
}

// Change the picture at once: buttons without light sensors (the book never opens) and the
// SHOW command from the phone. NEXT: next photo. MODE: next album. ACTION long: lock/unlock.
void App::show_direct(sm::Button button) {
  if (button == sm::Button::kActionLong) {
    st_.locked = !st_.locked;
    save();
    return;
  }
  if (button == sm::Button::kMode) {
    st_.album = (uint8_t)((st_.album + 1) % hal::flash::album_count());
    st_.photo = 0;
    rescan();
  } else if (button == sm::Button::kNext) {
    advance_photo();
  } else {
    return;
  }
  draw(Screen::kPhoto);
  save();
  sm_.display_refreshed(hal::time::now_ms());
}

void App::loop() {
  process_ble();
  if (hal::flash::take_changed()) rescan();

  bool motion = hal::accel::take_motion();
  sm::Button button = hal::gpio::take_button();
  bool field = hal::nfc::take_field();
  if (show_uploaded_ && !drawing_ && !hal::ble::connected()) {
    show_uploaded_ = false;
    draw(Screen::kPhoto);
    sm_.display_refreshed(hal::time::now_ms());
  }
  if (pending_show_ != sm::Button::kNone && !drawing_) {
    sm::Button b = pending_show_;
    pending_show_ = sm::Button::kNone;
    show_direct(b);
  }
  if (!cfg_.light_sensors && button != sm::Button::kNone) {
    show_direct(button);
    button = sm::Button::kNone;
  }

  sm::Input in;
  in.now_ms = hal::time::now_ms();
  in.wake = motion || button != sm::Button::kNone || field;
  in.motion = motion;
  in.button = button;
  in.lit = (sm_.state() != sm::State::kSleep || in.wake) ? lit_now() : false;

  sm::State before = sm_.state();
  sm::Output out = sm_.step(in);
  if (sm_.state() != before || (out.actions & ~sm::kEnterSleep)) {
    hal::log("sm: %u->%u wake=%u lit=%u btn=%u nfc=%u act=0x%lx\n", (unsigned)before,
             (unsigned)sm_.state(), in.wake, in.lit, (unsigned)button, field,
             (unsigned long)out.actions);
  }
  update_advertising();  // before any refresh: visible as soon as the book opens

  if (out.actions & sm::kSaveSession) record_session(out.session_s);
  if (out.actions & sm::kToggleLock) {
    st_.locked = !st_.locked;
    save();
  }
  if (out.actions & sm::kNextAlbum) {
    st_.album = (uint8_t)((st_.album + 1) % hal::flash::album_count());
    st_.photo = 0;
    rescan();
  } else if (out.actions & sm::kShowNextPhoto) {
    advance_photo();
  }
  if (out.actions & sm::kShowClosing) {
    draw(Screen::kClosing);
  } else if (out.actions & sm::kShowNextPhoto) {
    draw(Screen::kPhoto);
    save();
  } else if (out.actions & sm::kMaintenanceRefresh) {
    draw(last_screen_ == Screen::kNone ? Screen::kPhoto : last_screen_);
  }
  if (out.actions & (sm::kShowClosing | sm::kShowNextPhoto | sm::kMaintenanceRefresh)) {
    sm_.display_refreshed(hal::time::now_ms());
  }

  uint32_t wait = out.next_poll_ms;
  if (hal::ble::connected() && (wait == 0 || wait > cfg_.ble_poll_ms)) wait = cfg_.ble_poll_ms;
  hal::time::wait_event(wait);
}

bool App::set_time(uint32_t unix_utc, int16_t tz_offset_min) {
  hal::time::set_unix(unix_utc);
  st_.tz_offset_min = tz_offset_min;
  save();
  return true;
}

void App::get_stats(proto::StatsReply* out) {
  stats::View v = stats::view(&st_, today(), cfg_.goal_min);
  out->today_min = v.today_min;
  out->book_min = v.book_min;
  out->streak_days = v.streak_days;
  out->battery_pct = battery();
}

size_t App::get_book(uint16_t* pages, uint16_t* page, char* title) {
  *pages = st_.book_pages;
  *page = st_.book_page;
  size_t n = strlen(st_.book_title);
  memcpy(title, st_.book_title, n);
  return n;
}

uint16_t App::max_data_payload() { return hal::ble::max_data_payload(); }

proto::Result App::request_show(uint8_t what) {
  if (drawing_ || pending_show_ != sm::Button::kNone) return proto::kBusy;
  if (photos_.count() == 0 && what == 0) return proto::kUnknown;
  pending_show_ = what ? sm::Button::kMode : sm::Button::kNext;
  hal::time::signal_event();
  return proto::kOk;
}

bool App::set_book(uint16_t pages, uint16_t page, const char* title, size_t len) {
  stats::set_book(&st_, pages, page, title, len);
  save();
  return true;
}
