// =====================================================================================
//  Scheda: Seeed XIAO nRF52840 Sense (FQBN Seeeduino:nrf52:xiaonRF52840Sense). Incluso da config.h.
//  Numeri = pin Arduino del variant Seeed_XIAO_nRF52840_Sense (core 1.1.13). Solo D0-D10 sono sui bordi.
//  Accelerometro: LSM6DS3TR-C di bordo (niente LIS2DW12 esterno). ⚠ = da verificare sul pezzo vero.
// =====================================================================================
#pragma once
#include <Arduino.h>

// ---------------- Pin ⚠ (variant.cpp: Dn -> P0.xx/P1.xx) ----------------
#define CFG_PIN_ALS_FRONT     A0       // D0 = P0.02 (AIN0)
#define CFG_PIN_ALS_BACK      A1       // D1 = P0.03 (AIN1)
#define CFG_PIN_ALS_EN        -1       // nessun pin libero: collettori dei fototransistor a 3V3 fissi
#define CFG_LIGHT_SENSORS     0        // prototipo attuale: fototransistor non montati (A0/A1 flottanti)
#define CFG_PIN_EPD_BUSY      D2       // D2 = P0.28
#define CFG_PIN_EPD_RST       D3       // D3 = P0.29
#define CFG_PIN_BTN_MODE      D4       // D4 = P0.04 (I2C esterno non usato su Sense)
#define CFG_PIN_BTN_NEXT      D5       // D5 = P0.05
#define CFG_PIN_EPD_DC        D6       // D6 = P1.11
#define CFG_PIN_EPD_CS        D7       // D7 = P1.12
#define CFG_PIN_EPD_SCK       PIN_SPI_SCK   // D8 = P1.13
#define CFG_PIN_BTN_ACTION    D9       // D9 = P1.14 (sarebbe MISO: vedi CFG_PIN_SPI_MISO)
#define CFG_PIN_EPD_MOSI      PIN_SPI_MOSI  // D10 = P1.15
// SPI.begin() configura MISO come ingresso senza pull e SPI.end() lo riporta al default (disconnesso):
// su D9 cancellerebbe il pull-up del tasto. Il display non trasmette dati verso la MCU, quindi MISO va
// su un pin interno non usato: D21 = P0.16, dati del microfono PDM (spento: MIC_PWR D19 non pilotato) ⚠.
#define CFG_PIN_SPI_MISO      PIN_PDM_DIN

// ---------------- Alimentazione display ----------------
#define CFG_PIN_EPD_PWR       -1       // adattatore osptek sempre alimentato
#define CFG_EPD_PWR_ON_LEVEL  LOW      // usato solo se CFG_PIN_EPD_PWR >= 0
#define CFG_EPD_PWR_SETTLE_MS 2        // ⚠ attesa dopo l'accensione prima del reset (stima ≈ 1,5 ms sul PCB)
#define CFG_EPD_SPI_HZ        2000000UL  // 2 MHz come l'esempio osptek (cavi volanti)

// ---------------- Batteria (come la Plus: variant.h) ----------------
#define CFG_PIN_VBAT          PIN_VBAT     // D32 = P0.31 (AIN7)
#define CFG_PIN_VBAT_EN       VBAT_ENABLE  // D14 = P0.14, basso solo durante la misura
#define CFG_VBAT_EN_LEVEL     LOW
#define CFG_VBAT_DIVIDER_NUM  1510     // ⚠ partitore XIAO 1 M + 510 k (wiki Seeed): Vbat = Vadc * 1510/510
#define CFG_VBAT_DIVIDER_DEN  510

// ---------------- Accelerometro LSM6DS3TR-C di bordo (Wire1) ----------------
#define CFG_ACCEL_LSM6DS3TRC  1        // sceglie hal_accel_lsm6_arduino.cpp al posto del LIS2DW12
#define CFG_PIN_ACC_PWR       PIN_LSM6DS3TR_C_POWER  // D15 = P1.08, alto = sensore alimentato
#define CFG_PIN_ACC_INT1      PIN_LSM6DS3TR_C_INT1   // D18 = P0.11
#define CFG_ACC_I2C_ADDR      0x6A     // ⚠ SA0 = 0 sulla XIAO Sense (datasheet ST: 0x6A / 0x6B)
#define CFG_ACC_POWER_UP_MS   35       // ⚠ tempo di accensione (datasheet ST, "turn-on time")
#define CFG_ACC_LSM6_ODR_BITS 0x1      // ⚠ CTRL1_XL.ODR_XL = 0001: 12,5 Hz (low power con XL_HM_MODE = 1)

// ---------------- Flash QSPI (variant.h: P25Q16H come la Plus) ----------------
// ⚠ Valori da verificare sul datasheet Puya P25Q16H; all'avvio il firmware stampa il JEDEC letto.
#define CFG_QSPI_FLASH_DEVICE { .total_size = (1UL << 21), .start_up_time_us = 10000,         \
    .manufacturer_id = 0x85, .memory_type = 0x60, .capacity = 0x15, .max_clock_speed_mhz = 55, \
    .quad_enable_bit_mask = 0x02, .has_sector_protection = false, .supports_fast_read = true,   \
    .supports_qspi = true, .supports_qspi_writes = true, .write_status_register_split = false, \
    .single_status_byte = false, .is_fram = false }
