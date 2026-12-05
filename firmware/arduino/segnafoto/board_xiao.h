// =====================================================================================
//  Scheda: Seeed XIAO nRF52840 Plus (prototipo, firmware Arduino). Incluso da config.h.
//  Numeri = pin Arduino (Dxx) del core Seeeduino:nrf52 1.1.13, NON i P0.xx del modulo MDBT50Q.
//  ⚠ = valore d'esempio o da verificare sul pezzo vero.
// =====================================================================================
#pragma once
#include <Arduino.h>

// ---------------- Pin ⚠ ----------------
// Mappa proposta: verificare con il pinout ufficiale Seeed e il variant.h del core 1.1.13
// (D11..D19 sono i pad sul retro; D16 = P0.31 è la lettura batteria: non usarlo).
#define CFG_PIN_ALS_FRONT     A0       // D0 = P0.02 (AIN0) fototransistor faccia anteriore
#define CFG_PIN_ALS_BACK      A1       // D1 = P0.03 (AIN1) fototransistor faccia posteriore
#define CFG_PIN_ALS_EN        D2       // D2 = P0.28 alimenta i fototransistor solo durante la misura
#define CFG_PIN_ACC_INT1      D3       // D3 = P0.29 INT1 del LIS2DW12 (risveglio)
// I2C: D4 = SDA (P0.04), D5 = SCL (P0.05), quelli di default di Wire
#define CFG_PIN_EPD_DC        D6       // D6 = P1.11
#define CFG_PIN_EPD_CS        D7       // D7 = P1.12
#define CFG_PIN_EPD_SCK       PIN_SPI_SCK   // D8 = P1.13 (default di SPI)
#define CFG_PIN_EPD_MOSI      PIN_SPI_MOSI  // D10 = P1.15 (default di SPI). D9 (MISO) resta libero.
#define CFG_PIN_EPD_RST       D11      // pad D11 = P0.15
#define CFG_PIN_EPD_BUSY      D12      // pad D12 = P0.19
// D13 = P1.01 libero. D14/D15 = P0.09/P0.10 = antenna NFC (non usarli come GPIO).
#define CFG_PIN_BTN_MODE      D17      // ⚠ il core 1.1.13 mappa D17 = P1.03 (Seeed lo chiama SCK1)
#define CFG_PIN_BTN_NEXT      D18      // D18 = P1.05
#define CFG_PIN_BTN_ACTION    D19      // ⚠ D19 = P1.07

// ---------------- Alimentazione display ----------------
#define CFG_PIN_EPD_PWR       -1       // ⚠ -1 = nessun interruttore (l'adattatore osptek è sempre alimentato)
#define CFG_EPD_PWR_ON_LEVEL  LOW      // usato solo se CFG_PIN_EPD_PWR >= 0
#define CFG_EPD_PWR_SETTLE_MS 2        // ⚠ attesa dopo l'accensione prima del reset (stima ≈ 1,5 ms sul PCB, da misurare)
#define CFG_EPD_SPI_HZ        2000000UL  // 2 MHz come l'esempio osptek (cavi volanti)

// ---------------- Batteria ----------------
// P0.14 (VBAT_ENABLE) basso collega il partitore a P0.31 solo durante la misura (variant.h).
#define CFG_PIN_VBAT          PIN_VBAT     // D16 = P0.31 (AIN7)
#define CFG_PIN_VBAT_EN       VBAT_ENABLE  // se non definito: partitore sempre collegato
#define CFG_VBAT_EN_LEVEL     LOW
#define CFG_VBAT_DIVIDER_NUM  1510     // ⚠ partitore XIAO 1 M + 510 k (wiki Seeed): Vbat = Vadc * 1510/510
#define CFG_VBAT_DIVIDER_DEN  510

// ---------------- Accelerometro ----------------
// ⚠ Sulla XIAO il LIS2DW12 è il breakout DFRobot SEN0405: l'indirizzo dipende da come il breakout
// collega SA0/SDO (datasheet ST: SA0 = 0 -> 0x18, SA0 = 1 -> 0x19). Controllare sul breakout.
#define CFG_ACC_I2C_ADDR      0x18

// ---------------- Flash QSPI ----------------
// Puya P25Q16H 2 MB (variant.h del core), assente dall'elenco di Adafruit_SPIFlash.
// ⚠ Valori da verificare sul datasheet Puya P25Q16H; all'avvio il firmware stampa il JEDEC letto.
#define CFG_QSPI_FLASH_DEVICE { .total_size = (1UL << 21), .start_up_time_us = 10000,         \
    .manufacturer_id = 0x85, .memory_type = 0x60, .capacity = 0x15, .max_clock_speed_mhz = 55, \
    .quad_enable_bit_mask = 0x02, .has_sector_protection = false, .supports_fast_read = true,   \
    .supports_qspi = true, .supports_qspi_writes = true, .write_status_register_split = false, \
    .single_status_byte = false, .is_fram = false }
