// BLE GATT protocol (protocol contract, section 4). Transport independent:
// feed CTRL/DATA writes, send back the returned bytes as CTRL notifications.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace proto {

enum Op : uint8_t {
  kBeginPhoto = 0x01,
  kEndPhoto = 0x02,
  kSetTime = 0x03,
  kGetStats = 0x04,
  kSetBook = 0x05,
  kAbort = 0x06,
  kGetBook = 0x07,
  kShow = 0x08,  // u8: 0 = next photo, 1 = next album (revision 3)
  kReplyBit = 0x80,
  kProgress = 0x90,
};

enum Result : uint8_t {
  kOk = 0,
  kBusy = 1,
  kBadLength = 2,
  kBadCrc = 3,
  kFull = 4,
  kUnknown = 5,
  kBadFormat = 6,  // .sf6 header not valid (revision 2)
};

// GATT UUIDs (contract section 4).
extern const char kServiceUuid[];
extern const char kCtrlUuid[];
extern const char kDataUuid[];

// "xxxxxxxx-xxxx-..." -> 16 bytes little endian (byte order used by the nRF stacks).
bool uuid_to_le(const char* text, uint8_t out[16]);

const uint32_t kProgressStep = 16384;
const size_t kTitleMax = 32;
const size_t kMaxReply = 1 + 2 + 2 + 32;  // largest reply: GET_BOOK

// Where the photo bytes go (flash file on the device, RAM in tests).
class UploadStore {
 public:
  virtual ~UploadStore() {}
  virtual Result begin(uint32_t length, uint8_t album) = 0;
  virtual bool write(uint32_t offset, const uint8_t* data, size_t len) = 0;
  virtual bool read(uint32_t offset, uint8_t* data, size_t len) = 0;
  virtual Result commit(uint16_t* photo_count) = 0;
  virtual void abort() = 0;
};

struct StatsReply {
  uint16_t today_min;
  uint32_t book_min;
  uint16_t streak_days;
  uint8_t battery_pct;
};

class DeviceApi {
 public:
  virtual ~DeviceApi() {}
  virtual bool set_time(uint32_t unix_utc, int16_t tz_offset_min) = 0;
  virtual void get_stats(StatsReply* out) = 0;
  virtual bool set_book(uint16_t pages, uint16_t page, const char* title, size_t len) = 0;
  // Title is written without NUL; returns its length (<= kTitleMax).
  virtual size_t get_book(uint16_t* pages, uint16_t* page, char* title) = 0;
  // Largest DATA payload for the current link: negotiated MTU - 3 - 4.
  virtual uint16_t max_data_payload() = 0;
  // Ask for a new picture (0 = next photo, 1 = next album). The refresh runs after the reply.
  virtual Result request_show(uint8_t what) = 0;
};

class Handler {
 public:
  Handler(UploadStore& store, DeviceApi& dev) : store_(store), dev_(dev) { reset(); }

  // CTRL write -> reply to notify (returns its length, 0 = nothing).
  size_t on_ctrl(const uint8_t* data, size_t len, uint8_t* reply);
  // DATA write -> optional progress notify (returns its length, 0 = nothing).
  size_t on_data(const uint8_t* data, size_t len, uint8_t* notify);
  bool uploading() const { return active_; }
  // Connection dropped: drop a half done upload.
  void on_disconnect();

 private:
  void reset();
  Result finish(uint32_t crc, uint16_t* count);
  UploadStore& store_;
  DeviceApi& dev_;
  bool active_;
  bool error_;
  bool in_order_;
  uint32_t expected_;
  uint32_t next_offset_;
  uint32_t received_;
  uint32_t running_crc_;
  uint32_t next_progress_;
};

}  // namespace proto
