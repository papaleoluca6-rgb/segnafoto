// Objects shared by hal_flash and hal_usb (same QSPI chip, same FAT volume).
#pragma once
#include <Adafruit_SPIFlash.h>
#include <SdFat.h>

extern Adafruit_SPIFlash g_flash;
extern FatVolume g_fat;
extern volatile bool g_fat_changed;  // set by USB flush, read by hal::flash::take_changed()
