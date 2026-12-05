// hal_adc: light sensors and battery voltage.
#include <segnafoto.h>

#include "config.h"

namespace hal {
namespace adc {

static const int kAlsEn = CFG_PIN_ALS_EN;  // -1 = sensors always powered

void begin() {
  analogReadResolution(12);
  if (kAlsEn >= 0) {
    pinMode(kAlsEn, OUTPUT);
    digitalWrite(kAlsEn, LOW);
  }
}

void read_light(uint16_t* front, uint16_t* back) {
  if (kAlsEn >= 0) {
    digitalWrite(kAlsEn, HIGH);
    delay(CFG_ALS_SETTLE_MS);
  }
  *front = (uint16_t)analogRead(CFG_PIN_ALS_FRONT);
  *back = (uint16_t)analogRead(CFG_PIN_ALS_BACK);
  if (kAlsEn >= 0) digitalWrite(kAlsEn, LOW);
}

uint32_t battery_mv() {
#ifdef CFG_PIN_VBAT_EN
  // Divider connected only while measuring (XIAO: P0.14). The PCB has no enable pin.
  pinMode(CFG_PIN_VBAT_EN, OUTPUT);
  digitalWrite(CFG_PIN_VBAT_EN, CFG_VBAT_EN_LEVEL);
  delay(CFG_ALS_SETTLE_MS);
#endif
  uint32_t raw = (uint32_t)analogRead(CFG_PIN_VBAT);
#ifdef CFG_PIN_VBAT_EN
  digitalWrite(CFG_PIN_VBAT_EN, !CFG_VBAT_EN_LEVEL);
#endif
  uint32_t adc_mv = raw * CFG_ADC_REF_MV / 4095;
  return adc_mv * CFG_VBAT_DIVIDER_NUM / CFG_VBAT_DIVIDER_DEN;
}

}  // namespace adc
}  // namespace hal
