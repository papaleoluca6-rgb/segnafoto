// hal_accel: LIS2DW12 wake-up on motion (I2C).
#include <Wire.h>
#include <segnafoto.h>

#include "config.h"

#if !CFG_ACCEL_LSM6DS3TRC  // boards with the onboard LSM6DS3TR-C use hal_accel_lsm6_arduino.cpp

namespace hal {
namespace accel {

// LIS2DW12 registers (ST datasheet, register map). ⚠ to verify on the part in F-04.
static const uint8_t kWhoAmI = 0x0F, kWhoAmIValue = 0x44;
static const uint8_t kCtrl1 = 0x20, kCtrl2 = 0x21, kCtrl3 = 0x22, kCtrl4Int1 = 0x23;
static const uint8_t kCtrl6 = 0x25, kWakeThs = 0x34, kWakeDur = 0x35, kAllIntSrc = 0x3B;
static const uint8_t kCtrl7 = 0x3F;
static const uint8_t kCtrl2BduIncr = 0x0C;     // BDU | IF_ADD_INC
static const uint8_t kCtrl3Latched = 0x10;     // LIR: latched interrupt, active high
static const uint8_t kInt1WakeUp = 0x20;       // INT1_WU
static const uint8_t kCtrl7IntEnable = 0x20;   // INTERRUPTS_ENABLE

static volatile bool s_irq;

static void on_irq() {
  s_irq = true;
  hal::time::signal_event();
}

static bool wr(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(CFG_ACC_I2C_ADDR);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static int rd(uint8_t reg) {
  Wire.beginTransmission(CFG_ACC_I2C_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom((uint8_t)CFG_ACC_I2C_ADDR, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

bool begin() {
  Wire.begin();
  pinMode(CFG_PIN_ACC_INT1, INPUT);
  if (rd(kWhoAmI) != kWhoAmIValue) return false;
  bool ok = wr(kCtrl2, kCtrl2BduIncr);
  ok &= wr(kCtrl6, 0x00);                                    // +-2 g, low noise off
  ok &= wr(kCtrl1, (uint8_t)((CFG_ACC_ODR_BITS & 0x0F) << 4));  // low power mode 1
  ok &= wr(kWakeThs, (uint8_t)(CFG_ACC_WAKE_THS & 0x3F));
  ok &= wr(kWakeDur, (uint8_t)((CFG_ACC_WAKE_DUR & 0x03) << 5));
  ok &= wr(kCtrl3, kCtrl3Latched);
  ok &= wr(kCtrl4Int1, kInt1WakeUp);
  ok &= wr(kCtrl7, kCtrl7IntEnable);
  rd(kAllIntSrc);
  attachInterrupt(digitalPinToInterrupt(CFG_PIN_ACC_INT1), on_irq, RISING);
  return ok;
}

bool take_motion() {
  if (!s_irq) return false;
  s_irq = false;
  rd(kAllIntSrc);  // clears the latched interrupt
  return true;
}

}  // namespace accel
}  // namespace hal

#endif  // !CFG_ACCEL_LSM6DS3TRC
