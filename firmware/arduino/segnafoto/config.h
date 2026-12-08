// =====================================================================================
//  Segnafoto - parametri regolabili NON legati alla scheda. Pin e valori della scheda: board_xiao.h.
//  ⚠ = valore d'esempio o da verificare sul pezzo vero. Fonti tra parentesi.
// =====================================================================================
#pragma once
#include <Arduino.h>

// Arduino gira solo sulla XIAO; la PCB (board_pcb.h) andrà su nRF Connect SDK (riga N-01).
// Scheda scelta dalla FQBN (il core definisce ARDUINO_<build.board>).
#if defined(ARDUINO_Seeed_XIAO_nRF52840_Sense)
#include "board_xiao_sense.h"   // xiaonRF52840Sense
#elif defined(ARDUINO_Seeed_XIAO_nRF52840_Plus)
#include "board_xiao.h"         // xiaonRF52840Plus
#else
#error "Scheda non supportata: usare xiaonRF52840Plus o xiaonRF52840Sense"
#endif

// ---------------- Modalità ----------------
#define CFG_DEBUG_SERIAL      1        // 1 = messaggi su USB seriale 115200 (consuma di più)
#define CFG_DEBUG_WAIT_MS     4000UL   // all'avvio aspetta il monitor seriale al massimo così (solo debug)
#ifndef CFG_DEMO                 // si può anche passare da riga di comando: -DCFG_DEMO=1
#define CFG_DEMO              0        // 1 = 6 barre di colore al posto delle foto (collaudo display)
#endif

// ---------------- Display JD7601 (codice d'esempio osptek, vedi firmware/README.md) ----------------
#define CFG_EPD_CHUNK_BYTES   4096       // blocco letto dalla flash e inviato (osptek: 4096)
#define CFG_EPD_BUSY_TIMEOUT_MS 60000UL  // osptek: 60 s
#define CFG_EPD_BUSY_POLL_MS  5          // ogni quanto si guarda BUSY (non è un ritardo fisso)
#define CFG_EPD_BUSY_IDLE     HIGH       // osptek: BUSY = 1 significa libero
// Impulso di reset dell'esempio osptek: basso 20 ms, alto 10 ms, ripetuto 2 volte, poi BUSY.
#define CFG_EPD_RST_LOW_MS    20
#define CFG_EPD_RST_HIGH_MS   10
#define CFG_EPD_RST_PULSES    2
// Pause che l'esempio osptek mette dopo alcuni passi, oltre all'attesa di BUSY. ⚠ provare a 0.
#define CFG_EPD_SETTLE_MS     10
// Sequenza di init: { comando, n. dati, dati... }, terminata da 0xFF. osptek: solo E9 01.
#define CFG_EPD_INIT_SEQ      { 0xE9, 1, 0x01,  0xFF }
// Comandi (codice osptek 3D7_E6_480x720_7601).
#define CFG_EPD_CMD_DATA      0x10       // dati immagine, 172 800 byte
#define CFG_EPD_CMD_PON       0x04       // accensione, poi BUSY
#define CFG_EPD_CMD_DRF       0x12       // refresh (dato 0x00), poi BUSY
#define CFG_EPD_DRF_DATA      0x00
#define CFG_EPD_CMD_POF       0x02       // spegnimento (dato 0x00), poi BUSY
#define CFG_EPD_POF_DATA      0x00
#define CFG_EPD_CMD_DSLP      0x07       // deep sleep (dato 0xA5)
#define CFG_EPD_DSLP_DATA     0xA5
// Indice colore del file .sf6 -> codice JD7601. osptek usa gli stessi valori (identità).
#define CFG_EPD_COLOR_LUT     { 0x0, 0x1, 0x2, 0x3, 0x1, 0x5, 0x6, 0x1, \
                                0x1, 0x1, 0x1, 0x1, 0x1, 0x1, 0x1, 0x1 }  // non usati -> bianco
#define CFG_EPD_SWAP_NIBBLES  0          // ⚠ 1 se i pixel risultano scambiati a coppie (sx/dx)
// Il JD7601 scrive righe da 720 px lungo il lato lungo (visto sul pannello 2026-12-08: una foto 480x720
// inviata così com'è appare schiacciata e ripetuta 4 volte). Il .sf6 resta verticale e il firmware lo ruota:
// 1 = alto della foto sul lato sinistro del pannello visto con il connettore in basso, 2 = verso opposto, 0 = nessuna.
#define CFG_EPD_ROTATION      1          // ⚠ verso da confermare con l'immagine di prova (freccia "ALTO")
#define CFG_EPD_BAND_LINES    48         // righe del pannello preparate per volta (RAM: 48/2*720 = 17 280 byte)

// ---------------- Luce (fototransistor ALS-PT19) ----------------
#ifndef CFG_LIGHT_SENSORS        // la scheda può dire 0 se i fototransistor non sono montati
#define CFG_LIGHT_SENSORS     1        // 0 = ingressi A0/A1 ignorati, libro sempre "chiuso"
#endif
#define CFG_LIGHT_THRESHOLD_RAW 300      // ⚠ conteggi ADC 12 bit sopra cui la faccia è "illuminata" (F-04)
#define CFG_ALS_SETTLE_MS     2          // ⚠ attesa dopo ALS_EN prima di leggere

// ---------------- Tempi macchina a stati (ARCH §7) ----------------
#define CFG_LIGHT_CONFIRM_MS  3000UL     // luce > 3 s -> READING
#define CFG_DARK_CONFIRM_MS   5000UL     // buio > 5 s -> CLOSING
#define CFG_CHECK_POLL_MS     500UL      // ⚠ misura luce durante CHECK_LIGHT
#define CFG_READING_POLL_MS   10000UL    // controllo luce ogni 10 s
#define CFG_DARK_POLL_MS      1000UL     // ⚠ misura luce mentre si conferma il buio
#define CFG_IDLE_PAUSE_MS     (120UL * 60UL * 1000UL)   // 2 h senza movimento (libro aperto) -> pausa timer (scelta Luca)
#define CFG_MAINTENANCE_MS    (24UL * 3600UL * 1000UL)  // refresh completo ogni 24 h

// ---------------- Tasti ----------------
#define CFG_BTN_DEBOUNCE_MS   30         // ⚠
#define CFG_BTN_LONG_MS       1500       // ⚠ pressione lunga = blocca foto
#define CFG_BTN_POLL_MS       10         // controllo del tasto tenuto premuto

// ---------------- Accelerometro (LIS2DW12 su Plus, LSM6DS3TR-C su Sense) ⚠ da tarare ----------------
#define CFG_ACC_ODR_BITS      0x1        // ⚠ LIS2DW12 CTRL1.ODR = 0001: 1,6 Hz in low power (Sense: board file)
#define CFG_ACC_WAKE_THS      2          // ⚠ WAKE_UP_THS (stesso significato sui due sensori), 1 LSB = fondo scala/64 (±2 g: 31,25 mg)
#define CFG_ACC_WAKE_DUR      0          // ⚠ WAKE_UP_DUR, durata minima sopra soglia

// ---------------- Statistiche e schermata di chiusura ----------------
#define CFG_GOAL_MIN          30         // ⚠ obiettivo giornaliero in minuti
#define CFG_SHOW_STRIP        1          // striscia 480x60 nella schermata di chiusura
#define CFG_STRIP_BG          0x1        // bianco (indici palette .sf6)
#define CFG_STRIP_TEXT        0x0        // nero
#define CFG_STRIP_BAR         0x5        // blu
#define CFG_STRIP_BAR_DONE    0x6        // verde a obiettivo raggiunto
#define CFG_STRIP_FONT_SCALE  2          // font 5x7 ingrandito 2x (14 px)
#define CFG_STATS_LOG_MAX     16384      // ⚠ byte massimi del registro sessioni in flash interna

// ---------------- Batteria ----------------
#define CFG_ADC_REF_MV        3600       // riferimento ADC di default del core (0,6 V interni, guadagno 1/6)
#define CFG_VBAT_EMPTY_MV     3100       // utile fino a ~3,1 V (ARCH §2)
#define CFG_VBAT_FULL_MV      4200       // ⚠ LiPo carica

// ---------------- Memoria foto (FAT sulla flash QSPI, vista anche via USB) ----------------
#define CFG_PHOTO_DIR         "/FOTO"
#define CFG_PHOTO_EXT         ".sf6"
#define CFG_ALBUM_PREFIX      "ALBUM"    // ⚠ cartella creata se BLE chiede un album che non c'è
#define CFG_UPLOAD_TMP        "/FOTO/_UPLOAD.TMP"
#define CFG_UPLOAD_PREFIX     "BLE"      // nomi delle foto ricevute: BLE00001.sf6 ...
#define CFG_STATS_CSV         "/STATS.CSV"
#define CFG_USB_VENDOR        "Segnafoto"
#define CFG_USB_PRODUCT       "Foto"
#define CFG_USB_REATTACH_MS   10         // pausa staccare/riattaccare USB per mostrare la chiavetta

// ---------------- BLE e NFC ----------------
#define CFG_BLE_NAME_PREFIX   "Segnafoto-"   // + ultime 4 cifre hex del MAC (protocollo §4)
// Advertising senza timer: acceso finché c'è luce su una faccia (libro aperto), spento al buio.
// Senza fototransistor (CFG_LIGHT_SENSORS 0) resta sempre acceso.
#define CFG_BLE_ADV_FAST_UNITS 32        // ⚠ intervallo advertising veloce, unità 0,625 ms (20 ms)
#define CFG_BLE_ADV_SLOW_UNITS 244       // ⚠ intervallo lento (152,5 ms)
#define CFG_BLE_ADV_FAST_S    30         // ⚠ secondi di advertising veloce prima del lento
#define CFG_BLE_POLL_MS       20UL       // ciclo principale mentre il telefono è connesso
#define CFG_BLE_RX_SLOTS      72         // pacchetti in coda: almeno 16 KB + 1 pacchetto (protocollo §7)
#define CFG_BLE_TX_POWER      0          // ⚠ dBm
#define CFG_NFC_URI           "https://papaleoluca6-rgb.github.io/segnafoto/"  // GitHub Pages del repo
#define CFG_NFC_IRQ_PRIORITY  7          // priorità libera per l'app con SoftDevice S140
// Tempo massimo tra fine comando del lettore e risposta del tag (FRAMEDELAYMAX, unità 1/13,56 MHz).
// Default del registro 0x1000 ≈ 302 µs: con BLE attivo l'interrupt a priorità 7 arriva spesso dopo.
#define CFG_NFC_FDT_MAX_FC    67800UL    // ⚠ ≈ 5 ms (FWT dei tag tipo 2); provare con più telefoni
#define CFG_SHOW_AFTER_UPLOAD 1          // ⚠ 1 = a fine caricamento BLE (disconnessione) mostra la foto
