# Misure reali

Ogni riga: data, cosa, valore, condizioni, strumento.

| Data | Misura | Valore | Condizioni | Strumento |
|---|---|---|---|---|
| 2026-12-07 | Refresh completo EPD037A02 (reset + init + 172 800 byte + PON/DRF/POF), dall'avvio di `display::show` al ritorno | 29 951 ms | XIAO nRF52840 Sense, USB dal PC, SPI 2 MHz su cavi volanti, foto di prova (6 barre + cerchio rosso), temperatura ambiente ⚠ non misurata | `millis()` nel firmware, log seriale `display: refresh ok` |
| 2026-12-07 | Caricamento di una foto `.sf6` (172 816 byte) via BLE, da BEGIN a risposta END | 6,9–7,5 s | PC Linux (BlueZ, script Python bleak), pacchetti da 240 byte senza risposta, finestra 16 KB, MTU 247 | orologio del PC |
| 2026-12-08 | Refresh completo con rotazione 90° nel firmware (bande da 48 righe, letture dalla flash QSPI) | 30 533–30 545 ms | come sopra, foto da `/FOTO` | `millis()`, log `display: refresh ok` |
