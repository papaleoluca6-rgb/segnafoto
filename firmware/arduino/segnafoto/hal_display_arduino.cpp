// hal_display: JD7601 panel (osptek EPD037A02) over 4-wire SPI. Sequence ported from the
// osptek example esp32s3-jd7601-spi-bringup (github.com/osptek/display-epd-3.7inch-480x720).
#include <SPI.h>
#include <segnafoto.h>

#include "config.h"

namespace hal {
namespace display {

static const uint8_t kInitSeq[] = CFG_EPD_INIT_SEQ;
static const uint8_t kColorLut[16] = CFG_EPD_COLOR_LUT;
static uint8_t s_byte_lut[256];             // file byte (2 px) -> controller byte
static uint8_t s_chunk[CFG_EPD_CHUNK_BYTES];
static uint8_t s_band[CFG_EPD_BAND_LINES / 2 * RotatedSource::kLinePixels];  // rotation cache
static_assert(RotatedSource::kLines % CFG_EPD_BAND_LINES == 0 && CFG_EPD_BAND_LINES % 2 == 0,
              "band lines must be even and divide 480");
static const SPISettings kSpi(CFG_EPD_SPI_HZ, MSBFIRST, SPI_MODE0);

static void power(bool on) {
#if CFG_PIN_EPD_PWR >= 0
  digitalWrite(CFG_PIN_EPD_PWR, on ? CFG_EPD_PWR_ON_LEVEL : !CFG_EPD_PWR_ON_LEVEL);
#else
  (void)on;
#endif
}

static bool s_spi_on = false;
static BusyHook s_hook = nullptr;
static void* s_hook_ctx = nullptr;

void set_busy_hook(BusyHook fn, void* ctx) {
  s_hook = fn;
  s_hook_ctx = ctx;
}

// Display off: SPI stopped and every line driven low, so no GPIO feeds the panel parasitically.
static void bus_off() {
  if (s_spi_on) SPI.end();  // nrfx asserts on uninit of a driver never started
  s_spi_on = false;
  const uint8_t pins[] = {CFG_PIN_EPD_CS, CFG_PIN_EPD_DC, CFG_PIN_EPD_RST, CFG_PIN_EPD_SCK,
                          CFG_PIN_EPD_MOSI};
  for (uint8_t p : pins) {
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
  power(false);
}

// Power on, wait for the supply to rise, then idle levels and SPI (reset follows).
static void bus_on() {
  power(true);
  delay(CFG_EPD_PWR_SETTLE_MS);
  digitalWrite(CFG_PIN_EPD_CS, HIGH);
  digitalWrite(CFG_PIN_EPD_DC, HIGH);
  digitalWrite(CFG_PIN_EPD_RST, HIGH);
#ifdef CFG_PIN_SPI_MISO
  SPI.setPins(CFG_PIN_SPI_MISO, CFG_PIN_EPD_SCK, CFG_PIN_EPD_MOSI);  // keep MISO off a button pin
#endif
  SPI.begin();
  s_spi_on = true;
}

static void send_cmd(uint8_t cmd) {
  SPI.beginTransaction(kSpi);
  digitalWrite(CFG_PIN_EPD_DC, LOW);
  digitalWrite(CFG_PIN_EPD_CS, LOW);
  SPI.transfer(cmd);
  digitalWrite(CFG_PIN_EPD_CS, HIGH);
  SPI.endTransaction();
}

static void send_data(const uint8_t* buf, size_t len) {
  SPI.beginTransaction(kSpi);
  digitalWrite(CFG_PIN_EPD_DC, HIGH);
  digitalWrite(CFG_PIN_EPD_CS, LOW);
  SPI.transfer(buf, nullptr, len);  // buf must be in RAM (EasyDMA)
  digitalWrite(CFG_PIN_EPD_CS, HIGH);
  SPI.endTransaction();
}

static void send_byte(uint8_t b) {
  s_chunk[0] = b;
  send_data(s_chunk, 1);
}

// Waits for BUSY to report idle; never a fixed delay in place of BUSY.
static bool wait_busy() {
  uint32_t t0 = millis();
  while (digitalRead(CFG_PIN_EPD_BUSY) != CFG_EPD_BUSY_IDLE) {
    if (millis() - t0 > CFG_EPD_BUSY_TIMEOUT_MS) {
      hal::log("epd: BUSY timeout\n");
      return false;
    }
    if (s_hook) s_hook(s_hook_ctx);
    delay(CFG_EPD_BUSY_POLL_MS);
  }
  return true;
}

static bool reset_and_init() {
  for (uint8_t i = 0; i < CFG_EPD_RST_PULSES; i++) {
    digitalWrite(CFG_PIN_EPD_RST, LOW);
    delay(CFG_EPD_RST_LOW_MS);
    digitalWrite(CFG_PIN_EPD_RST, HIGH);
    delay(CFG_EPD_RST_HIGH_MS);
  }
  if (!wait_busy()) return false;
  delay(CFG_EPD_SETTLE_MS);
  for (size_t i = 0; i < sizeof(kInitSeq) && kInitSeq[i] != 0xFF;) {
    uint8_t cmd = kInitSeq[i++];
    uint8_t n = kInitSeq[i++];
    send_cmd(cmd);
    if (n) {
      memcpy(s_chunk, &kInitSeq[i], n);
      send_data(s_chunk, n);
    }
    i += n;
  }
  return true;
}

static bool refresh() {
  send_cmd(CFG_EPD_CMD_PON);
  if (!wait_busy()) return false;
  delay(CFG_EPD_SETTLE_MS);
  send_cmd(CFG_EPD_CMD_DRF);
  send_byte(CFG_EPD_DRF_DATA);
  delay(CFG_EPD_SETTLE_MS);
  if (!wait_busy()) return false;
  send_cmd(CFG_EPD_CMD_POF);
  send_byte(CFG_EPD_POF_DATA);
  if (!wait_busy()) return false;
  delay(CFG_EPD_SETTLE_MS);
  return true;
}

bool begin() {
  pinMode(CFG_PIN_EPD_BUSY, INPUT);
#if CFG_PIN_EPD_PWR >= 0
  pinMode(CFG_PIN_EPD_PWR, OUTPUT);
#endif
  for (int b = 0; b < 256; b++) {
    uint8_t left = kColorLut[b >> 4], right = kColorLut[b & 0x0F];
    s_byte_lut[b] = CFG_EPD_SWAP_NIBBLES ? sf6::pack(right, left) : sf6::pack(left, right);
  }
  bus_off();
  return true;
}

bool show(FrameSource& frame) {
  // Portrait file -> panel line order (rows of 720 px along the long side).
  RotatedSource src(frame, (RotatedSource::Mode)CFG_EPD_ROTATION, s_band, CFG_EPD_BAND_LINES);
  bus_on();
  bool ok = reset_and_init();
  if (ok) {
    send_cmd(CFG_EPD_CMD_DATA);
    ok = wait_busy();
  }
  for (uint32_t off = 0; ok && off < sf6::kPixelBytes; off += sizeof(s_chunk)) {
    uint32_t n = sf6::kPixelBytes - off;
    if (n > sizeof(s_chunk)) n = sizeof(s_chunk);
    if (!src.read(off, s_chunk, n)) {
      hal::log("epd: source read failed at %lu\n", (unsigned long)off);
      ok = false;
      break;
    }
    for (uint32_t i = 0; i < n; i++) s_chunk[i] = s_byte_lut[s_chunk[i]];
    send_data(s_chunk, n);
  }
  if (ok) ok = refresh();
  send_cmd(CFG_EPD_CMD_DSLP);
  send_byte(CFG_EPD_DSLP_DATA);
  bus_off();
  return ok;
}

}  // namespace display
}  // namespace hal
