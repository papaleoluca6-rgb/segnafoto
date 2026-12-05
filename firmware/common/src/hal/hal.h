// Thin hardware abstraction. Only these functions touch the hardware: the Arduino
// implementation lives in firmware/arduino/segnafoto/hal_*_arduino.cpp, the nRF Connect
// SDK one will replace it without changing the portable logic.
#pragma once
#include "hal_log.h"
#include "hal_time.h"
#include "hal_gpio.h"
#include "hal_adc.h"
#include "hal_accel.h"
#include "hal_display.h"
#include "hal_flash.h"
#include "hal_usb.h"
#include "hal_ble.h"
#include "hal_nfc.h"
