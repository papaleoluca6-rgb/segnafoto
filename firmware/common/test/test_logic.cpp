// Unit tests of the portable logic.
#include <string.h>

#include <vector>

#include "../src/segnafoto.h"
#include "test.h"

// ---------------- CRC / format ----------------

TEST(crc32_known_vector) {
  const char* s = "123456789";
  CHECK_EQ(crc32_update(0, (const uint8_t*)s, 9), 0xCBF43926u);
  uint32_t c = crc32_update(0, (const uint8_t*)s, 4);
  c = crc32_update(c, (const uint8_t*)s + 4, 5);
  CHECK_EQ(c, 0xCBF43926u);
  CHECK_EQ(crc32_update(0, 0, 0), 0u);
}

TEST(sf6_header_roundtrip) {
  uint8_t h[16];
  sf6::write_header(h, sf6::kFlagLocked);
  CHECK(memcmp(h, "SGF6", 4) == 0);
  CHECK_EQ(h[6], 0xE0);  // 480 little endian
  CHECK_EQ(h[7], 0x01);
  CHECK_EQ(h[8], 0xD0);  // 720
  CHECK_EQ(h[9], 0x02);
  sf6::Header hd;
  CHECK(sf6::parse_header(h, 16, &hd) == sf6::HeaderError::kOk);
  CHECK_EQ(hd.flags, 1);
  CHECK_EQ(sf6::kFileBytes, 172816u);
  CHECK(sf6::parse_header(h, 15, &hd) == sf6::HeaderError::kShort);
  h[5] = 8;
  CHECK(sf6::parse_header(h, 16, &hd) == sf6::HeaderError::kBpp);
  sf6::write_header(h, 0);
  h[8] = 0;
  CHECK(sf6::parse_header(h, 16, &hd) == sf6::HeaderError::kSize);
  h[0] = 'X';
  CHECK(sf6::parse_header(h, 16, &hd) == sf6::HeaderError::kMagic);
  CHECK_EQ(sf6::pack(sf6::kRed, sf6::kGreen), 0x36);
  CHECK(sf6::is_palette_index(5));
  CHECK(!sf6::is_palette_index(4));
}

// ---------------- dates ----------------

TEST(datetime_days) {
  char s[11];
  dt::format_iso_date(0, s);
  CHECK(strcmp(s, "1970-01-01") == 0);
  dt::format_iso_date(11017, s);
  CHECK(strcmp(s, "2000-03-01") == 0);
  dt::format_iso_date(11016, s);
  CHECK(strcmp(s, "2000-02-29") == 0);
  // 1700000000 = 2023-11-14 22:13:20 UTC
  CHECK_EQ(dt::local_day(1700000000u, 0), 19675);
  CHECK_EQ(dt::local_day(1700000000u, 120), 19676);
  CHECK_EQ(dt::local_day(0u, -60), -1);
  dt::format_iso_date(19676, s);
  CHECK(strcmp(s, "2023-11-15") == 0);
}

// ---------------- stats ----------------

TEST(stats_streak_and_view) {
  stats::SavedState s;
  stats::reset(&s);
  CHECK(stats::is_valid(&s));
  stats::add_session(&s, 100, 600);
  stats::add_session(&s, 100, 300);
  stats::View v = stats::view(&s, 100, 30);
  CHECK_EQ(v.today_min, 15);
  CHECK_EQ(v.streak_days, 1);
  CHECK_EQ(v.goal_pct, 50);
  stats::add_session(&s, 101, 1800);
  stats::add_session(&s, 102, 120);
  v = stats::view(&s, 102, 30);
  CHECK_EQ(v.streak_days, 3);
  CHECK_EQ(v.today_min, 2);
  CHECK_EQ(v.total_min, 47);
  CHECK_EQ(v.avg_min, 15);  // 47 / 3 days
  // Next day without reading: streak still alive, today is 0.
  v = stats::view(&s, 103, 30);
  CHECK_EQ(v.streak_days, 3);
  CHECK_EQ(v.today_min, 0);
  // Two days later: broken.
  v = stats::view(&s, 104, 30);
  CHECK_EQ(v.streak_days, 0);
  stats::add_session(&s, 105, 60);
  CHECK_EQ(s.streak_days, 1);
  stats::seal(&s);
  CHECK(stats::is_valid(&s));
  s.today_s++;
  CHECK(!stats::is_valid(&s));
}

TEST(stats_untimed_and_clock_backwards) {
  stats::SavedState s;
  stats::reset(&s);
  stats::add_untimed(&s, 600);
  CHECK_EQ(s.total_s, 600);
  CHECK_EQ(s.last_read_day, stats::kNoDay);
  stats::add_session(&s, 200, 60);
  stats::add_session(&s, 150, 120);  // clock went back: totals only
  stats::View v = stats::view(&s, 200, 0);
  CHECK_EQ(v.today_min, 1);
  CHECK_EQ(v.total_min, 13);
  CHECK_EQ(s.last_read_day, 200);
}

TEST(stats_book_and_estimate) {
  stats::SavedState s;
  stats::reset(&s);
  CHECK_EQ(s.book_start_page, stats::kNoPage);
  stats::add_session(&s, 1, 600);  // before any book: not in the book time
  stats::set_book(&s, 300, 0, "Il nome della rosa", 18);
  CHECK_EQ(s.book_s, 0);
  stats::add_session(&s, 1, 3600);
  stats::set_book(&s, 300, 100, "Il nome della rosa", 18);
  CHECK_EQ(s.book_start_page, 0);
  stats::View v = stats::view(&s, 1, 0);
  CHECK_EQ(v.book_min, 60);
  CHECK_EQ(v.remaining_min, 120);  // 200 pages at 100 pages/hour
  CHECK_EQ(v.goal_pct, 0);
  // Tracking started mid book: speed uses pages since the first one received.
  stats::set_book(&s, 400, 150, "Altro", 5);
  CHECK_EQ(s.book_start_page, 150);
  v = stats::view(&s, 1, 0);
  CHECK_EQ(v.book_min, 0);
  CHECK_EQ(v.remaining_min, -1);
  CHECK_EQ(v.total_min, 70);
  stats::add_session(&s, 2, 1800);
  stats::set_book(&s, 400, 200, "Altro", 5);  // 50 pages in 30 min
  v = stats::view(&s, 2, 0);
  CHECK_EQ(v.remaining_min, 120);              // 200 pages left at 100 pages/hour
  CHECK_EQ(s.book_start_page, 150);
  // State survives a save/load cycle (CRC covers the new field).
  stats::seal(&s);
  stats::SavedState copy;
  memcpy(&copy, &s, sizeof(s));
  CHECK(stats::is_valid(&copy));
  CHECK_EQ(copy.book_start_page, 150);
  char long_title[40];
  memset(long_title, 'a', sizeof(long_title));
  stats::set_book(&s, 1, 0, long_title, sizeof(long_title));
  CHECK_EQ(strlen(s.book_title), 32);
}

// ---------------- state machine ----------------

static sm::Config sm_cfg() {
  sm::Config c;
  c.light_confirm_ms = 3000;
  c.dark_confirm_ms = 5000;
  c.check_poll_ms = 500;
  c.reading_poll_ms = 10000;
  c.dark_poll_ms = 1000;
  c.idle_pause_ms = 120u * 60u * 1000u;  // 2 h, as in config.h
  c.maintenance_ms = 24u * 3600u * 1000u;
  return c;
}

static sm::Input in_at(uint32_t t, bool lit, bool wake = false, bool motion = false,
                       sm::Button b = sm::Button::kNone) {
  sm::Input i;
  i.now_ms = t;
  i.lit = lit;
  i.wake = wake;
  i.motion = motion;
  i.button = b;
  return i;
}

TEST(sm_dark_wake_goes_back_to_sleep) {
  sm::Machine m;
  m.init(sm_cfg(), 0);
  sm::Output o = m.step(in_at(1000, false, true));
  CHECK(m.state() == sm::State::kSleep);
  CHECK(o.actions & sm::kEnterSleep);
  // Button with both faces dark: ignored.
  o = m.step(in_at(2000, false, true, false, sm::Button::kNext));
  CHECK(!(o.actions & sm::kShowNextPhoto));
}

TEST(sm_full_session) {
  sm::Machine m;
  m.init(sm_cfg(), 0);
  m.step(in_at(1000, true, true));
  CHECK(m.state() == sm::State::kCheckLight);
  sm::Output o = m.step(in_at(2000, true));
  CHECK(m.state() == sm::State::kCheckLight);
  o = m.step(in_at(4000, true));
  CHECK(m.state() == sm::State::kReading);
  CHECK(o.actions & sm::kShowNextPhoto);
  CHECK_EQ(o.next_poll_ms, 10000);
  // Read 10 minutes with motion every minute.
  uint32_t t = 4000;
  for (int i = 0; i < 10; i++) {
    t += 60000;
    o = m.step(in_at(t, true, false, true));
  }
  o = m.step(in_at(t + 1000, true, false, false, sm::Button::kNext));
  CHECK(o.actions & sm::kShowNextPhoto);
  // Book closed at t + 2000: dark for 5 s.
  o = m.step(in_at(t + 2000, false));
  CHECK(m.state() == sm::State::kReading);
  CHECK_EQ(o.next_poll_ms, 1000);
  o = m.step(in_at(t + 7000, false));
  CHECK(o.actions & sm::kSaveSession);
  CHECK(o.actions & sm::kShowClosing);
  CHECK(o.actions & sm::kEnterSleep);
  CHECK(m.state() == sm::State::kSleep);
  CHECK_EQ(o.session_s, 602);  // 10 min + 2 s until darkness
}

TEST(sm_light_flicker_cancels) {
  sm::Machine m;
  m.init(sm_cfg(), 0);
  m.step(in_at(0, true, true));
  m.step(in_at(4000, true));
  CHECK(m.state() == sm::State::kReading);
  m.step(in_at(10000, false));
  m.step(in_at(12000, true));  // light back before 5 s
  sm::Output o = m.step(in_at(20000, false));
  CHECK(!(o.actions & sm::kSaveSession));
  o = m.step(in_at(24000, false));
  CHECK(!(o.actions & sm::kSaveSession));
  o = m.step(in_at(25000, false));
  CHECK(o.actions & sm::kSaveSession);
}

TEST(sm_idle_pause_discards_idle_time) {
  sm::Machine m;
  m.init(sm_cfg(), 0);
  m.step(in_at(0, true, true));
  m.step(in_at(3000, true));  // reading from 3 s
  m.step(in_at(63000, true, false, true));  // 1 min read, committed
  uint32_t t = 63000 + 120u * 60u * 1000u;
  m.step(in_at(t - 1000, true));  // just under 2 h: still counting
  CHECK(!m.paused());
  m.step(in_at(t, true));  // 2 h without motion -> paused
  CHECK(m.paused());
  m.step(in_at(t + 60000, true, false, true));  // resume
  CHECK(!m.paused());
  m.step(in_at(t + 120000, true, false, true));  // +1 min
  sm::Output o = m.step(in_at(t + 120000, false));
  o = m.step(in_at(t + 125000, false));
  CHECK(o.actions & sm::kSaveSession);
  CHECK_EQ(o.session_s, 120);
}

TEST(sm_buttons_and_maintenance) {
  sm::Machine m;
  m.init(sm_cfg(), 0);
  m.step(in_at(0, true, true));
  m.step(in_at(3000, true));
  sm::Output o = m.step(in_at(4000, true, false, false, sm::Button::kMode));
  CHECK(o.actions & sm::kNextAlbum);
  o = m.step(in_at(5000, true, false, false, sm::Button::kActionLong));
  CHECK(o.actions & sm::kToggleLock);
  m.step(in_at(6000, false));
  o = m.step(in_at(11000, false));
  CHECK(m.state() == sm::State::kSleep);
  m.display_refreshed(11000);
  CHECK_EQ(o.next_poll_ms, 24u * 3600u * 1000u - 11000u);
  o = m.step(in_at(11000 + 24u * 3600u * 1000u, false));
  CHECK(o.actions & sm::kMaintenanceRefresh);
  CHECK(m.state() == sm::State::kSleep);
}

// ---------------- BLE protocol ----------------

class RamStore : public proto::UploadStore {
 public:
  std::vector<uint8_t> mem;
  bool active = false;
  bool aborted = false;
  proto::Result begin_result = proto::kOk;
  uint16_t saved = 0;
  proto::Result begin(uint32_t len, uint8_t) override {
    if (begin_result != proto::kOk) return begin_result;
    mem.assign(len, 0xFF);
    active = true;
    return proto::kOk;
  }
  bool write(uint32_t off, const uint8_t* d, size_t n) override {
    memcpy(&mem[off], d, n);
    return true;
  }
  bool read(uint32_t off, uint8_t* d, size_t n) override {
    memcpy(d, &mem[off], n);
    return true;
  }
  proto::Result commit(uint16_t* count) override {
    active = false;
    *count = ++saved;
    return proto::kOk;
  }
  void abort() override {
    active = false;
    aborted = true;
  }
};

class FakeDevice : public proto::DeviceApi {
 public:
  uint32_t t = 0;
  int16_t tz = 0;
  char title[40] = {0};
  uint16_t pages = 0, page = 0;
  int shows = 0;
  proto::Result request_show(uint8_t) override {
    shows++;
    return proto::kOk;
  }
  bool set_time(uint32_t u, int16_t z) override {
    t = u;
    tz = z;
    return true;
  }
  void get_stats(proto::StatsReply* o) override {
    o->today_min = 0x1234;
    o->book_min = 0x01020304;
    o->streak_days = 7;
    o->battery_pct = 88;
  }
  bool set_book(uint16_t p, uint16_t pg, const char* ti, size_t n) override {
    pages = p;
    page = pg;
    memcpy(title, ti, n);
    title[n] = 0;
    return true;
  }
  size_t get_book(uint16_t* p, uint16_t* pg, char* ti) override {
    *p = pages;
    *pg = page;
    size_t n = strlen(title);
    memcpy(ti, title, n);
    return n;
  }
  uint16_t max_data_payload() override { return 240; }
};

static std::vector<uint8_t> make_file(uint8_t seed) {
  std::vector<uint8_t> f(sf6::kFileBytes);
  sf6::write_header(&f[0], 0);
  for (uint32_t i = 16; i < f.size(); i++) f[i] = (uint8_t)(i * 7 + seed);
  return f;
}

static size_t send_data(proto::Handler& h, const std::vector<uint8_t>& f, uint32_t off,
                        uint32_t n, uint8_t* notify) {
  std::vector<uint8_t> pkt(4 + n);
  for (int i = 0; i < 4; i++) pkt[i] = (uint8_t)(off >> (8 * i));
  memcpy(&pkt[4], &f[off], n);
  return h.on_data(&pkt[0], pkt.size(), notify);
}

static void begin_cmd(uint8_t* b, uint32_t len, uint8_t album) {
  b[0] = 0x01;
  for (int i = 0; i < 4; i++) b[1 + i] = (uint8_t)(len >> (8 * i));
  b[5] = album;
}

static void end_cmd(uint8_t* b, uint32_t crc) {
  b[0] = 0x02;
  for (int i = 0; i < 4; i++) b[1 + i] = (uint8_t)(crc >> (8 * i));
}

TEST(proto_upload_ok) {
  RamStore store;
  FakeDevice dev;
  proto::Handler h(store, dev);
  std::vector<uint8_t> f = make_file(3);
  uint8_t cmd[8], r[16], nt[16];

  begin_cmd(cmd, 1000, 0);
  CHECK_EQ(h.on_ctrl(cmd, 6, r), 4);
  CHECK_EQ(r[0], 0x81);
  CHECK_EQ(r[1], proto::kBadLength);
  CHECK_EQ(r[2] | (r[3] << 8), 240);  // max DATA payload (revision 2)

  begin_cmd(cmd, sf6::kFileBytes, 0);
  CHECK_EQ(h.on_ctrl(cmd, 6, r), 4);
  CHECK_EQ(r[1], proto::kOk);
  CHECK_EQ(r[2], 240);
  CHECK_EQ(r[3], 0);
  CHECK_EQ(h.on_ctrl(cmd, 6, r), 4);
  CHECK_EQ(r[1], proto::kBusy);

  int progress = 0;
  uint32_t last = 0;
  for (uint32_t off = 0; off < f.size(); off += 240) {
    uint32_t n = f.size() - off < 240 ? (uint32_t)(f.size() - off) : 240;
    size_t k = send_data(h, f, off, n, nt);
    if (k) {
      CHECK_EQ(k, 5);
      CHECK_EQ(nt[0], 0x90);
      uint32_t got = nt[1] | (nt[2] << 8) | (nt[3] << 16) | ((uint32_t)nt[4] << 24);
      progress++;
      CHECK(got >= (uint32_t)progress * 16384u);  // once per 16 KB boundary
      CHECK(got > last);
      last = got;
    }
  }
  CHECK_EQ(progress, 10);  // 172816 / 16384
  end_cmd(cmd, crc32_update(0, &f[0], f.size()));
  CHECK_EQ(h.on_ctrl(cmd, 5, r), 4);
  CHECK_EQ(r[0], 0x82);
  CHECK_EQ(r[1], proto::kOk);
  CHECK_EQ(r[2] | (r[3] << 8), 1);
  CHECK(store.mem == f);
  CHECK(!h.uploading());
}

TEST(proto_upload_bad_crc_and_short) {
  RamStore store;
  FakeDevice dev;
  proto::Handler h(store, dev);
  std::vector<uint8_t> f = make_file(1);
  uint8_t cmd[8], r[16], nt[16];
  begin_cmd(cmd, sf6::kFileBytes, 0);
  h.on_ctrl(cmd, 6, r);
  for (uint32_t off = 0; off < f.size(); off += 240)
    send_data(h, f, off, f.size() - off < 240 ? (uint32_t)(f.size() - off) : 240, nt);
  end_cmd(cmd, 0x12345678);
  h.on_ctrl(cmd, 5, r);
  CHECK_EQ(r[1], proto::kBadCrc);
  CHECK(store.aborted);

  store.aborted = false;
  begin_cmd(cmd, sf6::kFileBytes, 0);
  h.on_ctrl(cmd, 6, r);
  send_data(h, f, 0, 240, nt);
  end_cmd(cmd, crc32_update(0, &f[0], f.size()));
  h.on_ctrl(cmd, 5, r);
  CHECK_EQ(r[1], proto::kBadLength);
  CHECK(store.aborted);
}

TEST(proto_upload_out_of_order) {
  RamStore store;
  FakeDevice dev;
  proto::Handler h(store, dev);
  std::vector<uint8_t> f = make_file(9);
  uint8_t cmd[8], r[16], nt[16];
  begin_cmd(cmd, sf6::kFileBytes, 2);
  h.on_ctrl(cmd, 6, r);
  // Second half first, then first half, plus a duplicate chunk.
  uint32_t half = 86400;
  for (uint32_t off = half; off < f.size(); off += 200)
    send_data(h, f, off, f.size() - off < 200 ? (uint32_t)(f.size() - off) : 200, nt);
  for (uint32_t off = 0; off < half; off += 200) send_data(h, f, off, 200, nt);
  send_data(h, f, 0, 200, nt);
  end_cmd(cmd, crc32_update(0, &f[0], f.size()));
  h.on_ctrl(cmd, 5, r);
  CHECK_EQ(r[1], proto::kOk);
}

TEST(proto_bad_header_and_overflow) {
  RamStore store;
  FakeDevice dev;
  proto::Handler h(store, dev);
  std::vector<uint8_t> f = make_file(2);
  f[0] = 'X';
  uint8_t cmd[8], r[16], nt[16];
  begin_cmd(cmd, sf6::kFileBytes, 0);
  h.on_ctrl(cmd, 6, r);
  for (uint32_t off = 0; off < f.size(); off += 240)
    send_data(h, f, off, f.size() - off < 240 ? (uint32_t)(f.size() - off) : 240, nt);
  end_cmd(cmd, crc32_update(0, &f[0], f.size()));
  h.on_ctrl(cmd, 5, r);
  CHECK_EQ(r[1], proto::kBadFormat);  // esito 6

  h.on_ctrl(cmd, 0, r);  // empty write: ignored
  begin_cmd(cmd, sf6::kFileBytes, 0);
  h.on_ctrl(cmd, 6, r);
  std::vector<uint8_t> big(sf6::kFileBytes + 300, 0);
  send_data(h, big, sf6::kFileBytes - 10, 100, nt);
  end_cmd(cmd, 0);
  h.on_ctrl(cmd, 5, r);
  CHECK_EQ(r[1], proto::kUnknown);

  store.begin_result = proto::kFull;
  begin_cmd(cmd, sf6::kFileBytes, 0);
  h.on_ctrl(cmd, 6, r);
  CHECK_EQ(r[1], proto::kFull);
  CHECK(!h.uploading());
}

TEST(proto_other_commands) {
  RamStore store;
  FakeDevice dev;
  proto::Handler h(store, dev);
  uint8_t r[16];
  uint8_t st[7] = {0x03, 0x00, 0xF1, 0x53, 0x65, 0x3C, 0x00};  // 1700000000, +60
  CHECK_EQ(h.on_ctrl(st, 7, r), 2);
  CHECK_EQ(r[0], 0x83);
  CHECK_EQ(r[1], 0);
  CHECK_EQ(dev.t, 1700000000u);
  CHECK_EQ(dev.tz, 60);
  uint8_t neg[7] = {0x03, 0, 0, 0, 0, 0xC4, 0xFF};  // -60
  h.on_ctrl(neg, 7, r);
  CHECK_EQ(dev.tz, -60);

  uint8_t gs[1] = {0x04};
  CHECK_EQ(h.on_ctrl(gs, 1, r), 10);
  CHECK_EQ(r[0], 0x84);
  CHECK_EQ(r[1], 0x34);
  CHECK_EQ(r[2], 0x12);
  CHECK_EQ(r[3], 0x04);
  CHECK_EQ(r[6], 0x01);
  CHECK_EQ(r[7], 7);
  CHECK_EQ(r[9], 88);

  uint8_t sb[5 + 6] = {0x05, 0x2C, 0x01, 0x0A, 0x00, 'D', 'u', 'n', 'e', ' ', '1'};
  h.on_ctrl(sb, sizeof(sb), r);
  CHECK_EQ(r[0], 0x85);
  CHECK_EQ(r[1], 0);
  CHECK_EQ(dev.pages, 300);
  CHECK_EQ(dev.page, 10);
  CHECK(strcmp(dev.title, "Dune 1") == 0);
  uint8_t gb[1] = {0x07};
  uint8_t rb[proto::kMaxReply];
  CHECK_EQ(h.on_ctrl(gb, 1, rb), 5 + 6);
  CHECK_EQ(rb[0], 0x87);
  CHECK_EQ(rb[1] | (rb[2] << 8), 300);
  CHECK_EQ(rb[3] | (rb[4] << 8), 10);
  CHECK(memcmp(rb + 5, "Dune 1", 6) == 0);
  memset(dev.title, 'x', 32);
  dev.title[32] = 0;
  CHECK_EQ(h.on_ctrl(gb, 1, rb), 37);
  CHECK_EQ(proto::kMaxReply, 37u);
  dev.title[0] = 0;
  dev.pages = 0;
  CHECK_EQ(h.on_ctrl(gb, 1, rb), 5);
  uint8_t sbl[5 + 33] = {0x05};
  h.on_ctrl(sbl, sizeof(sbl), r);
  CHECK_EQ(r[1], proto::kBadLength);

  uint8_t ab[1] = {0x06};
  h.on_ctrl(ab, 1, r);
  CHECK_EQ(r[0], 0x86);
  CHECK_EQ(r[1], 0);
  uint8_t unk[1] = {0x42};
  h.on_ctrl(unk, 1, r);
  CHECK_EQ(r[0], 0xC2);
  CHECK_EQ(r[1], proto::kUnknown);
  uint8_t e[5] = {0x02, 0, 0, 0, 0};
  h.on_ctrl(e, 5, r);  // END without BEGIN
  CHECK_EQ(r[1], proto::kUnknown);
}

TEST(proto_uuid_bytes) {
  uint8_t u[16];
  CHECK(proto::uuid_to_le(proto::kServiceUuid, u));
  CHECK_EQ(u[0], 0x75);   // last byte of the text first
  CHECK_EQ(u[1], 0x1c);
  CHECK_EQ(u[15], 0x98);
  CHECK_EQ(u[14], 0x09);
  CHECK(proto::uuid_to_le(proto::kCtrlUuid, u));
  CHECK(proto::uuid_to_le(proto::kDataUuid, u));
  CHECK(!proto::uuid_to_le("1234", u));
  CHECK(!proto::uuid_to_le("zz09e96b-442c-491c-af26-955451831c75", u));
}

// ---------------- NFC ----------------

TEST(ndef_uri_and_t2t) {
  uint8_t rec[64];
  size_t n = ndef::build_uri_record("https://utente.github.io/segnafoto/", rec, sizeof(rec));
  CHECK_EQ(n, 5 + 27);
  CHECK_EQ(rec[0], 0xD1);
  CHECK_EQ(rec[2], 28);
  CHECK_EQ(rec[3], 'U');
  CHECK_EQ(rec[4], 0x04);
  CHECK(memcmp(rec + 5, "utente.github.io/segnafoto/", 27) == 0);
  CHECK_EQ(ndef::build_uri_record("https://www.a.it", rec, sizeof(rec)), 4 + 1 + 4);
  CHECK_EQ(rec[4], 0x02);

  uint8_t uid[7] = {0x5F, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
  uint8_t mem[128];
  size_t m = ndef::build_t2t_image(uid, "https://utente.github.io/segnafoto/", mem, sizeof(mem));
  CHECK(m > 0 && m % 16 == 0);
  CHECK_EQ(mem[3], 0x88 ^ 0x5F ^ 0x11 ^ 0x22);
  CHECK_EQ(mem[8], 0x33 ^ 0x44 ^ 0x55 ^ 0x66);
  CHECK_EQ(mem[12], 0xE1);
  CHECK_EQ(mem[15], 0x0F);
  CHECK(mem[14] * 8 >= 2 + 32 + 1);
  CHECK_EQ(mem[16], 0x03);
  CHECK_EQ(mem[17], 32);
  CHECK_EQ(mem[18 + 32], 0xFE);
  CHECK_EQ(ndef::build_t2t_image(uid, "https://x.it", mem, 16), 0);
}

// ---------------- drawing ----------------

TEST(canvas_pixels_and_text) {
  uint8_t buf[16 * 8 / 2];
  Canvas4 c(buf, 16, 8);
  c.fill(sf6::kWhite);
  CHECK_EQ(buf[0], 0x11);
  c.set_pixel(0, 0, sf6::kRed);
  c.set_pixel(1, 0, sf6::kBlue);
  CHECK_EQ(buf[0], 0x35);  // high nibble = left pixel
  CHECK_EQ(c.get_pixel(1, 0), sf6::kBlue);
  c.set_pixel(-1, 0, 0);
  c.set_pixel(16, 0, 0);
  c.fill(sf6::kWhite);
  int x = c.text(0, 0, "1", sf6::kBlack, 1);
  CHECK_EQ(x, 6);
  // '1' = {0x00,0x42,0x7F,0x40,0x00}: column 2 is fully set.
  for (int y = 0; y < 7; y++) CHECK_EQ(c.get_pixel(2, y), sf6::kBlack);
  CHECK_EQ(c.get_pixel(0, 3), sf6::kWhite);
  CHECK_EQ(Canvas4::text_width("abc", 2), 36);
}

TEST(strip_render_contents) {
  char s[16];
  strip::format_duration(34, s, sizeof(s));
  CHECK(strcmp(s, "34 min") == 0);
  strip::format_duration(372, s, sizeof(s));
  CHECK(strcmp(s, "6 h 12") == 0);

  static uint8_t buf[strip::kBytes];
  strip::Info info;
  memset(&info, 0, sizeof(info));
  info.view.today_min = 45;
  info.view.goal_pct = 100;
  info.view.streak_days = 12;
  info.view.book_min = 372;
  info.view.remaining_min = 200;
  info.goal_min = 30;
  info.battery_pct = 80;
  strip::Style st = {sf6::kWhite, sf6::kBlack, sf6::kBlue, sf6::kGreen, 2};
  strip::render(buf, info, st);
  Canvas4 c(buf, strip::kWidth, strip::kHeight);
  int black = 0, green = 0;
  for (int y = 0; y < strip::kHeight; y++)
    for (int x = 0; x < strip::kWidth; x++) {
      uint8_t p = c.get_pixel(x, y);
      if (p == sf6::kBlack) black++;
      if (p == sf6::kGreen) green++;
      CHECK(sf6::is_palette_index(p));
    }
  CHECK(black > 500);
  CHECK(green > 1000);  // goal reached -> full green bar
  CHECK_EQ(c.get_pixel(0, 0), sf6::kWhite);
}

namespace {
uint8_t pattern(uint32_t x, uint32_t y) { return (uint8_t)((x * 7 + y * 3) % 16); }
class PatternSource : public FrameSource {
 public:
  int reads = 0;
  bool read(uint32_t offset, uint8_t* buf, uint32_t len) override {
    reads++;
    for (uint32_t i = 0; i < len; i++) {
      uint32_t o = offset + i, y = o / sf6::kRowBytes, x = (o % sf6::kRowBytes) * 2;
      buf[i] = sf6::pack(pattern(x, y), pattern(x + 1, y));
    }
    return true;
  }
};
}  // namespace

TEST(rotated_source_maps_every_pixel) {
  static uint8_t band[48 / 2 * 720];
  static uint8_t chunk[4096];
  for (int m = 1; m <= 2; m++) {
    PatternSource src;
    RotatedSource rot(src, (RotatedSource::Mode)m, band, 48);
    uint32_t bad = 0;
    for (uint32_t off = 0; off < sf6::kPixelBytes; off += sizeof(chunk)) {
      uint32_t n = sf6::kPixelBytes - off < sizeof(chunk) ? sf6::kPixelBytes - off : sizeof(chunk);
      CHECK(rot.read(off, chunk, n));
      for (uint32_t i = 0; i < n; i++) {
        uint32_t o = off + i, line = o / 360, p = (o % 360) * 2;
        for (uint32_t k = 0; k < 2; k++) {
          uint32_t x = m == 1 ? 479 - line : line;
          uint32_t y = m == 1 ? p + k : 719 - (p + k);
          uint8_t got = k ? (chunk[i] & 0x0F) : (chunk[i] >> 4);
          if (got != pattern(x, y)) bad++;
        }
      }
    }
    CHECK_EQ(bad, 0u);
    CHECK_EQ(src.reads, 10 * 720);  // 480 / 48 bands, one read per image row each
  }
  PatternSource src;  // kNone: passthrough
  RotatedSource rot(src, RotatedSource::kNone, band, 48);
  uint8_t a[4], b[4];
  rot.read(1000, a, 4);
  src.read(1000, b, 4);
  CHECK(memcmp(a, b, 4) == 0);
}

TEST(frame_sources) {
  DemoBarsSource bars;
  uint8_t b[4];
  bars.read(0, b, 4);
  CHECK_EQ(b[0], 0x00);
  bars.read(120 * 240, b, 1);
  CHECK_EQ(b[0], 0x11);
  bars.read(sf6::kPixelBytes - 1, b, 1);
  CHECK_EQ(b[0], 0x66);

  static uint8_t strip_buf[strip::kBytes];
  memset(strip_buf, 0x33, sizeof(strip_buf));
  StripOverlaySource ov(bars, strip_buf, strip::kBytes);
  uint32_t split = sf6::kPixelBytes - strip::kBytes;  // row 660
  CHECK_EQ(split, 660u * 240u);
  uint8_t chunk[4096];
  ov.read(split - 2, chunk, 4);
  CHECK_EQ(chunk[0], 0x66);
  CHECK_EQ(chunk[1], 0x66);
  CHECK_EQ(chunk[2], 0x33);
  CHECK_EQ(chunk[3], 0x33);
}

TEST(name_list_sorting) {
  static NameList l;
  l.clear();
  l.add("b.sf6");
  l.add("A.SF6");
  l.add("c.sf6");
  l.add("a2.sf6");
  l.sort();
  CHECK(strcmp(l.at(0), "A.SF6") == 0);
  CHECK(strcmp(l.at(1), "a2.sf6") == 0);
  CHECK(strcmp(l.at(3), "c.sf6") == 0);
  CHECK_EQ(l.next(3), 0);
  CHECK_EQ(l.find("C.SF6"), 3);
  CHECK(NameList::has_ext("x.SF6", ".sf6"));
  CHECK(!NameList::has_ext("x.sf", ".sf6"));
  char too_long[60];
  memset(too_long, 'x', 59);
  too_long[59] = 0;
  CHECK(!l.add(too_long));
}

TEST(battery_percent) {
  CHECK_EQ(battery_pct(3100, 3100, 4200), 0);
  CHECK_EQ(battery_pct(4200, 3100, 4200), 100);
  CHECK_EQ(battery_pct(3650, 3100, 4200), 50);
  CHECK_EQ(battery_pct(5000, 3100, 4200), 100);
  CHECK_EQ(battery_pct(3000, 3100, 3100), 0);
}
