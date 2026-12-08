// hal_ble: Bluefruit peripheral with the photo service (CTRL write+notify, DATA write).
// Writes arrive in the BLE task: they are copied into a queue and handled by the main loop.
#include <bluefruit.h>
#include <segnafoto.h>

#include "config.h"

namespace hal {
namespace ble {

static BLEService* s_svc;
static BLECharacteristic* s_ctrl;
static BLECharacteristic* s_data;

static Packet s_queue[CFG_BLE_RX_SLOTS];
// Contract revision 2: the page sends at most 16 KB beyond the last 0x90, so the queue
// must hold 16 KB + 1 packet (one slot always stays empty in this ring).
static_assert((CFG_BLE_RX_SLOTS - 1) * (kMaxPacket - 4) >= 16384 + (kMaxPacket - 4),
              "BLE queue smaller than the 16 KB flow control window");
static volatile uint16_t s_head, s_tail;  // single producer (BLE task), single consumer
static volatile bool s_overflow;
static volatile bool s_disconnected;

static void push(Channel ch, const uint8_t* data, uint16_t len) {
  uint16_t next = (uint16_t)((s_head + 1) % CFG_BLE_RX_SLOTS);
  if (next == s_tail) {
    s_overflow = true;
    return;
  }
  if (len > kMaxPacket) len = kMaxPacket;
  s_queue[s_head].ch = ch;
  s_queue[s_head].len = len;
  memcpy(s_queue[s_head].data, data, len);
  __DMB();
  s_head = next;
  hal::time::signal_event();
}

static void on_ctrl(uint16_t, BLECharacteristic*, uint8_t* data, uint16_t len) {
  push(Channel::kCtrl, data, len);
}

static void on_data(uint16_t, BLECharacteristic*, uint8_t* data, uint16_t len) {
  push(Channel::kData, data, len);
}

static void on_disconnect(uint16_t, uint8_t) {
  s_disconnected = true;
  hal::time::signal_event();
}

bool begin(const char* name_prefix) {
  static uint8_t svc_uuid[16], ctrl_uuid[16], data_uuid[16];
  if (!proto::uuid_to_le(proto::kServiceUuid, svc_uuid) ||
      !proto::uuid_to_le(proto::kCtrlUuid, ctrl_uuid) ||
      !proto::uuid_to_le(proto::kDataUuid, data_uuid)) {
    return false;
  }
  static BLEService svc(svc_uuid);
  static BLECharacteristic ctrl(ctrl_uuid);
  static BLECharacteristic data(data_uuid);
  s_svc = &svc;
  s_ctrl = &ctrl;
  s_data = &data;

  Bluefruit.configPrphBandwidth(BANDWIDTH_MAX);  // MTU 247 (contract section 4), larger queues
  if (!Bluefruit.begin()) return false;
  Bluefruit.setTxPower(CFG_BLE_TX_POWER);
  Bluefruit.autoConnLed(false);

  uint8_t mac[6];
  Bluefruit.getAddr(mac);  // mac[0] = least significant byte
  char name[32];
  snprintf(name, sizeof(name), "%s%02X%02X", name_prefix, mac[1], mac[0]);
  Bluefruit.setName(name);
  hal::log("ble: %s\n", name);
  Bluefruit.Periph.setDisconnectCallback(on_disconnect);

  svc.begin();
  ctrl.setProperties(CHR_PROPS_WRITE | CHR_PROPS_NOTIFY);
  ctrl.setPermission(SECMODE_OPEN, SECMODE_OPEN);
  ctrl.setMaxLen(kMaxPacket);
  ctrl.setWriteCallback(on_ctrl);
  ctrl.begin();
  data.setProperties(CHR_PROPS_WRITE | CHR_PROPS_WRITE_WO_RESP);
  data.setPermission(SECMODE_OPEN, SECMODE_OPEN);
  data.setMaxLen(kMaxPacket);
  data.setWriteCallback(on_data);
  data.begin();

  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addService(svc);
  Bluefruit.ScanResponse.addName();
  Bluefruit.Advertising.restartOnDisconnect(false);  // the app decides (light), see advertise()
  Bluefruit.Advertising.setInterval(CFG_BLE_ADV_FAST_UNITS, CFG_BLE_ADV_SLOW_UNITS);
  Bluefruit.Advertising.setFastTimeout(CFG_BLE_ADV_FAST_S);
  return true;
}

void advertise(bool on) {
  if (on) {
    if (Bluefruit.connected() || Bluefruit.Advertising.isRunning()) return;
    Bluefruit.Advertising.start(0);  // 0 = no timeout: it runs until advertise(false)
  } else if (Bluefruit.Advertising.isRunning()) {
    Bluefruit.Advertising.stop();
  }
}

bool connected() { return Bluefruit.connected() > 0; }

bool take_disconnect() {
  if (s_overflow) {
    s_overflow = false;
    hal::log("ble: rx queue overflow\n");
  }
  if (!s_disconnected) return false;
  s_disconnected = false;
  s_tail = s_head;  // drop packets of the old connection
  return true;
}

bool pop(Packet* out) {
  if (s_tail == s_head) return false;
  *out = s_queue[s_tail];
  __DMB();
  s_tail = (uint16_t)((s_tail + 1) % CFG_BLE_RX_SLOTS);
  return true;
}

uint16_t max_data_payload() {
  const uint16_t kAttHeader = 3, kOffsetField = 4;
  uint16_t mtu = 0;
  if (Bluefruit.connected()) {
    BLEConnection* c = Bluefruit.Connection(Bluefruit.connHandle());
    if (c) mtu = c->getMtu();
  }
  if (mtu <= kAttHeader + kOffsetField) return 0;
  uint16_t n = (uint16_t)(mtu - kAttHeader - kOffsetField);
  return n > kMaxPacket - kOffsetField ? (uint16_t)(kMaxPacket - kOffsetField) : n;
}

bool notify(const uint8_t* data, size_t len) {
  return s_ctrl && s_ctrl->notify(data, (uint16_t)len);
}

}  // namespace ble
}  // namespace hal
