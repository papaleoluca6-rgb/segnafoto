// hal_nfc: NFC-A Type 2 Tag emulation on the nRF52840 NFCT peripheral (registers, no
// library in the core). Read only, one NDEF URI record. Field detection wakes the loop.
// ⚠ untested on hardware: check with a phone in F-07 (nRF52840 NFCT errata included).
#include <nrf_nvic.h>
#include <nrf_soc.h>
#include <segnafoto.h>

#include "config.h"

namespace {

const uint8_t kCmdRead = 0x30;   // T2T READ: returns 16 bytes (4 pages)
const uint8_t kCmdHalt = 0x50;   // ISO 14443-3 HLTA
const uint8_t kNak = 0x0;        // 4 bit NAK
const uint8_t kNordicMfr = 0x5F; // ⚠ first UID byte (manufacturer code used by Nordic tags)
const uint32_t kHfclkPolls = 20000;  // upper bound of the HFXO start wait

uint8_t g_mem[128];
size_t g_mem_len;
uint8_t g_rx[16];
uint8_t g_tx[16];
volatile bool g_field;
bool g_hfclk;
bool g_idle_after_tx;  // a NAK puts a T2T back to IDLE (the reader re-selects with WUPA/REQA)

void hfclk_on() {
  if (!g_hfclk) {
    sd_clock_hfclk_request();
    g_hfclk = true;
  }
  uint32_t running = 0;
  // Bounded wait in the IRQ: HFXO starts in well under 1 ms. ⚠ move out of the IRQ if it hurts BLE.
  for (uint32_t i = 0; i < kHfclkPolls && !running; i++) sd_clock_hfclk_is_running(&running);
}

void hfclk_off() {
  if (g_hfclk) {
    sd_clock_hfclk_release();
    g_hfclk = false;
  }
}

void rx_enable() {
  g_idle_after_tx = false;
  NRF_NFCT->PACKETPTR = (uint32_t)g_rx;
  NRF_NFCT->MAXLEN = sizeof(g_rx);
  NRF_NFCT->RXD.FRAMECONFIG = NFCT_RXD_FRAMECONFIG_PARITY_Msk | NFCT_RXD_FRAMECONFIG_SOF_Msk |
                              NFCT_RXD_FRAMECONFIG_CRCMODERX_Msk;
  NRF_NFCT->TASKS_ENABLERXDATA = 1;
}

void tx_bytes(size_t n) {
  NRF_NFCT->PACKETPTR = (uint32_t)g_tx;
  NRF_NFCT->TXD.AMOUNT = (uint32_t)n << NFCT_TXD_AMOUNT_TXDATABYTES_Pos;
  NRF_NFCT->TXD.FRAMECONFIG = NFCT_TXD_FRAMECONFIG_PARITY_Msk |
                              NFCT_TXD_FRAMECONFIG_DISCARDMODE_Msk |
                              NFCT_TXD_FRAMECONFIG_SOF_Msk | NFCT_TXD_FRAMECONFIG_CRCMODETX_Msk;
  NRF_NFCT->TASKS_STARTTX = 1;
}

void tx_nak() {
  g_idle_after_tx = true;
  g_tx[0] = kNak;
  NRF_NFCT->PACKETPTR = (uint32_t)g_tx;
  NRF_NFCT->TXD.AMOUNT = 4u << NFCT_TXD_AMOUNT_TXDATABITS_Pos;  // 4 bits, no parity, no CRC
  NRF_NFCT->TXD.FRAMECONFIG = NFCT_TXD_FRAMECONFIG_SOF_Msk;
  NRF_NFCT->TASKS_STARTTX = 1;
}

void handle_frame() {
  const uint32_t errors = NFCT_FRAMESTATUS_RX_CRCERROR_Msk | NFCT_FRAMESTATUS_RX_PARITYSTATUS_Msk |
                          NFCT_FRAMESTATUS_RX_OVERRUN_Msk;
  uint32_t status = NRF_NFCT->FRAMESTATUS.RX;
  uint32_t n = (NRF_NFCT->RXD.AMOUNT & NFCT_RXD_AMOUNT_RXDATABYTES_Msk) >>
               NFCT_RXD_AMOUNT_RXDATABYTES_Pos;
  if (status & errors) {
    NRF_NFCT->FRAMESTATUS.RX = errors;
    rx_enable();
    return;
  }
  if (n >= 2 && g_rx[0] == kCmdRead) {
    size_t start = (size_t)g_rx[1] * 4;
    for (size_t i = 0; i < 16; i++) g_tx[i] = g_mem[(start + i) % g_mem_len];  // wraps like T2T
    tx_bytes(16);
  } else if (n >= 1 && g_rx[0] == kCmdHalt) {
    NRF_NFCT->TASKS_GOSLEEP = 1;
  } else {
    tx_nak();  // writes and other commands are refused
  }
}

}  // namespace

extern "C" void NFCT_IRQHandler(void) {
  if (NRF_NFCT->EVENTS_FIELDDETECTED) {
    NRF_NFCT->EVENTS_FIELDDETECTED = 0;
    g_field = true;
    hfclk_on();
    NRF_NFCT->TASKS_ACTIVATE = 1;
    hal::time::signal_event();
  }
  if (NRF_NFCT->EVENTS_FIELDLOST) {
    NRF_NFCT->EVENTS_FIELDLOST = 0;
    hfclk_off();
    g_idle_after_tx = false;
    NRF_NFCT->TASKS_SENSE = 1;
  }
  if (NRF_NFCT->EVENTS_SELECTED) {
    NRF_NFCT->EVENTS_SELECTED = 0;
    rx_enable();
  }
  if (NRF_NFCT->EVENTS_RXFRAMEEND) {
    NRF_NFCT->EVENTS_RXFRAMEEND = 0;
    handle_frame();
  }
  if (NRF_NFCT->EVENTS_TXFRAMEEND) {
    NRF_NFCT->EVENTS_TXFRAMEEND = 0;
    if (g_idle_after_tx) {
      g_idle_after_tx = false;
      NRF_NFCT->TASKS_GOIDLE = 1;  // collision resolution again in hardware
    } else {
      rx_enable();
    }
  }
  if (NRF_NFCT->EVENTS_RXERROR) {
    NRF_NFCT->EVENTS_RXERROR = 0;
    NRF_NFCT->FRAMESTATUS.RX = 0xFFFFFFFF;
    rx_enable();
  }
  if (NRF_NFCT->EVENTS_ERROR) {
    NRF_NFCT->EVENTS_ERROR = 0;
    NRF_NFCT->ERRORSTATUS = 0xFFFFFFFF;
  }
}

namespace hal {
namespace nfc {

bool begin(const char* uri) {
  if ((NRF_UICR->NFCPINS & UICR_NFCPINS_PROTECT_Msk) == 0) {
    hal::log("nfc: UICR sets P0.09/P0.10 as GPIO, NFC disabled\n");
    return false;
  }
  uint8_t uid[ndef::kUidLen];
  uint32_t id0 = NRF_FICR->DEVICEID[0], id1 = NRF_FICR->DEVICEID[1];
  uid[0] = kNordicMfr;
  uid[1] = (uint8_t)id0;
  uid[2] = (uint8_t)(id0 >> 8);
  uid[3] = (uint8_t)(id0 >> 16);
  uid[4] = (uint8_t)(id0 >> 24);
  uid[5] = (uint8_t)id1;
  uid[6] = (uint8_t)(id1 >> 8);
  g_mem_len = ndef::build_t2t_image(uid, uri, g_mem, sizeof(g_mem));
  if (g_mem_len == 0) return false;

  // ⚠ byte order of the double size NFCID1 as in Nordic's nrfx_nfct driver.
  NRF_NFCT->NFCID1_2ND_LAST = ((uint32_t)uid[0] << 16) | ((uint32_t)uid[1] << 8) | uid[2];
  NRF_NFCT->NFCID1_LAST = ((uint32_t)uid[3] << 24) | ((uint32_t)uid[4] << 16) |
                          ((uint32_t)uid[5] << 8) | uid[6];
  NRF_NFCT->SENSRES = (NFCT_SENSRES_NFCIDSIZE_NFCID1Double << NFCT_SENSRES_NFCIDSIZE_Pos) |
                      (NFCT_SENSRES_BITFRAMESDD_SDD00100 << NFCT_SENSRES_BITFRAMESDD_Pos);
  NRF_NFCT->SELRES = 0;  // protocol: Type 2 Tag
  // Reply window: WindowGrid (reset value) sends on the first grid slot after STARTTX, up to
  // FRAMEDELAYMAX. The reset value (~302 us) is often missed when the SoftDevice delays this IRQ.
  NRF_NFCT->FRAMEDELAYMODE = NFCT_FRAMEDELAYMODE_FRAMEDELAYMODE_WindowGrid;
  NRF_NFCT->FRAMEDELAYMAX = CFG_NFC_FDT_MAX_FC & NFCT_FRAMEDELAYMAX_FRAMEDELAYMAX_Msk;
  NRF_NFCT->INTENSET = NFCT_INTENSET_FIELDDETECTED_Msk | NFCT_INTENSET_FIELDLOST_Msk |
                       NFCT_INTENSET_SELECTED_Msk | NFCT_INTENSET_RXFRAMEEND_Msk |
                       NFCT_INTENSET_TXFRAMEEND_Msk | NFCT_INTENSET_RXERROR_Msk |
                       NFCT_INTENSET_ERROR_Msk;
  sd_nvic_SetPriority(NFCT_IRQn, CFG_NFC_IRQ_PRIORITY);
  sd_nvic_ClearPendingIRQ(NFCT_IRQn);
  sd_nvic_EnableIRQ(NFCT_IRQn);
  NRF_NFCT->TASKS_SENSE = 1;
  return true;
}

bool take_field() {
  if (!g_field) return false;
  g_field = false;
  return true;
}

}  // namespace nfc
}  // namespace hal
