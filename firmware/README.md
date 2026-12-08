# Firmware Segnafoto (fase 1, Arduino)

Schede: Seeed XIAO nRF52840 Plus o XIAO nRF52840 Sense, core `Seeeduino:nrf52` 1.1.13. Lo stesso sketch
sceglie il file della scheda dalla FQBN (`board_xiao.h` per la Plus, `board_xiao_sense.h` per la Sense).

```
firmware/
├── common/                  logica portabile (C++11, niente API Arduino) = libreria "SegnafotoCommon"
│   ├── src/                 macchina a stati, statistiche, formato .sf6, protocollo BLE, CRC-32,
│   │   │                    tag NFC, striscia statistiche, app.cpp (collega tutto)
│   │   └── hal/hal_*.h      interfacce verso l'hardware (da riscrivere per nRF Connect SDK)
│   └── test/                test sul PC (g++, nessuna dipendenza)
└── arduino/segnafoto/       sketch: segnafoto.ino, config.h, board_*.h, hal_*_arduino.cpp
```

**Schede**: Arduino serve solo per la XIAO. La PCB (schema H-02, modulo MDBT50Q) andrà su nRF Connect SDK
(riga N-01): nessuna variante Arduino per la PCB.

- `board_xiao.h`: pin e valori della XIAO Plus (pin Arduino Dxx), incluso da `config.h` con FQBN `xiaonRF52840Plus`.
- `board_xiao_sense.h`: XIAO Sense (solo D0–D10, accelerometro LSM6DS3TR-C di bordo), con FQBN `xiaonRF52840Sense`.
- `board_pcb.h`: pin P0.xx/P1.xx e valori della PCB (accelerometro 0x19, partitore 10 M/10 M senza pin di
  abilitazione, EPD_PWR_EN attivo basso, flash W25Q256 32 MB, CHG_STAT, buzzer non montato), scritto senza API
  Arduino perché N-01 lo riusi. Arduino non lo compila.
- `config.h`: solo parametri non legati alla scheda (tempi, soglie, display, BLE...).

## Prima volta: collegare la libreria comune

arduino-cli compila solo le librerie che trova nello sketchbook. Una volta sola, crea un collegamento
(junction, nessun file copiato) da `Documents\Arduino\libraries\SegnafotoCommon` a `firmware\common`:

```powershell
New-Item -ItemType Junction -Path "$HOME\Documents\Arduino\libraries\SegnafotoCommon" -Target "$PWD\firmware\common"
```

(da lanciare nella cartella del repo). Le librerie Adafruit (Bluefruit, SPIFlash, TinyUSB, SdFat, LittleFS)
sono già nel core: non serve installare altro.

## Compilare, caricare, leggere i messaggi

```powershell
arduino-cli compile --fqbn Seeeduino:nrf52:xiaonRF52840Plus firmware/arduino/segnafoto
```

```powershell
arduino-cli upload -p COM5 --fqbn Seeeduino:nrf52:xiaonRF52840Plus firmware/arduino/segnafoto
```

```powershell
arduino-cli monitor -p COM5 -c baudrate=115200
```

(sostituisci `COM5` con la porta della XIAO, `arduino-cli board list`).

## Test della logica sul PC

```powershell
pwsh -File firmware/common/test/run_tests.ps1
```

## Primo collaudo: cosa cambiare in `config.h`

I valori regolabili sono in `firmware/arduino/segnafoto/config.h` e, per pin/batteria/accelerometro/flash,
in `board_xiao.h`; quelli con ⚠ sono d'esempio.

1. **Pin** (`CFG_PIN_*` in `board_xiao.h`): la mappa proposta è nella tabella sotto. Cablare così o cambiare lì.
2. **Display senza foto**: `CFG_DEMO 1` → al primo avvio compaiono 6 barre (nero, bianco, giallo, rosso,
   blu, verde dall'alto). Se i colori sono sbagliati: `CFG_EPD_COLOR_LUT`; se i pixel sono scambiati a coppie:
   `CFG_EPD_SWAP_NIBBLES 1`; se BUSY va in timeout: controllare il cavo e `CFG_EPD_BUSY_IDLE`.
3. **Luce**: col monitor seriale guardare i valori ADC a libro aperto/chiuso e impostare `CFG_LIGHT_THRESHOLD_RAW`.
4. **Accelerometro**: soglia `CFG_ACC_WAKE_THS` (più bassa = più sensibile). Indirizzo I2C `CFG_ACC_I2C_ADDR`
   in `board_xiao.h`: 0x18 o 0x19 secondo come il breakout DFRobot SEN0405 collega SA0 ⚠.
5. **NFC**: `CFG_NFC_URI` con l'indirizzo vero della pagina web.
6. **Flash**: al primo avvio la flash viene formattata (FAT) e compare come chiavetta USB con la cartella `FOTO/`.
   Il monitor stampa il JEDEC letto: deve essere `856015` (P25Q16H), altrimenti correggere `CFG_QSPI_FLASH_DEVICE` (`board_xiao.h`).

### Mappa pin proposta (XIAO nRF52840 Plus) ⚠

Fonte: `variant.h`/`variant.cpp` del core Seeeduino nrf52 1.1.13 (D11–D19 sono i pad sul retro).

| Pin XIAO | nRF52840 | Segnale |
|---|---|---|
| D0 / A0 | P0.02 (AIN0) | ALS_FRONT |
| D1 / A1 | P0.03 (AIN1) | ALS_BACK |
| D2 | P0.28 | ALS_EN |
| D3 | P0.29 | ACC_INT1 |
| D4 / D5 | P0.04 / P0.05 | I2C SDA / SCL (LIS2DW12) |
| D6 | P1.11 | EPD DC |
| D7 | P1.12 | EPD CS |
| D8 | P1.13 | EPD SCK |
| D9 | P1.14 | (MISO, libero) |
| D10 | P1.15 | EPD MOSI (SDA del display) |
| D11 | P0.15 | EPD RST |
| D12 | P0.19 | EPD BUSY |
| D13 | P1.01 | libero |
| D14 / D15 | P0.09 / P0.10 | antenna NFC |
| D16 | P0.31 | lettura batteria (non usare) |
| D17 / D18 / D19 | P1.03 / P1.05 / P1.07 | tasti MODE / NEXT / ACTION |

**Display**: a display spento il firmware ferma l'SPI e porta bassi CS, DC, RST, SCK e MOSI (niente
alimentazione parassita dai GPIO); alla riaccensione aspetta `CFG_EPD_PWR_SETTLE_MS` ⚠ prima del reset.
Collegare la XIAO ai pin logici dell'adattatore osptek (BUSY, RST, DC, CS, SCL, SDA, 3V3, GND),
mai direttamente all'FPC: i pin 1–7, 16 e 18–32 dell'FPC sono ad alta tensione.

## Demo display con XIAO Sense

Serve solo la XIAO Sense, l'adattatore osptek e il display: niente sensori, niente foto. Con `CFG_DEMO 1`
all'accensione compaiono 6 barre orizzontali di colore.

⚠ **Usare solo l'adattatore osptek, mai l'FPC del display collegato direttamente**: il pin 1 e gli altri pin
ad alta tensione dell'FPC (1–7, 16, 18–32) non devono mai arrivare alla XIAO.

L'adattatore osptek (EPD037A02, `20261105_V0.1`) ha un connettore 2×20 in formato Raspberry Pi, pensato per
una scheda ESP32-P4: la serigrafia dà i GPIO dell'ESP32-P4 e la "EINK PIN MAP" (MOSI→GPIO1, CLK→GPIO4,
CS→GPIO5, DC→GPIO2, RST→GPIO47, BUSY→GPIO0). Numerazione come sul Raspberry Pi: pin 1 = 3V3 (segno `°`
sulla serigrafia), dispari su una fila, pari sull'altra. Ricavata dalla foto della scheda: ⚠ verificare col
tester prima di alimentare (3V3 sui pin 1 e 17, GND sui pin 6/9/14/20/25/30/39).

| Segnale | Pin connettore adattatore | GPIO in serigrafia | XIAO Sense | nRF52840 |
|---|---|---|---|---|
| 3V3 | 1 (o 17) | 3V3 | 3V3 | — |
| GND | 6 (o 9, 14, 20, 25, 30, 39) | GND | GND | — |
| MOSI | 19 | GPIO1 | D10 | P1.15 |
| CLK (SCK) | 23 | GPIO4 | D8 | P1.13 |
| CS | 24 | GPIO5 | D7 | P1.12 |
| DC | 22 | GPIO2 | D6 | P1.11 |
| RST | 11 | GPIO47 | D3 | P0.29 |
| BUSY | 18 | GPIO0 | D2 | P0.28 |

**Non collegare i pin 2 e 4 (5V0)** né gli altri pin del connettore. Sono gli stessi pin SPI0 di un
Raspberry Pi (19/23/24), conferma che la numerazione è quella.

D9 (MISO) resta per il tasto ACTION: il firmware sposta il MISO dell'SPI su un pin interno non usato.
Tasti (facoltativi per la demo): D4 MODE, D5 NEXT, D9 ACTION verso GND. Fototransistor: A0 / A1.

Compilare e caricare con la demo attiva (senza modificare `config.h`):

```powershell
arduino-cli compile --fqbn Seeeduino:nrf52:xiaonRF52840Sense --build-property "compiler.cpp.extra_flags=-DCFG_DEMO=1" firmware/arduino/segnafoto
```

```powershell
arduino-cli upload -p COM5 --fqbn Seeeduino:nrf52:xiaonRF52840Sense firmware/arduino/segnafoto
```

```powershell
arduino-cli monitor -p COM5 -c baudrate=115200
```

(oppure mettere `CFG_DEMO 1` in `config.h` e compilare senza `--build-property`).

**Cosa aspettarsi**: il refresh di un pannello a 6 colori è lungo, 15–30 s ⚠ (da misurare, va in
`docs/misure.md`), con lampeggi durante l'aggiornamento. Alla fine, dall'alto: nero, bianco, giallo, rosso,
blu, verde. Il monitor seriale può dire `accel: not found` o `flash: ...`: nella demo non conta.

**Se qualcosa non va**:
- barre giuste ma pixel scambiati a coppie (righe sfrangiate, colori mescolati a strisce sottili):
  `CFG_EPD_SWAP_NIBBLES 1` in `config.h`;
- colori al posto sbagliato: `CFG_EPD_COLOR_LUT`;
- resta bianco o non cambia: controllare 3V3/GND e i fili CS, DC, RST, BUSY; se il monitor stampa
  `epd: BUSY timeout`, controllare il filo BUSY e `CFG_EPD_BUSY_IDLE`; provare `CFG_EPD_SPI_HZ` più basso
  (in `board_xiao_sense.h`) se i fili sono lunghi.

## Come funziona (in breve)

- **Foto**: file `.sf6` in `FOTO/` (album = sottocartelle), ordine alfabetico. Si caricano copiandoli sulla
  chiavetta USB o dal telefono via BLE (pagina web aperta dal tag NFC).
- **Lettura**: luce su una faccia per 3 s → nuova foto e cronometro; buio su entrambe per 5 s → si salva la
  sessione e compare la foto con la striscia statistiche in basso (480×60). 2 h senza movimento = pausa
  (`CFG_IDLE_PAUSE_MS`).
- **Bluetooth**: visibile solo a libro aperto (luce su una faccia), senza limite di tempo; al buio l'advertising si spegne.
  Senza fototransistor (`CFG_LIGHT_SENSORS 0`, prototipo XIAO attuale) è sempre visibile.
- **Tasti** (solo a libro aperto): NEXT foto successiva, MODE album successivo, ACTION lungo = blocca la foto.
- **Stima "fine tra"**: dalla pagina web (SET_BOOK) il segnalibro riceve titolo, pagine totali e pagina attuale.
  Per ogni libro salva la prima pagina ricevuta (inizio del tracciamento), l'ultima e il tempo letto da allora:
  velocità = (ultima − prima) / tempo, "fine tra" = (totali − ultima) / velocità. Un titolo diverso fa ripartire
  il conto. La pagina si aggiorna solo dal telefono (inserimento con i tasti non ancora fatto).
- **Statistiche**: in flash interna (non visibile da USB); `STATS.CSV` sulla chiavetta, in sola lettura,
  viene riscritto a ogni chiusura quando la chiavetta non è collegata al PC.
