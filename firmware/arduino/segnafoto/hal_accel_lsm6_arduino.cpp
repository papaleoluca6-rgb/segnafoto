// hal_accel: onboard LSM6DS3TR-C (XIAO nRF52840 Sense) wake-up on motion, I2C on Wire1.
// Registers from the ST LSM6DS3TR-C datasheet (register map) and AN5130 (wake-up interrupt).
#include <Wire.h>
#include <segnafoto.h>

#include "config.h"

#if CFG_ACCEL_LSM6DS3TRC

namespace hal {
namespace accel {

// ⚠ to verify on the part.
static const uint8_t kWhoAmI = 0x0F, kWhoAmIValue = 0x6A;
static const uint8_t kWakeUpSrc = 0x1B, kCtrl1Xl = 0x10, kCtrl3C = 0x12, kCtrl6C = 0x15;
static const uint8_t kTapCfg = 0x58, kWakeUpThs = 0x5B, kWakeUpDur = 0x5C, kMd1Cfg = 0x5E;
static const uint8_t kCtrl3BduIncr = 0x44;     // BDU | IF_INC, INT active high, push-pull
static const uint8_t kCtrl6XlLowPower = 0x10;  // XL_HM_MODE: high-performance off
static const uint8_t kTapCfgWake = 0x91;       // INTERRUPTS_ENABLE | SLOPE_FDS (AN5130) | LIR latched ⚠
static const uint8_t kInt1Wu = 0x20;           // MD1_CFG.INT1_WU

static volatile bool s_irq;

static void on_irq() {
  s_irq = true;
  hal::time::signal_event();
}

static bool wr(uint8_t reg, uint8_t val) {
  Wire1.beginTransmission(CFG_ACC_I2C_ADDR);
  Wire1.write(reg);
  Wire1.write(val);
  return Wire1.endTransmission() == 0;
}

static int rd(uint8_t reg) {
  Wire1.beginTransmission(CFG_ACC_I2C_ADDR);
  Wire1.write(reg);
  if (Wire1.endTransmission(false) != 0) return -1;
  if (Wire1.requestFrom((uint8_t)CFG_ACC_I2C_ADDR, (uint8_t)1) != 1) return -1;
  return Wire1.read();
}

bool begin() {
  // The sensor is powered from a GPIO: high drive, as in Seeed's LSM6DS3 library. With
  // standard drive the supply sags and the first I2C transfer hangs the TWIM.
  nrf_gpio_cfg(g_ADigitalPinMap[CFG_PIN_ACC_PWR], NRF_GPIO_PIN_DIR_OUTPUT,
               NRF_GPIO_PIN_INPUT_DISCONNECT, NRF_GPIO_PIN_NOPULL, NRF_GPIO_PIN_H0H1,
               NRF_GPIO_PIN_NOSENSE);
  digitalWrite(CFG_PIN_ACC_PWR, HIGH);
  delay(CFG_ACC_POWER_UP_MS);
  Wire1.begin();
  pinMode(CFG_PIN_ACC_INT1, INPUT);
  if (rd(kWhoAmI) != kWhoAmIValue) return false;
  bool ok = wr(kCtrl3C, kCtrl3BduIncr);
  ok &= wr(kCtrl6C, kCtrl6XlLowPower);
  ok &= wr(kCtrl1Xl, (uint8_t)((CFG_ACC_LSM6_ODR_BITS & 0x0F) << 4));  // +-2 g, gyro stays off
  ok &= wr(kWakeUpThs, (uint8_t)(CFG_ACC_WAKE_THS & 0x3F));
  ok &= wr(kWakeUpDur, (uint8_t)((CFG_ACC_WAKE_DUR & 0x03) << 5));
  ok &= wr(kTapCfg, kTapCfgWake);
  ok &= wr(kMd1Cfg, kInt1Wu);
  rd(kWakeUpSrc);
  attachInterrupt(digitalPinToInterrupt(CFG_PIN_ACC_INT1), on_irq, RISING);
  return ok;
}

bool take_motion() {
  if (!s_irq) return false;
  s_irq = false;
  rd(kWakeUpSrc);  // clears the latched interrupt
  return true;
}

}  // namespace accel
}  // namespace hal

#endif  // CFG_ACCEL_LSM6DS3TRC
