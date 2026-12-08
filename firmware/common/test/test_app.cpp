// Integration test of App with a fake HAL (RAM flash, virtual clock, recorded display).
#include <stdarg.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "../src/hal/hal.h"
#include "../src/segnafoto.h"
#include "test.h"

namespace fake {
uint32_t now = 0;
uint32_t unix_base = 0;
uint16_t light = 0;
bool motion = false;
sm::Button button = sm::Button::kNone;
int shows = 0;
uint32_t last_frame_crc = 0;
uint8_t last_frame_last_byte = 0;
uint8_t last_frame_first_byte = 0;
std::map<std::string, std::vector<uint8_t> > files;  // "album/name"
std::vector<uint8_t> state_blob;
std::vector<std::string> csv;
std::vector<std::vector<uint8_t> > notifies;
std::vector<hal::ble::Packet> rx;
bool disconnect = false;
bool advertising = false;
hal::ble::Packet rx_during_show;
bool pending_during_show = false;
}  // namespace fake

namespace hal {
void log(const char*, ...) {}

namespace time {
void begin() {}
uint32_t now_ms() { return fake::now; }
uint32_t unix_now() { return fake::unix_base + fake::now / 1000; }
bool unix_valid() { return true; }
void set_unix(uint32_t u) { fake::unix_base = u - fake::now / 1000; }
void wait_event(uint32_t) {}
void signal_event() {}
}  // namespace time

namespace gpio {
void begin() {}
sm::Button take_button() {
  sm::Button b = fake::button;
  fake::button = sm::Button::kNone;
  return b;
}
}  // namespace gpio

namespace adc {
void begin() {}
void read_light(uint16_t* f, uint16_t* b) {
  *f = fake::light;
  *b = 0;
}
uint32_t battery_mv() { return 3650; }
}  // namespace adc

namespace accel {
bool begin() { return true; }
bool take_motion() {
  bool m = fake::motion;
  fake::motion = false;
  return m;
}
}  // namespace accel

namespace display {
static BusyHook hook = 0;
static void* hook_ctx = 0;
void set_busy_hook(BusyHook fn, void* ctx) {
  hook = fn;
  hook_ctx = ctx;
}
bool begin() { return true; }
bool show(FrameSource& src) {
  if (fake::pending_during_show) {
    fake::rx.push_back(fake::rx_during_show);
    fake::pending_during_show = false;
  }
  if (hook) hook(hook_ctx);  // the panel is "busy" once per refresh
  static uint8_t chunk[4096];
  uint32_t crc = 0;
  for (uint32_t off = 0; off < sf6::kPixelBytes; off += sizeof(chunk)) {
    uint32_t n = sf6::kPixelBytes - off < sizeof(chunk) ? sf6::kPixelBytes - off : sizeof(chunk);
    if (!src.read(off, chunk, n)) return false;
    if (off == 0) fake::last_frame_first_byte = chunk[0];
    crc = crc32_update(crc, chunk, n);
    fake::last_frame_last_byte = chunk[n - 1];
  }
  fake::last_frame_crc = crc;
  fake::shows++;
  return true;
}
}  // namespace display

namespace flash {
static std::string open_name;
static std::string album_prefix(uint8_t album) {
  return album == 0 ? std::string("") : std::string("ALBUM1/");
}
class Store : public proto::UploadStore {
 public:
  std::vector<uint8_t> tmp;
  uint8_t album = 0;
  int seq = 0;
  proto::Result begin(uint32_t len, uint8_t a) override {
    tmp.assign(len, 0);
    album = a;
    return proto::kOk;
  }
  bool write(uint32_t off, const uint8_t* d, size_t n) override {
    memcpy(&tmp[off], d, n);
    return true;
  }
  bool read(uint32_t off, uint8_t* d, size_t n) override {
    memcpy(d, &tmp[off], n);
    return true;
  }
  proto::Result commit(uint16_t* count) override {
    char name[24];
    snprintf(name, sizeof(name), "BLE%05d.SF6", ++seq);
    fake::files[album_prefix(album) + name] = tmp;
    *count = (uint16_t)fake::files.size();
    return proto::kOk;
  }
  void abort() override { tmp.clear(); }
};
static Store store;

bool begin() { return true; }
bool writable() { return true; }
bool readable() { return true; }
bool take_changed() { return false; }
uint8_t album_count() { return 2; }
bool list_photos(uint8_t album, NameList& out) {
  out.clear();
  std::string pre = album_prefix(album);
  for (std::map<std::string, std::vector<uint8_t> >::iterator it = fake::files.begin();
       it != fake::files.end(); ++it) {
    std::string k = it->first;
    if (album == 0 && k.find('/') == std::string::npos) out.add(k.c_str());
    if (album != 0 && k.compare(0, pre.size(), pre) == 0) out.add(k.c_str() + pre.size());
  }
  out.sort();
  return true;
}
uint16_t total_photos() { return (uint16_t)fake::files.size(); }
bool open_photo(uint8_t album, const char* name) {
  open_name = album_prefix(album) + name;
  return fake::files.count(open_name) != 0;
}
bool read_photo(uint32_t off, uint8_t* buf, uint32_t len) {
  std::vector<uint8_t>& f = fake::files[open_name];
  if (off + len > f.size()) return false;
  memcpy(buf, &f[off], len);
  return true;
}
void close_photo() { open_name.clear(); }
proto::UploadStore& upload_store() { return store; }
bool load_state(void* buf, size_t len) {
  if (fake::state_blob.size() != len) return false;
  memcpy(buf, &fake::state_blob[0], len);
  return true;
}
bool save_state(const void* buf, size_t len) {
  fake::state_blob.assign((const uint8_t*)buf, (const uint8_t*)buf + len);
  return true;
}
bool append_session(const char* line) {
  fake::csv.push_back(line);
  return true;
}
}  // namespace flash

namespace usb {
bool begin() { return true; }
bool mounted() { return false; }
}  // namespace usb

namespace ble {
bool begin(const char*) { return true; }
void advertise(bool on) { fake::advertising = on; }
bool connected() { return false; }
bool take_disconnect() {
  bool d = fake::disconnect;
  fake::disconnect = false;
  return d;
}
bool pop(Packet* out) {
  if (fake::rx.empty()) return false;
  *out = fake::rx.front();
  fake::rx.erase(fake::rx.begin());
  return true;
}
uint16_t max_data_payload() { return 240; }
bool notify(const uint8_t* d, size_t n) {
  fake::notifies.push_back(std::vector<uint8_t>(d, d + n));
  return true;
}
}  // namespace ble

namespace nfc {
bool begin(const char*) { return true; }
bool take_field() { return false; }
}  // namespace nfc
}  // namespace hal

static std::vector<uint8_t> photo_file(uint8_t color, uint8_t flags) {
  std::vector<uint8_t> f(sf6::kFileBytes, sf6::pack(color, color));
  sf6::write_header(&f[0], flags);
  return f;
}

static AppConfig app_cfg() {
  AppConfig c;
  c.sm.light_confirm_ms = 3000;
  c.sm.dark_confirm_ms = 5000;
  c.sm.check_poll_ms = 500;
  c.sm.reading_poll_ms = 10000;
  c.sm.dark_poll_ms = 1000;
  c.sm.idle_pause_ms = 120u * 60u * 1000u;  // 2 h, as in config.h
  c.sm.maintenance_ms = 24u * 3600u * 1000u;
  c.light_threshold_raw = 500;
  c.demo = false;
  c.light_sensors = true;
  c.show_after_upload = true;
  c.show_strip = true;
  c.goal_min = 30;
  c.strip_style.background = sf6::kWhite;
  c.strip_style.text = sf6::kBlack;
  c.strip_style.bar = sf6::kBlue;
  c.strip_style.bar_done = sf6::kGreen;
  c.strip_style.scale = 2;
  c.vbat_empty_mv = 3100;
  c.vbat_full_mv = 4200;
  c.nfc_uri = "https://x.github.io/segnafoto/";
  c.ble_name_prefix = "Segnafoto-";
  c.ble_poll_ms = 50;
  return c;
}

static void tick(App& app, uint32_t ms) {
  fake::now += ms;
  app.loop();
}

static void ctrl(const uint8_t* d, size_t n) {
  hal::ble::Packet p;
  p.ch = hal::ble::Channel::kCtrl;
  p.len = (uint16_t)n;
  memcpy(p.data, d, n);
  fake::rx.push_back(p);
}

TEST(app_reading_session_end_to_end) {
  fake::files.clear();
  fake::files["a.sf6"] = photo_file(sf6::kRed, 0);
  fake::files["b.sf6"] = photo_file(sf6::kBlue, 0);
  fake::files["broken.sf6"] = std::vector<uint8_t>(100, 0);
  fake::state_blob.clear();
  fake::csv.clear();
  fake::now = 1000;

  static App app;
  app.setup(app_cfg());
  CHECK_EQ(fake::shows, 1);  // first boot draws photo a
  CHECK_EQ(fake::last_frame_first_byte, 0x33);

  // SET_TIME: 2023-11-14 22:13:20 UTC, +60 min.
  uint8_t st[7] = {0x03, 0x00, 0xF1, 0x53, 0x65, 0x3C, 0x00};
  ctrl(st, 7);
  uint8_t sb[5 + 4] = {0x05, 100, 0, 50, 0, 'D', 'u', 'n', 'e'};
  ctrl(sb, sizeof(sb));
  uint8_t gbk[1] = {0x07};
  ctrl(gbk, 1);
  tick(app, 10);
  CHECK_EQ(fake::notifies.size(), 3u);
  CHECK_EQ(fake::notifies[2][0], 0x87);
  CHECK_EQ(fake::notifies[2][1], 100);
  CHECK_EQ(fake::notifies[2][3], 50);
  CHECK_EQ(fake::notifies[2].size(), 5u + 4u);

  // Open the book: wake by motion with light.
  fake::light = 1000;
  fake::motion = true;
  tick(app, 100);
  tick(app, 3000);
  CHECK_EQ(fake::shows, 2);  // next photo: b (blue)
  CHECK_EQ(fake::last_frame_first_byte, 0x55);
  for (int i = 0; i < 6; i++) {
    fake::motion = true;
    tick(app, 60000);
  }
  // NEXT button: skips the broken file and wraps to a.
  fake::button = sm::Button::kNext;
  tick(app, 1000);
  CHECK_EQ(fake::shows, 3);
  CHECK_EQ(fake::last_frame_first_byte, 0x33);

  // Close the book.
  fake::light = 0;
  tick(app, 1000);
  tick(app, 5000);
  CHECK_EQ(fake::shows, 4);
  CHECK_EQ(fake::last_frame_first_byte, 0x33);     // photo on top
  CHECK(fake::last_frame_last_byte != 0x33);         // strip at the bottom
  CHECK_EQ(fake::csv.size(), 1u);
  CHECK(fake::csv[0] == "2023-11-14,6,\"Dune\"");

  // GET_STATS: 6 minutes today.
  fake::notifies.clear();
  uint8_t gs[1] = {0x04};
  ctrl(gs, 1);
  tick(app, 10);
  CHECK_EQ(fake::notifies.size(), 1u);
  CHECK_EQ(fake::notifies[0][0], 0x84);
  CHECK_EQ(fake::notifies[0][1], 6);
  CHECK_EQ(fake::notifies[0][9], 50);  // 3650 mV

  // State survives a restart.
  static App app2;
  app2.setup(app_cfg());
  stats::SavedState s;
  memcpy(&s, &fake::state_blob[0], sizeof(s));
  CHECK(stats::is_valid(&s));
  CHECK(strcmp(s.book_title, "Dune") == 0);
  CHECK_EQ(s.book_start_page, 50);  // first page received, kept across the restart
  CHECK_EQ(s.book_page, 50);
  // Same book, now at page 56 after the 6 minute session: 1 page/min, 44 pages left.
  uint8_t sb2[5 + 4] = {0x05, 100, 0, 56, 0, 'D', 'u', 'n', 'e'};
  ctrl(sb2, sizeof(sb2));
  fake::notifies.clear();
  tick(app2, 10);
  memcpy(&s, &fake::state_blob[0], sizeof(s));
  CHECK_EQ(s.book_start_page, 50);
  stats::View v = stats::view(&s, 0, 0);
  CHECK_EQ(v.remaining_min, 44);
  CHECK_EQ(s.tz_offset_min, 60);
}

TEST(app_no_light_sensors_stays_closed) {
  fake::files.clear();
  fake::files["a.sf6"] = photo_file(sf6::kRed, 0);
  fake::state_blob.clear();
  fake::shows = 0;
  fake::now = 1000;
  static App app;
  AppConfig c = app_cfg();
  c.light_sensors = false;
  app.setup(c);
  CHECK_EQ(fake::shows, 1);  // boot picture
  fake::light = 4000;        // floating input reading "lit": must be ignored
  for (int i = 0; i < 20; i++) {
    fake::motion = true;
    tick(app, 1000);
  }
  CHECK_EQ(fake::shows, 1);

  // Buttons act at once: NEXT shows another photo.
  fake::button = sm::Button::kNext;
  tick(app, 100);
  CHECK_EQ(fake::shows, 2);
  fake::light = 0;
}

TEST(app_advertising_follows_light) {
  fake::files.clear();
  fake::files["a.sf6"] = photo_file(sf6::kRed, 0);
  fake::state_blob.clear();
  fake::now = 1000;
  fake::light = 0;
  static App app;
  app.setup(app_cfg());
  CHECK(!fake::advertising);  // closed book: not visible
  fake::light = 1000;
  fake::motion = true;
  tick(app, 100);
  CHECK(fake::advertising);   // light: visible, no time limit
  for (int i = 0; i < 30; i++) tick(app, 10000);
  CHECK(fake::advertising);
  fake::light = 0;
  for (int i = 0; i < 10; i++) tick(app, 1000);
  CHECK(!fake::advertising);  // dark confirmed: off

  static App nosens;
  AppConfig c = app_cfg();
  c.light_sensors = false;
  nosens.setup(c);
  CHECK(fake::advertising);   // no sensors: always visible
}

TEST(app_ble_served_during_refresh) {
  fake::files.clear();
  fake::files["a.sf6"] = photo_file(sf6::kRed, 0);
  fake::files["b.sf6"] = photo_file(sf6::kGreen, 0);
  fake::state_blob.clear();
  fake::notifies.clear();
  fake::rx.clear();
  fake::shows = 0;
  fake::now = 1000;
  static App app;
  AppConfig c = app_cfg();
  c.light_sensors = false;
  app.setup(c);
  // A GET_STATS arriving while the panel refreshes is answered before the refresh ends.
  fake::rx_during_show.ch = hal::ble::Channel::kCtrl;
  fake::rx_during_show.len = 1;
  fake::rx_during_show.data[0] = 0x04;
  fake::pending_during_show = true;
  fake::button = sm::Button::kNext;
  tick(app, 100);
  CHECK_EQ(fake::shows, 2);
  CHECK_EQ(fake::last_frame_first_byte, sf6::pack(sf6::kGreen, sf6::kGreen));
  CHECK_EQ(fake::notifies.size(), 1u);
  CHECK_EQ(fake::notifies.back()[0], 0x84);

  // SHOW from the phone: reply first, then the refresh in the same loop pass.
  uint8_t sh[2] = {0x08, 0};
  ctrl(sh, 2);
  tick(app, 100);
  CHECK_EQ(fake::notifies.back()[0], 0x88);
  CHECK_EQ(fake::notifies.back()[1], 0);
  CHECK_EQ(fake::shows, 3);
  CHECK_EQ(fake::last_frame_first_byte, sf6::pack(sf6::kRed, sf6::kRed));
  uint8_t bad[2] = {0x08, 7};
  ctrl(bad, 2);
  tick(app, 100);
  CHECK_EQ(fake::notifies.back()[1], 5);
  CHECK_EQ(fake::shows, 3);
}

TEST(app_ble_upload_then_album) {
  fake::files.clear();
  fake::files["a.sf6"] = photo_file(sf6::kRed, 0);
  fake::state_blob.clear();
  fake::notifies.clear();
  fake::shows = 0;
  fake::now = 1000;
  static App app;
  app.setup(app_cfg());

  std::vector<uint8_t> f = photo_file(sf6::kYellow, sf6::kFlagLocked);
  uint8_t b[6] = {0x01, 0x10, 0xA3, 0x02, 0x00, 1};  // 172816, album 1
  ctrl(b, 6);
  for (uint32_t off = 0; off < f.size(); off += 240) {
    uint32_t n = f.size() - off < 240 ? (uint32_t)(f.size() - off) : 240;
    hal::ble::Packet p;
    p.ch = hal::ble::Channel::kData;
    p.len = (uint16_t)(4 + n);
    for (int i = 0; i < 4; i++) p.data[i] = (uint8_t)(off >> (8 * i));
    memcpy(p.data + 4, &f[off], n);
    fake::rx.push_back(p);
  }
  uint32_t crc = crc32_update(0, &f[0], f.size());
  uint8_t e[5] = {0x02, (uint8_t)crc, (uint8_t)(crc >> 8), (uint8_t)(crc >> 16),
                  (uint8_t)(crc >> 24)};
  ctrl(e, 5);
  tick(app, 10);
  CHECK_EQ(fake::notifies.front()[0], 0x81);
  CHECK_EQ(fake::notifies.front()[1], 0);
  CHECK_EQ(fake::notifies.front().size(), 4u);
  CHECK_EQ(fake::notifies.front()[2], 240);
  CHECK_EQ(fake::notifies.back()[0], 0x82);
  CHECK_EQ(fake::notifies.back()[1], 0);
  CHECK_EQ(fake::notifies.back()[2], 2);
  CHECK(fake::files.count("ALBUM1/BLE00001.SF6") == 1);

  // Phone disconnects after the upload: one refresh, and only one.
  int shows_before = fake::shows;
  fake::disconnect = true;
  tick(app, 10);
  CHECK_EQ(fake::shows, shows_before + 1);
  fake::disconnect = true;
  tick(app, 10);
  CHECK_EQ(fake::shows, shows_before + 1);

  // Open, MODE -> album 1 (yellow, locked in file): NEXT keeps it.
  fake::light = 1000;
  fake::motion = true;
  tick(app, 100);
  tick(app, 3000);
  fake::button = sm::Button::kMode;
  tick(app, 1000);
  CHECK_EQ(fake::last_frame_first_byte, 0x22);
  int before = fake::shows;
  fake::button = sm::Button::kNext;
  tick(app, 1000);
  CHECK_EQ(fake::shows, before + 1);
  CHECK_EQ(fake::last_frame_first_byte, 0x22);
}
