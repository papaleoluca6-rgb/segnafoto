#include "ble_proto.h"

#include <string.h>

#include "crc32.h"
#include "sf6.h"

namespace proto {

const char kServiceUuid[] = "9809e96b-442c-491c-af26-955451831c75";
const char kCtrlUuid[] = "d0b625a0-ea31-485d-a729-3238439e86c4";
const char kDataUuid[] = "10e77dc1-dc65-4da9-aaee-e442e230c748";

static int hex_val(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool uuid_to_le(const char* text, uint8_t out[16]) {
  uint8_t be[16];
  int n = 0;
  for (const char* p = text; *p; p++) {
    if (*p == '-') continue;
    int v = hex_val(*p);
    if (v < 0 || n >= 32) return false;
    if (n % 2 == 0) be[n / 2] = (uint8_t)(v << 4);
    else be[n / 2] |= (uint8_t)v;
    n++;
  }
  if (n != 32) return false;
  for (int i = 0; i < 16; i++) out[i] = be[15 - i];
  return true;
}

static uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void wr16(uint8_t* p, uint16_t v) {
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
}
static void wr32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

void Handler::reset() {
  active_ = false;
  error_ = false;
  in_order_ = true;
  expected_ = 0;
  next_offset_ = 0;
  received_ = 0;
  running_crc_ = 0;
  next_progress_ = kProgressStep;
}

void Handler::on_disconnect() {
  if (active_) store_.abort();
  reset();
}

Result Handler::finish(uint32_t crc, uint16_t* count) {
  if (error_) return kUnknown;
  if (next_offset_ != expected_ || received_ < expected_) return kBadLength;

  uint32_t actual = running_crc_;
  if (!in_order_) {
    // Out of order writes: compute the CRC by reading the stored file back.
    uint8_t buf[256];
    actual = 0;
    for (uint32_t off = 0; off < expected_; off += sizeof(buf)) {
      uint32_t n = expected_ - off < sizeof(buf) ? expected_ - off : (uint32_t)sizeof(buf);
      if (!store_.read(off, buf, n)) return kUnknown;
      actual = crc32_update(actual, buf, n);
    }
  }
  if (actual != crc) return kBadCrc;

  uint8_t hdr[sf6::kHeaderBytes];
  if (!store_.read(0, hdr, sizeof(hdr))) return kUnknown;
  if (sf6::parse_header(hdr, sizeof(hdr), 0) != sf6::HeaderError::kOk) return kBadFormat;
  return store_.commit(count);
}

size_t Handler::on_ctrl(const uint8_t* d, size_t len, uint8_t* r) {
  if (len < 1) return 0;
  const uint8_t op = d[0];
  r[0] = (uint8_t)(op | kReplyBit);

  switch (op) {
    case kBeginPhoto: {
      // Reply: 0x81 + result + u16 max DATA payload (revision 2).
      wr16(r + 2, dev_.max_data_payload());
      if (len < 6) { r[1] = kUnknown; return 4; }
      if (active_) { r[1] = kBusy; return 4; }
      uint32_t total = rd32(d + 1);
      uint8_t album = d[5];
      if (total != sf6::kFileBytes) { r[1] = kBadLength; return 4; }
      Result res = store_.begin(total, album);
      if (res == kOk) {
        reset();
        active_ = true;
        expected_ = total;
      }
      r[1] = res;
      return 4;
    }
    case kEndPhoto: {
      uint16_t count = 0;
      Result res;
      if (len < 5) {
        res = kUnknown;
      } else if (!active_) {
        res = kUnknown;
      } else {
        res = finish(rd32(d + 1), &count);
        if (res != kOk) store_.abort();
        reset();
      }
      r[1] = res;
      wr16(r + 2, count);
      return 4;
    }
    case kSetTime: {
      if (len < 7) { r[1] = kUnknown; return 2; }
      int16_t tz = (int16_t)rd16(d + 5);
      r[1] = dev_.set_time(rd32(d + 1), tz) ? kOk : kUnknown;
      return 2;
    }
    case kGetStats: {
      StatsReply s;
      memset(&s, 0, sizeof(s));
      dev_.get_stats(&s);
      wr16(r + 1, s.today_min);
      wr32(r + 3, s.book_min);
      wr16(r + 7, s.streak_days);
      r[9] = s.battery_pct;
      return 10;
    }
    case kSetBook: {
      if (len < 5) { r[1] = kUnknown; return 2; }
      size_t tlen = len - 5;
      if (tlen > kTitleMax) { r[1] = kBadLength; return 2; }
      r[1] = dev_.set_book(rd16(d + 1), rd16(d + 3), (const char*)(d + 5), tlen) ? kOk : kUnknown;
      return 2;
    }
    case kGetBook: {
      uint16_t pages = 0, page = 0;
      size_t n = dev_.get_book(&pages, &page, (char*)(r + 5));
      if (n > kTitleMax) n = kTitleMax;
      wr16(r + 1, pages);
      wr16(r + 3, page);
      return 5 + n;
    }
    case kShow:
      r[1] = (len < 2 || d[1] > 1) ? kUnknown : active_ ? kBusy : dev_.request_show(d[1]);
      return 2;
    case kAbort:
      if (active_) store_.abort();
      reset();
      r[1] = kOk;
      return 2;
    default:
      r[1] = kUnknown;
      return 2;
  }
}

size_t Handler::on_data(const uint8_t* d, size_t len, uint8_t* notify) {
  if (!active_ || len < 4) return 0;
  uint32_t off = rd32(d);
  const uint8_t* payload = d + 4;
  uint32_t n = (uint32_t)(len - 4);
  if (n == 0) return 0;
  if (off > expected_ || n > expected_ - off) {
    error_ = true;
    return 0;
  }
  if (!store_.write(off, payload, n)) {
    error_ = true;
    return 0;
  }
  if (off == next_offset_ && in_order_) {
    running_crc_ = crc32_update(running_crc_, payload, n);
  } else {
    in_order_ = false;
  }
  if (off + n > next_offset_) next_offset_ = off + n;
  received_ += n;

  if (received_ >= next_progress_) {
    while (next_progress_ <= received_) next_progress_ += kProgressStep;
    notify[0] = kProgress;
    wr32(notify + 1, received_);
    return 5;
  }
  return 0;
}

}  // namespace proto
