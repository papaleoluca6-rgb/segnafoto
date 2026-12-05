// =====================================================================================
//  Scheda: PCB Segnafoto H-02 (modulo Raytac MDBT50Q-1MV2). Fonte: ARCH §5.4 e schema H-02.
//  NON usato dal firmware Arduino: la PCB andrà su nRF Connect SDK (riga N-01), che riusa questo file.
//  Scritto in modo neutro: niente API Arduino, pin come (porta, numero) del nRF52840.
//  ⚠ = valore da verificare al bring-up.
// =====================================================================================
#pragma once

// Pin nRF52840 come numero assoluto port * 32 + pin (stessa regola di NRF_GPIO_PIN_MAP).
#define SF_GPIO(port, pin)    ((port) * 32 + (pin))
#define SF_GPIO_PORT(p)       ((p) / 32)
#define SF_GPIO_PIN(p)        ((p) % 32)
#define SF_LEVEL_LOW          0
#define SF_LEVEL_HIGH         1

// ---------------- Flash QSPI: Winbond W25Q256, 32 MB (valori per N-01, non usati da Arduino) ----------------
#define CFG_PIN_QSPI_SCK      SF_GPIO(0, 19)
#define CFG_PIN_QSPI_CSN      SF_GPIO(0, 17)
#define CFG_PIN_QSPI_IO0      SF_GPIO(0, 20)
#define CFG_PIN_QSPI_IO1      SF_GPIO(0, 21)
#define CFG_PIN_QSPI_IO2      SF_GPIO(0, 22)
#define CFG_PIN_QSPI_IO3      SF_GPIO(0, 23)
#define CFG_FLASH_TOTAL_BYTES (32UL * 1024UL * 1024UL)
#define CFG_FLASH_JEDEC_ID    0xEF4019   // EF 40 19
#define CFG_FLASH_ADDR_4BYTE  1          // oltre 16 MB servono indirizzi a 4 byte

// ---------------- Display EPD (SPI 4 fili) ----------------
#define CFG_PIN_EPD_SCK       SF_GPIO(0, 13)
#define CFG_PIN_EPD_MOSI      SF_GPIO(0, 14)
#define CFG_PIN_EPD_CS        SF_GPIO(0, 15)
#define CFG_PIN_EPD_DC        SF_GPIO(0, 16)
#define CFG_PIN_EPD_RST       SF_GPIO(0, 24)
#define CFG_PIN_EPD_BUSY      SF_GPIO(0, 25)
#define CFG_EPD_SPI_HZ        4000000UL  // ARCH §5.4
// EPD_PWR_EN attivo basso: R8 100 k pull-up (spento al reset), R22 47 k + C42 10 nF = avvio lento.
#define CFG_PIN_EPD_PWR       SF_GPIO(1, 0)
#define CFG_EPD_PWR_ON_LEVEL  SF_LEVEL_LOW
#define CFG_EPD_PWR_SETTLE_MS 2          // ⚠ stima ≈ 0,75-1,5 ms di salita (R22/C42), da misurare
// Display spento: SPI fermo e CS/DC/RST/SCK/MOSI bassi (niente alimentazione parassita dai GPIO).

// ---------------- I2C (LIS2DW12), pull-up 10 k sulla scheda ----------------
#define CFG_PIN_I2C_SDA       SF_GPIO(0, 26)
#define CFG_PIN_I2C_SCL       SF_GPIO(0, 27)
#define CFG_PIN_ACC_INT1      SF_GPIO(0, 11)
#define CFG_ACC_I2C_ADDR      0x19       // SA0 collegato a 3V0 (datasheet ST: SA0 = 1 -> 0x19)

// ---------------- Luce (fototransistor ALS-PT19) ----------------
#define CFG_PIN_ALS_FRONT     SF_GPIO(0, 2)   // AIN0
#define CFG_PIN_ALS_BACK      SF_GPIO(0, 3)   // AIN1
#define CFG_PIN_ALS_EN        SF_GPIO(0, 28)

// ---------------- Batteria ----------------
// Partitore R5/R6 10 M / 10 M sempre collegato (nessun pin di abilitazione: CFG_PIN_VBAT_EN non definito),
// C6 su VBAT_SENSE. Con 10 M di sorgente serve un tempo di acquisizione ADC lungo.
#define CFG_PIN_VBAT          SF_GPIO(0, 31)  // AIN7
#define CFG_VBAT_DIVIDER_NUM  2               // Vbat = Vadc * 2
#define CFG_VBAT_DIVIDER_DEN  1
#define CFG_VBAT_ADC_TACQ_US  40              // ⚠ tempo di acquisizione SAADC, da verificare al bring-up

// ---------------- Tasti (verso GND, pull-up interni) ----------------
#define CFG_PIN_BTN_MODE      SF_GPIO(1, 2)
#define CFG_PIN_BTN_NEXT      SF_GPIO(1, 4)
#define CFG_PIN_BTN_ACTION    SF_GPIO(1, 6)

// ---------------- Carica (MCP73831 STAT) ----------------
// Partitore R20 82 k / R21 100 k, nessun pull-up: NON usare il pull-up interno; valido solo con VBUS presente.
#define CFG_PIN_CHG_STAT      SF_GPIO(1, 9)
#define CFG_CHG_STAT_PULL     0

// ---------------- Buzzer (DNP: non montato) ----------------
#define CFG_PIN_BUZZER_A      SF_GPIO(0, 6)
#define CFG_PIN_BUZZER_B      SF_GPIO(0, 8)
#define CFG_BUZZER_FITTED     0

// ---------------- Pin riservati ----------------
// P0.09 / P0.10 = antenna NFC (NFC1/NFC2), P0.18 = reset.
